# Plan

Gift deadline: **Dec 25, 2026**. Target: working on the second board by Dec 20, soaked
and framed by Dec 23. That leaves about two days of slack.

## Design (decided Dec 8)

Direction A from the mockup canvas: one thing per screen, rotating, modern dark style
(same palette and fonts as metar-desk-display). Desk placement. No live scores. Team
logos are used (personal gift, not sold). Parrish is the winter home, but there is no
seasonal logic: both places always show.

| # | Screen | Shows | Source |
|---|---|---|---|
| A1 | Ellicott City (21042) | now, today, next few days | NWS |
| A2 | Parrish, FL | now, today, next few days | NWS |
| A3 | Ravens | next few games, record, last result | ESPN |
| A4 | Orioles | next few games incl. spring training; offseason note | MLB StatsAPI |
| A5 | St. Louis CITY SC | next few matches incl. playoffs | ESPN |
| A6 | Tides (Manatee River) | today's highs and lows, moon phase, sunrise/sunset | NOAA CO-OPS |
| A7 | Garden | quote of the day; frost tile when the low is 34 F or below | built in + NWS |

States: offseason (team with no games scheduled), feed down (amber banner, keep showing
saved data with its age), no Wi-Fi (amber banner over saved data; full no-Wi-Fi screen
only when there's nothing saved).

## Data sources (checked Dec 9)

- **NWS** (`api.weather.gov`, needs a User-Agent). 21042 -> `/points/39.2673,-76.7983`
  -> grid LWX/103,89, observations KBWI. Parrish -> `/points/27.5873,-82.4243` -> TBW/74,82,
  observations KSRQ. Forecast JSON is about 13 KB. Look up the grid once and cache it in
  NVS; the forecast every 30 min, observations every 10 min.
- **ESPN** (unofficial, may change without notice). `site.api.espn.com/apis/site/v2/sports/...`
  - Team schedule: `{sport}/teams/{id}/schedule`. Ravens `football/nfl/teams/bal` (about
    380 KB, oldest first), St. Louis CITY SC `soccer/usa.1/teams/21812` (about 650 KB,
    newest first). Downloaded whole into a 1 MB PSRAM buffer; `components/sched` walks the
    top-level `events` array and parses one event at a time, keeping only the last
    final and the next 8 games. `?season=2027` returns no events yet (checked Dec 15).
  - Team: `{sport}/teams/{id}` (about 21 KB). The schedule feed leaves out playoff games;
    this one's `nextEvent` has them, so both are fetched and merged.
- **MLB StatsAPI** (`statsapi.mlb.com/api/v1/schedule?sportId=1&teamId=110&startDate=...&endDate=...&fields=...`,
  a few KB with the `fields=` filter). The display asks for 14 days back to 150 days
  ahead, game types S,E,R,F,D,L,W. 2027: spring training from Feb 19 (Sarasota),
  Opening Day Mar 25 at TB. `startTimeTBD: true` games carry a placeholder time.
- **NOAA tides** (`api.tidesandcurrents.noaa.gov/api/prod/datagetter`, `product=predictions`,
  `interval=hilo`, `datum=MLLW`, `time_zone=lst_ldt`). Station 8726278 Redfish Point,
  Manatee River (5.5 mi from Parrish): highs and lows only, sometimes one of each per day,
  and a "high" can be lower than the next "low". Fallback with hourly data: 8726384 Port
  Manatee (9 mi).
- **Moon phase, sunrise/sunset**: computed on the display (`components/core`).
- **Logos**: 72 px PNGs from ESPN, converted to LVGL images and built into the firmware.

The cloud build environment can't reach any of these hosts, so parsers are tested
against saved responses in `sim/fixtures/`, and live checks happen on the device.

## Milestones

| | What | Done when | Target |
|---|---|---|---|
| M0 | Skeleton (done, v0.1.0) | CI green; flashed board rotates 7 placeholder screens; phone setup works; an update installs | Dec 15-16 |
| M1 | Weather A1 + A2, swipe between screens (done, v0.2.0) | Both screens show live NWS data on the board; rollback proof switches to "drew live weather" | Dec 17 |
| M2 | Teams A3-A5 (done, v0.3.0) | Next games for all three teams, offseason state for the Orioles, logos | Dec 18-19 |
| M3 | Tides A6 + garden A7 (done, v0.4.0) | Tide curve or hi/lo list, moon, sun; daily quote; frost tile | Dec 19-20 |
| M4 | Polish + soak (states in review, v0.5.0) | Feed-down and no-Wi-Fi states, 48 h soak with no resets | Dec 20-22 |
| | Frame | In the shadow box, powered over USB-C | Dec 23 |

Each milestone ships as a release, so the board updates itself and every step is tested
the way Dad's display will be.

## Open questions

- Tide screen: settled on a curve drawn between the hi/lo points (cosine), as in the mockup.

## Risks

- **ESPN's API is unofficial.** Mitigation: the last good schedule stays on screen (and
  in flash across restarts) with an amber note after 12 hours; parsers tolerate missing
  fields.
- **NVS space.** Saved data (about 9 KB) shares the 24 KB NVS partition with settings.
  A save is skipped if it would leave less than one spare page, so settings always fit.
- **Response sizes.** The MLS team schedule is about 650 KB and grows through a season.
  The buffer is 1 MB of PSRAM; a response that doesn't fit counts as a failed fetch.
- **Season rollover.** When ESPN switches the default season for MLS (Feb) and NFL
  (after the draft) is unverified; until it does, the screen shows "No more games".
- **Ten days.** M1 and M2 are the gift; M3 can ship after Christmas through an update if
  it runs late, since updates install themselves.
