/* Renders every screen to PNG: render_screens <out_dir> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "lvgl.h"
#include "src/libs/lodepng/lodepng.h"
#include "fmt.h"
#include "wx.h"
#include "wx_view.h"
#include "sched.h"
#include "sched_view.h"
#include "tide.h"
#include "tide_view.h"
#include "garden.h"
#include "pages.h"
#include "ui.h"

#define W 800
#define H 480

static uint16_t s_fb[W * H];
static uint32_t s_tick;

static uint32_t tick_cb(void) { return s_tick; }

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    /* Direct mode: px is the full-screen buffer, already in place. */
    (void)a; (void)px;
    lv_display_flush_ready(d);
}

static void save_png(const char *dir, const char *name)
{
    static uint8_t rgb[W * H * 3];
    for (int i = 0; i < W * H; i++) {
        uint16_t c = s_fb[i];
        uint8_t r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
        rgb[i * 3 + 0] = (uint8_t)((r << 3) | (r >> 2));
        rgb[i * 3 + 1] = (uint8_t)((g << 2) | (g >> 4));
        rgb[i * 3 + 2] = (uint8_t)((b << 3) | (b >> 2));
    }
    char path[512];
    snprintf(path, sizeof path, "%s/%s.png", dir, name);
    unsigned char *png = NULL;
    size_t png_size = 0;
    unsigned err = lodepng_encode24(&png, &png_size, rgb, W, H);
    FILE *f = err ? NULL : fopen(path, "wb");
    if (!f || fwrite(png, 1, png_size, f) != png_size) {
        fprintf(stderr, "png %s: %s\n", path, err ? lodepng_error_text(err) : "write failed");
        exit(1);
    }
    fclose(f);
    lv_free(png);
    printf("wrote %s\n", path);
}

static char *load(const char *name)
{
    static char bufs[2][262144];
    static int next;
    char *b = bufs[next++ % 2];
    char path[512];
    snprintf(path, sizeof path, "%s/%s", FIXTURE_DIR, name);
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(b, 1, sizeof bufs[0] - 1, f) : 0;
    if (f) fclose(f);
    if (!n) {
        fprintf(stderr, "missing fixture %s\n", name);
        exit(1);
    }
    b[n] = 0;
    return b;
}

