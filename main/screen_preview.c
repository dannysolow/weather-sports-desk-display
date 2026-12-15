#include "screen_preview.h"
#include "pages.h"
#include "ui.h"

#define STEP_MS 4000

static lv_obj_t *s_back;
static lv_timer_t *s_timer;
static int s_step;

static void show_step(int step)
{
    if (step < k_n_pages) {
        const page_def_t *p = &k_pages[step];
        ui_show_placeholder(p->title, p->sub, p->body, "6:47 PM", "Tue, Dec 8 \xC2\xB7 Eastern",
                            (ui_pager_t){ .page = step, .pages = k_n_pages });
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
