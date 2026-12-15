#include "fmt.h"
#include <stdio.h>

void fmt_clock(time_t t, char *buf, int len)
{
    struct tm tm;
    localtime_r(&t, &tm);
    int h = tm.tm_hour % 12;
    snprintf(buf, len, "%d:%02d %s", h ? h : 12, tm.tm_min, tm.tm_hour < 12 ? "AM" : "PM");
}

void fmt_date(time_t t, char *buf, int len)
{
    static const char *wd[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char *mo[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(buf, len, "%s, %s %d", wd[tm.tm_wday], mo[tm.tm_mon], tm.tm_mday);
}
