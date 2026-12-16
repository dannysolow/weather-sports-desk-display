#include "weather.h"
#include "net.h"
#include "cache.h"
#include "wx_view.h"

#include <stdio.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "weather";

#define OBS_EVERY_S     (10 * 60)
#define FC_EVERY_S      (30 * 60)
#define RETRY_S         (2 * 60)
#define BUF_SIZE        (64 * 1024)   /* a forecast is about 15 KB */
#define REGRID_AFTER    2             /* forecast failures in a row before re-looking up the grid */
#define CACHE_EVERY_S   (3 * 3600)    /* forecast to flash at most this often */

typedef struct {
    place_t cfg;
    wx_obs_t obs;
    wx_forecast_t fc;
    bool have_obs, have_fc;
    time_t obs_due, fc_due;  /* uptime seconds */
    int fc_fails;
    time_t fc_saved;         /* uptime of the last forecast written to flash */
    int obs_src;             /* 0 station, 1 station2 */
    char obs_note[32];       /* why the fallback, or why nothing: "KSRQ no temp" */
} place_state_t;

static place_state_t *s_p;    /* PSRAM, SETTINGS_PLACES */
static SemaphoreHandle_t s_lock;
static volatile bool s_paused;
static volatile uint32_t s_seq;
static volatile bool s_any_fc;
static weather_stats_t s_stats;
static char *s_buf;

static time_t uptime_s(void) { return (time_t)(xTaskGetTickCount() / configTICK_RATE_HZ); }

static bool get(const char *url)
{
    int n = net_https_get(url, s_buf, BUF_SIZE);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (n < 0) s_stats.failed++;
    else {
        s_stats.ok++;
        s_stats.last_ok = time(NULL);
    }
    xSemaphoreGive(s_lock);
    return n >= 0;
}

/* Current conditions come from aviationweather.gov METARs: one request for both of a
 * place's stations. api.weather.gov's observation feed has stalled for hours at a time
 * (Dec 15 and 16: every station's latest observation stuck at noon while the stations
 * kept reporting), so it is only the fallback when the METAR request itself fails.
 * Good = a temperature under 2 hours old. */
static bool parse_station(bool metar, const char *station, wx_obs_t *o, bool *good, char *why, size_t why_len)
{
    *good = false;
    bool ok = metar ? wx_parse_metar(s_buf, station, o) : wx_parse_obs(s_buf, o);
    if (!ok) {
        snprintf(why, why_len, "%s none", station);
        return false;
    }
    if (!o->has_temp) snprintf(why, why_len, "%s no temp", station);
    else if (time(NULL) - o->time > WX_OBS_STALE_S) snprintf(why, why_len, "%s old", station);
    else *good = true;
    return true;
}

static void fetch_obs(place_state_t *p)
{
    static wx_obs_t a, b;
    char url[160], why[24] = "", why2[24] = "";
    bool good_a = false, good_b = false, ok_a = false, ok_b = false;
    const char *s2 = p->cfg.station2;
    snprintf(url, sizeof url, "https://aviationweather.gov/api/data/metar?ids=%s%s%s&format=json&hours=3",
             p->cfg.station, s2[0] ? "," : "", s2);
    bool metar = get(url);
    if (metar) {
        ok_a = parse_station(true, p->cfg.station, &a, &good_a, why, sizeof why);
        if (!good_a && s2[0]) ok_b = parse_station(true, s2, &b, &good_b, why2, sizeof why2);
    } else {
        snprintf(url, sizeof url, "https://api.weather.gov/stations/%s/observations?limit=6", p->cfg.station);
        if (get(url)) ok_a = parse_station(false, p->cfg.station, &a, &good_a, why, sizeof why);
        else snprintf(why, sizeof why, "%s failed", p->cfg.station);
        if (!good_a && s2[0]) {
            snprintf(url, sizeof url, "https://api.weather.gov/stations/%s/observations?limit=6", s2);
            if (get(url)) ok_b = parse_station(false, s2, &b, &good_b, why2, sizeof why2);
            else snprintf(why2, sizeof why2, "%s failed", s2);
        }
    }

    const wx_obs_t *use = NULL;
    int src = 0;
    if (good_a) use = &a;
    else if (good_b) { use = &b; src = 1; }
    else if (ok_a && (!ok_b || a.time >= b.time)) use = &a;
    else if (ok_b) { use = &b; src = 1; }

    /* Keep what we have if this round found nothing newer. */
    bool newer = use && (!p->have_obs || use->time >= p->obs.time || good_a || good_b);
    p->obs_due = uptime_s() + (good_a || good_b ? OBS_EVERY_S : RETRY_S);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    snprintf(p->obs_note, sizeof p->obs_note, "%s%s%s", good_a ? "" : why,
             !good_a && !metar ? ", " : "", metar ? "" : "nws");
    if (newer) {
        p->obs = *use;
        p->have_obs = true;
        p->obs_src = src;
        s_seq++;
    }
    xSemaphoreGive(s_lock);
    if (!use) {
        ESP_LOGW(TAG, "%s: no observation (%s%s%s)", p->cfg.label, why, why2[0] ? ", " : "", why2);
        return;
    }
    ESP_LOGI(TAG, "%s: %s %.0f F, %s%s%s", p->cfg.label, src ? s2 : p->cfg.station,
             use->has_temp ? use->temp_f : -999.0f, metar ? "metar" : "nws", why[0] ? " after " : "", why);
}

