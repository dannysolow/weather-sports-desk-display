# weather-sports-desk-display

A 7-inch desk display for Dad: weather at home in Ellicott City, MD (21042) and in
Parrish, FL, the next few Ravens, Orioles and St. Louis CITY SC games, Florida tides,
and a garden quote of the day. One thing per screen, rotating.

Hardware: Waveshare ESP32-S3-Touch-LCD-7 (800x480 RGB LCD, GT911 touch, 8 MB PSRAM),
USB powered. Set up from a phone through a captive portal, updates itself from GitHub
Releases with automatic rollback.

Started from [metar-desk-display](https://github.com/dannysolow/metar-desk-display) (its
history is kept here). The board bring-up, phone setup, updates, hardware test and
simulator come from there; the aviation weather code was removed.

The build plan, data sources and milestones are in [docs/PLAN.md](docs/PLAN.md).

## Status

| Milestone | What | State |
|---|---|---|
| M0 | Skeleton: rename, METAR code removed, 7 placeholder screens rotating, Wi-Fi setup, updates | done (v0.1.0) |
| M1 | Weather screens (Ellicott City, Parrish) from the National Weather Service; swipe between screens | done (v0.2.0) |
| M2 | Team schedule screens (Ravens, Orioles, St. Louis CITY SC) | done (v0.3.0) |
| M3 | Tides + moon screen, garden quote + frost screen | done (v0.4.0; weather fix v0.4.1) |
| M4 | Feed-down and no-Wi-Fi states, data saved across restarts, soak diagnostics | in review (v0.5.0); 48 h soak next |

## Screens

Rendered by the simulator (`docs/screens/`) from sample NWS, ESPN, MLB and NOAA responses.

| | |
|---|---|
| ![Ellicott City](docs/screens/weather_ellicott_city.png) | ![Parrish](docs/screens/weather_parrish.png) |
| ![Ravens](docs/screens/team_ravens.png) | ![Orioles in winter](docs/screens/team_orioles_offseason.png) |
| ![St. Louis CITY SC, season over](docs/screens/team_stlcity_season_over.png) | ![Orioles in season](docs/screens/team_orioles_season.png) |
| ![Tides](docs/screens/tides.png) | ![Garden](docs/screens/garden.png) |
| ![Stale weather](docs/screens/weather_stale.png) | ![Setup](docs/screens/setup.png) |
| ![No Wi-Fi, saved forecast](docs/screens/weather_offline.png) | ![Schedule feed down](docs/screens/team_feed_down.png) |

Rotation: Ellicott City 20 s, Parrish 15 s, the rest 12 s each. A tap anywhere (a swipe
counts as a tap) moves to the next screen, which then gets its full time before the
rotation carries on. The gear opens phone setup.

Weather: the big number is the latest report from the nearby airport (BWI, SRQ),
refreshed every 10 minutes from aviationweather.gov (the same METARs pilots use; one
small request covers both of a place's stations, and humidity is worked out from
temperature and dew point). The NWS observation API is the fallback if that request
fails. If the station has no temperature from the last 2 hours, the display uses a
fallback station (Baltimore Inner Harbor, Tampa airport) and says so in the subtitle;
with neither, it shows `--` and "Last update" turns amber. The setup screen (gear) shows
which station each place is using, how old its reading is, and why when it isn't the
first choice. The outlook line and the four day tiles come from the NWS
7-day forecast (every 30 minutes). A tile's rain chance is the higher of the day and the
night after it, in blue from 50%.

Teams: the band shows the record and the last result (for 45 days after a game), then
the next four games with date, local start time and TV network. "TBD" means the league
hasn't set the time (NFL flex games, some spring games); "Now" means it has started (no
live scores, by design). Playoff rounds show in the team colour. With nothing scheduled
the screen shows the last game and says so. While only spring training is next, the
Orioles screen counts down to Opening Day. Schedules refresh every 3 hours; after 12
hours without a good update an amber note in the bottom strip says when it last worked.

