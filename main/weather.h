#pragma once
/* Background NWS fetching for the weather places in settings: latest observation every
 * 10 minutes, forecast every 30, sooner after a failure. Runs in its own task so slow
 * requests never hold up the screen or a swipe. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "settings.h"
#include "wx.h"

void weather_start(const settings_t *cfg);

/* While paused (phone setup) nothing is fetched. */
void weather_set_paused(bool paused);

/* Copies the latest data for a place. Returns false for a field never fetched;
 * obs/fc may be NULL. */
bool weather_get(int place, wx_obs_t *obs, wx_forecast_t *fc, bool *have_obs, bool *have_fc);

/* Which station the observation came from: 0 the place's station, 1 its fallback. */
int weather_obs_source(int place);

/* One line for the setup screen: "KSRQ 12m", "KTPA 8m (KSRQ no temp)", "KSRQ none". */
void weather_obs_info(int place, char *out, size_t len);

/* Bumped on every new result, so the screen knows to redraw. */
uint32_t weather_seq(void);

/* At least one forecast arrived this boot: an update has proven it can get weather. */
bool weather_any_forecast(void);

typedef struct {
    uint32_t ok, failed;
    time_t last_ok;
} weather_stats_t;
weather_stats_t weather_stats(void);
