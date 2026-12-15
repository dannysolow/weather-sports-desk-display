#pragma once
/* Everything the tide screen shows: a 24-hour curve from now, the next high and low,
 * the moon and the sun. Times use the process time zone. */
#include <stdbool.h>
#include <time.h>
#include "moon.h"
#include "tide.h"

#define TIDE_SAMPLES 97          /* every 15 minutes over 24 h */
#define TIDE_SPAN_S  (24 * 3600)
#define TIDE_MARKS   6
#define TIDE_STALE_S (3 * 86400) /* predictions run out before this anyway */

typedef struct {
    float x;            /* 0..1 across the window */
    float ft;
    bool high;
    char label[24];     /* "High 11:52 PM" */
} tide_mark_t;

typedef struct {
    float x;
    char label[8];      /* "3 AM" */
} tide_tick_t;

typedef struct {
    bool have;          /* predictions cover now */
    bool rising;
    char now_label[24]; /* "Now, rising" */
    float level[TIDE_SAMPLES];
    float lo_ft, hi_ft; /* axis range, whole feet around the data */
    int n_marks;
    tide_mark_t marks[TIDE_MARKS];
    int n_ticks;
    tide_tick_t ticks[8];

    char next_high_time[16], next_high_sub[40];   /* "11:52 PM", "1.4 ft, in 1 hour" */
    char next_low_time[16], next_low_sub[40];     /* "5:54 AM", "Wed, 0.9 ft" */
    moon_t moon;
    char moon_name[24], moon_sub[40];             /* "Waning crescent", "New moon Sat. Big tides" */
    char sun_title[24];                           /* "Sun, today" / "Sun, Wed" */
    char sun_rise[16], sun_sub[32];               /* "7:09 AM", "Sets 5:35 PM" */
} tide_view_t;

/* td may be NULL. lat/lon for the sun tile. */
void tide_view_build(const tide_t *td, double lat, double lon, time_t now, tide_view_t *out);
