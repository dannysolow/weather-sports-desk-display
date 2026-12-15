#include "sched.h"
#include "wx.h" /* wx_parse_time */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

/* ------------------------------------------------------------------ store */

void sched_clear(sched_t *s) { memset(s, 0, sizeof *s); }

static bool is_upcoming(const sched_game_t *g) { return !g->final; }

void sched_add(sched_t *s, const sched_game_t *g)
{
    if (g->final) {
        if (!s->have_last || g->when >= s->last.when) {
            s->last = *g;
            s->have_last = true;
        }
        /* A game that was upcoming in an earlier feed is over now. */
        for (int i = 0; i < s->n; i++) {
            if (g->id[0] && !strcmp(s->next[i].id, g->id)) {
                memmove(&s->next[i], &s->next[i + 1], (size_t)(s->n - i - 1) * sizeof *g);
                s->n--;
                break;
            }
        }
        return;
    }
    if (!is_upcoming(g)) return;
    if (g->phase == SCHED_REGULAR && (!s->have_opener || g->when < s->opener.when)) {
        s->opener = *g;
        s->have_opener = true;
    }
    for (int i = 0; i < s->n; i++) {
        if (g->id[0] && !strcmp(s->next[i].id, g->id)) {
            memmove(&s->next[i], &s->next[i + 1], (size_t)(s->n - i - 1) * sizeof *g);
            s->n--;
            break;
        }
    }
    int at = s->n;
    while (at > 0 && s->next[at - 1].when > g->when) at--;
    if (at >= SCHED_MAX) return;
    int keep = s->n < SCHED_MAX ? s->n : SCHED_MAX - 1;
    memmove(&s->next[at + 1], &s->next[at], (size_t)(keep - at) * sizeof *g);
    s->next[at] = *g;
    if (s->n < SCHED_MAX) s->n++;
}

/* ------------------------------------------------------------------ helpers */

static const char *str(const cJSON *o, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(v) ? v->valuestring : NULL;
}

static void copy(char *dst, size_t len, const char *src)
{
    snprintf(dst, len, "%s", src ? src : "");
}

static int num(const cJSON *v)
{
    if (cJSON_IsNumber(v)) return (int)(v->valuedouble + 0.5);
    if (cJSON_IsString(v)) return atoi(v->valuestring);
    if (cJSON_IsObject(v)) return num(cJSON_GetObjectItemCaseSensitive(v, "value"));
    return -1;
}

void sched_nickname(const char *full, char *out, size_t len)
{
    if (!full) full = "";
    const char *last = strrchr(full, ' ');
    if (!last) {
        snprintf(out, len, "%s", full);
        return;
    }
    /* Two-word nicknames: Red Sox, White Sox, Blue Jays. */
    if (!strcmp(last, " Sox") || !strcmp(last, " Jays")) {
        const char *p = last;
        while (p > full && p[-1] != ' ') p--;
        if (p > full) last = p - 1;
    }
    snprintf(out, len, "%s", last + 1);
}

/* "Western Conference Playoffs - Final" -> "Western Conf. Final" */
static void short_round(const char *in, char *out, size_t len)
{
    char tmp[96];
    snprintf(tmp, sizeof tmp, "%s", in ? in : "");
    char *p;
    while ((p = strstr(tmp, " Playoffs - ")) != NULL) memmove(p + 1, p + 12, strlen(p + 12) + 1);
    while ((p = strstr(tmp, "Conference")) != NULL) {
        memcpy(p, "Conf.", 5);
        memmove(p + 5, p + 10, strlen(p + 10) + 1);
    }
    if (!len) return;
    size_t n = strlen(tmp);
    if (n >= len) n = len - 1; /* cut, like snprintf, without a truncation warning */
    memcpy(out, tmp, n);
    out[n] = 0;
}

/* --------------------------------------------------------------- ESPN event */

static sched_phase_t espn_phase(const cJSON *st)
{
    const char *name = str(st, "name");
    int type = num(cJSON_GetObjectItemCaseSensitive(st, "type"));
    if (name && strstr(name, "Regular")) return SCHED_REGULAR;
    if (name && (strstr(name, "Pre") || strstr(name, "Spring"))) return SCHED_PRE;
    if (type == 3 || (name && (strstr(name, "Playoff") || strstr(name, "Postseason") || strstr(name, "Final")
                               || strstr(name, "Cup"))))
        return SCHED_POST;
    if (type == 1) return SCHED_PRE;
    return SCHED_REGULAR;
}

