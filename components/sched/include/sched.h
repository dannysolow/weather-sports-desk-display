#pragma once
/* Team schedules: parsing ESPN (NFL, MLS) and MLB StatsAPI responses into the few
 * games the screen needs. Parsers keep only the last finished game, the next
 * SCHED_MAX upcoming games and the season opener, so a 600 KB feed never becomes a
 * 600 KB tree in memory. */
#include <stdbool.h>
#include <stddef.h>
#include <time.h>

#define SCHED_MAX 8

typedef enum { SCHED_PRE, SCHED_REGULAR, SCHED_POST } sched_phase_t; /* spring/preseason, season, playoffs */

typedef struct {
    char id[16];
    time_t when;
    bool tbd;            /* date known, start time not set yet */
    bool home;
    bool final;
    int us, them;        /* final only */
    sched_phase_t phase;
    char opp[32];        /* "Browns", "Vancouver Whitecaps", "Red Sox" */
    char tv[24];         /* "CBS", "Prime Video", "" */
    char venue[48];
    char round[40];      /* playoffs: "Western Conf. Final" */
} sched_game_t;

typedef struct {
    char record[24];     /* "4-9", "" when unknown */
    char standing[40];   /* "4th in AFC North" */
    bool have_last;
    sched_game_t last;   /* most recent finished game */
    int n;
    sched_game_t next[SCHED_MAX]; /* upcoming (or in progress), soonest first */
    bool have_opener;
    sched_game_t opener; /* first upcoming regular-season game (Opening Day) */
} sched_t;

void sched_clear(sched_t *s);

/* Adds one game: keeps it if it is the latest final, one of the next SCHED_MAX, or
 * the opener. Games already present (same id) are replaced. */
void sched_add(sched_t *s, const sched_game_t *g);

/* ESPN site API team schedule: .../teams/{id}/schedule. Our team is the response's
 * team.id. short_names: "Browns" (NFL) rather than "Cleveland Browns". Adds to s. */
bool sched_parse_espn_schedule(const char *json, size_t len, bool short_names, sched_t *s);

/* ESPN site API team: .../teams/{id}. Adds team.nextEvent (the team schedule feed
 * leaves out playoff games) and fills record/standing when the schedule had none. */
bool sched_parse_espn_team(const char *json, size_t len, bool short_names, sched_t *s);

/* MLB StatsAPI /api/v1/schedule?teamId=... . Adds to s; record from the latest
 * finished regular-season game. */
bool sched_parse_mlb(const char *json, size_t len, int team_id, sched_t *s);

/* "Atlanta Braves" -> "Braves", "Boston Red Sox" -> "Red Sox". */
void sched_nickname(const char *full, char *out, size_t len);
