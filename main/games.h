#pragma once
/* Background schedule fetching for the three teams: every 3 hours, sooner after a
 * failure. ESPN (Ravens, St. Louis CITY SC) and MLB StatsAPI (Orioles). */
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include "sched.h"

#define GAMES_TEAMS 3   /* indexes follow ui_team_t */

void games_start(void);
void games_set_paused(bool paused);

/* Copies the latest schedule for a team. Returns false if never fetched.
 * updated: wall-clock time of the last good fetch. */
bool games_get(int team, sched_t *out, time_t *updated);

/* Bumped on every new result, so the screen knows to redraw. */
uint32_t games_seq(void);

typedef struct {
    uint32_t ok, failed;
} games_stats_t;
games_stats_t games_stats(void);
