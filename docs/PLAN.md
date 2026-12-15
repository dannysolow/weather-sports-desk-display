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
  - Ravens: `football/nfl/teams/bal` (21 KB: record + next game). The full
    `teams/bal/schedule` is 328 KB, too big to parse comfortably; use it only if the
    next few games are needed beyond `nextEvent`, with a streaming parser.
  - St. Louis CITY SC: `soccer/usa.1/teams/21812`. The team schedule feed leaves out
    playoff games; `nextEvent` and `/scoreboard?dates=YYYYMMDD` include them.
- **MLB StatsAPI** (`statsapi.mlb.com/api/v1/schedule?sportId=1&teamId=110&startDate=...&endDate=...&fields=...`,
  about 4 KB). 2027: spring training from Feb 19 (Sarasota), Opening Day Mar 25 at TB.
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
| M0 | Skeleton (this repo's first PR) | CI green; flashed board rotates 7 placeholder screens; phone setup works; an update installs | Dec 15-16 |
| M1 | Weather A1 + A2 | Both screens show live NWS data on the board; rollback proof switches to "drew live weather" | Dec 17 |
| M2 | Teams A3-A5 | Next games for all three teams, offseason state for the Orioles, logos | Dec 18-19 |
| M3 | Tides A6 + garden A7 | Tide curve or hi/lo list, moon, sun; daily quote; frost tile | Dec 19-20 |
| M4 | Polish + soak | Feed-down and no-Wi-Fi states, 48 h soak with no resets | Dec 20-22 |
| | Frame | In the shadow box, powered over USB-C | Dec 23 |

Each milestone ships as a release, so the board updates itself and every step is tested
the way Dad's display will be.

## Open questions

- Has the second board arrived? M0 needs it on the desk.
- Release downloads need this repo to be public (it was created private).
- Tide screen: hi/lo list (what the nearest station provides) or a smooth curve drawn
  from the hi/lo points? The mockup draws a curve.

## Risks

- **ESPN's API is unofficial.** Mitigation: keep the last good schedule in NVS and show
  it with its age; parsers tolerate missing fields.
- **Response sizes.** NFL full schedule is 328 KB. Stay on the small endpoints; the HTTP
  buffer lives in PSRAM and can grow if needed.
- **Ten days.** M1 and M2 are the gift; M3 can ship after Christmas through an update if
  it runs late, since updates install themselves.
