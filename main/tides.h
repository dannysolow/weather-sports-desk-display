#pragma once
/* Background NOAA tide predictions for the Manatee River (Redfish Point, 8726278):
 * four days of highs and lows from yesterday, every 6 hours, sooner after a failure. */
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include "tide.h"

void tides_start(void);
void tides_set_paused(bool paused);
bool tides_get(tide_t *out);       /* false if never fetched */
uint32_t tides_seq(void);
