#include "moon.h"
#include <math.h>
#include <stdbool.h>

#define SYNODIC 29.530588861
#define DEG (M_PI / 180.0)

static const char *const k_names[MOON_PHASES] = {
    "New moon", "Waxing crescent", "First quarter", "Waxing gibbous",
    "Full moon", "Waning gibbous", "Last quarter", "Waning crescent",
};

/* New (frac 0) or full (frac 0.5) moon number k, Meeus ch. 49 with the main
 * periodic terms: within a few minutes. Returns Unix time. */
static double phase_time(double k)
{
    double T = k / 1236.85;
    double jde = 2451550.09766 + SYNODIC * k + 0.00015437 * T * T;
    double E = 1 - 0.002516 * T;
    double M = (2.5534 + 29.10535670 * k) * DEG;
    double Mp = (201.5643 + 385.81693528 * k) * DEG;
    double F = (160.7108 + 390.67050284 * k) * DEG;
    bool full = fmod(fabs(k), 1.0) > 0.25;
    if (full)
        jde += -0.40614 * sin(Mp) + 0.17302 * E * sin(M) + 0.01614 * sin(2 * Mp) + 0.01043 * sin(2 * F)
               + 0.00734 * E * sin(Mp - M) - 0.00515 * E * sin(Mp + M) + 0.00209 * E * E * sin(2 * M);
    else
        jde += -0.40720 * sin(Mp) + 0.17241 * E * sin(M) + 0.01608 * sin(2 * Mp) + 0.01039 * sin(2 * F)
               + 0.00739 * E * sin(Mp - M) - 0.00514 * E * sin(Mp + M) + 0.00208 * E * E * sin(2 * M);
    return (jde - 2440587.5) * 86400.0;
}

/* First new (frac 0) or full (frac 0.5) moon after t, and the one before it. */
static void around(double t, double frac, double *before, double *after)
{
    double jd = t / 86400.0 + 2440587.5;
    double k = floor((jd - 2451550.09766) / SYNODIC) - 1 + frac;
    double prev = phase_time(k);
    for (int i = 0; i < 4; i++) {
        double next = phase_time(k + 1);
        if (next > t && prev <= t) break;
        prev = next;
        k += 1;
    }
    *before = prev;
    *after = phase_time(k + 1);
}

moon_t moon_at(time_t t)
{
    moon_t m;
    double new_b, new_a, full_b, full_a;
    around((double)t, 0.0, &new_b, &new_a);
    around((double)t, 0.5, &full_b, &full_a);
    m.next_new = (time_t)new_a;
    m.next_full = (time_t)full_a;
    m.age_days = ((double)t - new_b) / 86400.0;
    m.illum_pct = (int)lround((1.0 - cos(2.0 * M_PI * m.age_days / SYNODIC)) / 2.0 * 100.0);

    /* Within a day of new or full (true times) or a quarter (mean): that phase;
     * otherwise the one between. */
    double day = 86400.0, ts = (double)t;
    int idx;
    if (ts - new_b <= day || new_a - ts <= day) idx = MOON_NEW;
    else if (ts - full_b <= day || full_a - ts <= day) idx = MOON_FULL;
    else {
        double q = SYNODIC / 4.0;
        int nq = (int)floor(m.age_days / q + 0.5);
        if (nq == 1 && fabs(m.age_days - q) <= 1.0) idx = MOON_FIRST_QUARTER;
        else if (nq == 3 && fabs(m.age_days - 3 * q) <= 1.0) idx = MOON_LAST_QUARTER;
        else idx = full_a < new_a ? (m.age_days < q ? MOON_WAXING_CRESCENT : MOON_WAXING_GIBBOUS)
                                  : (m.age_days > 3 * q ? MOON_WANING_CRESCENT : MOON_WANING_GIBBOUS);
    }
    m.phase = (moon_phase_t)idx;
    m.name = k_names[idx];
    return m;
}
