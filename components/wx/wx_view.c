#include "wx_view.h"
#include "fmt.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define DEG "\xC2\xB0"        /* ° */
#define MINUS "\xE2\x88\x92"  /* − */
#define MIDDOT "\xC2\xB7"     /* · */
#define FC_STALE_S (6 * 3600)

static void fmt_temp(int t, char *buf, int len)
{
    if (t < 0) snprintf(buf, len, MINUS "%d" DEG, -t);
    else snprintf(buf, len, "%d" DEG, t);
}

static const char *compass(int deg)
{
    static const char *pts[] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    return pts[((deg + 22) % 360) / 45];
}

/* "Patchy Fog then Mostly Sunny" -> "Patchy Fog": the tile has room for one line. */
static void short_text(const char *in, char *out, int len)
{
    const char *cut = strstr(in, " then ");
    int n = cut ? (int)(cut - in) : (int)strlen(in);
    snprintf(out, len, "%.*s", n, in);
}

static int local_day(time_t t)
{
    struct tm tm;
    localtime_r(&t, &tm);
    return (tm.tm_year + 1900) * 1000 + tm.tm_yday;
}

void wx_view_build(const wx_obs_t *obs, const wx_forecast_t *fc, time_t now, wx_view_t *out)
{
    memset(out, 0, sizeof *out);
    /* A forecast saved before a restart can start in the past: skip the periods that
     * are over. NWS periods run back to back; the last one gets 12 hours. */
    int first = 0;
    while (fc && first < fc->n &&
           (first + 1 < fc->n ? fc->p[first + 1].start : fc->p[first].start + 12 * 3600) <= now)
        first++;
    if (fc && first >= fc->n) fc = NULL;
    bool fresh = obs && obs->time && now - obs->time <= WX_OBS_STALE_S;
    out->have = fresh || fc;
    snprintf(out->temp, sizeof out->temp, "--");
    if (!out->have) return;

    const wx_period_t *p0 = fc ? &fc->p[first] : NULL;

    /* Now */
    if (fresh && obs->has_temp) fmt_temp((int)lroundf(obs->temp_f), out->temp, sizeof out->temp);
    if (fresh && obs->text[0]) snprintf(out->cond, sizeof out->cond, "%s", obs->text);
    else if (p0) snprintf(out->cond, sizeof out->cond, "%s", p0->text);
    out->icon = fresh && obs->icon != WX_ICON_NONE ? obs->icon : p0 ? p0->icon : WX_ICON_NONE;

    if (fresh && obs->has_wind) {
        int mph = (int)lroundf(obs->wind_mph);
        if (mph < 1) snprintf(out->wind, sizeof out->wind, "Calm");
        else if (obs->wind_dir < 0) snprintf(out->wind, sizeof out->wind, "%d mph", mph);
        else snprintf(out->wind, sizeof out->wind, "%s %d mph", compass(obs->wind_dir), mph);
    } else {
        snprintf(out->wind, sizeof out->wind, "--");
    }
    if (fresh && obs->has_humidity) snprintf(out->humidity, sizeof out->humidity, "%d%%", obs->humidity);
    else snprintf(out->humidity, sizeof out->humidity, "--");

    /* Rest of today */
    if (p0) {
        char a[12], b[12];
        fmt_temp(p0->temp_f, a, sizeof a);
        if (p0->day && first + 1 < fc->n && !fc->p[first + 1].day) {
            fmt_temp(fc->p[first + 1].temp_f, b, sizeof b);
            snprintf(out->outlook, sizeof out->outlook, "High %s " MIDDOT " Low %s", a, b);
        } else if (p0->day) {
            snprintf(out->outlook, sizeof out->outlook, "High %s", a);
        } else {
            struct tm tm;
            localtime_r(&now, &tm);
            snprintf(out->outlook, sizeof out->outlook, "%s %s", tm.tm_hour >= 12 ? "Tonight" : "Low", a);
        }
    }

    /* Updated */
    char clock[16];
    time_t upd = obs && obs->time ? obs->time : fc ? fc->updated : 0;
    if (upd) {
        out->stale = obs && obs->time ? !fresh : now - upd > FC_STALE_S;
        fmt_clock(upd, clock, sizeof clock);
        char when[24] = "";
        if (local_day(upd) != local_day(now)) {
            static const char *dows[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
            struct tm tm;
            localtime_r(&upd, &tm);
            snprintf(when, sizeof when, "%s ", local_day(now) - local_day(upd) == 1 ? "yesterday" : dows[tm.tm_wday]);
        }
        snprintf(out->updated, sizeof out->updated, "%s %s%s", out->stale ? "Last update" : "Updated", when, clock);
    }

    /* Next days: each daytime period after today, with the night after it. */
    if (!fc) return;
    int today = local_day(now);
    static const char *dows[] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
    for (int i = 0; i < fc->n && out->n_days < WX_DAYS; i++) {
        const wx_period_t *p = &fc->p[i];
        if (!p->day || local_day(p->start) <= today) continue;
        wx_day_t *d = &out->days[out->n_days++];
        struct tm tm;
        localtime_r(&p->start, &tm);
        snprintf(d->dow, sizeof d->dow, "%s", dows[tm.tm_wday]);
        d->icon = p->icon;
        fmt_temp(p->temp_f, d->hi, sizeof d->hi);
        int pop = p->pop;
        if (i + 1 < fc->n && !fc->p[i + 1].day) {
            fmt_temp(fc->p[i + 1].temp_f, d->lo, sizeof d->lo);
            if (fc->p[i + 1].pop > pop) pop = fc->p[i + 1].pop;
        }
        short_text(p->text, d->text, sizeof d->text);
        snprintf(d->pop, sizeof d->pop, "%d%% %s", pop, p->icon == WX_ICON_SNOW ? "snow" : "rain");
        d->wet = pop >= 50;
    }
}
