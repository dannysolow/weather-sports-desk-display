#pragma once
/* National Weather Service data: latest observation and the 7-day forecast for one
 * place, parsed from api.weather.gov JSON. No ESP-IDF dependencies (unit-tested in sim/). */
#include <stdbool.h>
#include <time.h>

typedef enum {
    WX_ICON_NONE,
    WX_ICON_SUN,
    WX_ICON_MOON,
    WX_ICON_PARTLY_DAY,
    WX_ICON_PARTLY_NIGHT,
    WX_ICON_CLOUD,
    WX_ICON_RAIN,
    WX_ICON_SNOW,
    WX_ICON_STORM,
    WX_ICON_FOG,
    WX_ICON_COUNT
} wx_icon_t;

/* GET /stations/{id}/observations/latest. Missing values have has_* false. */
typedef struct {
    time_t time;              /* 0 if missing */
    char text[48];            /* "Mostly Cloudy" */
    wx_icon_t icon;
    bool has_temp, has_wind, has_humidity;
    float temp_f;
    float wind_mph;
    int wind_dir;             /* degrees, -1 if variable or missing */
    int humidity;             /* percent */
} wx_obs_t;

#define WX_MAX_PERIODS 14

typedef struct {
    time_t start;
    bool day;
    int temp_f;
    int pop;                  /* chance of precipitation, percent; 0 if null */
    char text[48];            /* shortForecast */
    wx_icon_t icon;
} wx_period_t;

/* GET /gridpoints/{office}/{x},{y}/forecast */
typedef struct {
    time_t updated;           /* generatedAt / updateTime, 0 if missing */
    int n;
    wx_period_t p[WX_MAX_PERIODS];
} wx_forecast_t;

/* GET /stations/{id}/observations/latest (one Feature) or
 * /stations/{id}/observations?limit=N (FeatureCollection, newest first: fields missing
 * from the newest report are filled from older ones up to WX_OBS_MERGE_S back, and
 * time is the time of the temperature reading). */
#define WX_OBS_MERGE_S (90 * 60)
bool wx_parse_obs(const char *json, wx_obs_t *out);

/* aviationweather.gov /api/data/metar?ids=A,B&format=json: the newest report for icao
 * that has a temperature. Humidity from temperature and dew point, wind knots to mph,
 * "VRB" to -1. Text and icon only for weather (rain, fog...) and broken/overcast cloud;
 * otherwise empty, so the screen uses the forecast's. */
bool wx_parse_metar(const char *json, const char *icao, wx_obs_t *out);
bool wx_parse_forecast(const char *json, wx_forecast_t *out);

/* GET /points/{lat},{lon}: "LWX/103,89" into grid. */
bool wx_parse_points(const char *json, char *grid, int len);

/* "https://api.weather.gov/icons/land/night/rain,40/tsra,60?size=medium" -> WX_ICON_RAIN.
 * Uses the first condition; day/night picks sun or moon. */
wx_icon_t wx_icon_from_url(const char *url);

/* ISO 8601 with offset ("2026-12-15T10:00:00-05:00", "+00:00", "Z") to time_t. 0 on error. */
time_t wx_parse_time(const char *s);