static const cJSON *espn_status_type(const cJSON *ev, const cJSON *comp)
{
    const cJSON *st = cJSON_GetObjectItemCaseSensitive(comp, "status");
    if (!st) st = cJSON_GetObjectItemCaseSensitive(ev, "status");
    return cJSON_GetObjectItemCaseSensitive(st, "type");
}

static bool espn_event(const cJSON *ev, const char *team_id, bool short_names, sched_game_t *g)
{
    memset(g, 0, sizeof *g);
    const cJSON *comps = cJSON_GetObjectItemCaseSensitive(ev, "competitions");
    const cJSON *comp = cJSON_GetArrayItem(comps, 0);
    const char *date = str(comp, "date");
    if (!date) date = str(ev, "date");
    g->when = wx_parse_time(date);
    if (!comp || !g->when) return false;
    copy(g->id, sizeof g->id, str(ev, "id"));
    const cJSON *tv = cJSON_GetObjectItemCaseSensitive(comp, "timeValid");
    if (!tv) tv = cJSON_GetObjectItemCaseSensitive(ev, "timeValid");
    g->tbd = cJSON_IsFalse(tv);

    const cJSON *stype = espn_status_type(ev, comp);
    const char *state = str(stype, "state");
    const char *sname = str(stype, "name");
    bool completed = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(stype, "completed"));
    if (sname && (strstr(sname, "POSTPONED") || strstr(sname, "CANCELED") || strstr(sname, "CANCELLED")))
        return false;
    if (completed || (state && !strcmp(state, "post"))) {
        if (!completed) return false;
        g->final = true;
    }

    const cJSON *season = cJSON_GetObjectItemCaseSensitive(ev, "seasonType");
    g->phase = espn_phase(season);
    if (g->phase == SCHED_POST) {
        const cJSON *note = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(comp, "notes"), 0);
        const char *h = str(note, "headline");
        if (h && strstr(h, "Flex")) h = NULL;
        short_round(h ? h : str(season, "name"), g->round, sizeof g->round);
    }

    bool found = false;
    const cJSON *c;
    cJSON_ArrayForEach(c, cJSON_GetObjectItemCaseSensitive(comp, "competitors")) {
        const cJSON *team = cJSON_GetObjectItemCaseSensitive(c, "team");
        const char *id = str(c, "id");
        if (!id) id = str(team, "id");
        bool us = id && team_id && !strcmp(id, team_id);
        int score = num(cJSON_GetObjectItemCaseSensitive(c, "score"));
        if (us) {
            found = true;
            const char *ha = str(c, "homeAway");
            g->home = ha && !strcmp(ha, "home");
            g->us = score;
        } else {
            const char *n = short_names ? str(team, "shortDisplayName") : NULL;
            if (!n) n = str(team, "displayName");
            copy(g->opp, sizeof g->opp, n);
            g->them = score;
        }
    }
    if (!found) return false;
    if (g->final && (g->us < 0 || g->them < 0)) return false;

    const cJSON *b = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(comp, "broadcasts"), 0);
    const char *tvn = str(cJSON_GetObjectItemCaseSensitive(b, "media"), "shortName");
    if (!tvn) { /* scoreboard style: "broadcasts": [{"names": ["CBS"]}] */
        const cJSON *names = cJSON_GetObjectItemCaseSensitive(b, "names");
        const cJSON *n0 = cJSON_GetArrayItem(names, 0);
        tvn = cJSON_IsString(n0) ? n0->valuestring : NULL;
    }
    copy(g->tv, sizeof g->tv, tvn);
    copy(g->venue, sizeof g->venue, str(cJSON_GetObjectItemCaseSensitive(comp, "venue"), "fullName"));
    return true;
}

/* ------------------------------------------------- top-level array scanner */

/* Index just past the value starting at s[i] (object, array, string or scalar). */
static size_t skip_value(const char *s, size_t len, size_t i)
{
    if (i >= len) return len;
    if (s[i] == '"') {
        for (i++; i < len; i++) {
            if (s[i] == '\\') i++;
            else if (s[i] == '"') return i + 1;
        }
        return len;
    }
    if (s[i] == '{' || s[i] == '[') {
        int depth = 0;
        for (; i < len; i++) {
            char ch = s[i];
            if (ch == '"') {
                i = skip_value(s, len, i) - 1;
            } else if (ch == '{' || ch == '[') {
                depth++;
            } else if (ch == '}' || ch == ']') {
                if (--depth == 0) return i + 1;
            }
        }
        return len;
    }
    while (i < len && s[i] != ',' && s[i] != '}' && s[i] != ']') i++;
    return i;
}

