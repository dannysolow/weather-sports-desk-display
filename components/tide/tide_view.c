#include "tide_view.h"
#include "fmt.h"
#include "sun.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define MINUS "\xE2\x88\x92"  /* U+2212 */

static void feet(float ft, char *out, size_t len)
{
    float a = fabsf(ft);
    if (a < 0.05f) snprintf(out, len, "0.0 ft");
    else snprintf(out, len, "%s%.1f ft", ft < 0 ? MINUS : "", a);
}

static long local_day(time_t t)
{
    struct tm tm;
    localtime_r(&t, &tm);
    return (tm.tm_year + 1900L) * 400 + tm.tm_yday;
}

static void hour_label(time_t t, char *out, size_t len)
{
    struct tm tm;
    localtime_r(&t, &tm);
    int h = tm.tm_hour % 12;
    snprintf(out, len, "%d %s", h ? h : 12, tm.tm_hour < 12 ? "AM" : "PM");
}

/* "Wed" / "today" / "tomorrow" */
static void day_word(time_t t, time_t now, char *out, size_t len)
{
    long d = local_day(t) - local_day(now);
    if (d == 0) snprintf(out, len, "today");
    else if (d == 1 || (d > 1 && local_day(now + 86400) == local_day(t))) snprintf(out, len, "tomorrow");
    else {
        struct tm tm;
        localtime_r(&t, &tm);
        strftime(out, len, "%a", &tm);
    }
}

/* "1.4 ft, in 3 hours" when soon, else "1.4 ft, tomorrow" */
static void event_sub(const tide_event_t *e, time_t now, char *out, size_t len)
{
    char ft[16], when[16];
    feet(e->ft, ft, sizeof ft);
    long mins = (long)((e->t - now) / 60);
    if (mins < 60) snprintf(when, sizeof when, "in %ld min", mins < 1 ? 1 : mins);
    else if (mins < 90) snprintf(when, sizeof when, "in 1 hour");
    else if (mins < 12 * 60) snprintf(when, sizeof when, "in %ld hours", (mins + 30) / 60);
    else day_word(e->t, now, when, sizeof when);
    snprintf(out, len, "%s, %s", ft, when);
}

static void tides(const tide_t *td, time_t now, tide_view_t *v)
{
    float now_ft;
    if (!td || !tide_level(td, now, &now_ft)) return;
    v->have = true;

    float mn = 1e9f, mx = -1e9f;
    for (int i = 0; i < TIDE_SAMPLES; i++) {
        float ft;
        time_t t = now + (time_t)i * (TIDE_SPAN_S / (TIDE_SAMPLES - 1));
        if (!tide_level(td, t, &ft)) {
            v->level[i] = NAN;
            continue;
        }
        v->level[i] = ft;
        if (ft < mn) mn = ft;
        if (ft > mx) mx = ft;
    }
    v->lo_ft = floorf(mn);
    v->hi_ft = ceilf(mx);
    if (v->hi_ft - v->lo_ft < 1) v->hi_ft = v->lo_ft + 1;

    float soon;
    v->rising = tide_level(td, now + 600, &soon) ? soon >= now_ft : false;
    snprintf(v->now_label, sizeof v->now_label, "Now, %s", v->rising ? "rising" : "falling");

    bool got_hi = false, got_lo = false;
    for (int i = 0; i < td->n; i++) {
        const tide_event_t *e = &td->e[i];
        if (e->t <= now) continue;
        if (e->t < now + TIDE_SPAN_S && v->n_marks < TIDE_MARKS) {
            tide_mark_t *m = &v->marks[v->n_marks++];
            char c[16];
            fmt_clock(e->t, c, sizeof c);
            m->x = (float)(e->t - now) / TIDE_SPAN_S;
            m->ft = e->ft;
            m->high = e->high;
            snprintf(m->label, sizeof m->label, "%s %s", e->high ? "High" : "Low", c);
        }
        if (e->high && !got_hi) {
            got_hi = true;
            fmt_clock(e->t, v->next_high_time, sizeof v->next_high_time);
            event_sub(e, now, v->next_high_sub, sizeof v->next_high_sub);
        } else if (!e->high && !got_lo) {
            got_lo = true;
            fmt_clock(e->t, v->next_low_time, sizeof v->next_low_time);
            event_sub(e, now, v->next_low_sub, sizeof v->next_low_sub);
        }
    }
    if (!got_hi) snprintf(v->next_high_time, sizeof v->next_high_time, "--");
    if (!got_lo) snprintf(v->next_low_time, sizeof v->next_low_time, "--");

    /* Hour ticks every 4 hours from the first whole hour at least 30 min away. */
    time_t t = (now + 1800 + 3599) / 3600 * 3600;
    for (; v->n_ticks < 8; t += 4 * 3600) {
        float x = (float)(t - now) / TIDE_SPAN_S;
        if (x > 0.97f) break;
        v->ticks[v->n_ticks].x = x;
        hour_label(t, v->ticks[v->n_ticks].label, sizeof v->ticks[0].label);
        v->n_ticks++;
    }
}

static const char *const k_moon_short[MOON_PHASES] = {
    "New", "Crescent", "Half", "Gibbous", "Full", "Gibbous", "Half", "Crescent",
};

static void moon(time_t now, tide_view_t *v)
{
    v->moon = moon_at(now);
    snprintf(v->moon_name, sizeof v->moon_name, "%s", k_moon_short[v->moon.phase]);
    double half = 29.530588853 / 2;
    double from_syzygy = fmin(fmin(v->moon.age_days, 29.530588853 - v->moon.age_days),
                              fabs(v->moon.age_days - half));
    if (from_syzygy <= 2.0) {
        snprintf(v->moon_sub, sizeof v->moon_sub, "Big tides this week");
        return;
    }
    bool full_next = v->moon.next_full < v->moon.next_new;
    time_t t = full_next ? v->moon.next_full : v->moon.next_new;
    char d[16];
    if (t - now < 6 * 86400) {
        struct tm tm;
        localtime_r(&t, &tm);
        strftime(d, sizeof d, "%a", &tm);
    } else {
        fmt_date(t, d, sizeof d);
        char *comma = strchr(d, ',');
        if (comma) memmove(d, comma + 2, strlen(comma + 2) + 1);
    }
    snprintf(v->moon_sub, sizeof v->moon_sub, "%s %s", full_next ? "Full" : "New", d);
}

static void sun(double lat, double lon, time_t now, tide_view_t *v)
{
    sun_times_t s = sun_times_for_day(lat, lon, now);
    bool tomorrow = s.ok && now > s.sunset;
    if (tomorrow) s = sun_times_for_day(lat, lon, now + 86400);
    if (!s.ok) return;
    if (tomorrow) {
        char w[16];
        day_word(s.sunrise, now, w, sizeof w);
        snprintf(v->sun_title, sizeof v->sun_title, "Sun, %s", w);
    } else {
        snprintf(v->sun_title, sizeof v->sun_title, "Sun, today");
    }
    fmt_clock(s.sunrise, v->sun_rise, sizeof v->sun_rise);
    char c[16];
    fmt_clock(s.sunset, c, sizeof c);
    snprintf(v->sun_sub, sizeof v->sun_sub, "Sets %s", c);
}

void tide_view_build(const tide_t *td, double lat, double lon, time_t now, tide_view_t *v)
{
    memset(v, 0, sizeof *v);
    tides(td, now, v);
    moon(now, v);
    sun(lat, lon, now, v);
}
