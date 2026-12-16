#pragma once
/* Everything the weather screen shows, as text, built from the latest observation and
 * forecast. Times use the process time zone. */
#include <stdbool.h>
#include <time.h>
#include "wx.h"

#define WX_DAYS 4
#define WX_OBS_STALE_S (2 * 3600)  /* older observations don't show as "now" */

typedef struct {
    char dow[8];          /* "WED" */
    wx_icon_t icon;
    char hi[8], lo[8];    /* "54°", "35°"; lo "" if unknown */
    char text[48];        /* "Rain at night" */
    char pop[16];         /* "73% rain" */
    bool wet;             /* pop >= 50: highlighted */
} wx_day_t;

typedef struct {
    bool have;            /* anything to show at all */
    wx_icon_t icon;
    char temp[12];        /* "41°", "--" when there's no recent observation */
    char cond[48];        /* "Clear" */
    char outlook[40];     /* "Tonight 31°" or "High 54° · Low 35°" */
    char wind[24];        /* "NW 5 mph", "Calm" */
    char humidity[8];     /* "61%" */
    char updated[48];     /* "Updated 10:30 PM" / "Last update yesterday 10:30 PM" */
    bool stale;           /* updated shown in amber */
    int n_days;
    wx_day_t days[WX_DAYS];
} wx_view_t;

/* obs and fc may be NULL (not fetched yet). */
void wx_view_build(const wx_obs_t *obs, const wx_forecast_t *fc, time_t now, wx_view_t *out);
