#pragma once
/* Sunrise, sunset and civil twilight, computed locally (no network). */
#include <stdbool.h>
#include <time.h>

typedef struct {
    bool ok;               /* false in polar day/night */
    time_t first_light;    /* morning civil twilight (sun 6° below the horizon) */
    time_t sunrise, sunset;
    time_t last_light;     /* evening civil twilight: FAA night starts  */
} sun_times_t;

/* Times for the local calendar day containing t (process TZ). lat/lon in degrees,
 * east positive. Accurate to about a minute at mid latitudes. */
sun_times_t sun_times_for_day(double lat, double lon, time_t t);
