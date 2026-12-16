#include "app.h"
#include "bringup_ui.h"
#include "net.h"
#include "ota.h"
#include "portal.h"
#include "settings.h"
#include "weather.h"
#include "games.h"
#include "tides.h"
#include "garden.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_attr.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "fmt.h"
#include "pages.h"
#include "ui.h"
#include "sched_view.h"

static const char *TAG = "app";

#define NO_WIFI_AFTER_S   20
#define OFFLINE_BANNER_S  60    /* Wi-Fi down this long while rotating: say so */
#define HEAL_AFTER_S      (30 * 60) /* Wi-Fi up, every request failing this long: restart */
#define HEAL_MIN_FAILS    10
#define HEAL_LOW_HEAP     (8 * 1024) /* internal RAM this low: restart */

/* Survives esp_restart (not a power cut): self-heal restarts in a row, so an internet
 * outage behind a working router backs off to 1, 2, 4 hours between restarts. */
static RTC_NOINIT_ATTR uint32_t s_heals;
static RTC_NOINIT_ATTR uint32_t s_heals_magic;
#define HTTP_BUF          (32 * 1024)
#define SETUP_IDLE_S      (15 * 60) /* close setup if the phone never shows up */
#define RESTART_AFTER_MS  8000      /* after saving, so the phone can read the result */
#define OTA_BOOT_DELAY_S  120       /* first update check after start */
#define OTA_HOUR          3         /* daily check, local time, random minute */
#define PROVE_ONLINE_S    (10 * 60) /* an update that can't show live weather in this long rolls back */
#define PROVE_GIVE_UP_S   (30 * 60) /* ...unless the network was down: then keep it */

static settings_t s_cfg;
static volatile bool s_dirty = true;
static volatile bool s_in_hw_test;
static volatile bool s_in_setup;
static volatile bool s_req_setup, s_req_cancel, s_req_hw_test;
static volatile int s_req_next;
static TaskHandle_t s_app_task;

/* Rotating screens: see pages.c. Data fetching per screen arrives with each milestone. */
static int s_page;
static bool s_ready;            /* online with the clock set: rotation runs */
static time_t s_page_since;
static bool s_marked_valid;
static bool s_pending;          /* first boot after an update, not yet proven */
static uint32_t s_online_s;     /* seconds online this boot, for the rollback rule */
static bool s_boot_ota_done;
static int s_ota_yday = -1;
static int s_ota_minute;
static char *s_http;
static uint32_t s_wx_seq;
static wx_obs_t s_obs;          /* render scratch, too big for the stack */
static wx_forecast_t s_fc;
static wx_view_t s_view;
static uint32_t s_games_seq;
static sched_t s_sched;
static sched_view_t s_sview;
static uint32_t s_tides_seq;
static tide_t s_tide;
static tide_view_t s_tview;

/* ----------------------------------------------------------------- render */

