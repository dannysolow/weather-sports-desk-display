#pragma once
/* Garden screen: a quote for the day and a frost check for each place. */
#include <stdbool.h>
#include <time.h>
#include "wx.h"

#define GARDEN_FROST_F 34   /* tonight's low at or below this: frost warning */

typedef struct {
    const char *text;     /* without quote marks */
    const char *author;
    const char *source;   /* "" if none */
} garden_quote_t;

extern const garden_quote_t k_garden_quotes[];
extern const int k_garden_quotes_n;

/* Same quote all day, a different one each day, cycling through the list. */
const garden_quote_t *garden_quote_for(time_t now);

typedef struct {
    bool have;            /* a forecast with a night period */
    bool frost;
    char title[48];       /* "Frost tonight in Ellicott City" / "No frost in Parrish" */
    char sub[48];         /* "Low 31°. Cover tender plants." / "Low 67° tonight" */
} garden_frost_t;

/* place: short name ("Ellicott City"). fc may be NULL. */
void garden_frost(const wx_forecast_t *fc, const char *place, time_t now, garden_frost_t *out);
