#include "games.h"
#include "net.h"
#include "cache.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "games";

#define EVERY_S   (3 * 3600)
#define RETRY_S   (15 * 60)
#define BUF_SIZE  (1024 * 1024)   /* ESPN MLS team schedule is ~650 KB */
#define MLB_BACK_DAYS  14
#define MLB_AHEAD_DAYS 150

typedef enum { SRC_ESPN, SRC_MLB } source_t;

static const struct {
    source_t src;
    const char *path;   /* ESPN sport/league */
    const char *id;     /* ESPN team id or abbreviation; MLB team id */
    bool short_names;
} k_teams[GAMES_TEAMS] = {
    { SRC_ESPN, "football/nfl", "bal", true },     /* Ravens */
    { SRC_MLB, NULL, "110", false },               /* Orioles */
    { SRC_ESPN, "soccer/usa.1", "21812", false },  /* St. Louis CITY SC */
};

typedef struct {
    sched_t s;
    bool have;
    time_t updated;
    time_t due; /* uptime seconds */
} team_state_t;

static team_state_t *s_t;  /* PSRAM */

typedef struct {
    sched_t s;
    time_t updated;
} saved_t;
static sched_t *s_scratch;
static SemaphoreHandle_t s_lock;
static volatile bool s_paused;
static volatile uint32_t s_seq;
static games_stats_t s_stats;
static char *s_buf;

static time_t uptime_s(void) { return (time_t)(xTaskGetTickCount() / configTICK_RATE_HZ); }

static void *psram_malloc(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }

static int get(const char *url)
{
    int n = net_https_get(url, s_buf, BUF_SIZE);
    xSemaphoreTake(s_lock, portMAX_DELAY);
    if (n < 0) s_stats.failed++;
    else s_stats.ok++;
    xSemaphoreGive(s_lock);
    return n;
}

static void ymd(time_t t, char *out, size_t len)
{
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(out, len, "%Y-%m-%d", &tm);
}

static bool fetch(int i)
{
    char url[512];
    sched_t *s = s_scratch;
    sched_clear(s);
    int n;
    if (k_teams[i].src == SRC_ESPN) {
        snprintf(url, sizeof url, "https://site.api.espn.com/apis/site/v2/sports/%s/teams/%s/schedule",
                 k_teams[i].path, k_teams[i].id);
        n = get(url);
        if (n < 0 || !sched_parse_espn_schedule(s_buf, (size_t)n, k_teams[i].short_names, s)) return false;
        /* Playoff games are only in the team's nextEvent; not fatal if this fails. */
        snprintf(url, sizeof url, "https://site.api.espn.com/apis/site/v2/sports/%s/teams/%s",
                 k_teams[i].path, k_teams[i].id);
        n = get(url);
        if (n < 0 || !sched_parse_espn_team(s_buf, (size_t)n, k_teams[i].short_names, s))
            ESP_LOGW(TAG, "%s: team info failed", k_teams[i].id);
    } else {
        char from[12], to[12];
        time_t now = time(NULL);
        ymd(now - MLB_BACK_DAYS * 86400L, from, sizeof from);
        ymd(now + MLB_AHEAD_DAYS * 86400L, to, sizeof to);
        snprintf(url, sizeof url,
                 "https://statsapi.mlb.com/api/v1/schedule?sportId=1&teamId=%s&startDate=%s&endDate=%s"
                 "&gameType=S,E,R,F,D,L,W&fields=dates,games,gamePk,gameDate,gameType,status,"
                 "abstractGameState,detailedState,startTimeTBD,teams,away,home,team,id,name,score,"
                 "leagueRecord,wins,losses,venue",
                 k_teams[i].id, from, to);
        n = get(url);
        if (n < 0 || !sched_parse_mlb(s_buf, (size_t)n, atoi(k_teams[i].id), s)) return false;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_t[i].s = *s;
    s_t[i].have = true;
    s_t[i].updated = time(NULL);
    s_seq++;
    saved_t sv = { s_t[i].s, s_t[i].updated };
    xSemaphoreGive(s_lock);
    char key[16];
    snprintf(key, sizeof key, "sc%d", i);
    cache_save(key, &sv, sizeof sv);
    ESP_LOGI(TAG, "%s: %d upcoming, record %s", k_teams[i].id, s->n, s->record[0] ? s->record : "-");
    return true;
}

static void games_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(5000)); /* let the first weather fetch go first */
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (s_paused || !net_connected() || !net_time_synced()) continue;
        for (int i = 0; i < GAMES_TEAMS && !s_paused; i++) {
            if (uptime_s() < s_t[i].due) continue;
            bool ok = fetch(i);
            if (!ok) ESP_LOGW(TAG, "%s: schedule failed", k_teams[i].id);
            s_t[i].due = uptime_s() + (ok ? EVERY_S : RETRY_S);
        }
    }
}

void games_start(void)
{
    /* Schedules parse one event at a time, but an event tree can still be tens of KB:
     * keep cJSON in PSRAM so it never squeezes Wi-Fi and TLS out of internal RAM. */
    cJSON_Hooks hooks = { .malloc_fn = psram_malloc, .free_fn = heap_caps_free };
    cJSON_InitHooks(&hooks);

    s_lock = xSemaphoreCreateMutex();
    s_t = heap_caps_calloc(GAMES_TEAMS, sizeof *s_t, MALLOC_CAP_SPIRAM);
    s_scratch = heap_caps_calloc(1, sizeof *s_scratch, MALLOC_CAP_SPIRAM);
    s_buf = heap_caps_malloc(BUF_SIZE, MALLOC_CAP_SPIRAM);
    if (!s_lock || !s_t || !s_scratch || !s_buf) {
        ESP_LOGE(TAG, "out of memory");
        return;
    }
    for (int i = 0; i < GAMES_TEAMS; i++) {
        static saved_t sv;
        char key[16];
        snprintf(key, sizeof key, "sc%d", i);
        if (cache_load(key, &sv, sizeof sv)) {
            s_t[i].s = sv.s;
            s_t[i].updated = sv.updated;
            s_t[i].have = true;
        }
    }
    xTaskCreatePinnedToCore(games_task, "games", 8192, NULL, 3, NULL, 0);
}

void games_set_paused(bool paused) { s_paused = paused; }

bool games_get(int team, sched_t *out, time_t *updated)
{
    if (!s_t || team < 0 || team >= GAMES_TEAMS) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool have = s_t[team].have;
    if (have) {
        *out = s_t[team].s;
        *updated = s_t[team].updated;
    }
    xSemaphoreGive(s_lock);
    return have;
}

uint32_t games_seq(void) { return s_seq; }

games_stats_t games_stats(void)
{
    games_stats_t st = { 0 };
    if (!s_lock) return st;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    st = s_stats;
    xSemaphoreGive(s_lock);
    return st;
}