static void render(time_t now)
{
    char clock[16];
    fmt_clock(now, clock, sizeof clock);
    bool online = net_connected();
    const char *home = s_cfg.place[0].label;

    if (!settings_has_wifi(&s_cfg)) {
        ui_show_no_wifi(home, net_time_synced() ? clock : "", "(no network set up yet)", "");
        return;
    }

    if (s_ready) {
        char note[96] = "";
        uint32_t down = online ? 0 : net_down_seconds();
        if (down > OFFLINE_BANNER_S) {
            time_t since = now - (time_t)down;
            char when[24];
            if (down < 20 * 3600) fmt_clock(since, when, sizeof when);
            else fmt_date(since, when, sizeof when);
            snprintf(note, sizeof note, "No Wi-Fi since %s \xC2\xB7 showing saved info", when);
        }
        ui_set_banner(note);
        char d[24], date[48];
        fmt_date(now, d, sizeof d);
        snprintf(date, sizeof date, "%s \xC2\xB7 %s", d, s_cfg.tz_label);
        const page_def_t *p = &k_pages[s_page];
        ui_pager_t pg = { .page = s_page, .pages = k_n_pages, .paused = false };
        if (p->kind == PAGE_WEATHER) {
            const place_t *pl = &s_cfg.place[p->place];
            bool ho, hf;
            weather_get(p->place, &s_obs, &s_fc, &ho, &hf);
            wx_view_build(ho ? &s_obs : NULL, hf ? &s_fc : NULL, now, &s_view);
            const char *sub = weather_obs_source(p->place) && pl->sub2[0] ? pl->sub2 : pl->sub;
            ui_show_weather(&s_view, pl->label, sub, clock, date, pg);
        } else if (p->kind == PAGE_TEAM) {
            time_t updated = 0;
            bool have = games_get(p->place, &s_sched, &updated);
            sched_view_build(have ? &s_sched : NULL, updated, now, &s_sview);
            ui_show_team(&s_sview, (ui_team_t)p->place, clock, date, pg);
        } else if (p->kind == PAGE_TIDES) {
            const place_t *pl = &s_cfg.place[p->place];
            bool have = tides_get(&s_tide);
            tide_view_build(have ? &s_tide : NULL, pl->lat, pl->lon, now, &s_tview);
            ui_show_tides(&s_tview, p->title, p->sub, clock, date, pg);
        } else if (p->kind == PAGE_GARDEN) {
            garden_frost_t fr[SETTINGS_PLACES];
            for (int i = 0; i < SETTINGS_PLACES; i++) {
                char name[48];
                snprintf(name, sizeof name, "%s", s_cfg.place[i].label);
                char *comma = strchr(name, ',');
                if (comma) *comma = 0; /* "Ellicott City, MD" -> "Ellicott City" */
                bool ho, hf;
                weather_get(i, NULL, &s_fc, &ho, &hf);
                garden_frost(hf ? &s_fc : NULL, name, now, &fr[i]);
            }
            char sub[64];
            struct tm tm;
            localtime_r(&now, &tm);
            strftime(sub, sizeof sub, "Thought for %A, %B ", &tm);
            snprintf(sub + strlen(sub), sizeof sub - strlen(sub), "%d", tm.tm_mday);
            ui_show_garden(garden_quote_for(now), fr, SETTINGS_PLACES, sub, clock, date, pg);
        } else {
            ui_show_placeholder(p->title, p->sub, p->body, clock, date, pg);
        }
        /* A build proves itself by getting a forecast and drawing a screen with it. */
        if (!s_marked_valid && weather_any_forecast()) {
            esp_ota_mark_app_valid_cancel_rollback();
            s_marked_valid = true;
        }
        return;
    }

    if (online) {
        char body[96];
        snprintf(body, sizeof body, "Connected to %s. Setting the clock\xE2\x80\xA6", s_cfg.wifi_ssid);
        ui_show_message("Getting ready", body);
    } else if (net_down_seconds() > NO_WIFI_AFTER_S) {
        ui_show_no_wifi(home, net_time_synced() ? clock : "", s_cfg.wifi_ssid, "");
    } else {
        char body[96];
        snprintf(body, sizeof body, "Connecting to %s" "\xE2\x80\xA6", s_cfg.wifi_ssid);
        ui_show_message("Getting ready", body);
    }
}

/* ------------------------------------------------------------------- ui */
/* These run in the LVGL task; the work happens in app_task. */

static void exit_hw_test(void)
{
    s_in_hw_test = false;
    s_dirty = true;
}

static void open_setup(void) { s_req_setup = true; }
static void cancel_setup(void) { s_req_cancel = true; }
static void open_hw_test(void) { s_req_hw_test = true; }
/* Wake the app task so a tap takes effect at once, not on the next tick. */
static void wake(void)
{
    if (s_app_task) xTaskNotifyGive(s_app_task);
}

static void tapped(void)
{
    s_req_next++;
    wake();
}

/* Anything to show without Wi-Fi: fetched this boot, or saved before a restart. */
static bool have_data(void)
{
    for (int i = 0; i < SETTINGS_PLACES; i++) {
        bool ho, hf;
        if (weather_get(i, NULL, NULL, &ho, &hf)) return true;
    }
    return false;
}

/* Moves to the next screen when its time is up, or at once on a tap; either way the
 * new screen gets its full time. Runs once the clock is set, online or with saved
 * weather to show (then with a banner); other states stay on their own screen. */
