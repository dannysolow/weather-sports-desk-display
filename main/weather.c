#include "weather.h"
#include "net.h"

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

typedef struct {
    place_t cfg;
    wx_obs_t obs;
    wx_forecast_t fc;
    bool have_obs, have_fc;
    time_t obs_due, fc_due;  /* uptime seconds */
    int fc_fails;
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

static void fetch_obs(place_state_t *p)
{
    static wx_obs_t o;
    char url[128];
    snprintf(url, sizeof url, "https://api.weather.gov/stations/%s/observations/latest", p->cfg.station);
    bool ok = get(url) && wx_parse_obs(s_buf, &o);
    p->obs_due = uptime_s() + (ok ? OBS_EVERY_S : RETRY_S);
    if (!ok) {
        ESP_LOGW(TAG, "%s observation failed", p->cfg.station);
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    p->obs = o;
    p->have_obs = true;
    s_seq++;
    xSemaphoreGive(s_lock);
    ESP_LOGI(TAG, "%s: %s, %.0f F", p->cfg.station, o.text, o.has_temp ? o.temp_f : -999.0f);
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
    for (int i = 0; i < SETTINGS_PLACES; i++) s_p[i].cfg = cfg->place[i];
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
