#include "sched_view.h"
#include "fmt.h"

#include <stdio.h>
#include <string.h>

#define LIVE_FOR_S   (5 * 3600)        /* an unfinished game this old is dropped */
#define LAST_FOR_S   (45L * 86400)     /* "Last:" line only for a recent game */

static long day_number(time_t t)
{
    struct tm tm;
    localtime_r(&t, &tm);
    /* Days since 1970 by local calendar date. */
    int y = tm.tm_year + 1900, m = tm.tm_mon + 1, d = tm.tm_mday;
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}

static void day_label(time_t when, time_t now, char *out, size_t len)
{
    long diff = day_number(when) - day_number(now);
    if (diff == 0) snprintf(out, len, "Today");
    else if (diff == 1) snprintf(out, len, "Tomorrow");
    else fmt_date(when, out, (int)len);
}

static const char *result_letter(const sched_game_t *g)
{
    return g->us > g->them ? "W" : g->us < g->them ? "L" : "D";
}

/* "L 32-33" (our score first) */
static void result(const sched_game_t *g, char *out, size_t len)
{
    snprintf(out, len, "%s %d-%d", result_letter(g), g->us, g->them);
}

static void row_for(const sched_game_t *g, time_t now, bool past, sched_row_t *r)
{
    memset(r, 0, sizeof *r);
    day_label(g->when, now, r->date, sizeof r->date);
    if (past) snprintf(r->time, sizeof r->time, "Final");
    else if (now >= g->when) snprintf(r->time, sizeof r->time, "Now");
    else if (g->tbd) snprintf(r->time, sizeof r->time, "TBD");
    else fmt_clock(g->when, r->time, sizeof r->time);
    snprintf(r->vs, sizeof r->vs, "%s", g->home ? "vs" : "at");
    snprintf(r->opp, sizeof r->opp, "%s", g->opp);
    if (past) {
        result(g, r->right, sizeof r->right);
        r->accent = g->phase == SCHED_POST;
    } else if (g->phase == SCHED_POST && g->round[0]) {
        snprintf(r->right, sizeof r->right, "%s", g->round);
        r->accent = true;
    } else if (g->tv[0]) {
        snprintf(r->right, sizeof r->right, "%s", g->tv);
    } else if (g->phase == SCHED_PRE) {
        snprintf(r->right, sizeof r->right, "Spring");
    }
}

void sched_view_build(const sched_t *s, time_t updated, time_t now, sched_view_t *v)
{
    memset(v, 0, sizeof *v);
    if (!s) return;
    v->have = true;

    /* Upcoming games, without ones long started that the feed hasn't closed yet. */
    const sched_game_t *up[SCHED_MAX];
    int n = 0;
    for (int i = 0; i < s->n; i++)
        if (s->next[i].when > now - LIVE_FOR_S) up[n++] = &s->next[i];

    const sched_game_t *first = n ? up[0] : NULL;
    bool preseason = first && first->phase == SCHED_PRE;
    bool recent_last = s->have_last && now - s->last.when < LAST_FOR_S;

    /* Header: record and one line under it. */
    if (recent_last || (first && !preseason && s->record[0]))
        snprintf(v->record, sizeof v->record, "%s", s->record[0] ? s->record : n ? "" : "Season over");
    else
        snprintf(v->record, sizeof v->record, "Offseason");

    if (recent_last) {
        char r[16];
        result(&s->last, r, sizeof r);
        if (s->last.phase == SCHED_POST && s->last.round[0] && !n)
            snprintf(v->sub, sizeof v->sub, "%s: %s", s->last.round, r);
        else
            snprintf(v->sub, sizeof v->sub, "Last: %s %s %s", r, s->last.home ? "vs" : "at", s->last.opp);
    } else if (preseason) {
        char d[16];
        fmt_date(first->when, d, sizeof d);
        const char *comma = strchr(d, ',');
        snprintf(v->sub, sizeof v->sub, "Spring training starts %s", comma ? comma + 2 : d);
    } else if (s->standing[0]) {
        snprintf(v->sub, sizeof v->sub, "%s", s->standing);
    }

    if (updated && now - updated > SCHED_STALE_S) {
        char d[16];
        fmt_date(updated, d, sizeof d);
        snprintf(v->banner, sizeof v->banner, "Schedule not updated since %s", d);
        v->stale = true;
    }

    /* Opening Day bar while only spring games are next. */
    int max_rows = SCHED_ROWS;
    if (preseason && s->have_opener && s->opener.when > now) {
        long days = day_number(s->opener.when) - day_number(now);
        v->note = true;
        max_rows = SCHED_ROWS - 1;
        if (days > 1) snprintf(v->note_big, sizeof v->note_big, "Opening Day in %ld days", days);
        else snprintf(v->note_big, sizeof v->note_big, "Opening Day %s", days == 1 ? "tomorrow" : "today");
        char d[16], t[12];
        fmt_date(s->opener.when, d, sizeof d);
        if (s->opener.tbd) snprintf(t, sizeof t, "TBD");
        else fmt_clock(s->opener.when, t, sizeof t);
        snprintf(v->note_mid, sizeof v->note_mid, "%s, %s %s %s", d, t, s->opener.home ? "vs" : "at", s->opener.opp);
        for (int i = 0; i < n; i++) {
            if (up[i]->home && up[i]->venue[0]) {
                snprintf(v->note_small, sizeof v->note_small, "Spring home: %s", up[i]->venue);
                break;
            }
        }
    }

    for (int i = 0; i < n && v->n_rows < max_rows; i++) row_for(up[i], now, false, &v->rows[v->n_rows++]);

    if (!n) {
        if (s->have_last) {
            row_for(&s->last, now, true, &v->rows[0]);
            v->n_rows = 1;
            v->rows_past = true;
        }
        snprintf(v->empty, sizeof v->empty, "No more games on the schedule yet.");
        snprintf(v->empty_note, sizeof v->empty_note,
                 "Next season\xE2\x80\x99s games show here once the league publishes the schedule.");
    }
}