static void rotate(time_t now)
{
    bool ready = net_time_synced() && !s_in_setup && !s_in_hw_test &&
                 (net_connected() || have_data());
    if (ready != s_ready) {
        s_ready = ready;
        s_page_since = now;
        s_dirty = true;
    }
    int taps = s_req_next;
    s_req_next = 0;
    if (!s_ready) return;
    if (taps) {
        s_page = (s_page + taps) % k_n_pages;
        s_page_since = now;
        s_dirty = true;
        return;
    }
    if (now - s_page_since < k_pages[s_page].show_s) return;
    s_page = (s_page + 1) % k_n_pages;
    s_page_since = now;
    s_dirty = true;
}

static void show_locked(void (*fn)(void *), void *arg)
{
    if (lvgl_port_lock(1000)) {
        fn(arg);
        lvgl_port_unlock();
    }
}

static const char *reset_name(esp_reset_reason_t r)
{
    switch (r) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "restart";
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return "other";
    }
}

/* "v0.2.0 · up 2d 03:14 (power on)\n123 KB free, low 98 KB\nweather 3 min ago\n412 ok, 2 failed" */
static void build_info(char *out, size_t len)
{
    int64_t up = esp_timer_get_time() / 1000000;
    weather_stats_t ws = weather_stats();
    games_stats_t gs = games_stats();
    char ago[24] = "never";
    if (ws.last_ok) snprintf(ago, sizeof ago, "%ld min ago", (long)((time(NULL) - ws.last_ok) / 60));
    char obs0[48], obs1[48];
    weather_obs_info(0, obs0, sizeof obs0);
    weather_obs_info(1, obs1, sizeof obs1);
    uint32_t drops, longest, streak, since_ok;
    const char *err;
    net_drop_stats(&drops, &longest);
    net_https_health(&streak, &since_ok, &err);
    nvs_stats_t nv = { 0 };
    nvs_get_stats(NULL, &nv);
    /* Short lines: the setup screen's left column is about 34 characters wide.
     * Memory in KB: internal free, lowest, largest block; PSRAM lowest. */
    snprintf(out, len, "v%s \xC2\xB7 up %dd %02d:%02d (%s)\n"
             "heap %u low %u big %u \xC2\xB7 psram %u\n"
             "weather %s, %u ok, %u failed\n%s \xC2\xB7 %s\n"
             "games %u ok, %u failed\n"
             "wifi drops %u, max %um \xC2\xB7 nvs %u/%u\n"
             "fails %u %s \xC2\xB7 heal %u",
             esp_app_get_description()->version, (int)(up / 86400), (int)(up / 3600 % 24),
             (int)(up / 60 % 60), reset_name(esp_reset_reason()),
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM) / 1024), ago,
             (unsigned)ws.ok, (unsigned)ws.failed, obs0, obs1, (unsigned)gs.ok, (unsigned)gs.failed,
             (unsigned)drops, (unsigned)((longest + 59) / 60), (unsigned)nv.used_entries,
             (unsigned)nv.total_entries, (unsigned)streak, err, (unsigned)s_heals);
}

static void show_setup_cb(void *arg)
{
    const portal_info_t *p = arg;
    ui_show_setup(p->qr, p->ssid, p->pass, p->url);
    ui_setup_status("");
    char info[448];
    build_info(info, sizeof info);
    ui_setup_info(info);
}

static void show_status_cb(void *arg) { ui_setup_status(arg); }
static void show_hw_test_cb(void *arg) { (void)arg; bringup_ui_show(exit_hw_test); }

static void show_saved_cb(void *arg)
{
    ui_show_message("All set", arg);
}

static void show_wait_cb(void *arg)
{
    (void)arg;
    ui_show_message("Starting setup\xE2\x80\xA6", "Looking for Wi-Fi networks nearby.");
}

