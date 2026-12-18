#pragma once
/* All screens of the display. Depends only on LVGL, so it runs unchanged on the
 * device and in the desktop simulator (sim/).
 * Call from the LVGL thread (on device: inside lvgl_port_lock). */
#include <stdbool.h>
#include "lvgl.h"
#include "wx_view.h"
#include "sched_view.h"
#include "tide_view.h"
#include "garden.h"

typedef struct {
    void (*on_open_setup)(void);   /* gear in the bottom strip, "Set up Wi-Fi" on no-Wi-Fi */
    void (*on_cancel_setup)(void); /* Cancel on the setup screen */
    void (*on_hw_test)(void);      /* "Hardware test" on the setup screen */
    void (*on_tap)(void);          /* a tap (or swipe) anywhere else on the rotating screens: next screen */
} ui_callbacks_t;

void ui_init(const ui_callbacks_t *cb);

/* Which of the rotating screens is up (dots in the bottom strip). pages 0 hides them. */
#define UI_MAX_PAGES 8
typedef struct {
    int page, pages;
    bool paused;
} ui_pager_t;

/* Amber note in the bottom strip of every rotating screen, in place of the dots, until
 * cleared with NULL or "". For "no Wi-Fi, showing saved data". */
void ui_set_banner(const char *text);

/* Placeholder for a rotating screen that isn't built yet: header title and subtitle,
 * a centred note, and the shared bottom strip (clock, date, dots, gear). */
void ui_show_placeholder(const char *title, const char *sub, const char *body, const char *clock,
                         const char *date, ui_pager_t pg);

/* Weather for one place (A1, A2). title "Ellicott City, MD", sub "21042 · obs. BWI airport". */
void ui_show_weather(const wx_view_t *v, const char *title, const char *sub, const char *clock,
                     const char *date, ui_pager_t pg);

/* Team schedule (A3-A5). */
typedef enum { UI_TEAM_RAVENS, UI_TEAM_ORIOLES, UI_TEAM_STLCITY, UI_TEAM_COUNT } ui_team_t;
void ui_show_team(const sched_view_t *v, ui_team_t team, const char *clock, const char *date, ui_pager_t pg);

/* Tides, moon and sun (A6). title "Tides, Manatee River". */
void ui_show_tides(const tide_view_t *v, const char *title, const char *sub, const char *clock,
                   const char *date, ui_pager_t pg);

/* Garden quote and frost tiles (A7). sub "Thought for Tuesday, December 15". */
void ui_show_garden(const garden_quote_t *q, const garden_frost_t *frost, int n_frost, const char *sub,
                    const char *clock, const char *date, ui_pager_t pg);

/* place: top-left label. ssid: network it can't reach. last: extra line, may be "". */
void ui_show_no_wifi(const char *place, const char *time, const char *ssid, const char *last);

/* qr_payload: e.g. "WIFI:T:WPA;S:Display-Setup-4F2A;P:abcd1234;;" */
void ui_show_setup(const char *qr_payload, const char *ap_ssid, const char *ap_pass, const char *url);

/* Progress line on the setup screen, e.g. "Checking Wi-Fi…". "" hides it. */
void ui_setup_status(const char *text);

/* Small diagnostics under the QR code (version, uptime, memory, last fetch). */
void ui_setup_info(const char *text);

/* Welcome picture for Grandpa Ken, shown for a few seconds at power-up. A tap calls
 * on_tap. */
void ui_show_splash(void);

/* Plain centred message, e.g. first boot "Getting the forecast". */
void ui_show_message(const char *title, const char *body);
