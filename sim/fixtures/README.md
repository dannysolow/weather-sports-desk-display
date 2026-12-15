# Fixtures

- `release_latest.json`: a real GitHub `releases/latest` response.
- `nws_*.json`: **hand-built** to the api.weather.gov schema (the build environment can't
  reach the NWS). Field names, units and nesting follow the live API; values are made up
  for Tue Dec 8, 10:45 PM EST. Replace them with captured responses when convenient.

## Team schedules (M2)

`espn_*` and `mlb_*` are trimmed copies of real responses, checked Dec 15 2026 in a
browser (this container can't reach ESPN or MLB):

- `espn_nfl_bal_schedule.json`: `site.api.espn.com/apis/site/v2/sports/football/nfl/teams/bal/schedule`
  (real feed ~377 KB). Fields, ids and the Dec 27 / Dec 31 / Week 18 flex games are as
  seen; the leaders/links noise is cut down but kept in one event, with braces inside
  strings, to exercise the scanner. Event ids are made up.
- `espn_mls_stl_schedule.json`: `.../soccer/usa.1/teams/21812/schedule` (~634 KB, newest
  first). The three playoff games are as seen; ids made up.
- `espn_nfl_bal_team.json`: `.../nfl/teams/bal` shape with a made-up playoff `nextEvent`
  (the schedule feed leaves out playoff games).
- `mlb_bal_spring.json`: `statsapi.mlb.com/api/v1/schedule?sportId=1&teamId=110&...` 2027
  spring games and Opening Day as published; gamePks made up.
- `mlb_bal_season.json`: made-up in-season games (final with record, a postponement,
  one upcoming) in the same shape.

## Tides (M3)

`noaa_tides_8726278.json` is a real, unedited response saved Dec 15 2026:
`api.tidesandcurrents.noaa.gov/api/prod/datagetter?product=predictions&datum=MLLW&time_zone=gmt&units=english&format=json&interval=hilo&station=8726278&begin_date=20261214&range=96`
(Redfish Point, Manatee River). Times are UTC.

## Observation lists

`nws_obs_ksrq_list.json` is hand-built from `nws_obs_ksrq.json` in the shape of
`/stations/KSRQ/observations?limit=6`: a newest special report with every value null
(one way a station ends up showing "--"), the normal report, and one older than the
merge window that must be ignored.