/* Setup requests from the screen, and progress from the phone. */
static void handle_setup(void)
{
    static uint32_t seen_seq;
    static portal_info_t info;

    if (s_req_setup) {
        s_req_setup = false;
        if (!s_in_setup) {
            s_in_setup = true;
            show_locked(show_wait_cb, NULL);
            if (portal_start(&info)) {
                show_locked(show_setup_cb, &info);
            } else {
                s_in_setup = false;
                s_dirty = true;
            }
        }
    }
    if (!s_in_setup) {
        s_req_cancel = s_req_hw_test = false;
        return;
    }

    char msg[160];
    uint32_t seq;
    portal_state_t st = portal_status(msg, sizeof msg, &seq);
    bool busy = st == PORTAL_CHECKING || st == PORTAL_SAVED;

    if ((s_req_cancel || s_req_hw_test) && !busy) {
        bool hw = s_req_hw_test;
        s_req_cancel = s_req_hw_test = false;
        portal_stop();
        s_in_setup = false;
        if (hw) {
            s_in_hw_test = true;
            show_locked(show_hw_test_cb, NULL);
        } else {
            s_dirty = true;
        }
        return;
    }
    s_req_cancel = s_req_hw_test = false;

    if (seq != seen_seq) {
        seen_seq = seq;
        if (st == PORTAL_SAVED) {
            show_locked(show_saved_cb, msg);
            vTaskDelay(pdMS_TO_TICKS(RESTART_AFTER_MS));
            portal_stop();
            esp_restart();
        }
        show_locked(show_status_cb, msg);
    }

    if (!busy && portal_idle_seconds() > SETUP_IDLE_S) {
        ESP_LOGI(TAG, "setup idle, closing");
        portal_stop();
        s_in_setup = false;
        s_dirty = true;
    }
}

/* ------------------------------------------------------------------- OTA */

/* A new build proves itself by getting a forecast and drawing (render marks it valid).
 * If it was online for 10 min and still couldn't, go back to the previous build. If the
 * network was down, there's no way to judge it, so keep it after 30 min. */
static void check_valid(void)
{
    if (s_marked_valid) return;
    int64_t up_s = esp_timer_get_time() / 1000000;
    if (s_pending && s_online_s >= PROVE_ONLINE_S) {
        ESP_LOGE(TAG, "update never got weather; rolling back");
        esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    if (!s_pending || up_s >= PROVE_GIVE_UP_S) {
        esp_ota_mark_app_valid_cancel_rollback();
        s_marked_valid = true;
    }
}

static void show_progress_cb(void *arg) { ui_show_message("Updating software", arg); }

static void ota_progress(const char *tag, int pct)
{
    char body[96];
    snprintf(body, sizeof body, "Installing %s: %d%%. Please don\xE2\x80\x99t unplug the display.", tag, pct);
    show_locked(show_progress_cb, body);
}

/* At most once after start (2 min in) and once a day around 3 AM. Only from a build
 * that has proven itself, and never during setup or the hardware test. */
static void maybe_update(const struct tm *tm, bool can)
{
    if (!can || !s_marked_valid || s_in_setup || s_in_hw_test) return;
    bool boot = !s_boot_ota_done && esp_timer_get_time() > OTA_BOOT_DELAY_S * 1000000LL;
    bool daily = tm->tm_hour == OTA_HOUR && tm->tm_min >= s_ota_minute && tm->tm_yday != s_ota_yday;
    if (!boot && !daily) return;
    s_boot_ota_done = true;
    s_ota_yday = tm->tm_yday;

    ota_result_t r = ota_check(s_http, HTTP_BUF, ota_progress);
    if (r == OTA_INSTALLED) {
        show_locked(show_progress_cb, (void *)"Installed. Restarting\xE2\x80\xA6");
        vTaskDelay(pdMS_TO_TICKS(1500));
        esp_restart();
    }
    s_dirty = true; /* redraw over the progress screen if it failed */
}

/* ------------------------------------------------------------------ loop */

/* Restarts when the board can no longer fetch anything but Wi-Fi is up (what internal
 * RAM running out looked like), or internal RAM is nearly gone. The clock survives a
 * restart and saved data is shown at once, so on the screen it is a few seconds. */
static void self_heal(void)
{
    if (s_in_setup || s_in_hw_test) return;
    uint32_t streak, since_ok;
    const char *err;
    net_https_health(&streak, &since_ok, &err);
    if (streak == 0 && s_heals) s_heals = 0;
    size_t heap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    uint32_t wait = HEAL_AFTER_S << (s_heals < 3 ? s_heals : 3);
    bool stuck = net_connected() && streak >= HEAL_MIN_FAILS && since_ok > wait;
    if (!stuck && heap >= HEAL_LOW_HEAP) return;
    ESP_LOGE(TAG, "self-heal restart: %u failed in a row, last ok %u s ago (%s), %u bytes internal free",
             (unsigned)streak, (unsigned)since_ok, err, (unsigned)heap);
    if (stuck) s_heals++;
    esp_restart();
}

static void app_task(void *arg)
{
    (void)arg;
    int last_minute = -1;
    bool last_online = false;
    int64_t last_tick_s = esp_timer_get_time() / 1000000;
    for (;;) {
        handle_setup();
        weather_set_paused(s_in_setup);
        games_set_paused(s_in_setup);
        tides_set_paused(s_in_setup);
        uint32_t seq = weather_seq();
        if (seq != s_wx_seq) {
            s_wx_seq = seq;
            s_dirty = true;
        }
        seq = games_seq();
        if (seq != s_games_seq) {
            s_games_seq = seq;
            s_dirty = true;
        }
        seq = tides_seq();
        if (seq != s_tides_seq) {
            s_tides_seq = seq;
            s_dirty = true;
        }
        time_t now = time(NULL);
        bool synced = net_time_synced();
        bool online = net_connected();

        struct tm tm;
        localtime_r(&now, &tm);
        if (tm.tm_min != last_minute || online != last_online) {
            last_minute = tm.tm_min;
            last_online = online;
            s_dirty = true;
        }
        rotate(now);
        /* Until rotation starts, refresh every second so connection status moves. */
        if (!s_ready) s_dirty = true;

        if (s_dirty && !s_in_hw_test && !s_in_setup && lvgl_port_lock(100)) {
            s_dirty = false;
            render(now);
            lvgl_port_unlock();
        }

        int64_t up_s = esp_timer_get_time() / 1000000;
        if (online && !s_in_setup) s_online_s += (uint32_t)(up_s - last_tick_s);
        last_tick_s = up_s;
        check_valid();
        self_heal();
        maybe_update(&tm, online && synced);

        /* Sleep until the next second, or until a tap wakes us. */
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(s_in_setup ? 250 : 1000));
    }
}

