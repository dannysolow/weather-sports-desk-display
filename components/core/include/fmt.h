#pragma once
/* Shared text formatting for every screen. Uses the process time zone (TZ). */
#include <time.h>

/* "6:47 PM" */
void fmt_clock(time_t t, char *buf, int len);
/* "Tue, Dec 8" */
void fmt_date(time_t t, char *buf, int len);
