#include "wx.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

/* ------------------------------------------------------------------ time */

static long days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    long yoe = y - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

time_t wx_parse_time(const char *s)
{
    if (!s) return 0;
    int y, mo, d, h, mi, sec = 0, n = 0;
    if (sscanf(s, "%4d-%2d-%2dT%2d:%2d%n", &y, &mo, &d, &h, &mi, &n) != 5) return 0;
    const char *p = s + n;
    if (*p == ':') {
        if (sscanf(p, ":%2d%n", &sec, &n) != 1) return 0;
        p += n;
    }
    if (*p == '.') { /* fractional seconds */
        p++;
        while (*p >= '0' && *p <= '9') p++;
    }
    long off = 0;
    if (*p == '+' || *p == '-') {
        int oh, om;
        if (sscanf(p + 1, "%2d:%2d", &oh, &om) != 2) return 0;
        off = (oh * 60L + om) * 60L * (*p == '-' ? -1 : 1);
    } else if (*p != 'Z' && *p != 0) {
        return 0;
    }
    if (mo < 1 || mo > 12 || d < 1 || d > 31) return 0;
    long long t = days_from_civil(y, mo, d) * 86400LL + h * 3600L + mi * 60L + sec - off;
    return (time_t)t;
}

/* ------------------------------------------------------------------ icons */

wx_icon_t wx_icon_from_url(const char *url)
{
    if (!url) return WX_ICON_NONE;
    const char *p = strstr(url, "/icons/");
    if (!p) return WX_ICON_NONE;
    /* /icons/land/{day|night}/{code}[,pct][/...] */
    p = strstr(p, "/day/") ? strstr(p, "/day/") + 5 : strstr(p, "/night/") ? strstr(p, "/night/") + 7 : NULL;
    if (!p) return WX_ICON_NONE;
    bool night = strstr(url, "/night/") != NULL;
    char code[24];
    size_t n = strcspn(p, ",/?");
    if (n == 0 || n >= sizeof code) return WX_ICON_NONE;
    memcpy(code, p, n);
    code[n] = 0;
    const char *c = !strncmp(code, "wind_", 5) ? code + 5 : code;

    if (!strcmp(c, "skc") || !strcmp(c, "few") || !strcmp(c, "hot") || !strcmp(c, "cold"))
        return night ? WX_ICON_MOON : WX_ICON_SUN;
    if (!strcmp(c, "sct") || !strcmp(c, "bkn"))
        return night ? WX_ICON_PARTLY_NIGHT : WX_ICON_PARTLY_DAY;
    if (!strcmp(c, "ovc")) return WX_ICON_CLOUD;
    if (strstr(c, "tsra") || !strcmp(c, "tornado") || !strcmp(c, "hurricane") || !strcmp(c, "tropical_storm"))
        return WX_ICON_STORM;
    if (strstr(c, "snow") || !strcmp(c, "blizzard")) return WX_ICON_SNOW;
    if (strstr(c, "rain") || strstr(c, "fzra") || !strcmp(c, "sleet")) return WX_ICON_RAIN;
    if (!strcmp(c, "fog") || !strcmp(c, "haze") || !strcmp(c, "smoke") || !strcmp(c, "dust"))
        return WX_ICON_FOG;
    return WX_ICON_CLOUD;
}

/* ------------------------------------------------------------------ parsing */

/* {"unitCode": "wmoUnit:degC", "value": 3.9} -> value; false if null or missing. */
static bool qv(const cJSON *props, const char *key, double *out)
{
    const cJSON *o = cJSON_GetObjectItemCaseSensitive(props, key);
    const cJSON *v = o ? cJSON_GetObjectItemCaseSensitive(o, "value") : NULL;
    if (!cJSON_IsNumber(v)) return false;
    *out = v->valuedouble;
    return true;
}

static const char *unit_of(const cJSON *props, const char *key)
{
    const cJSON *o = cJSON_GetObjectItemCaseSensitive(props, key);
    const cJSON *u = o ? cJSON_GetObjectItemCaseSensitive(o, "unitCode") : NULL;
    return cJSON_IsString(u) ? u->valuestring : "";
}

static const char *str(const cJSON *o, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(v) ? v->valuestring : NULL;
}

