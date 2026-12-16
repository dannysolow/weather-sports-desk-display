/* Unit tests for components/wx: NWS JSON parsing and the weather view model.
 * test_wx <fixture dir> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "wx.h"
#include "wx_view.h"

static int s_fail;
#define EXPECT(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)
#define EXPECT_STR(a, b) do { if (strcmp((a), (b))) { fprintf(stderr, "%s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, (a), (b)); s_fail++; } } while (0)

static char *load(const char *dir, const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    static char bufs[4][65536];
    static int next;
    char *b = bufs[next++ % 4];
    size_t n = fread(b, 1, 65535, f);
    fclose(f);
    b[n] = 0;
    return b;
}

#define NOW 1796787900 /* Tue Dec 8 2026, 10:45 PM EST */

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "fixtures";
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();

    /* time */
    EXPECT(wx_parse_time("2026-12-09T03:45:00+00:00") == NOW);
    EXPECT(wx_parse_time("2026-12-08T22:45:00-05:00") == NOW);
    EXPECT(wx_parse_time("2026-12-09T03:45:00Z") == NOW);
    EXPECT(wx_parse_time("2026-12-09T03:45:00.123+00:00") == NOW);
    EXPECT(wx_parse_time("garbage") == 0);
    EXPECT(wx_parse_time(NULL) == 0);

    /* icons */
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/night/skc?size=medium") == WX_ICON_MOON);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/day/few?size=medium") == WX_ICON_SUN);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/day/bkn?size=medium") == WX_ICON_PARTLY_DAY);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/night/wind_sct?size=medium") == WX_ICON_PARTLY_NIGHT);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/day/ovc?size=medium") == WX_ICON_CLOUD);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/day/rain,70/rain,40?size=medium") == WX_ICON_RAIN);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/day/rain_showers_hi,20?size=medium") == WX_ICON_RAIN);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/day/tsra_sct,40?size=medium") == WX_ICON_STORM);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/night/rain_snow,40?size=medium") == WX_ICON_SNOW);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/night/fzra?size=medium") == WX_ICON_RAIN);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/day/fog/few?size=medium") == WX_ICON_FOG);
    EXPECT(wx_icon_from_url("https://api.weather.gov/icons/land/day/haze?size=medium") == WX_ICON_FOG);
    EXPECT(wx_icon_from_url(NULL) == WX_ICON_NONE);
    EXPECT(wx_icon_from_url("") == WX_ICON_NONE);

    /* points */
    char grid[24];
    EXPECT(wx_parse_points(load(dir, "nws_points_21042.json"), grid, sizeof grid));
    EXPECT_STR(grid, "LWX/103,89");
    EXPECT(!wx_parse_points("{}", grid, sizeof grid));

    /* observation */
    wx_obs_t obs;
    EXPECT(wx_parse_obs(load(dir, "nws_obs_kbwi.json"), &obs));
    EXPECT(obs.has_temp && obs.temp_f > 40.9f && obs.temp_f < 41.1f);
    EXPECT(obs.has_wind && obs.wind_mph > 5.0f && obs.wind_mph < 5.3f);
    EXPECT(obs.wind_dir == 320);
    EXPECT(obs.humidity == 61);
    EXPECT(obs.icon == WX_ICON_MOON);
    EXPECT_STR(obs.text, "Clear");
    EXPECT(!wx_parse_obs("not json", &obs));
    EXPECT(!wx_parse_obs("{\"properties\":{}}", &obs));

    /* nulls everywhere */
    EXPECT(wx_parse_obs("{\"properties\":{\"timestamp\":\"2026-12-09T03:30:00+00:00\",\"textDescription\":\"\","
                        "\"icon\":null,\"temperature\":{\"unitCode\":\"wmoUnit:degC\",\"value\":null},"
                        "\"windSpeed\":{\"value\":null},\"relativeHumidity\":{\"value\":null}}}", &obs));
    EXPECT(!obs.has_temp && !obs.has_wind && !obs.has_humidity && obs.wind_dir == -1);

    /* forecast */
    static wx_forecast_t fc;
    EXPECT(wx_parse_forecast(load(dir, "nws_forecast_lwx.json"), &fc));
    EXPECT(fc.n == 14);
    EXPECT(!fc.p[0].day && fc.p[0].temp_f == 31 && fc.p[0].pop == 0);
    EXPECT(fc.p[4].pop == 73 && fc.p[4].icon == WX_ICON_RAIN);
    EXPECT(fc.updated == wx_parse_time("2026-12-09T03:12:40+00:00"));
    EXPECT(!wx_parse_forecast("{\"properties\":{\"periods\":[]}}", &fc));

    /* view: Ellicott City at night */
    EXPECT(wx_parse_obs(load(dir, "nws_obs_kbwi.json"), &obs));
    EXPECT(wx_parse_forecast(load(dir, "nws_forecast_lwx.json"), &fc));
    wx_view_t v;
    wx_view_build(&obs, &fc, NOW, &v);
    EXPECT(v.have);
    EXPECT_STR(v.temp, "41\xC2\xB0");
    EXPECT_STR(v.cond, "Clear");
    EXPECT_STR(v.outlook, "Tonight 31\xC2\xB0");
    EXPECT_STR(v.wind, "NW 5 mph");
    EXPECT_STR(v.humidity, "61%");
    EXPECT_STR(v.updated, "Updated 10:30 PM");
    EXPECT(!v.stale);
    EXPECT(v.icon == WX_ICON_MOON);
    EXPECT(v.n_days == 4);
    EXPECT_STR(v.days[0].dow, "WED");
    EXPECT_STR(v.days[0].hi, "54\xC2\xB0");
    EXPECT_STR(v.days[0].lo, "35\xC2\xB0");
    EXPECT_STR(v.days[0].pop, "10% rain");
    EXPECT_STR(v.days[1].dow, "THU");
    EXPECT_STR(v.days[1].pop, "73% rain"); /* the night's chance counts */
    EXPECT(v.days[1].wet);
    EXPECT_STR(v.days[3].dow, "SAT");

    /* daytime: today's period is not a tile, outlook shows high and low */
    wx_view_build(&obs, &fc, NOW + 9 * 3600, &v); /* Wed 7:45 AM: fc still starts Tonight */
    EXPECT_STR(v.outlook, "High 54\xC2\xB0 \xC2\xB7 Low 35\xC2\xB0"); /* Tonight is over: Wednesday */
    EXPECT_STR(v.days[0].dow, "THU");
    EXPECT_STR(v.temp, "--");      /* observation is 9 h old */
    EXPECT(v.stale);
    EXPECT_STR(v.updated, "Last update yesterday 10:30 PM");

    /* Saved forecast after a restart, two days on: only the periods still ahead. */
    wx_view_build(NULL, &fc, NOW + 2 * 86400 + 4 * 3600, &v); /* Fri 2:45 AM */
    EXPECT(v.have);
    EXPECT_STR(v.days[0].dow, "SAT");
    EXPECT(v.stale);
    wx_view_build(NULL, &fc, NOW + 30 * 86400, &v);            /* every period over */
    EXPECT(!v.have);

    /* Parrish: calm wind with no direction, fog */
    EXPECT(wx_parse_obs(load(dir, "nws_obs_ksrq.json"), &obs));
    EXPECT(wx_parse_forecast(load(dir, "nws_forecast_tbw.json"), &fc));
    wx_view_build(&obs, &fc, NOW, &v);
    EXPECT_STR(v.temp, "72\xC2\xB0");
    EXPECT_STR(v.wind, "Calm");
    EXPECT_STR(v.humidity, "83%");
    EXPECT(v.days[0].icon == WX_ICON_FOG);
    EXPECT_STR(v.days[0].text, "Patchy Fog");
    EXPECT(v.days[1].icon == WX_ICON_STORM);

    /* Observation list whose newest report is all nulls: older values fill in, and the
     * report beyond the merge window is ignored. */
    EXPECT(wx_parse_obs(load(dir, "nws_obs_ksrq_list.json"), &obs));
    EXPECT(obs.has_temp && obs.has_wind && obs.has_humidity);
    EXPECT(obs.time == wx_parse_time("2026-12-09T03:25:00+00:00"));
    EXPECT(obs.temp_f > 71.5f && obs.temp_f < 72.5f);
    EXPECT_STR(obs.text, "Clear");
    wx_view_build(&obs, &fc, NOW, &v);
    EXPECT_STR(v.temp, "72\xC2\xB0");
    EXPECT_STR(v.humidity, "83%");
    {
        wx_obs_t none;
        EXPECT(!wx_parse_obs("{\"type\":\"FeatureCollection\",\"features\":[]}", &none));
    }

    /* aviationweather.gov METAR (real response, Dec 16): newest report per station */
    {
        const char *j = load(dir, "awc_metar_kbwi_kdmh.json");
        wx_obs_t m;
        EXPECT(wx_parse_metar(j, "KBWI", &m));
        EXPECT(m.time == 1797458040);
        EXPECT(m.has_temp && m.temp_f > 39.8f && m.temp_f < 40.0f);
        EXPECT(m.has_humidity && m.humidity == 46);
        EXPECT(m.has_wind && m.wind_dir == 270 && m.wind_mph > 20.5f && m.wind_mph < 21.0f);
        EXPECT_STR(m.text, "");                 /* FEW: the forecast's words */
        EXPECT(wx_parse_metar(j, "KDMH", &m));  /* AUTO station without wind */
        EXPECT(m.time == 1797457980 && m.has_temp && !m.has_wind);
        EXPECT(!wx_parse_metar(j, "KSRQ", &m));
        EXPECT(!wx_parse_metar("[]", "KBWI", &m));
        EXPECT(wx_parse_metar("[{\"icaoId\":\"KSRQ\",\"obsTime\":1797458040,\"temp\":20,\"dewp\":19,"
                              "\"wdir\":\"VRB\",\"wspd\":3,\"wxString\":\"-RA BR\",\"cover\":\"OVC\"}]", "KSRQ", &m));
        EXPECT(m.wind_dir == -1 && m.has_wind);
        EXPECT_STR(m.text, "Light Rain");
        EXPECT(m.icon == WX_ICON_RAIN);
        wx_view_build(&m, &fc, 1797458040 + 600, &v);
        EXPECT_STR(v.wind, "3 mph");
        EXPECT_STR(v.cond, "Light Rain");
    }

    /* negative temperature, forecast only */
    obs.temp_f = -3.4f;
    wx_view_build(&obs, NULL, NOW, &v);
    EXPECT_STR(v.temp, "\xE2\x88\x92" "3\xC2\xB0");
    EXPECT(v.n_days == 0);

    /* nothing yet */
    wx_view_build(NULL, NULL, NOW, &v);
    EXPECT(!v.have);

    if (s_fail) fprintf(stderr, "%d failed\n", s_fail);
    else printf("all passed\n");
    return s_fail ? 1 : 0;
}