Offline: when Wi-Fi drops, the screens keep rotating with what the display already has,
and after a minute an amber note replaces the page dots ("No Wi-Fi since 8:12 PM ·
showing saved info"). The forecast skips periods that are already over and "Last update"
turns amber. The last good forecast (saved at most every 3 hours), schedules and tide
predictions are kept in flash, so they survive a restart. The clock does not survive a
power cut (the board has no clock battery), so after one the display needs Wi-Fi to set
the time before it shows anything; until then it shows the no-Wi-Fi screen.

Soak diagnostics (gear screen, left column): version, uptime and reset reason; internal
RAM free, lowest and largest block, PSRAM lowest (KB); weather and schedule fetch counts; the station each
place is using; Wi-Fi drops this boot and the longest outage; flash (NVS) entries used; web requests
failed in a row with the last error, and self-heal restarts.

Memory and self-heal: on v0.4.1 the board's internal RAM ran out after about a day
(low-water 0 KB), and from then on every HTTPS request failed while Wi-Fi stayed up, so
weather and schedules froze. TLS buffers, Wi-Fi/lwIP buffers and any allocation over 2 KB
now live in the 8 MB PSRAM. As a backstop the display restarts itself when Wi-Fi is up
but every request has failed for 30 minutes (then 1, 2 and 4 hours apart if that keeps
happening, as in an internet outage behind a working router), or when internal RAM
drops under 8 KB. The clock and saved data survive the restart.

Tides: NOAA high/low predictions for Redfish Point on the Manatee River (station
8726278, 5 mi from Parrish), fetched every 6 hours for four days from yesterday. The
curve covers the next 24 hours, drawn between the highs and lows with a cosine (NOAA
publishes only highs and lows there). Moon phase and sunrise/sunset are computed on the
display; "Big tides this week" shows within two days of a new or full moon.

Garden: a quote a day from a list of public-domain authors in `components/garden/quotes.c`,
changing at midnight. The two tiles check tonight's NWS low for each place: 34° or
below shows an amber frost warning.

## Build

ESP-IDF v5.5.6. Dependencies are git submodules, so the component registry isn't needed.

```sh
git clone --recursive https://github.com/dannysolow/weather-sports-desk-display
cd weather-sports-desk-display
. $IDF_PATH/export.sh
idf.py build flash monitor
```

CI builds every push and PR. To release, bump `version.txt` in a PR; when it merges, CI
tags it and publishes a release with a flash-ready image. To flash without installing
anything, see [docs/flashing.md](docs/flashing.md).

## Updates

The display checks `releases/latest` two minutes after it starts and daily at a random
minute past 3 AM local time. If the release is newer than the running build, it downloads
`weather-sports-desk-display.bin`, checks it against the SHA-256 digest GitHub publishes
for the asset, and restarts into it. The new build must prove itself to stay:

- Gets a forecast from the NWS and draws: kept.
- Online for 10 minutes without that, or crashes before then: the bootloader goes
  back to the previous build, and that version is never downloaded again.
- Network down the whole time (can't judge): kept after 30 minutes.

The display reads releases without a token, so **this repository must be public** for
updates to work. Releases whose version contains `-rc`, `-beta` or `-test` are published
as pre-releases, which displays ignore. A build whose version contains `-broken` crashes
15 s after start, for testing rollback.

## Simulator

The UI (`components/ui`) and shared helpers (`components/core`) have no ESP-IDF
dependencies, so they build on a desktop. No SDL needed: it renders PNGs.

```sh
cmake -S sim -B build-sim && cmake --build build-sim -j
ctest --test-dir build-sim             # formatting, sun times, NWS parsing, release parsing
build-sim/render_screens docs/screens  # one PNG per screen
```

Fonts are Inter and JetBrains Mono (SIL OFL), converted by `tools/gen_fonts.sh`. Weather
icons are line art rasterized to alpha-only images by `tools/gen_icons.py`.

## Layout

- `components/board`: pins, CH422G expander, RGB panel (bounce buffers), GT911, LVGL port
- `components/core`: clock/date formatting, sunrise/sunset (unit-tested)
- `components/wx`: NWS observation/forecast/points parsing and the weather view model (unit-tested)
- `components/ui`: every screen, shared by device and simulator
- `components/update`: GitHub release parsing and version comparison (unit-tested)
- `main`: app entry and rotation (`app.c`), the screen list (`pages.c`), NWS fetching
  (`weather.c`), Wi-Fi/clock/HTTPS
  (`net.c`), NVS settings (`settings.c`), updates (`ota.c`), phone setup hotspot + captive
  page (`portal.c`, `portal.html`); hardware test screen, drift stress test, on-device
  screen preview
- `sim`: desktop renderer and unit tests
- `components/lvgl`, `third_party/esp-bsp`, `third_party/cJSON`: pinned submodules

## Screen drift

ESP32-S3 RGB panels can shift during Wi-Fi and flash writes. Mitigations carried over
from metar-desk-display (tested there on the same board): bounce buffers in SRAM, code and
rodata executed from PSRAM, 64 B cache lines, 1 kHz tick, RGB ISR in IRAM, panel on core
1 away from Wi-Fi, and restart-on-VSYNC as a safety net.
