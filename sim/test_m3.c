/* Unit tests for M3: tides, moon phase, garden quote and frost.
 * test_m3 <fixture dir> */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "garden.h"
#include "moon.h"
#include "tide.h"
#include "tide_view.h"
#include "wx.h"

static int s_fail;
#define EXPECT(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)
#define EXPECT_STR(a, b) do { if (strcmp((a), (b))) { fprintf(stderr, "%s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, (a), (b)); s_fail++; } } while (0)
#define NEAR(a, b, tol) (fabs((double)(a) - (double)(b)) <= (tol))

static char *load(const char *dir, const char *name, size_t *len)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    static char b[65536];
    *len = fread(b, 1, sizeof b - 1, f);
    b[*len] = 0;
    fclose(f);
    return b;
}

static tide_t td;
static tide_view_t v;

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "fixtures";
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();
    size_t len;

    /* ---- tides (real NOAA response, UTC) ---- */
    char *j = load(dir, "noaa_tides_8726278.json", &len);
    EXPECT(tide_parse_noaa(j, len, &td));
    EXPECT(td.n == 15);
    EXPECT(td.e[0].t == wx_parse_time("2026-12-14T03:17:00Z"));
    EXPECT(!td.e[0].high && td.e[1].high);
    EXPECT(NEAR(td.e[2].ft, -0.182, 0.001));
    float ft;
    EXPECT(tide_level(&td, td.e[5].t, &ft) && NEAR(ft, 1.633, 0.001));
    /* Halfway between low 1.058 (04:33Z) and high 1.633 (09:24Z): the mean. */
    time_t mid = td.e[4].t + (td.e[5].t - td.e[4].t) / 2;
    EXPECT(tide_level(&td, mid, &ft) && NEAR(ft, (1.058 + 1.633) / 2, 0.01));
    EXPECT(!tide_level(&td, td.e[0].t - 60, &ft));
    EXPECT(!tide_parse_noaa("{\"error\":{\"message\":\"No data\"}}", 31, &td) && td.n == 0);

    j = load(dir, "noaa_tides_8726278.json", &len);
    tide_parse_noaa(j, len, &td);
    time_t now = wx_parse_time("2026-12-15T22:45:00Z"); /* Tue Dec 15, 5:45 PM EST */
    tide_view_build(&td, 27.5873, -82.4243, now, &v);
    EXPECT(v.have);
    EXPECT(v.rising);                 /* just past the 12:38 PM... 5:38 PM EST low */
    EXPECT_STR(v.now_label, "Now, rising");
    EXPECT_STR(v.next_high_time, "6:52 PM");
    EXPECT_STR(v.next_high_sub, "1.4 ft, in 1 hour");
    EXPECT_STR(v.next_low_time, "12:54 AM");
    EXPECT_STR(v.next_low_sub, "0.9 ft, in 7 hours" ) ;
    EXPECT(v.lo_ft == 0 && v.hi_ft == 2);
    EXPECT(v.n_marks == 4);
    EXPECT_STR(v.marks[0].label, "High 6:52 PM");
    EXPECT(v.marks[0].high && NEAR(v.marks[0].x, 67.0 / 1440, 0.001));
    EXPECT(v.n_ticks == 6);
    EXPECT_STR(v.ticks[0].label, "7 PM");
    EXPECT_STR(v.ticks[1].label, "11 PM");
    EXPECT(!isnan(v.level[0]) && !isnan(v.level[TIDE_SAMPLES - 1]));
    EXPECT_STR(v.sun_title, "Sun, tomorrow");
    EXPECT_STR(v.sun_sub, "Sets 5:37 PM");

    /* Earlier the same day: sun today, falling toward the 12:38 PM low. */
    now = wx_parse_time("2026-12-15T15:00:00Z"); /* 10:00 AM */
    tide_view_build(&td, 27.5873, -82.4243, now, &v);
    EXPECT(!v.rising);
    EXPECT_STR(v.sun_title, "Sun, today");
    EXPECT_STR(v.next_low_sub, "0.0 ft, in 3 hours"); /* -0.039 */
    /* Past the end of the predictions: nothing to show, moon and sun still there. */
    tide_view_build(&td, 27.5873, -82.4243, wx_parse_time("2026-12-20T15:00:00Z"), &v);
    EXPECT(!v.have);
    EXPECT(v.moon_name[0] && v.sun_rise[0]);
    tide_view_build(NULL, 27.5873, -82.4243, now, &v);
    EXPECT(!v.have);

    /* ---- moon: full Dec 24 2026 01:28 UTC, new Jan 8 2027 ---- */
    moon_t m = moon_at(wx_parse_time("2026-12-15T15:00:00Z"));
    EXPECT(NEAR(m.next_full, wx_parse_time("2026-12-24T01:28:00Z"), 30 * 60));
    EXPECT(m.phase == MOON_WAXING_CRESCENT || m.phase == MOON_FIRST_QUARTER);
    m = moon_at(wx_parse_time("2026-12-24T02:00:00Z"));
    EXPECT(m.phase == MOON_FULL && m.illum_pct >= 98);
    m = moon_at(wx_parse_time("2026-12-28T12:00:00Z"));
    EXPECT(m.phase == MOON_WANING_GIBBOUS);
    tide_view_build(&td, 27.5873, -82.4243, wx_parse_time("2026-12-23T15:00:00Z"), &v);
    EXPECT_STR(v.moon_name, "Full");
    EXPECT_STR(v.moon_sub, "Big tides this week");
    tide_view_build(&td, 27.5873, -82.4243, wx_parse_time("2026-12-15T15:00:00Z"), &v);
    EXPECT_STR(v.moon_sub, "Full Dec 23"); /* 8:28 PM EST */
    EXPECT(NEAR(moon_at(wx_parse_time("2026-12-15T15:00:00Z")).next_full, wx_parse_time("2026-12-24T01:28:00Z"), 30 * 60));

    /* ---- garden ---- */
    EXPECT(k_garden_quotes_n >= 20);
    for (int i = 0; i < k_garden_quotes_n; i++) {
        EXPECT(strlen(k_garden_quotes[i].text) <= 150);
        EXPECT(k_garden_quotes[i].author[0]);
    }
    time_t day = wx_parse_time("2026-12-15T15:00:00Z");
    const garden_quote_t *q1 = garden_quote_for(day);
    EXPECT(garden_quote_for(day + 8 * 3600) == q1);           /* same all day (to 11 PM) */
    EXPECT(garden_quote_for(day + 86400) != q1);               /* next day, next quote */
    EXPECT(garden_quote_for(day + 86400L * k_garden_quotes_n) == q1);

    j = load(dir, "nws_forecast_lwx.json", &len);
    static wx_forecast_t fc;
    EXPECT(wx_parse_forecast(j, &fc));
    garden_frost_t fr;
    garden_frost(&fc, "Ellicott City", 1796787900 /* Dec 8 10:45 PM */, &fr);
    EXPECT(fr.have && fr.frost);
    EXPECT_STR(fr.title, "Frost tonight in Ellicott City");
    EXPECT_STR(fr.sub, "Low 31\xC2\xB0. Cover tender plants.");
    j = load(dir, "nws_forecast_tbw.json", &len);
    EXPECT(wx_parse_forecast(j, &fc));
    garden_frost(&fc, "Parrish", 1796787900, &fr);
    EXPECT(fr.have && !fr.frost);
    EXPECT_STR(fr.title, "No frost in Parrish");
    garden_frost(NULL, "Parrish", 1796787900, &fr);
    EXPECT(!fr.have);

    if (s_fail) fprintf(stderr, "%d failed\n", s_fail);
    else printf("m3: all passed\n");
    return s_fail != 0;
}
