#include "garden.h"

#include <stdio.h>
#include <string.h>

const garden_quote_t *garden_quote_for(time_t now)
{
    struct tm tm;
    localtime_r(&now, &tm);
    /* Days since 2000 by local date, so the pick changes at midnight. */
    long days = (tm.tm_year - 100) * 365L + (tm.tm_year - 97) / 4 + tm.tm_yday;
    return &k_garden_quotes[days % k_garden_quotes_n];
}

void garden_frost(const wx_forecast_t *fc, const char *place, time_t now, garden_frost_t *out)
{
    memset(out, 0, sizeof *out);
    if (!fc) {
        snprintf(out->title, sizeof out->title, "%s", place);
        snprintf(out->sub, sizeof out->sub, "Waiting for the forecast");
        return;
    }
    /* The coming night: the first night period that hasn't ended. */
    const wx_period_t *night = NULL;
    for (int i = 0; i < fc->n; i++) {
        const wx_period_t *p = &fc->p[i];
        time_t end = i + 1 < fc->n ? fc->p[i + 1].start : p->start + 12 * 3600;
        if (!p->day && end > now) {
            night = p;
            break;
        }
    }
    if (!night) {
        snprintf(out->title, sizeof out->title, "%s", place);
        snprintf(out->sub, sizeof out->sub, "No forecast for tonight");
        return;
    }
    out->have = true;
    out->frost = night->temp_f <= GARDEN_FROST_F;
    struct tm a, b;
    localtime_r(&now, &a);
    localtime_r(&night->start, &b);
    bool tonight = a.tm_yday == b.tm_yday || night->start <= now;
    const char *when = tonight ? "tonight" : "tomorrow night";
    if (out->frost) {
        snprintf(out->title, sizeof out->title, "Frost %s in %s", when, place);
        snprintf(out->sub, sizeof out->sub, "Low %d\xC2\xB0. Cover tender plants.", night->temp_f);
    } else {
        snprintf(out->title, sizeof out->title, "No frost in %s", place);
        snprintf(out->sub, sizeof out->sub, "Low %d\xC2\xB0 %s", night->temp_f, when);
    }
}
