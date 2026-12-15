#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "settings";

static void defaults(settings_t *s)
{
    memset(s, 0, sizeof *s);
    /* Grids and stations from api.weather.gov/points (checked Dec 9). v0.1.0 saved the
     * old short labels under p%d_label; those keys are no longer read. */
    strcpy(s->place[0].label, "Ellicott City, MD");
    strcpy(s->place[0].sub, "21042 \xC2\xB7 obs. BWI airport");
    s->place[0].lat = 39.2673;
    s->place[0].lon = -76.7983;
    strcpy(s->place[0].grid, "LWX/103,89");
    strcpy(s->place[0].station, "KBWI");
    strcpy(s->place[0].station2, "KDMH");
    strcpy(s->place[0].sub2, "21042 \xC2\xB7 obs. Baltimore Inner Harbor");
    strcpy(s->place[1].label, "Parrish, FL");
    strcpy(s->place[1].sub, "obs. Sarasota-Bradenton airport");
    s->place[1].lat = 27.5873;
    s->place[1].lon = -82.4243;
    strcpy(s->place[1].grid, "TBW/74,82");
    strcpy(s->place[1].station, "KSRQ");
    strcpy(s->place[1].station2, "KTPA");
    strcpy(s->place[1].sub2, "obs. Tampa airport");
    strcpy(s->tz, "EST5EDT,M3.2.0,M11.1.0");
    strcpy(s->tz_label, "Eastern");
}

static void get(nvs_handle_t h, const char *key, char *dst, size_t len)
{
    size_t n = len;
    if (nvs_get_str(h, key, dst, &n) != ESP_OK) {
        /* missing or too long: keep the default already in dst */
    }
}

static void get_num(nvs_handle_t h, const char *key, double *dst)
{
    char num[24] = "";
    get(h, key, num, sizeof num);
    if (num[0]) *dst = atof(num);
}

void settings_load(settings_t *s)
{
    defaults(s);
    nvs_handle_t h;
    if (nvs_open("cfg", NVS_READONLY, &h) != ESP_OK) return; /* nothing saved yet */
    get(h, "ssid", s->wifi_ssid, sizeof s->wifi_ssid);
    get(h, "pass", s->wifi_pass, sizeof s->wifi_pass);
    for (int i = 0; i < SETTINGS_PLACES; i++) {
        char key[12];
        snprintf(key, sizeof key, "p%d_title", i);
        get(h, key, s->place[i].label, sizeof s->place[i].label);
        snprintf(key, sizeof key, "p%d_sub", i);
        get(h, key, s->place[i].sub, sizeof s->place[i].sub);
        snprintf(key, sizeof key, "p%d_grid", i);
        get(h, key, s->place[i].grid, sizeof s->place[i].grid);
        snprintf(key, sizeof key, "p%d_stn", i);
        get(h, key, s->place[i].station, sizeof s->place[i].station);
        snprintf(key, sizeof key, "p%d_lat", i);
        get_num(h, key, &s->place[i].lat);
        snprintf(key, sizeof key, "p%d_lon", i);
        get_num(h, key, &s->place[i].lon);
    }
    get(h, "tz", s->tz, sizeof s->tz);
    get(h, "tz_label", s->tz_label, sizeof s->tz_label);
    nvs_close(h);
}

static void put(nvs_handle_t h, const char *key, const char *val)
{
    char cur[128];
    size_t n = sizeof cur;
    if (nvs_get_str(h, key, cur, &n) == ESP_OK && !strcmp(cur, val)) return;
    nvs_set_str(h, key, val);
}

bool settings_save(const settings_t *s)
{
    nvs_handle_t h;
    if (nvs_open("cfg", NVS_READWRITE, &h) != ESP_OK) return false;
    put(h, "ssid", s->wifi_ssid);
    put(h, "pass", s->wifi_pass);
    for (int i = 0; i < SETTINGS_PLACES; i++) {
        char key[12], num[24];
        snprintf(key, sizeof key, "p%d_title", i);
        put(h, key, s->place[i].label);
        snprintf(key, sizeof key, "p%d_sub", i);
        put(h, key, s->place[i].sub);
        snprintf(key, sizeof key, "p%d_grid", i);
        put(h, key, s->place[i].grid);
        snprintf(key, sizeof key, "p%d_stn", i);
        put(h, key, s->place[i].station);
        snprintf(key, sizeof key, "p%d_lat", i);
        snprintf(num, sizeof num, "%.4f", s->place[i].lat);
        put(h, key, num);
        snprintf(key, sizeof key, "p%d_lon", i);
        snprintf(num, sizeof num, "%.4f", s->place[i].lon);
        put(h, key, num);
    }
    put(h, "tz", s->tz);
    put(h, "tz_label", s->tz_label);
    board_flash_write_begin();
    esp_err_t err = nvs_commit(h);
    board_flash_write_end();
    nvs_close(h);
    if (err != ESP_OK) ESP_LOGE(TAG, "commit: %s", esp_err_to_name(err));
    return err == ESP_OK;
}

bool settings_has_wifi(const settings_t *s) { return s->wifi_ssid[0] != 0; }