/* The forecast grid for a place can change when NWS redraws its offices' areas. */
static void regrid(place_state_t *p)
{
    char url[96], grid[24];
    snprintf(url, sizeof url, "https://api.weather.gov/points/%.4f,%.4f", p->cfg.lat, p->cfg.lon);
    if (get(url) && wx_parse_points(s_buf, grid, sizeof grid) && strcmp(grid, p->cfg.grid)) {
        ESP_LOGW(TAG, "%s: grid %s -> %s", p->cfg.label, p->cfg.grid, grid);
        snprintf(p->cfg.grid, sizeof p->cfg.grid, "%s", grid);
    }
}

static void fetch_fc(place_state_t *p)
{
    static wx_forecast_t f;
    char url[128];
    if (!p->cfg.grid[0]) regrid(p);
    snprintf(url, sizeof url, "https://api.weather.gov/gridpoints/%s/forecast", p->cfg.grid);
    bool ok = p->cfg.grid[0] && get(url) && wx_parse_forecast(s_buf, &f);
    p->fc_due = uptime_s() + (ok ? FC_EVERY_S : RETRY_S);
    if (!ok) {
        ESP_LOGW(TAG, "%s forecast failed", p->cfg.grid);
        if (++p->fc_fails >= REGRID_AFTER) {
            p->fc_fails = 0;
            regrid(p);
        }
        return;
    }
    p->fc_fails = 0;
    if (!p->fc_saved || uptime_s() - p->fc_saved > CACHE_EVERY_S) {
        char key[16];
        snprintf(key, sizeof key, "fc%d", (int)(p - s_p));
        cache_save(key, &f, sizeof f);
        p->fc_saved = uptime_s();
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    p->fc = f;
    p->have_fc = true;
    s_any_fc = true;
    s_seq++;
    xSemaphoreGive(s_lock);
    ESP_LOGI(TAG, "%s: %d periods", p->cfg.grid, f.n);
}

static void weather_task(void *arg)
{
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (s_paused || !net_connected() || !net_time_synced()) continue;
        time_t now = uptime_s();
        for (int i = 0; i < SETTINGS_PLACES && !s_paused; i++) {
            place_state_t *p = &s_p[i];
            if (!p->cfg.station[0] && !p->cfg.grid[0] && p->cfg.lat == 0) continue;
            if (p->cfg.station[0] && now >= p->obs_due) fetch_obs(p);
            if (now >= p->fc_due) fetch_fc(p);
        }
    }
}

void weather_start(const settings_t *cfg)
{
    s_lock = xSemaphoreCreateMutex();
    s_p = heap_caps_calloc(SETTINGS_PLACES, sizeof *s_p, MALLOC_CAP_SPIRAM);
    s_buf = heap_caps_malloc(BUF_SIZE, MALLOC_CAP_SPIRAM);
    if (!s_lock || !s_p || !s_buf) {
        ESP_LOGE(TAG, "out of memory");
        return;
    }
    for (int i = 0; i < SETTINGS_PLACES; i++) {
        s_p[i].cfg = cfg->place[i];
        char key[16];
        snprintf(key, sizeof key, "fc%d", i);
        /* Shown until the first fetch; its own age makes it read as old. */
        s_p[i].have_fc = cache_load(key, &s_p[i].fc, sizeof s_p[i].fc);
    }
    xTaskCreatePinnedToCore(weather_task, "weather", 8192, NULL, 3, NULL, 0);
}

void weather_set_paused(bool paused) { s_paused = paused; }

bool weather_get(int place, wx_obs_t *obs, wx_forecast_t *fc, bool *have_obs, bool *have_fc)
{
    *have_obs = *have_fc = false;
    if (!s_p || place < 0 || place >= SETTINGS_PLACES) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const place_state_t *p = &s_p[place];
    *have_obs = p->have_obs;
    *have_fc = p->have_fc;
    if (obs && p->have_obs) *obs = p->obs;
    if (fc && p->have_fc) *fc = p->fc;
    xSemaphoreGive(s_lock);
    return *have_obs || *have_fc;
}

int weather_obs_source(int place)
{
    if (!s_p || place < 0 || place >= SETTINGS_PLACES) return 0;
    return s_p[place].obs_src;
}

void weather_obs_info(int place, char *out, size_t len)
{
    if (!s_p || place < 0 || place >= SETTINGS_PLACES) {
        snprintf(out, len, "-");
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const place_state_t *p = &s_p[place];
    const char *stn = p->obs_src ? p->cfg.station2 : p->cfg.station;
    if (!p->have_obs) snprintf(out, len, "%s none", p->cfg.station);
    else if (!p->obs.has_temp) snprintf(out, len, "%s no temp", stn);
    else snprintf(out, len, "%s %ldm", stn, (long)((time(NULL) - p->obs.time) / 60));
    if (p->obs_note[0])
        snprintf(out + strlen(out), len - strlen(out), " (%s)", p->obs_note);
    xSemaphoreGive(s_lock);
}

uint32_t weather_seq(void) { return s_seq; }
bool weather_any_forecast(void) { return s_any_fc; }

weather_stats_t weather_stats(void)
{
    weather_stats_t st = { 0 };
    if (!s_lock) return st;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    st = s_stats;
    xSemaphoreGive(s_lock);
    return st;
}