static void render(lv_display_t *disp, const char *dir, const char *name)
{
    /* Let layouts and any animations settle. */
    for (int i = 0; i < 20; i++) {
        s_tick += 50;
        lv_timer_handler();
    }
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(disp);
    save_png(dir, name);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "out";
    mkdir(dir, 0755);
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();

    lv_init();
    lv_tick_set_cb(tick_cb);
    lv_display_t *disp = lv_display_create(W, H);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, s_fb, NULL, sizeof s_fb, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, flush_cb);

    ui_init(NULL);

    /* Weather screens from the NWS fixtures, Tue Dec 8 10:45 PM EST. */
    {
        const time_t now = 1796787900;
        static const struct { const char *obs, *fc, *title, *sub, *name; } places[] = {
            { "nws_obs_kbwi.json", "nws_forecast_lwx.json", "Ellicott City, MD",
              "21042 \xC2\xB7 obs. BWI airport", "weather_ellicott_city" },
            { "nws_obs_ksrq.json", "nws_forecast_tbw.json", "Parrish, FL",
              "obs. Sarasota-Bradenton airport", "weather_parrish" },
        };
        char clock[16], date[48], d[24];
        fmt_clock(now, clock, sizeof clock);
        fmt_date(now, d, sizeof d);
        snprintf(date, sizeof date, "%s \xC2\xB7 Eastern", d);
        static wx_obs_t obs;
        static wx_forecast_t fc;
        static wx_view_t v;
        for (int i = 0; i < 2; i++) {
            if (!wx_parse_obs(load(places[i].obs), &obs) || !wx_parse_forecast(load(places[i].fc), &fc)) {
                fprintf(stderr, "fixture parse failed\n");
                return 1;
            }
            wx_view_build(&obs, &fc, now, &v);
            ui_show_weather(&v, places[i].title, places[i].sub, clock, date,
                            (ui_pager_t){ .page = i, .pages = k_n_pages });
            render(disp, dir, places[i].name);
        }
        /* Next morning, with the observation 9 h old: stale, no "now" temperature. */
        wx_parse_obs(load(places[0].obs), &obs);
        wx_parse_forecast(load(places[0].fc), &fc);
        wx_view_build(&obs, &fc, now + 9 * 3600, &v);
        ui_show_weather(&v, places[0].title, places[0].sub, "7:45 AM", "Wed, Dec 9 \xC2\xB7 Eastern",
                        (ui_pager_t){ .page = 0, .pages = k_n_pages });
        render(disp, dir, "weather_stale");
        /* Before the first fetch. */
        wx_view_build(NULL, NULL, now, &v);
        ui_show_weather(&v, places[1].title, places[1].sub, clock, date,
                        (ui_pager_t){ .page = 1, .pages = k_n_pages });
        render(disp, dir, "weather_loading");
        /* Wi-Fi down since late morning the next day: the forecast saved last night,
         * its finished periods skipped, and the banner in place of the dots. */
        wx_parse_forecast(load(places[0].fc), &fc);
        wx_view_build(NULL, &fc, now + 15 * 3600, &v);
        ui_set_banner("No Wi-Fi since 11:20 AM \xC2\xB7 showing saved info");
        ui_show_weather(&v, places[0].title, places[0].sub, "1:45 PM", "Wed, Dec 9 \xC2\xB7 Eastern",
                        (ui_pager_t){ .page = 0, .pages = k_n_pages });
        render(disp, dir, "weather_offline");
        ui_set_banner(NULL);
    }

    /* Team screens from the schedule fixtures, Tue Dec 15 11:00 AM EST. */
    {
        const time_t now = wx_parse_time("2026-12-15T16:00:00Z");
        char date[48], d[24];
        fmt_date(now, d, sizeof d);
        snprintf(date, sizeof date, "%s \xC2\xB7 Eastern", d);
        static sched_t s;
        static sched_view_t v;
        int page_of[UI_TEAM_COUNT] = { 0 };
        for (int i = 0; i < k_n_pages; i++)
            if (k_pages[i].kind == PAGE_TEAM) page_of[k_pages[i].place] = i;
        const char *j;

        sched_clear(&s);
        j = load("espn_nfl_bal_schedule.json");
        sched_parse_espn_schedule(j, strlen(j), true, &s);
        sched_view_build(&s, now, now, &v);
        ui_show_team(&v, UI_TEAM_RAVENS, "11:00 AM", date, (ui_pager_t){ .page = page_of[0], .pages = k_n_pages });
        render(disp, dir, "team_ravens");
        /* Online, but ESPN has failed for two days. */
        sched_view_build(&s, now - 2 * 86400, now, &v);
        ui_show_team(&v, UI_TEAM_RAVENS, "11:00 AM", date, (ui_pager_t){ .page = page_of[0], .pages = k_n_pages });
        render(disp, dir, "team_feed_down");

        sched_clear(&s);
        j = load("mlb_bal_spring.json");
        sched_parse_mlb(j, strlen(j), 110, &s);
        sched_view_build(&s, now, now, &v);
        ui_show_team(&v, UI_TEAM_ORIOLES, "11:00 AM", date, (ui_pager_t){ .page = page_of[1], .pages = k_n_pages });
        render(disp, dir, "team_orioles_offseason");

        sched_clear(&s);
        j = load("espn_mls_stl_schedule.json");
        sched_parse_espn_schedule(j, strlen(j), false, &s);
        sched_view_build(&s, now, now, &v);
        ui_show_team(&v, UI_TEAM_STLCITY, "11:00 AM", date, (ui_pager_t){ .page = page_of[2], .pages = k_n_pages });
        render(disp, dir, "team_stlcity_season_over");

        /* Orioles in June: record, last result, a game day. */
        sched_clear(&s);
        j = load("mlb_bal_season.json");
        sched_parse_mlb(j, strlen(j), 110, &s);
        const time_t june = wx_parse_time("2027-06-03T15:00:00Z");
        sched_view_build(&s, june, june, &v);
        ui_show_team(&v, UI_TEAM_ORIOLES, "11:00 AM", "Thu, Jun 3 \xC2\xB7 Eastern",
                     (ui_pager_t){ .page = page_of[1], .pages = k_n_pages });
        render(disp, dir, "team_orioles_season");

        sched_view_build(NULL, 0, now, &v);
        ui_show_team(&v, UI_TEAM_RAVENS, "11:00 AM", date, (ui_pager_t){ .page = page_of[0], .pages = k_n_pages });
        render(disp, dir, "team_loading");
    }

    /* Tides from the saved NOAA response, Tue Dec 15 5:45 PM EST; garden on Dec 8 with the
     * NWS fixtures (frost in Ellicott City). */
    {
        int tides_page = 0, garden_page = 0;
        for (int i = 0; i < k_n_pages; i++) {
            if (k_pages[i].kind == PAGE_TIDES) tides_page = i;
            if (k_pages[i].kind == PAGE_GARDEN) garden_page = i;
        }
        static tide_t td;
        static tide_view_t tv;
        const char *j = load("noaa_tides_8726278.json");
        tide_parse_noaa(j, strlen(j), &td);
        time_t now = wx_parse_time("2026-12-15T22:45:00Z");
        tide_view_build(&td, 27.5873, -82.4243, now, &tv);
        const page_def_t *p = &k_pages[tides_page];
        ui_show_tides(&tv, p->title, p->sub, "5:45 PM", "Tue, Dec 15 \xC2\xB7 Eastern",
                      (ui_pager_t){ .page = tides_page, .pages = k_n_pages });
        render(disp, dir, "tides");
        tide_view_build(&td, 27.5873, -82.4243, wx_parse_time("2026-12-16T13:10:00Z"), &tv);
        ui_show_tides(&tv, p->title, p->sub, "8:10 AM", "Wed, Dec 16 \xC2\xB7 Eastern",
                      (ui_pager_t){ .page = tides_page, .pages = k_n_pages });
        render(disp, dir, "tides_morning");
        tide_view_build(NULL, 27.5873, -82.4243, now, &tv);
        ui_show_tides(&tv, p->title, p->sub, "5:45 PM", "Tue, Dec 15 \xC2\xB7 Eastern",
                      (ui_pager_t){ .page = tides_page, .pages = k_n_pages });
        render(disp, dir, "tides_loading");

        const time_t dec8 = 1796787900;
        static wx_forecast_t fc;
        garden_frost_t fr[2];
        wx_parse_forecast(load("nws_forecast_lwx.json"), &fc);
        garden_frost(&fc, "Ellicott City", dec8, &fr[0]);
        wx_parse_forecast(load("nws_forecast_tbw.json"), &fc);
        garden_frost(&fc, "Parrish", dec8, &fr[1]);
        static const int picks[] = { 0, 1, 10 };
        static const char *const names[] = { "garden", "garden_medium", "garden_long" };
        for (int i = 0; i < 3; i++) {
            ui_show_garden(&k_garden_quotes[picks[i]], fr, 2, "Thought for Tuesday, December 8", "10:45 PM",
                           "Tue, Dec 8 \xC2\xB7 Eastern", (ui_pager_t){ .page = garden_page, .pages = k_n_pages });
            render(disp, dir, names[i]);
        }
    }

    /* The other rotating screens (placeholders until their milestones). */
    {
        const time_t now = 1796773620; /* Tue Dec 8, 6:47 PM EST */
        char clock[16], date[48], d[24];
        fmt_clock(now, clock, sizeof clock);
        fmt_date(now, d, sizeof d);
        snprintf(date, sizeof date, "%s \xC2\xB7 Eastern", d);
        for (int i = 0; i < k_n_pages; i++) {
            const page_def_t *p = &k_pages[i];
            if (p->kind != PAGE_PLACEHOLDER) continue;
            ui_show_placeholder(p->title, p->sub, p->body, clock, date,
                                (ui_pager_t){ .page = i, .pages = k_n_pages });
            char name[32];
            snprintf(name, sizeof name, "page%d", i + 1);
            render(disp, dir, name);
        }
    }

    ui_show_no_wifi("Ellicott City", "6:47 PM", "HomeNetwork", "");
    render(disp, dir, "no_wifi");

    ui_show_setup("WIFI:T:WPA;S:Display-Setup-4F2A;P:kite-7342;;", "Display-Setup-4F2A", "kite-7342",
                  "http://192.168.4.1");
    ui_setup_info("v0.5.0 \xC2\xB7 up 2d 03:14 (power on)\nheap 123 low 98 big 96 \xC2\xB7 psram 6012\n"
                  "weather 3 min ago, 412 ok, 2 failed\nKBWI 12m \xC2\xB7 KSRQ 8m\n"
                  "games 36 ok, 0 failed\nwifi drops 1, max 3m \xC2\xB7 nvs 402/756\n0 fails in a row: none");
    render(disp, dir, "setup");
    ui_setup_status("Checking HomeNetwork\xE2\x80\xA6");
    render(disp, dir, "setup_checking");
    ui_setup_status("");

    ui_show_splash();
    render(disp, dir, "splash");

    ui_show_message("Getting ready", "Connected to HomeNetwork. Setting the clock\xE2\x80\xA6");
    render(disp, dir, "message_first_boot");
    ui_show_message("Starting setup\xE2\x80\xA6", "Looking for Wi-Fi networks nearby.\nv0.6.2");
    render(disp, dir, "setup_starting");
    ui_show_message("Settings couldn\xE2\x80\x99t open",
                    "Unplug the display, plug it back in, and try again.\n"
                    "v0.6.2 \xC2\xB7 web page: ESP_ERR_HTTPD_TASK \xC2\xB7 heap 24 big 7");
    render(disp, dir, "setup_failed");
    return 0;
}