static size_t skip_ws(const char *s, size_t len, size_t i)
{
    while (i < len && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++;
    return i;
}

/* Finds the value of a top-level key. Returns its start, or len. */
static size_t find_top_key(const char *s, size_t len, const char *key, size_t *end)
{
    size_t klen = strlen(key);
    size_t i = skip_ws(s, len, 0);
    if (i >= len || s[i] != '{') return len;
    i++;
    for (;;) {
        i = skip_ws(s, len, i);
        if (i >= len || s[i] != '"') return len;
        size_t kend = skip_value(s, len, i);
        bool match = kend - i == klen + 2 && !memcmp(s + i + 1, key, klen);
        i = skip_ws(s, len, kend);
        if (i >= len || s[i] != ':') return len;
        i = skip_ws(s, len, i + 1);
        size_t vend = skip_value(s, len, i);
        if (match) {
            *end = vend;
            return i;
        }
        i = skip_ws(s, len, vend);
        if (i >= len || s[i] != ',') return len;
        i++;
    }
}

/* Parses each object of a top-level array one at a time. */
typedef void (*each_fn)(const cJSON *item, void *ctx);
static bool each_in_top_array(const char *s, size_t len, const char *key, each_fn fn, void *ctx)
{
    size_t end, i = find_top_key(s, len, key, &end);
    if (i >= len || s[i] != '[') return false;
    i++;
    for (;;) {
        i = skip_ws(s, end, i);
        if (i >= end || s[i] == ']') return true;
        size_t vend = skip_value(s, end, i);
        if (s[i] == '{') {
            cJSON *item = cJSON_ParseWithLength(s + i, vend - i);
            if (item) {
                fn(item, ctx);
                cJSON_Delete(item);
            }
        }
        i = skip_ws(s, end, vend);
        if (i < end && s[i] == ',') i++;
    }
}

/* Small top-level object (e.g. "team"), parsed on its own. */
static cJSON *parse_top_object(const char *s, size_t len, const char *key)
{
    size_t end, i = find_top_key(s, len, key, &end);
    if (i >= len || s[i] != '{') return NULL;
    return cJSON_ParseWithLength(s + i, end - i);
}

/* ------------------------------------------------------------- ESPN feeds */

typedef struct {
    const char *team_id;
    bool short_names;
    sched_t *s;
    int added;
} espn_ctx_t;

static void espn_each(const cJSON *ev, void *arg)
{
    espn_ctx_t *c = arg;
    sched_game_t g;
    if (espn_event(ev, c->team_id, c->short_names, &g)) {
        sched_add(c->s, &g);
        c->added++;
    }
}

bool sched_parse_espn_schedule(const char *json, size_t len, bool short_names, sched_t *s)
{
    if (!json) return false;
    cJSON *team = parse_top_object(json, len, "team");
    const char *id = str(team, "id");
    if (!id) {
        cJSON_Delete(team);
        return false;
    }
    char team_id[16];
    copy(team_id, sizeof team_id, id);
    const char *rec = str(team, "recordSummary");
    if (rec && rec[0]) copy(s->record, sizeof s->record, rec);
    const char *standing = str(team, "standingSummary");
    if (standing && standing[0]) copy(s->standing, sizeof s->standing, standing);
    cJSON_Delete(team);

    espn_ctx_t c = { team_id, short_names, s, 0 };
    return each_in_top_array(json, len, "events", espn_each, &c);
}

bool sched_parse_espn_team(const char *json, size_t len, bool short_names, sched_t *s)
{
    if (!json) return false;
    cJSON *root = cJSON_ParseWithLength(json, len);
    const cJSON *team = cJSON_GetObjectItemCaseSensitive(root, "team");
    const char *id = str(team, "id");
    if (!id) {
        cJSON_Delete(root);
        return false;
    }
    if (!s->record[0]) {
        const cJSON *items = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(team, "record"), "items");
        copy(s->record, sizeof s->record, str(cJSON_GetArrayItem(items, 0), "summary"));
    }
    if (!s->standing[0]) copy(s->standing, sizeof s->standing, str(team, "standingSummary"));
    espn_ctx_t c = { id, short_names, s, 0 };
    const cJSON *ev;
    cJSON_ArrayForEach(ev, cJSON_GetObjectItemCaseSensitive(team, "nextEvent")) espn_each(ev, &c);
    cJSON_Delete(root);
    return true;
}

