#pragma once
/* Moon phase from the mean synodic month (no network). Phase times are good to about
 * half a day, so screens show the day of the next new or full moon, not the hour. */
#include <time.h>

typedef enum {
    MOON_NEW, MOON_WAXING_CRESCENT, MOON_FIRST_QUARTER, MOON_WAXING_GIBBOUS,
    MOON_FULL, MOON_WANING_GIBBOUS, MOON_LAST_QUARTER, MOON_WANING_CRESCENT,
    MOON_PHASES
} moon_phase_t;

typedef struct {
    double age_days;        /* since new moon, 0..29.53 */
    int illum_pct;          /* lit fraction, 0..100 */
    moon_phase_t phase;
    const char *name;       /* "Waxing crescent" */
    time_t next_new, next_full;
} moon_t;

moon_t moon_at(time_t t);
