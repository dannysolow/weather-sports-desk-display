#include "tides.h"
#include "net.h"
#include "cache.h"

#include <stdio.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "tides";

#define STATION   "8726278"
#define EVERY_S   (6 * 3600)
#define RETRY_S   (15 * 60)
#define BUF_SIZE  (16 * 1024)   /* four days of highs and lows is under 2 KB */

static SemaphoreHandle_t s_lock;
static tide_t s_tide, s_scratch;
static bool s_have;
static volatile bool s_paused;
static volatile uint32_t s_seq;
static char *s_buf;

static bool fetch(void)
{
    char url[320], begin[12];
    time_t yesterday = time(NULL) - 86400;
    struct tm tm;
    gmtime_r(&yesterday, &tm);
    strftime(begin, sizeof begin, "%Y%m%d", &tm);
    snprintf(url, sizeof url,
             "https://api.tidesandcurrents.noaa.gov/api/prod/datagetter?product=predictions"
             "&datum=MLLW&time_zone=gmt&units=english&format=json&interval=hilo"
             "&station=" STATION "&begin_date=%s&range=96&application=weather_sports_desk_display",
             begin);
    int n = net_https_get(url, s_buf, BUF_SIZE);
    if (n < 0 || !tide_parse_noaa(s_buf, (size_t)n, &s_scratch)) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_tide = s_scratch;
    s_have = true;
    s_seq++;
    xSemaphoreGive(s_lock);
    cache_save("tides", &s_scratch, sizeof s_scratch);
    ESP_LOGI(TAG, "%d highs and lows", s_scratch.n);
    return true;
}

static void tides_task(void *arg)
{
    (void)arg;
    time_t due = 0;
    vTaskDelay(pdMS_TO_TICKS(8000)); /* after the first weather and schedule requests */
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (s_paused || !net_connected() || !net_time_synced()) continue;
        time_t up = (time_t)(xTaskGetTickCount() / configTICK_RATE_HZ);
        if (up < due) continue;
        bool ok = fetch();
        if (!ok) ESP_LOGW(TAG, "predictions failed");
        due = up + (ok ? EVERY_S : RETRY_S);
    }
}

void tides_start(void)
{
    s_lock = xSemaphoreCreateMutex();
    s_buf = heap_caps_malloc(BUF_SIZE, MALLOC_CAP_SPIRAM);
    if (!s_lock || !s_buf) {
        ESP_LOGE(TAG, "out of memory");
        return;
    }
    s_have = cache_load("tides", &s_tide, sizeof s_tide);
    xTaskCreatePinnedToCore(tides_task, "tides", 6144, NULL, 3, NULL, 0);
}

void tides_set_paused(bool paused) { s_paused = paused; }

bool tides_get(tide_t *out)
{
    if (!s_lock) return false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool have = s_have;
    if (have) *out = s_tide;
    xSemaphoreGive(s_lock);
    return have;
}

uint32_t tides_seq(void) { return s_seq; }
