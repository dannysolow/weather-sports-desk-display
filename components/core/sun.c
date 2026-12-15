#include "sun.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define D2R (3.14159265358979323846 / 180.0)

/* Sunrise equation (as in the Wikipedia "Sunrise equation" article), with h0 the
 * altitude of the sun's centre: -0.833° for rise/set, -6° for civil twilight. */
static bool event_pair(double lat, double lon, double jd_noon, double h0, double *jrise, double *jset)
{
    double n = ceil(jd_noon - 2451545.0 + 0.0008 - 0.5);
    double jstar = n - lon / 360.0;
    double M = fmod(357.5291 + 0.98560028 * jstar, 360.0);
    double C = 1.9148 * sin(M * D2R) + 0.0200 * sin(2 * M * D2R) + 0.0003 * sin(3 * M * D2R);
    double lam = fmod(M + C + 180.0 + 102.9372, 360.0);
    double jtransit = 2451545.0 + jstar + 0.0053 * sin(M * D2R) - 0.0069 * sin(2 * lam * D2R);
    double sind = sin(lam * D2R) * sin(23.4397 * D2R);
    double cosd = cos(asin(sind));
    double cosw = (sin(h0 * D2R) - sin(lat * D2R) * sind) / (cos(lat * D2R) * cosd);
    if (cosw < -1.0 || cosw > 1.0) return false;
    double w = acos(cosw) / D2R;
    *jrise = jtransit - w / 360.0;
    *jset = jtransit + w / 360.0;
    return true;
}

static time_t from_jd(double jd) { return (time_t)llround((jd - 2440587.5) * 86400.0); }

sun_times_t sun_times_for_day(double lat, double lon, time_t t)
{
    sun_times_t s = { 0 };
    struct tm tm;
    localtime_r(&t, &tm);
    tm.tm_hour = 12;
    tm.tm_min = tm.tm_sec = 0;
    tm.tm_isdst = -1;
    time_t noon = mktime(&tm);
    /* Solar noon at this longitude is near 12:00 UTC - lon/15 h; use the UTC date of local noon. */
    double jd_noon = (double)noon / 86400.0 + 2440587.5;
    double r, st, fr, ls;
    if (!event_pair(lat, lon, jd_noon, -0.833, &r, &st)) return s;
    if (!event_pair(lat, lon, jd_noon, -6.0, &fr, &ls)) return s;
    s.ok = true;
    s.sunrise = from_jd(r);
    s.sunset = from_jd(st);
    s.first_light = from_jd(fr);
    s.last_light = from_jd(ls);
    return s;
}
