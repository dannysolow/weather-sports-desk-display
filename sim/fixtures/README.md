# Fixtures

- `release_latest.json`: a real GitHub `releases/latest` response.
- `nws_*.json`: **hand-built** to the api.weather.gov schema (the build environment can't
  reach the NWS). Field names, units and nesting follow the live API; values are made up
  for Tue Dec 8, 10:45 PM EST. Replace them with captured responses when convenient.