/* Fills the fields obs doesn't have yet from one observation's properties. */
static void merge_obs(const cJSON *props, wx_obs_t *out)
{
    time_t t = wx_parse_time(str(props, "timestamp"));
    if (!t) return;
    double v;
    if (!out->has_temp && qv(props, "temperature", &v)) {
        out->has_temp = true;
        out->temp_f = strstr(unit_of(props, "temperature"), "degF") ? (float)v : (float)(v * 9.0 / 5.0 + 32.0);
        out->time = t; /* the reading's age is the temperature's age */
    }
    if (!out->has_wind && qv(props, "windSpeed", &v)) {
        const char *u = unit_of(props, "windSpeed");
        out->has_wind = true;
        if (strstr(u, "m_s-1")) out->wind_mph = (float)(v * 2.23694);
        else if (strstr(u, "km_h-1")) out->wind_mph = (float)(v * 0.621371);
        else out->wind_mph = (float)v;
        out->wind_dir = qv(props, "windDirection", &v) ? (int)lround(v) % 360 : -1;
    }
    if (!out->has_humidity && qv(props, "relativeHumidity", &v)) {
        out->has_humidity = true;
        out->humidity = (int)lround(v);
    }
    const char *text = str(props, "textDescription");
    if (!out->text[0] && text && text[0]) {
        snprintf(out->text, sizeof out->text, "%s", text);
        out->icon = wx_icon_from_url(str(props, "icon"));
    }
    if (!out->time) out->time = t;
}

bool wx_parse_obs(const char *json, wx_obs_t *out)
{
    memset(out, 0, sizeof *out);
    out->wind_dir = -1;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    const cJSON *props = cJSON_GetObjectItemCaseSensitive(root, "properties");
    const cJSON *features = cJSON_GetObjectItemCaseSensitive(root, "features");
    if (cJSON_IsObject(props)) {
        merge_obs(props, out);
    } else if (cJSON_IsArray(features)) {
        /* Newest first. A station's latest report often has empty fields (a special
         * report, or values that failed quality control): take each field from the
         * newest report that has it, within WX_OBS_MERGE_S of the newest. */
        time_t newest = 0;
        const cJSON *f;
        cJSON_ArrayForEach(f, features) {
            const cJSON *p = cJSON_GetObjectItemCaseSensitive(f, "properties");
            time_t t = wx_parse_time(str(p, "timestamp"));
            if (!t) continue;
            if (!newest) newest = t;
            if (newest - t > WX_OBS_MERGE_S) break;
            merge_obs(p, out);
        }
    }
    cJSON_Delete(root);
    return out->time != 0;
}

bool wx_parse_forecast(const char *json, wx_forecast_t *out)
{
    memset(out, 0, sizeof *out);
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    const cJSON *props = cJSON_GetObjectItemCaseSensitive(root, "properties");
    const cJSON *periods = props ? cJSON_GetObjectItemCaseSensitive(props, "periods") : NULL;
    if (!cJSON_IsArray(periods)) {
        cJSON_Delete(root);
        return false;
    }
    out->updated = wx_parse_time(str(props, "generatedAt"));
    if (!out->updated) out->updated = wx_parse_time(str(props, "updateTime"));
    const cJSON *p;
    cJSON_ArrayForEach(p, periods) {
        if (out->n >= WX_MAX_PERIODS) break;
        const cJSON *temp = cJSON_GetObjectItemCaseSensitive(p, "temperature");
        time_t start = wx_parse_time(str(p, "startTime"));
        if (!cJSON_IsNumber(temp) || !start) continue;
        wx_period_t *w = &out->p[out->n++];
        w->start = start;
        w->day = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(p, "isDaytime"));
        const char *unit = str(p, "temperatureUnit");
        double f = temp->valuedouble;
        if (unit && !strcmp(unit, "C")) f = f * 9.0 / 5.0 + 32.0;
        w->temp_f = (int)lround(f);
        double pop;
        w->pop = qv(p, "probabilityOfPrecipitation", &pop) ? (int)lround(pop) : 0;
        const char *t = str(p, "shortForecast");
        snprintf(w->text, sizeof w->text, "%s", t ? t : "");
        w->icon = wx_icon_from_url(str(p, "icon"));
    }
    cJSON_Delete(root);
    return out->n > 0;
}

/* ------------------------------------------------------------- METAR (AWC) */

