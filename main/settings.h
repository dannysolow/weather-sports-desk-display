#pragma once
/* User settings, kept in NVS (namespace "cfg"). Defaults are for the gift:
 * Ellicott City, MD (21042) and Parrish, FL, Eastern time. */
#include <stdbool.h>

#define SETTINGS_PLACES 2

typedef struct {
    char label[24];     /* "Ellicott City" */
    double lat, lon;    /* for the NWS forecast grid and sunrise/sunset */
} place_t;

typedef struct {
    char wifi_ssid[33];
    char wifi_pass[65];
    place_t place[SETTINGS_PLACES];
    char tz[48];        /* POSIX TZ string */
    char tz_label[16];  /* shown after the date */
} settings_t;

void settings_load(settings_t *s);        /* defaults for anything not stored */
bool settings_save(const settings_t *s);  /* writes changed keys only */
bool settings_has_wifi(const settings_t *s);