void app_start(void)
{
    if (s_heals_magic != 0x48454131u || esp_reset_reason() == ESP_RST_POWERON) {
        s_heals_magic = 0x48454131u;
        s_heals = 0;
    }
    settings_load(&s_cfg);
    ota_boot();
    s_pending = ota_pending_verify();
    s_ota_minute = (int)(esp_random() % 60);
    if (s_pending) ESP_LOGW(TAG, "first boot of %s; it must show weather to stay", esp_app_get_description()->version);
    setenv("TZ", s_cfg.tz, 1);
    tzset();

    s_http = heap_caps_malloc(HTTP_BUF, MALLOC_CAP_SPIRAM);
    ui_callbacks_t cb = { .on_open_setup = open_setup, .on_cancel_setup = cancel_setup,
                          .on_hw_test = open_hw_test, .on_tap = tapped };
    ui_init(&cb);

    /* Rollback test: a release whose version contains "-broken" crashes on purpose, so the
     * bootloader should go back to the previous build (and never install this one again). */
    if (strstr(esp_app_get_description()->version, "-broken")) {
        if (lvgl_port_lock(1000)) {
            ui_show_message("Rollback test build",
                            "This version crashes on purpose. The display should go back to the "
                            "previous version by itself.");
            lvgl_port_unlock();
        }
        vTaskDelay(pdMS_TO_TICKS(15000));
        ESP_LOGE(TAG, "rollback test: crashing on purpose");
        abort();
    }

    if (settings_has_wifi(&s_cfg)) net_connect(s_cfg.wifi_ssid, s_cfg.wifi_pass);
    /* Core 0, with Wi-Fi; the panel and LVGL are on core 1. */
    weather_start(&s_cfg);
    games_start();
    tides_start();
    xTaskCreatePinnedToCore(app_task, "app", 8192, NULL, 4, &s_app_task, 0);
}
