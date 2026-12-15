#include "ui.h"
#include "ui_fonts.h"
#include "wx_icons.h"
#include "team_logos.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* ---- Teal spec (design canvas, Dec 8) ---- */
#define C_BG        0x0B0F14
#define C_TILE      0x161B22
#define C_TILE_LINE 0x262D36
#define C_STRIP     0x1F2630
#define C_RING      0x3B4552
#define C_LABEL     0x94A3B8
#define C_VALUE     0xF8FAFC
#define C_SUB       0xCBD5E1
#define C_ACCENT    0x1D4ED8
#define C_WET       0x7DD3FC
#define C_STALE     0xFBBF24
#define C_BUTTON    0x1D4ED8

#define SCR_W 800
#define SCR_H 480
#define BODY_H 424
#define STRIP_H 56

static ui_callbacks_t s_cb;

/* ------------------------------------------------------------------ helpers */

static lv_obj_t *make_screen(void)
{
    lv_obj_t *s = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s, lv_color_hex(C_BG), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(s, lv_color_hex(C_VALUE), 0);
    lv_obj_set_style_text_font(s, &font_inter_400_15, 0);
    lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    return s;
}

static lv_obj_t *box(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE); /* taps fall through to the screen */
    return o;
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_text(l, "");
    return l;
}

static lv_obj_t *spacer(lv_obj_t *parent)
{
    lv_obj_t *s = box(parent);
    lv_obj_set_width(s, 1);
    lv_obj_set_flex_grow(s, 1);
    return s;
}

static void set_text(lv_obj_t *l, const char *t)
{
    /* Avoid needless redraws when nothing changed (the screen updates every minute). */
    const char *cur = lv_label_get_text(l);
    if (!cur || strcmp(cur, t) != 0) lv_label_set_text(l, t);
}

static void clicked_open_setup(lv_event_t *e)
{
    (void)e;
    if (s_cb.on_open_setup) s_cb.on_open_setup();
}

static void clicked_cancel_setup(lv_event_t *e)
{
    (void)e;
    if (s_cb.on_cancel_setup) s_cb.on_cancel_setup();
}

/* A swipe also ends in a release, which LVGL may report as a click: ignore clicks
 * right after a swipe so it doesn't also pause the rotation. */
static uint32_t s_swiped_at;
#define SWIPE_CLICK_GUARD_MS 400

static void clicked_screen(lv_event_t *e)
{
    (void)e;
    if (s_swiped_at && lv_tick_elaps(s_swiped_at) < SWIPE_CLICK_GUARD_MS) return;
    if (s_cb.on_tap) s_cb.on_tap();
}

static void swiped_screen(lv_event_t *e)
{
    (void)e;
    lv_indev_t *in = lv_indev_active();
    if (!in) return;
    lv_dir_t dir = lv_indev_get_gesture_dir(in);
    if (dir != LV_DIR_LEFT && dir != LV_DIR_RIGHT) return;
    s_swiped_at = lv_tick_get();
    if (!s_swiped_at) s_swiped_at = 1;
    lv_indev_wait_release(in);
    /* Finger moves left: next screen, like turning a page. */
    if (s_cb.on_swipe) s_cb.on_swipe(dir == LV_DIR_LEFT ? 1 : -1);
}

/* ------------------------------------------------------------------ pager */

typedef struct {
    lv_obj_t *row, *dots[UI_MAX_PAGES], *pause;
} pager_t;

