#pragma once
/* Everything a team screen shows, as text. Times use the process time zone. */
#include <stdbool.h>
#include <time.h>
#include "sched.h"

#define SCHED_ROWS 4
#define SCHED_STALE_S (12 * 3600)   /* no successful update in this long: say so */

typedef struct {
    char date[16];       /* "Today", "Tomorrow", "Sun, Dec 27" */
    char time[16];       /* "1:00 PM", "TBD", "Now", "Final" */
    char vs[4];          /* "vs" / "at" */
    char opp[32];
    char right[40];      /* TV, "Spring", round, or "L 0-2" on a final */
    bool accent;         /* right side in the team accent (playoff round) */
} sched_row_t;

typedef struct {
    bool have;           /* fetched at least once */
    char record[24];     /* "4-9" or "Offseason" */
    char sub[64];        /* "Last: L 32-33 vs Buccaneers" */
    bool stale;          /* no good fetch in SCHED_STALE_S: banner says since when */
    char banner[64];     /* "Schedule not updated since Sun, Dec 13" */
    int n_rows;
    sched_row_t rows[SCHED_ROWS];
    bool rows_past;      /* rows[0] is the last game (nothing upcoming) */
    char empty[64];      /* nothing upcoming: "No more games on the schedule yet." */
    char empty_note[128];
    bool note;           /* Opening Day bar */
    char note_big[40];   /* "Opening Day in 100 days" */
    char note_mid[80];     /* "Thu, Mar 25, 4:10 PM at Rays" */
    char note_small[80]; /* "Spring home: Ed Smith Stadium" */
} sched_view_t;

/* s may be NULL (never fetched). updated: time of the last good fetch (0 never). */
void sched_view_build(const sched_t *s, time_t updated, time_t now, sched_view_t *out);
