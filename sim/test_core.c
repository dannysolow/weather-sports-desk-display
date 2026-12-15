/* Unit tests for components/core: clock/date formatting and sun times. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "fmt.h"
#include "sun.h"

static int s_fail;
#define EXPECT(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

static int minute_of_day(time_t t)
{
    struct tm tm;
    localtime_r(&t, &tm);
    return tm.tm_hour * 60 + tm.tm_min;
}

int main(void)
{
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();
    char buf[32];

    const time_t evening = 1796773620; /* Tue Dec 8 2026, 6:47 PM EST */
    fmt_clock(evening, buf, sizeof buf);
    EXPECT(!strcmp(buf, "6:47 PM"));
    fmt_date(evening, buf, sizeof buf);
    EXPECT(!strcmp(buf, "Tue, Dec 8"));
    fmt_clock(evening - 18 * 3600 - 47 * 60, buf, sizeof buf); /* 12:00 AM */
    EXPECT(!strcmp(buf, "12:00 AM"));

    /* Dec 8 reference times (NOAA solar calculator, rounded): within 5 minutes. */
    static const struct { const char *name; double lat, lon; int rise, set; } places[] = {
        { "Ellicott City", 39.2673, -76.7983, 7 * 60 + 13, 16 * 60 + 44 },
        { "Parrish", 27.5873, -82.4243, 7 * 60 + 9, 17 * 60 + 35 },
    };
    for (size_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        sun_times_t s = sun_times_for_day(places[i].lat, places[i].lon, evening);
        EXPECT(s.ok);
        int rise = minute_of_day(s.sunrise), set = minute_of_day(s.sunset);
        printf("%s: sunrise %d:%02d, sunset %d:%02d\n", places[i].name, rise / 60, rise % 60, set / 60, set % 60);
        EXPECT(abs(rise - places[i].rise) <= 5);
        EXPECT(abs(set - places[i].set) <= 5);
        EXPECT(s.first_light < s.sunrise && s.sunset < s.last_light);
    }

    if (s_fail) fprintf(stderr, "%d failed\n", s_fail);
    else printf("all passed\n");
    return s_fail ? 1 : 0;
}