static void pager_build(lv_obj_t *parent, pager_t *p)
{
    p->row = box(parent);
    lv_obj_set_size(p->row, LV_SIZE_CONTENT, 24);
    lv_obj_set_flex_flow(p->row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(p->row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(p->row, 8, 0);
    p->pause = label(p->row, &lv_font_montserrat_14, C_LABEL);
    lv_label_set_text(p->pause, LV_SYMBOL_PAUSE);
    lv_obj_set_style_margin_right(p->pause, 4, 0);
    for (int i = 0; i < UI_MAX_PAGES; i++) {
        p->dots[i] = box(p->row);
        lv_obj_set_size(p->dots[i], 8, 8);
        lv_obj_set_style_radius(p->dots[i], 4, 0);
        lv_obj_set_style_bg_opa(p->dots[i], LV_OPA_COVER, 0);
    }
}

static void pager_set(pager_t *p, ui_pager_t pg)
{
    if (!p->row) return;
    if (pg.pages <= 1) {
        lv_obj_add_flag(p->row, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(p->row, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < UI_MAX_PAGES; i++) {
        if (i >= pg.pages) {
            lv_obj_add_flag(p->dots[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(p->dots[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(p->dots[i], lv_color_hex(i == pg.page ? C_VALUE : C_RING), 0);
    }
    if (pg.paused) lv_obj_remove_flag(p->pause, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(p->pause, LV_OBJ_FLAG_HIDDEN);
}

static void clicked_hw_test(lv_event_t *e)
{
    (void)e;
    if (s_cb.on_hw_test) s_cb.on_hw_test();
}

static lv_obj_t *button(lv_obj_t *parent, const char *text, bool filled, int h, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_height(b, h);
    lv_obj_set_width(b, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_hor(b, filled ? 32 : 24, 0);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    if (filled) {
        lv_obj_set_style_bg_color(b, lv_color_hex(C_BUTTON), 0);
    } else {
        lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(C_RING), 0);
    }
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *l = label(b, &font_inter_600_18, C_VALUE);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    return b;
}

/* ------------------------------------------------------- rotating screens */

typedef struct {
    lv_obj_t *scr, *title, *sub, *right, *clock, *date;
    pager_t pager;
} frame_t;

/* Header (title, subtitle, right note) and bottom strip (clock, date, dots, gear). */
static void frame_build(frame_t *f, const char *title)
{
    f->scr = make_screen();
    lv_obj_add_event_cb(f->scr, clicked_screen, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(f->scr, swiped_screen, LV_EVENT_GESTURE, NULL);

    lv_obj_t *head = box(f->scr);
    lv_obj_set_pos(head, 0, 0);
    lv_obj_set_size(head, SCR_W, 72);
    lv_obj_set_style_pad_hor(head, 24, 0);
    lv_obj_set_style_pad_top(head, 20, 0);
    lv_obj_set_style_pad_column(head, 14, 0);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_START);
    f->title = label(head, &font_inter_600_28, C_VALUE);
    lv_label_set_text(f->title, title);
    f->sub = label(head, &font_inter_400_18, C_SUB);
    lv_obj_set_style_pad_bottom(f->sub, 3, 0);
    lv_obj_set_height(spacer(head), 1);
    f->right = label(head, &font_inter_400_15, C_LABEL);
    lv_obj_set_style_pad_bottom(f->right, 4, 0);

    lv_obj_t *strip = box(f->scr);
    lv_obj_set_pos(strip, 0, BODY_H);
    lv_obj_set_size(strip, SCR_W, STRIP_H);
    lv_obj_set_style_border_side(strip, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(strip, 1, 0);
    lv_obj_set_style_border_color(strip, lv_color_hex(C_STRIP), 0);
    lv_obj_set_style_pad_left(strip, 24, 0);
    lv_obj_set_style_pad_right(strip, 8, 0);
    lv_obj_set_style_pad_column(strip, 16, 0);
    lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(strip, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    f->clock = label(strip, &font_inter_600_18, C_VALUE);
    f->date = label(strip, &font_inter_400_14, C_LABEL);
    lv_obj_set_height(spacer(strip), 1);
    pager_build(strip, &f->pager);
    lv_obj_set_height(spacer(strip), 1);

    lv_obj_t *gear = lv_button_create(strip);
    lv_obj_remove_style_all(gear);
    lv_obj_set_size(gear, 44, 44);
    lv_obj_set_style_radius(gear, 10, 0);
    lv_obj_set_style_bg_color(gear, lv_color_hex(C_TILE), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(gear, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_add_event_cb(gear, clicked_open_setup, LV_EVENT_CLICKED, NULL);
    lv_obj_set_ext_click_area(gear, 8);
    lv_obj_t *gl = label(gear, &lv_font_montserrat_20, C_SUB);
    lv_label_set_text(gl, LV_SYMBOL_SETTINGS);
    lv_obj_center(gl);
}

static void frame_set(frame_t *f, const char *sub, const char *right, const char *clock,
                      const char *date, ui_pager_t pg)
{
    set_text(f->sub, sub ? sub : "");
    set_text(f->right, right ? right : "");
    set_text(f->clock, clock ? clock : "");
    set_text(f->date, date ? date : "");
    pager_set(&f->pager, pg);
}

/* Stand-in for a content screen that isn't built yet: the shared frame with a
 * centred note, so the rotation, pager and clock can be checked on the panel. */
static struct {
    frame_t f;
    lv_obj_t *body;
} P;

void ui_show_placeholder(const char *title, const char *sub, const char *body, const char *clock,
                         const char *date, ui_pager_t pg)
{
    if (!P.f.scr) {
        frame_build(&P.f, "");
        lv_obj_t *col = box(P.f.scr);
        lv_obj_set_pos(col, 0, 72);
        lv_obj_set_size(col, SCR_W, BODY_H - 72);
        lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t *card = box(col);
        lv_obj_set_size(card, 560, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_all(card, 28, 0);
        lv_obj_set_style_radius(card, 12, 0);
        lv_obj_set_style_bg_color(card, lv_color_hex(C_TILE), 0);
        lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_border_color(card, lv_color_hex(C_TILE_LINE), 0);
        P.body = label(card, &font_inter_400_18, C_SUB);
        lv_obj_set_width(P.body, LV_PCT(100));
        lv_obj_set_style_text_align(P.body, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(P.body, 8, 0);
    }
    set_text(P.f.title, title ? title : "");
    set_text(P.body, body ? body : "");
    frame_set(&P.f, sub, NULL, clock, date, pg);
    if (lv_screen_active() != P.f.scr) lv_screen_load(P.f.scr);
}

/* ------------------------------------------------------------ weather screen */
/* Mockup A1/A2: header, big "now" row, four day tiles above the bottom strip. */

#define DAY_TILES_H 150

static lv_obj_t *icon_image(lv_obj_t *parent, int size, uint32_t color)
{
    lv_obj_t *img = lv_image_create(parent);
    lv_obj_set_size(img, size, size);
    lv_obj_set_style_image_recolor(img, lv_color_hex(color), 0);
    lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
    return img;
}

static void set_icon(lv_obj_t *img, const lv_image_dsc_t *const *set, wx_icon_t icon)
{
    const lv_image_dsc_t *d = icon > WX_ICON_NONE && icon < WX_ICON_COUNT ? set[icon] : NULL;
    if (!d) {
        lv_obj_add_flag(img, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(img, LV_OBJ_FLAG_HIDDEN);
    if (lv_image_get_src(img) != d) lv_image_set_src(img, d);
}

typedef struct {
    lv_obj_t *tile, *dow, *icon, *hi, *lo, *text, *pop;
} day_tile_t;

static struct {
    frame_t f;
    lv_obj_t *icon, *temp, *cond, *outlook, *wind, *hum, *empty;
    lv_obj_t *now_row, *days_row;
    day_tile_t day[WX_DAYS];
} X;

static lv_obj_t *kv_line(lv_obj_t *parent, const char *key, lv_obj_t **value)
{
    lv_obj_t *row = box(parent);
    lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_t *k = label(row, &font_inter_400_16, C_LABEL);
    lv_label_set_text(k, key);
    *value = label(row, &font_inter_400_16, C_SUB);
    return row;
}

static void build_weather(void)
{
    frame_build(&X.f, "");
    lv_obj_set_style_text_font(X.f.title, &font_inter_700_30, 0);
    lv_obj_set_style_text_font(X.f.sub, &font_inter_400_15, 0);
    lv_obj_set_style_text_color(X.f.sub, lv_color_hex(C_LABEL), 0);
    lv_obj_set_style_pad_bottom(X.f.sub, 5, 0);
    lv_obj_set_style_text_font(X.f.right, &font_inter_400_14, 0);

    X.now_row = box(X.f.scr);
    lv_obj_set_pos(X.now_row, 0, 72);
    lv_obj_set_size(X.now_row, SCR_W, BODY_H - 72 - DAY_TILES_H);
    lv_obj_set_style_pad_hor(X.now_row, 24, 0);
    lv_obj_set_style_pad_column(X.now_row, 28, 0);
    lv_obj_set_flex_flow(X.now_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(X.now_row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    X.icon = icon_image(X.now_row, 112, C_SUB);
    X.temp = label(X.now_row, &font_inter_800_104, C_VALUE);
    lv_obj_set_style_text_letter_space(X.temp, -3, 0);

    lv_obj_t *mid = box(X.now_row);
    lv_obj_set_size(mid, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(mid, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(mid, 6, 0);
    X.cond = label(mid, &font_inter_600_26, C_VALUE);
    lv_label_set_long_mode(X.cond, LV_LABEL_LONG_DOT);
    lv_obj_set_size(X.cond, LV_SIZE_CONTENT, lv_font_get_line_height(&font_inter_600_26));
    lv_obj_set_style_max_width(X.cond, 300, 0);
    X.outlook = label(mid, &font_inter_400_17, C_SUB);

    lv_obj_set_height(spacer(X.now_row), 1);

    lv_obj_t *right = box(X.now_row);
    lv_obj_set_size(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(right, 10, 0);
    kv_line(right, "Wind", &X.wind);
    kv_line(right, "Humidity", &X.hum);

    X.days_row = box(X.f.scr);
    lv_obj_set_pos(X.days_row, 0, BODY_H - DAY_TILES_H);
    lv_obj_set_size(X.days_row, SCR_W, DAY_TILES_H);
    lv_obj_set_style_pad_hor(X.days_row, 16, 0);
    lv_obj_set_style_pad_bottom(X.days_row, 16, 0);
    lv_obj_set_style_pad_column(X.days_row, 12, 0);
    lv_obj_set_flex_flow(X.days_row, LV_FLEX_FLOW_ROW);

    for (int i = 0; i < WX_DAYS; i++) {
        day_tile_t *d = &X.day[i];
        d->tile = box(X.days_row);
        lv_obj_set_height(d->tile, LV_PCT(100));
        lv_obj_set_flex_grow(d->tile, 1);
        lv_obj_set_width(d->tile, 1); /* equal widths: flex-grow shares the rest */
        lv_obj_set_style_bg_color(d->tile, lv_color_hex(C_TILE), 0);
        lv_obj_set_style_bg_opa(d->tile, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(d->tile, 1, 0);
        lv_obj_set_style_border_color(d->tile, lv_color_hex(C_TILE_LINE), 0);
        lv_obj_set_style_radius(d->tile, 12, 0);
        lv_obj_set_style_pad_hor(d->tile, 16, 0);
        lv_obj_set_style_pad_ver(d->tile, 12, 0);
        lv_obj_set_style_pad_row(d->tile, 4, 0);
        lv_obj_set_flex_flow(d->tile, LV_FLEX_FLOW_COLUMN);

        d->dow = label(d->tile, &font_inter_600_13, C_LABEL);
        lv_obj_set_style_text_letter_space(d->dow, 1, 0);
        lv_obj_t *r = box(d->tile);
        lv_obj_set_size(r, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(r, 10, 0);
        d->icon = icon_image(r, 34, C_SUB);
        d->hi = label(r, &font_inter_700_30, C_VALUE);
        d->lo = label(r, &font_inter_400_18, C_LABEL);
        d->text = label(d->tile, &font_inter_400_15, C_SUB);
        lv_obj_set_size(d->text, LV_PCT(100), lv_font_get_line_height(&font_inter_400_15));
        lv_label_set_long_mode(d->text, LV_LABEL_LONG_DOT);
        d->pop = label(d->tile, &font_inter_400_14, C_LABEL);
    }

    X.empty = label(X.f.scr, &font_inter_400_18, C_SUB);
    lv_obj_align(X.empty, LV_ALIGN_CENTER, 0, -20);
}

void ui_show_weather(const wx_view_t *v, const char *title, const char *sub, const char *clock,
                     const char *date, ui_pager_t pg)
{
    if (!X.f.scr) build_weather();
    set_text(X.f.title, title ? title : "");
    frame_set(&X.f, sub, v->updated, clock, date, pg);
    lv_obj_set_style_text_color(X.f.right, lv_color_hex(v->stale ? C_STALE : C_LABEL), 0);

    if (!v->have) {
        lv_obj_add_flag(X.now_row, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(X.days_row, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(X.empty, LV_OBJ_FLAG_HIDDEN);
        set_text(X.empty, "Getting the forecast\xE2\x80\xA6");
    } else {
        lv_obj_remove_flag(X.now_row, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(X.empty, LV_OBJ_FLAG_HIDDEN);
        set_icon(X.icon, wx_icons_112, v->icon);
        set_text(X.temp, v->temp);
        set_text(X.cond, v->cond);
        set_text(X.outlook, v->outlook);
        set_text(X.wind, v->wind);
        set_text(X.hum, v->humidity);

        if (v->n_days) lv_obj_remove_flag(X.days_row, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(X.days_row, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < WX_DAYS; i++) {
            day_tile_t *d = &X.day[i];
            if (i >= v->n_days) {
                lv_obj_add_flag(d->tile, LV_OBJ_FLAG_HIDDEN);
                continue;
            }
            const wx_day_t *w = &v->days[i];
            lv_obj_remove_flag(d->tile, LV_OBJ_FLAG_HIDDEN);
            set_text(d->dow, w->dow);
            set_icon(d->icon, wx_icons_34, w->icon);
            set_text(d->hi, w->hi);
            set_text(d->lo, w->lo);
            set_text(d->text, w->text);
            set_text(d->pop, w->pop);
            lv_obj_set_style_text_color(d->pop, lv_color_hex(w->wet ? C_WET : C_LABEL), 0);
        }
    }
    if (lv_screen_active() != X.f.scr) lv_screen_load(X.f.scr);
}

/* -------------------------------------------------------------- team screen */
/* Mockup A3-A5: team-colour band with logo, name, record and last result; the next
 * games as rows (first one larger); Opening Day bar or "nothing scheduled" note. */

#define BAND_H 96
#define NOTE_H 64
#define ROW1_H 84
#define ROW_H 62

static const struct {
    const char *name;
    uint32_t band, ink, accent;
    const lv_image_dsc_t *logo;
} k_teams[UI_TEAM_COUNT] = {
    [UI_TEAM_RAVENS]  = { "Ravens",            0x241773, 0xFFFFFF, 0xD4B04C, &logo_ravens },
    [UI_TEAM_ORIOLES] = { "Orioles",           0xDF4601, 0x000000, 0xFB8B4B, &logo_orioles },
    [UI_TEAM_STLCITY] = { "St. Louis CITY SC", 0xEC1458, 0xFFFFFF, 0xFF6B9A, &logo_stlcity },
};

typedef struct {
    lv_obj_t *row, *date, *time, *vs, *opp, *right;
} game_row_t;

static struct {
    frame_t f;
    lv_obj_t *band, *logo, *name, *record, *sub;
    lv_obj_t *rows, *empty_box, *empty, *empty_note, *loading;
    lv_obj_t *note, *note_big, *note_mid, *note_small;
    game_row_t row[SCHED_ROWS];
} T;

static lv_obj_t *fixed_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int w)
{
    lv_obj_t *l = label(parent, font, color);
    lv_obj_set_size(l, w, lv_font_get_line_height(font));
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    return l;
}

static void build_team(void)
{
    frame_build(&T.f, "");
    lv_obj_add_flag(lv_obj_get_parent(T.f.title), LV_OBJ_FLAG_HIDDEN); /* the band replaces the header */

    T.band = box(T.f.scr);
    lv_obj_set_pos(T.band, 0, 0);
    lv_obj_set_size(T.band, SCR_W, BAND_H);
    lv_obj_set_style_bg_opa(T.band, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(T.band, 24, 0);
    lv_obj_set_style_pad_column(T.band, 16, 0);
    lv_obj_set_flex_flow(T.band, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(T.band, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *disc = box(T.band);
    lv_obj_set_size(disc, 72, 72);
    lv_obj_set_style_radius(disc, 36, 0);
    lv_obj_set_style_bg_color(disc, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_opa(disc, LV_OPA_COVER, 0);
    T.logo = lv_image_create(disc);
    lv_obj_remove_flag(T.logo, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(T.logo);

    T.name = label(T.band, &font_inter_700_36, C_VALUE);
    lv_obj_set_style_text_letter_space(T.name, -1, 0);
    lv_obj_set_height(spacer(T.band), 1);
    lv_obj_t *rc = box(T.band);
    lv_obj_set_size(rc, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(rc, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(rc, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_row(rc, 2, 0);
    T.record = label(rc, &font_inter_600_26, C_VALUE);
    T.sub = label(rc, &font_inter_400_15, C_VALUE);

    T.rows = box(T.f.scr);
    lv_obj_set_pos(T.rows, 0, BAND_H);
    lv_obj_set_size(T.rows, SCR_W, BODY_H - BAND_H);
    lv_obj_set_flex_flow(T.rows, LV_FLEX_FLOW_COLUMN);

    for (int i = 0; i < SCHED_ROWS; i++) {
        game_row_t *r = &T.row[i];
        bool big = i == 0;
        r->row = box(T.rows);
        lv_obj_set_size(r->row, SCR_W, big ? ROW1_H : ROW_H);
        lv_obj_set_style_pad_hor(r->row, 24, 0);
        lv_obj_set_style_pad_column(r->row, 12, 0);
        lv_obj_set_style_border_side(r->row, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(r->row, 1, 0);
        lv_obj_set_style_border_color(r->row, lv_color_hex(C_STRIP), 0);
        if (big) {
            lv_obj_set_style_bg_color(r->row, lv_color_hex(C_TILE), 0);
            lv_obj_set_style_bg_opa(r->row, LV_OPA_COVER, 0);
        }
        lv_obj_set_flex_flow(r->row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(r->row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        r->date = fixed_label(r->row, big ? &font_inter_700_20 : &font_inter_600_18, C_VALUE, 150);
        r->time = fixed_label(r->row, big ? &font_inter_400_18 : &font_inter_400_17, C_SUB, 100);
        lv_obj_t *who = box(r->row);
        lv_obj_set_height(who, LV_SIZE_CONTENT);
        lv_obj_set_width(who, 1);
        lv_obj_set_flex_grow(who, 1);
        lv_obj_set_flex_flow(who, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(who, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
        lv_obj_set_style_pad_column(who, 7, 0);
        r->vs = label(who, big ? &font_inter_400_18 : &font_inter_400_16, C_LABEL);
        lv_obj_set_style_pad_bottom(r->vs, big ? 3 : 1, 0);
        const lv_font_t *of = big ? &font_inter_600_26 : &font_inter_700_20;
        r->opp = label(who, of, C_VALUE);
        lv_obj_set_height(r->opp, lv_font_get_line_height(of));
        lv_obj_set_width(r->opp, 1);
        lv_obj_set_flex_grow(r->opp, 1);
        lv_label_set_long_mode(r->opp, LV_LABEL_LONG_DOT);
        r->right = fixed_label(r->row, &font_inter_400_15, C_LABEL, LV_SIZE_CONTENT);
        lv_obj_set_style_max_width(r->right, 200, 0);
    }

    T.empty_box = box(T.rows);
    lv_obj_set_size(T.empty_box, SCR_W, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_hor(T.empty_box, 24, 0);
    lv_obj_set_style_pad_ver(T.empty_box, 28, 0);
    lv_obj_set_style_pad_row(T.empty_box, 8, 0);
    lv_obj_set_flex_flow(T.empty_box, LV_FLEX_FLOW_COLUMN);
    T.empty = label(T.empty_box, &font_inter_400_18, C_SUB);
    T.empty_note = label(T.empty_box, &font_inter_400_15, C_LABEL);
    lv_obj_set_width(T.empty_note, SCR_W - 48);

    T.note = box(T.f.scr);
    lv_obj_set_pos(T.note, 0, BODY_H - NOTE_H);
    lv_obj_set_size(T.note, SCR_W, NOTE_H);
    lv_obj_set_style_bg_color(T.note, lv_color_hex(0x1A1410), 0);
    lv_obj_set_style_bg_opa(T.note, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(T.note, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(T.note, 1, 0);
    lv_obj_set_style_border_color(T.note, lv_color_hex(0x3A2A1C), 0);
    lv_obj_set_style_pad_hor(T.note, 24, 0);
    lv_obj_set_style_pad_column(T.note, 14, 0);
    lv_obj_set_flex_flow(T.note, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(T.note, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    T.note_big = label(T.note, &font_inter_700_20, C_VALUE);
    T.note_mid = label(T.note, &font_inter_400_16, C_SUB);
    lv_obj_set_height(spacer(T.note), 1);
    T.note_small = fixed_label(T.note, &font_inter_400_14, C_LABEL, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(T.note_small, 0);
    lv_obj_set_style_max_width(T.note_small, 230, 0);

    T.loading = label(T.f.scr, &font_inter_400_18, C_SUB);
    lv_obj_align(T.loading, LV_ALIGN_CENTER, 0, 20);
    lv_label_set_text(T.loading, "Getting the schedule\xE2\x80\xA6");
}

static void show(lv_obj_t *o, bool on)
{
    if (on) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

void ui_show_team(const sched_view_t *v, ui_team_t team, const char *clock, const char *date, ui_pager_t pg)
{
    if (!T.f.scr) build_team();
    if ((int)team < 0 || team >= UI_TEAM_COUNT) team = UI_TEAM_RAVENS;
    lv_obj_set_style_bg_color(T.band, lv_color_hex(k_teams[team].band), 0);
    if (lv_image_get_src(T.logo) != k_teams[team].logo) lv_image_set_src(T.logo, k_teams[team].logo);
    uint32_t ink = k_teams[team].ink, acc = k_teams[team].accent;
    lv_obj_set_style_text_color(T.name, lv_color_hex(ink), 0);
    lv_obj_set_style_text_color(T.record, lv_color_hex(ink), 0);
    lv_obj_set_style_text_color(T.sub, lv_color_hex(ink), 0);
    set_text(T.name, k_teams[team].name);
    frame_set(&T.f, NULL, NULL, clock, date, pg);

    show(T.loading, !v->have);
    show(T.rows, v->have);
    show(T.note, v->have && v->note);
    set_text(T.record, v->have ? v->record : "");
    set_text(T.sub, v->have ? v->sub : "");
    if (v->have) {
        for (int i = 0; i < SCHED_ROWS; i++) {
            game_row_t *r = &T.row[i];
            show(r->row, i < v->n_rows);
            if (i >= v->n_rows) continue;
            const sched_row_t *g = &v->rows[i];
            set_text(r->date, g->date);
            set_text(r->time, g->time);
            set_text(r->vs, g->vs);
            set_text(r->opp, g->opp);
            set_text(r->right, g->right);
            lv_obj_set_style_text_color(r->right, lv_color_hex(g->accent ? acc : C_LABEL), 0);
            lv_obj_set_style_text_font(r->right, g->accent ? &font_inter_600_18 : &font_inter_400_15, 0);
            lv_obj_set_height(r->right, lv_font_get_line_height(g->accent ? &font_inter_600_18 : &font_inter_400_15));
            lv_obj_set_style_text_color(r->time, lv_color_hex(!strcmp(g->time, "Now") ? acc : C_SUB), 0);
        }
        show(T.empty_box, v->empty[0] != 0);
        set_text(T.empty, v->empty);
        set_text(T.empty_note, v->empty_note);
        set_text(T.note_big, v->note_big);
        lv_obj_set_style_text_color(T.note_big, lv_color_hex(acc), 0);
        set_text(T.note_mid, v->note_mid);
        set_text(T.note_small, v->note_small);
    }
    if (lv_screen_active() != T.f.scr) lv_screen_load(T.f.scr);
}

/* ------------------------------------------------------------ no Wi-Fi screen */

static struct {
    lv_obj_t *scr, *place, *time, *body;
} W;

static void build_no_wifi(void)
{
    W.scr = make_screen();

    lv_obj_t *bar = box(W.scr);
    lv_obj_set_size(bar, SCR_W, STRIP_H);
    lv_obj_set_style_pad_hor(bar, 24, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_STRIP), 0);
    W.place = label(bar, &font_inter_700_20, C_VALUE);
    lv_obj_align(W.place, LV_ALIGN_LEFT_MID, 0, 0);
    W.time = label(bar, &font_inter_700_20, C_VALUE);
    lv_obj_align(W.time, LV_ALIGN_RIGHT_MID, 0, 0);

    lv_obj_t *col = box(W.scr);
    lv_obj_set_pos(col, 0, STRIP_H);
    lv_obj_set_size(col, SCR_W, SCR_H - STRIP_H);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(col, 16, 0);

    lv_obj_t *icon = label(col, &lv_font_montserrat_48, C_STALE);
    lv_label_set_text(icon, LV_SYMBOL_WIFI);
    /* Strike-through to say "no Wi-Fi". */
    static lv_point_precise_t slash[] = { { 2, 2 }, { 58, 46 } };
    lv_obj_t *ln = lv_line_create(icon);
    lv_line_set_points(ln, slash, 2);
    lv_obj_set_style_line_width(ln, 5, 0);
    lv_obj_set_style_line_color(ln, lv_color_hex(C_STALE), 0);
    lv_obj_set_style_line_rounded(ln, true, 0);
    lv_obj_add_flag(ln, LV_OBJ_FLAG_IGNORE_LAYOUT);

    lv_obj_t *title = label(col, &font_inter_700_36, C_VALUE);
    lv_label_set_text(title, "No Wi-Fi connection");

    W.body = label(col, &font_inter_400_18, C_SUB);
    lv_obj_set_width(W.body, 560);
    lv_obj_set_style_text_align(W.body, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(W.body, 8, 0);

    lv_obj_t *b = button(col, "Set up Wi-Fi", true, 56, clicked_open_setup);
    lv_obj_set_style_margin_top(b, 8, 0);
}

void ui_show_no_wifi(const char *place, const char *time, const char *ssid, const char *last)
{
    if (!W.scr) build_no_wifi();
    set_text(W.place, place);
    set_text(W.time, time);
    char body[200];
    snprintf(body, sizeof body,
             "Can\xE2\x80\x99t reach \xE2\x80\x9C%s\xE2\x80\x9D. Retrying every 30 seconds.%s%s",
             ssid, (last && last[0]) ? " " : "", last ? last : "");
    set_text(W.body, body);
    if (lv_screen_active() != W.scr) lv_screen_load(W.scr);
}

/* -------------------------------------------------------------- setup screen */

static struct {
    lv_obj_t *scr, *qr, *net, *status, *info;
} S;

static void build_setup(void)
{
    S.scr = make_screen();
    lv_obj_set_style_pad_all(S.scr, 32, 0);
    lv_obj_set_flex_flow(S.scr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(S.scr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(S.scr, 40, 0);

    lv_obj_t *left = box(S.scr);
    lv_obj_set_size(left, 296, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(left, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(left, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(left, 12, 0);

    lv_obj_t *card = box(left);
    lv_obj_set_size(card, 272, 272);
    lv_obj_set_style_bg_color(card, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(card, 12, 0);
    S.qr = lv_qrcode_create(card);
    lv_qrcode_set_size(S.qr, 248);
    lv_qrcode_set_dark_color(S.qr, lv_color_hex(C_BG));
    lv_qrcode_set_light_color(S.qr, lv_color_white());
    lv_obj_center(S.qr);

    lv_obj_t *cap = label(left, &font_inter_400_14, C_LABEL);
    lv_label_set_text(cap, "Scan with your phone camera");

    S.info = label(left, &font_mono_400_14, C_LABEL);
    lv_obj_set_width(S.info, LV_PCT(100));
    lv_obj_set_style_text_align(S.info, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(S.info, 4, 0);
    lv_obj_set_style_margin_top(S.info, 12, 0);

    lv_obj_t *right = box(S.scr);
    lv_obj_set_flex_grow(right, 1);
    lv_obj_set_height(right, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(right, 20, 0);

    lv_obj_t *title = label(right, &font_inter_700_32, C_VALUE);
    lv_label_set_text(title, "Set up with your phone");

    static const char *steps[] = {
        "Point your phone camera at the code to join the display\xE2\x80\x99s Wi-Fi.",
        "A setup page opens on its own. If it doesn\xE2\x80\x99t, open the address below.",
        "Pick your home Wi-Fi, enter the password, then tap Save.",
    };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *row = box(right);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_column(row, 14, 0);

        lv_obj_t *dot = box(row);
        lv_obj_set_size(dot, 32, 32);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(C_BUTTON), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_t *n = label(dot, &font_inter_600_18, C_VALUE);
        lv_label_set_text_fmt(n, "%d", i + 1);
        lv_obj_center(n);

        lv_obj_t *t = label(row, &font_inter_400_18, C_SUB);
        lv_obj_set_flex_grow(t, 1);
        lv_obj_set_style_text_line_space(t, 6, 0);
        lv_obj_set_style_pad_top(t, 4, 0);
        lv_label_set_text(t, steps[i]);
    }

    S.net = label(right, &font_mono_400_14, C_LABEL);
    lv_obj_set_width(S.net, LV_PCT(100));
    lv_obj_set_style_text_line_space(S.net, 6, 0);

    S.status = label(right, &font_inter_600_18, C_ACCENT);
    lv_obj_set_width(S.status, LV_PCT(100));
    lv_obj_add_flag(S.status, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *btns = box(right);
    lv_obj_set_size(btns, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(btns, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(btns, 12, 0);
    button(btns, "Cancel", false, 48, clicked_cancel_setup);
    button(btns, "Hardware test", false, 48, clicked_hw_test);
}

void ui_setup_info(const char *text)
{
    if (S.scr) set_text(S.info, text ? text : "");
}

void ui_setup_status(const char *text)
{
    if (!S.scr) return;
    if (text && text[0]) {
        set_text(S.status, text);
        lv_obj_remove_flag(S.status, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(S.status, LV_OBJ_FLAG_HIDDEN);
    }
}

void ui_show_setup(const char *qr_payload, const char *ap_ssid, const char *ap_pass, const char *url)
{
    if (!S.scr) build_setup();
    lv_qrcode_update(S.qr, qr_payload, (uint32_t)strlen(qr_payload));
    char net[160];
    snprintf(net, sizeof net, "Network: %s \xC2\xB7 Password: %s\nPage: %s", ap_ssid, ap_pass, url);
    set_text(S.net, net);
    if (lv_screen_active() != S.scr) lv_screen_load(S.scr);
}

/* ------------------------------------------------------------ message screen */

static struct {
    lv_obj_t *scr, *title, *body;
} G;

void ui_show_message(const char *title, const char *body)
{
    if (!G.scr) {
        G.scr = make_screen();
        lv_obj_set_flex_flow(G.scr, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(G.scr, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(G.scr, 16, 0);
        G.title = label(G.scr, &font_inter_700_36, C_VALUE);
        G.body = label(G.scr, &font_inter_400_18, C_SUB);
        lv_obj_set_width(G.body, 560);
        lv_obj_set_style_text_align(G.body, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(G.body, 8, 0);
    }
    set_text(G.title, title);
    set_text(G.body, body ? body : "");
    if (lv_screen_active() != G.scr) lv_screen_load(G.scr);
}

void ui_init(const ui_callbacks_t *cb)
{
    if (cb) s_cb = *cb;
}