static double num(const cJSON *o, const char *key, bool *ok)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    *ok = cJSON_IsNumber(v);
    return *ok ? v->valuedouble : 0;
}

/* Weather words first ("-RA BR" -> Light Rain), then cloud cover. Clear and few/scattered
 * clouds are left to the forecast, which knows day from night. */
static void metar_text(const cJSON *m, wx_obs_t *out)
{
    const char *wx = str(m, "wxString");
    if (wx && wx[0]) {
        static const struct { const char *code, *text; wx_icon_t icon; } k[] = {
            { "TS", "Thunderstorm", WX_ICON_STORM }, { "FZRA", "Freezing Rain", WX_ICON_RAIN },
            { "SN", "Snow", WX_ICON_SNOW },          { "PL", "Sleet", WX_ICON_SNOW },
            { "RA", "Rain", WX_ICON_RAIN },          { "DZ", "Drizzle", WX_ICON_RAIN },
            { "FG", "Fog", WX_ICON_FOG },            { "BR", "Mist", WX_ICON_FOG },
            { "HZ", "Haze", WX_ICON_FOG },
        };
        for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) {
            if (!strstr(wx, k[i].code)) continue;
            bool light = wx[0] == '-', heavy = wx[0] == '+';
            snprintf(out->text, sizeof out->text, "%s%s", light ? "Light " : heavy ? "Heavy " : "", k[i].text);
            out->icon = k[i].icon;
            return;
        }
    }
    const char *cover = str(m, "cover");
    if (!cover) return;
    if (!strcmp(cover, "BKN")) {
        snprintf(out->text, sizeof out->text, "Mostly Cloudy");
        out->icon = WX_ICON_CLOUD;
    } else if (!strcmp(cover, "OVC") || !strcmp(cover, "OVX")) {
        snprintf(out->text, sizeof out->text, "Cloudy");
        out->icon = WX_ICON_CLOUD;
    }
}

bool wx_parse_metar(const char *json, const char *icao, wx_obs_t *out)
{
    memset(out, 0, sizeof *out);
    out->wind_dir = -1;
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    if (!cJSON_IsArray(root)) {
        cJSON_Delete(root);
        return false;
    }
    /* Newest report for the station that has a temperature. */
    const cJSON *m, *best = NULL;
    double best_t = 0;
    cJSON_ArrayForEach(m, root) {
        const char *id = str(m, "icaoId");
        bool ok_t, ok_c;
        double t = num(m, "obsTime", &ok_t);
        num(m, "temp", &ok_c);
        if (!id || strcmp(id, icao) || !ok_t || !ok_c || t <= best_t) continue;
        best = m;
        best_t = t;
    }
    if (best) {
        bool ok;
        double c = num(best, "temp", &ok);
        out->time = (time_t)best_t;
        out->has_temp = true;
        out->temp_f = (float)(c * 9.0 / 5.0 + 32.0);
        double d = num(best, "dewp", &ok);
        if (ok) { /* Magnus formula */
            double rh = 100.0 * exp(17.625 * d / (243.04 + d)) / exp(17.625 * c / (243.04 + c));
            out->has_humidity = true;
            out->humidity = (int)lround(rh > 100 ? 100 : rh);
        }
        double kt = num(best, "wspd", &ok);
        if (ok) {
            out->has_wind = true;
            out->wind_mph = (float)(kt * 1.15078);
            double dir = num(best, "wdir", &ok); /* "VRB" is a string */
            out->wind_dir = ok && kt > 0 ? (int)lround(dir) % 360 : -1;
        }
        metar_text(best, out);
    }
    cJSON_Delete(root);
    return out->time != 0;
}

bool wx_parse_points(const char *json, char *grid, int len)
{
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    const cJSON *props = cJSON_GetObjectItemCaseSensitive(root, "properties");
    const char *id = props ? str(props, "gridId") : NULL;
    const cJSON *x = props ? cJSON_GetObjectItemCaseSensitive(props, "gridX") : NULL;
    const cJSON *y = props ? cJSON_GetObjectItemCaseSensitive(props, "gridY") : NULL;
    bool ok = id && cJSON_IsNumber(x) && cJSON_IsNumber(y);
    if (ok) snprintf(grid, len, "%s/%d,%d", id, x->valueint, y->valueint);
    cJSON_Delete(root);
    return ok;
}
