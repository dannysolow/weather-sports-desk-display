/* Unit tests for components/sched: ESPN and MLB schedule parsing, team screen view.
 * test_sched <fixture dir> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sched.h"
#include "sched_view.h"
#include "wx.h"

static int s_fail;
#define EXPECT(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)
#define EXPECT_STR(a, b) do { if (strcmp((a), (b))) { fprintf(stderr, "%s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, (a), (b)); s_fail++; } } while (0)

static char *load(const char *dir, const char *name, size_t *len)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    *len = fread(b, 1, (size_t)n, f);
    b[*len] = 0;
    fclose(f);
    return b;
}

static sched_t s;
static sched_view_t v;

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "fixtures";
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();
    time_t now = wx_parse_time("2026-12-15T16:00:00Z"); /* Tue Dec 15, 11:00 AM */
    size_t len;
    char *j;

    /* nicknames */
    char nick[32];
    sched_nickname("Atlanta Braves", nick, sizeof nick); EXPECT_STR(nick, "Braves");
    sched_nickname("Boston Red Sox", nick, sizeof nick); EXPECT_STR(nick, "Red Sox");
    sched_nickname("Toronto Blue Jays", nick, sizeof nick); EXPECT_STR(nick, "Blue Jays");
    sched_nickname("Athletics", nick, sizeof nick); EXPECT_STR(nick, "Athletics");

    /* ---- Ravens: regular season, last game, flex TBD ---- */
    sched_clear(&s);
    j = load(dir, "espn_nfl_bal_schedule.json", &len);
    EXPECT(sched_parse_espn_schedule(j, len, true, &s));
    free(j);
    EXPECT_STR(s.record, "4-9");
    EXPECT_STR(s.standing, "4th in AFC North");
    EXPECT(s.have_last);
    EXPECT_STR(s.last.opp, "Buccaneers");
    EXPECT(s.last.us == 32 && s.last.them == 33 && s.last.home);
    EXPECT(s.n == 4);
    EXPECT_STR(s.next[0].opp, "Jaguars");
    EXPECT(!s.next[0].home);
    EXPECT_STR(s.next[0].tv, "CBS");
    EXPECT_STR(s.next[2].tv, "Prime Video");
    EXPECT(s.next[3].tbd);
    EXPECT(s.have_opener);

    sched_view_build(&s, now, now, &v);
    EXPECT(v.have);
    EXPECT_STR(v.record, "4-9");
    EXPECT_STR(v.sub, "Last: L 32-33 vs Buccaneers");
    EXPECT(v.n_rows == 4 && !v.note && !v.rows_past);
    EXPECT_STR(v.rows[0].date, "Sun, Dec 20");
    EXPECT_STR(v.rows[0].time, "1:00 PM");
    EXPECT_STR(v.rows[0].vs, "at");
    EXPECT_STR(v.rows[0].opp, "Jaguars");
    EXPECT_STR(v.rows[0].right, "CBS");
    EXPECT_STR(v.rows[1].vs, "vs");
    EXPECT_STR(v.rows[2].date, "Thu, Dec 31");
    EXPECT_STR(v.rows[2].time, "8:15 PM");
    EXPECT_STR(v.rows[3].time, "TBD");
    EXPECT_STR(v.rows[3].date, "Sun, Jan 10");

    /* Day before / day of */
    sched_view_build(&s, now, wx_parse_time("2026-12-19T15:00:00Z"), &v);
    EXPECT_STR(v.rows[0].date, "Tomorrow");
    sched_view_build(&s, now, wx_parse_time("2026-12-20T19:00:00Z"), &v);
    EXPECT_STR(v.rows[0].date, "Today");
    EXPECT_STR(v.rows[0].time, "Now");
    /* Long started but not closed by the feed yet: dropped. */
    sched_view_build(&s, now, wx_parse_time("2026-12-21T02:00:00Z"), &v);
    EXPECT_STR(v.rows[0].opp, "Browns");

    /* Stale feed */
    sched_view_build(&s, now - 2 * 86400, now, &v);
    EXPECT(v.stale);
    EXPECT_STR(v.banner, "Schedule not updated since Sun, Dec 13");
    EXPECT_STR(v.sub, "Last: L 32-33 vs Buccaneers"); /* the rest stays as saved */

    /* Playoff game from the team endpoint lands after week 18 with its round. */
    j = load(dir, "espn_nfl_bal_team.json", &len);
    EXPECT(sched_parse_espn_team(j, len, true, &s));
    free(j);
    EXPECT(s.n == 5);
    EXPECT_STR(s.next[4].opp, "Bills");
    EXPECT(s.next[4].phase == SCHED_POST);
    EXPECT_STR(s.next[4].round, "AFC Wild Card Playoffs");
    /* Parsing the same feed again doesn't duplicate games. */
    j = load(dir, "espn_nfl_bal_team.json", &len);
    sched_parse_espn_team(j, len, true, &s);
    free(j);
    EXPECT(s.n == 5);

    /* Team endpoint alone fills the record. */
    sched_clear(&s);
    j = load(dir, "espn_nfl_bal_team.json", &len);
    EXPECT(sched_parse_espn_team(j, len, true, &s));
    free(j);
    EXPECT_STR(s.record, "4-9");

    /* ---- St. Louis CITY SC: season over after a playoff loss ---- */
    sched_clear(&s);
    j = load(dir, "espn_mls_stl_schedule.json", &len);
    EXPECT(sched_parse_espn_schedule(j, len, false, &s));
    free(j);
    EXPECT(s.n == 0);
    EXPECT(s.have_last);
    EXPECT_STR(s.last.opp, "Vancouver Whitecaps");
    EXPECT_STR(s.last.round, "Western Conf. Final");
    EXPECT(s.last.us == 0 && s.last.them == 2 && !s.last.home);
    sched_view_build(&s, now, now, &v);
    EXPECT_STR(v.record, "Season over");
    EXPECT_STR(v.sub, "Western Conf. Final: L 0-2");
    EXPECT(v.rows_past && v.n_rows == 1);
    EXPECT_STR(v.rows[0].date, "Sat, Dec 12");
    EXPECT_STR(v.rows[0].time, "Final");
    EXPECT_STR(v.rows[0].right, "L 0-2");
    EXPECT(v.rows[0].accent);
    EXPECT_STR(v.empty, "No more games on the schedule yet.");
    /* Two months on, it's the offseason. */
    sched_view_build(&s, now + 60L * 86400, now + 60L * 86400, &v);
    EXPECT_STR(v.record, "Offseason");
    EXPECT_STR(v.sub, "");

    /* Empty events array is valid (season=2027 before the schedule is out). */
    sched_clear(&s);
    const char *empty = "{\"team\":{\"id\":\"21812\"},\"events\":[]}";
    EXPECT(sched_parse_espn_schedule(empty, strlen(empty), false, &s));
    EXPECT(s.n == 0 && !s.have_last);
    EXPECT(!sched_parse_espn_schedule("{\"status\":\"error\"}", 18, false, &s));
    EXPECT(!sched_parse_espn_schedule("garbage", 7, false, &s));

    /* ---- Orioles: winter, spring games next, Opening Day bar ---- */
    sched_clear(&s);
    j = load(dir, "mlb_bal_spring.json", &len);
    EXPECT(sched_parse_mlb(j, len, 110, &s));
    free(j);
    EXPECT(s.n == SCHED_MAX);
    EXPECT_STR(s.next[0].opp, "Braves");
    EXPECT(s.next[0].home && s.next[0].phase == SCHED_PRE);
    EXPECT_STR(s.next[4].opp, "Red Sox");
    EXPECT(s.have_opener);
    EXPECT_STR(s.opener.opp, "Rays");
    EXPECT(!s.opener.home);
    sched_view_build(&s, now, now, &v);
    EXPECT_STR(v.record, "Offseason");
    EXPECT_STR(v.sub, "Spring training starts Feb 19");
    EXPECT(v.note);
    EXPECT_STR(v.note_big, "Opening Day in 100 days");
    EXPECT_STR(v.note_mid, "Thu, Mar 25, 4:10 PM at Rays");
    EXPECT_STR(v.note_small, "Spring home: Ed Smith Stadium");
    EXPECT(v.n_rows == SCHED_ROWS - 1);
    EXPECT_STR(v.rows[0].date, "Fri, Feb 19");
    EXPECT_STR(v.rows[0].time, "1:05 PM");
    EXPECT_STR(v.rows[0].right, "Spring");
    /* TBD spring game */
    EXPECT(s.next[6].tbd);

    /* ---- Orioles in season: record, postponement skipped ---- */
    sched_clear(&s);
    j = load(dir, "mlb_bal_season.json", &len);
    EXPECT(sched_parse_mlb(j, len, 110, &s));
    free(j);
    EXPECT_STR(s.record, "32-25");
    EXPECT(s.have_last && s.last.us == 5 && s.last.them == 3);
    EXPECT(s.n == 1);
    sched_view_build(&s, wx_parse_time("2027-06-02T12:00:00Z"), wx_parse_time("2027-06-02T12:00:00Z"), &v);
    EXPECT_STR(v.record, "32-25");
    EXPECT_STR(v.sub, "Last: W 5-3 vs Yankees");
    EXPECT_STR(v.rows[0].date, "Tomorrow");
    EXPECT_STR(v.rows[0].time, "1:05 PM");

    /* Never fetched */
    sched_view_build(NULL, 0, now, &v);
    EXPECT(!v.have);

    if (s_fail) fprintf(stderr, "%d failed\n", s_fail);
    else printf("sched: all passed\n");
    return s_fail != 0;
}
