#include "cache.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "cache";
#define MAGIC 0x43414348u /* "CACH" */

typedef struct {
    uint32_t magic, size;
} hdr_t;

bool cache_load(const char *key, void *data, size_t size)
{
    nvs_handle_t h;
    if (nvs_open("cache", NVS_READONLY, &h) != ESP_OK) return false;
    size_t n = 0;
    bool ok = false;
    if (nvs_get_blob(h, key, NULL, &n) == ESP_OK && n == sizeof(hdr_t) + size) {
        uint8_t *buf = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
        if (buf && nvs_get_blob(h, key, buf, &n) == ESP_OK) {
            hdr_t hd;
            memcpy(&hd, buf, sizeof hd);
            if (hd.magic == MAGIC && hd.size == size) {
                memcpy(data, buf + sizeof hd, size);
                ok = true;
            }
        }
        heap_caps_free(buf);
    }
    nvs_close(h);
    ESP_LOGI(TAG, "%s: %s", key, ok ? "loaded" : "none");
    return ok;
}

void cache_save(const char *key, const void *data, size_t size)
{
    /* Settings, Wi-Fi and PHY calibration share this 24 KB NVS partition. Live data plus
     * this write must leave the page NVS keeps for itself and one more page free, so a
     * settings save always fits. Erased entries are reclaimed by NVS and don't count. */
    size_t n = sizeof(hdr_t) + size;
    size_t need = (n + 31) / 32 + 4;
    nvs_stats_t st;
    if (nvs_get_stats(NULL, &st) == ESP_OK && st.used_entries + need + 2 * 126 > st.total_entries) {
        ESP_LOGW(TAG, "%s: skipped, NVS nearly full (%u of %u entries used)", key,
                 (unsigned)st.used_entries, (unsigned)st.total_entries);
        return;
    }
    nvs_handle_t h;
    if (nvs_open("cache", NVS_READWRITE, &h) != ESP_OK) return;
    uint8_t *buf = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
    if (buf) {
        hdr_t hd = { MAGIC, (uint32_t)size };
        memcpy(buf, &hd, sizeof hd);
        memcpy(buf + sizeof hd, data, size);
        esp_err_t err = nvs_set_blob(h, key, buf, n);
        if (err == ESP_OK) err = nvs_commit(h);
        if (err != ESP_OK) ESP_LOGW(TAG, "%s: %s", key, esp_err_to_name(err));
        heap_caps_free(buf);
    }
    nvs_close(h);
}
