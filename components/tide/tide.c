#include "tide.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

static long days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}

/* "2026-12-15 17:38" in UTC */
static time_t parse_utc(const char *s)
{
    int y, mo, d, h, mi;
    if (!s || sscanf(s, "%4d-%2d-%2d %2d:%2d", &y, &mo, &d, &h, &mi) != 5) return 0;
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59) return 0;
    return (time_t)(days_from_civil(y, mo, d) * 86400LL + h * 3600L + mi * 60L);
}

bool tide_parse_noaa(const char *json, size_t len, tide_t *out)
{
    memset(out, 0, sizeof *out);
    cJSON *root = cJSON_ParseWithLength(json, len);
    const cJSON *arr = cJSON_GetObjectItemCaseSensitive(root, "predictions");
    const cJSON *p;
    cJSON_ArrayForEach(p, arr) {
        if (out->n >= TIDE_MAX) break;
        const cJSON *t = cJSON_GetObjectItemCaseSensitive(p, "t");
        const cJSON *v = cJSON_GetObjectItemCaseSensitive(p, "v");
        const cJSON *ty = cJSON_GetObjectItemCaseSensitive(p, "type");
        if (!cJSON_IsString(t) || !cJSON_IsString(v) || !cJSON_IsString(ty)) continue;
        tide_event_t e = { parse_utc(t->valuestring), strtof(v->valuestring, NULL), ty->valuestring[0] == 'H' };
        if (!e.t || (out->n && e.t <= out->e[out->n - 1].t)) continue;
        out->e[out->n++] = e;
    }
    cJSON_Delete(root);
    return out->n >= 2;
}

bool tide_level(const tide_t *td, time_t t, float *ft)
{
    for (int i = 0; i + 1 < td->n; i++) {
        const tide_event_t *a = &td->e[i], *b = &td->e[i + 1];
        if (t < a->t || t > b->t) continue;
        double f = (double)(t - a->t) / (double)(b->t - a->t);
        *ft = (float)(a->ft + (b->ft - a->ft) * (1.0 - cos(M_PI * f)) / 2.0);
        return true;
    }
    return false;
}
