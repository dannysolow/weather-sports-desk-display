#include "ui.h"
#include "ui_fonts.h"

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

static void clicked_screen(lv_event_t *e)
{
    (void)e;
    if (s_cb.on_tap) s_cb.on_tap();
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
