#include "screen_preview.h"
#include "pages.h"
#include "settings.h"
#include "ui.h"
#include "weather.h"
#include "games.h"
#include "sched_view.h"
#include "tides.h"
#include "garden.h"
#include <time.h>

#define STEP_MS 4000

static lv_obj_t *s_back;
static lv_timer_t *s_timer;
static int s_step;

static void show_step(int step)
{
    if (step < k_n_pages) {
        const page_def_t *p = &k_pages[step];
        ui_pager_t pg = { .page = step, .pages = k_n_pages };
        if (p->kind == PAGE_WEATHER) {
            /* Whatever has been fetched so far (or the loading state). */
            static settings_t cfg;
            static wx_obs_t obs;
            static wx_forecast_t fc;
            static wx_view_t v;
            bool ho, hf;
            settings_load(&cfg);
            weather_get(p->place, &obs, &fc, &ho, &hf);
            wx_view_build(ho ? &obs : NULL, hf ? &fc : NULL, time(NULL), &v);
            ui_show_weather(&v, cfg.place[p->place].label, cfg.place[p->place].sub, "6:47 PM",
                            "Tue, Dec 8 \xC2\xB7 Eastern", pg);
        } else if (p->kind == PAGE_TEAM) {
            static sched_t s;
            static sched_view_t v;
            time_t updated = 0;
            bool have = games_get(p->place, &s, &updated);
            sched_view_build(have ? &s : NULL, updated, time(NULL), &v);
            ui_show_team(&v, (ui_team_t)p->place, "6:47 PM", "Tue, Dec 8 \xC2\xB7 Eastern", pg);
        } else if (p->kind == PAGE_TIDES) {
            static tide_t td;
            static tide_view_t v;
            bool have = tides_get(&td);
            tide_view_build(have ? &td : NULL, 27.5873, -82.4243, time(NULL), &v);
            ui_show_tides(&v, p->title, p->sub, "6:47 PM", "Tue, Dec 8 \xC2\xB7 Eastern", pg);
        } else if (p->kind == PAGE_GARDEN) {
            garden_frost_t fr[2];
            garden_frost(NULL, "Ellicott City", time(NULL), &fr[0]);
            garden_frost(NULL, "Parrish", time(NULL), &fr[1]);
            ui_show_garden(garden_quote_for(time(NULL)), fr, 2, "Thought for Tuesday, December 8", "6:47 PM",
                           "Tue, Dec 8 \xC2\xB7 Eastern", pg);
        } else {
            ui_show_placeholder(p->title, p->sub, p->body, "6:47 PM", "Tue, Dec 8 \xC2\xB7 Eastern", pg);
        }
    } else if (step == k_n_pages) {
        ui_show_no_wifi("Ellicott City", "6:47 PM", "HomeNetwork", "");
    } else if (step == k_n_pages + 1) {
        ui_show_setup("WIFI:T:WPA;S:Display-Setup-4F2A;P:kite-7342;;", "Display-Setup-4F2A",
                      "kite-7342", "http://192.168.4.1");
    } else if (step == k_n_pages + 2) {
        ui_show_message("Getting the forecast", "Connected to HomeNetwork. This takes a few seconds.");
    } else {
        lv_timer_delete(s_timer);
        s_timer = NULL;
        lv_screen_load(s_back);
    }
}

static void tick(lv_timer_t *t)
{
    (void)t;
    show_step(++s_step);
}

void screen_preview_start(lv_obj_t *back)
{
    if (s_timer) return;
    s_back = back;
    s_step = 0;
    show_step(0);
    s_timer = lv_timer_create(tick, STEP_MS, NULL);
}