/* -------------------------------------------------------------------- MLB */

static sched_phase_t mlb_phase(const char *t)
{
    if (!t) return SCHED_REGULAR;
    if (!strcmp(t, "S") || !strcmp(t, "E")) return SCHED_PRE;
    if (!strcmp(t, "R")) return SCHED_REGULAR;
    return SCHED_POST; /* F wild card, D division, L league, W World Series */
}

static const char *mlb_round(const char *t)
{
    if (!t) return "";
    if (!strcmp(t, "F")) return "Wild Card";
    if (!strcmp(t, "D")) return "Division Series";
    if (!strcmp(t, "L")) return "ALCS";
    if (!strcmp(t, "W")) return "World Series";
    return "";
}

typedef struct {
    int team_id;
    sched_t *s;
    time_t rec_when;
} mlb_ctx_t;

static void mlb_game(const cJSON *gm, mlb_ctx_t *c)
{
    sched_game_t g;
    memset(&g, 0, sizeof g);
    g.when = wx_parse_time(str(gm, "gameDate"));
    if (!g.when) return;
    const cJSON *pk = cJSON_GetObjectItemCaseSensitive(gm, "gamePk");
    if (cJSON_IsNumber(pk)) snprintf(g.id, sizeof g.id, "%d", pk->valueint);
    const char *type = str(gm, "gameType");
    g.phase = mlb_phase(type);
    if (g.phase == SCHED_POST) copy(g.round, sizeof g.round, mlb_round(type));

    const cJSON *st = cJSON_GetObjectItemCaseSensitive(gm, "status");
    const char *abs = str(st, "abstractGameState");
    const char *det = str(st, "detailedState");
    g.tbd = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(st, "startTimeTBD"));
    if (det && (strstr(det, "Postponed") || strstr(det, "Cancelled") || strstr(det, "Suspended"))) return;
    g.final = abs && !strcmp(abs, "Final");

    const cJSON *teams = cJSON_GetObjectItemCaseSensitive(gm, "teams");
    const cJSON *home = cJSON_GetObjectItemCaseSensitive(teams, "home");
    const cJSON *away = cJSON_GetObjectItemCaseSensitive(teams, "away");
    int hid = num(cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(home, "team"), "id"));
    const cJSON *us, *them;
    if (hid == c->team_id) {
        g.home = true;
        us = home;
        them = away;
    } else {
        us = away;
        them = home;
    }
    if (num(cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(us, "team"), "id")) != c->team_id) return;
    sched_nickname(str(cJSON_GetObjectItemCaseSensitive(them, "team"), "name"), g.opp, sizeof g.opp);
    if (g.final) {
        g.us = num(cJSON_GetObjectItemCaseSensitive(us, "score"));
        g.them = num(cJSON_GetObjectItemCaseSensitive(them, "score"));
        if (g.us < 0 || g.them < 0) return;
        const cJSON *lr = cJSON_GetObjectItemCaseSensitive(us, "leagueRecord");
        if (g.phase != SCHED_PRE && lr && g.when >= c->rec_when) {
            c->rec_when = g.when;
            snprintf(c->s->record, sizeof c->s->record, "%d-%d",
                     num(cJSON_GetObjectItemCaseSensitive(lr, "wins")),
                     num(cJSON_GetObjectItemCaseSensitive(lr, "losses")));
        }
    }
    copy(g.venue, sizeof g.venue, str(cJSON_GetObjectItemCaseSensitive(gm, "venue"), "name"));
    sched_add(c->s, &g);
}

static void mlb_each_date(const cJSON *d, void *arg)
{
    const cJSON *gm;
    cJSON_ArrayForEach(gm, cJSON_GetObjectItemCaseSensitive(d, "games")) mlb_game(gm, arg);
}

bool sched_parse_mlb(const char *json, size_t len, int team_id, sched_t *s)
{
    if (!json) return false;
    mlb_ctx_t c = { team_id, s, 0 };
    return each_in_top_array(json, len, "dates", mlb_each_date, &c);
}
