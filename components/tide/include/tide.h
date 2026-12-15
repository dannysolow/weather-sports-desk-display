#pragma once
/* NOAA CO-OPS tide predictions (high/low only) and the water level between them. */
#include <stdbool.h>
#include <stddef.h>
#include <time.h>

#define TIDE_MAX 24

typedef struct {
    time_t t;
    float ft;      /* above MLLW */
    bool high;
} tide_event_t;

typedef struct {
    int n;
    tide_event_t e[TIDE_MAX];  /* in time order */
} tide_t;

/* datagetter?product=predictions&interval=hilo&time_zone=gmt&format=json */
bool tide_parse_noaa(const char *json, size_t len, tide_t *out);

/* Water level at t, by cosine interpolation between the extremes around it. false
 * outside the predictions. */
bool tide_level(const tide_t *td, time_t t, float *ft);
