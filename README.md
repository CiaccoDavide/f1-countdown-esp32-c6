# f1-countdown-esp32-c6

Countdown to the next F1 event on a Waveshare ESP32-C6-Touch-LCD-1.47.
Polls `data/events.json` (raw GitHub URL) every 15 minutes.

- Set `WIFI_SSID` / `WIFI_PASS` in `src/config.h`
- Build/flash: `pio run -t upload`
- Events: JSON array of `{ "name", "timestamp" }` (ISO-8601 UTC or epoch). Edit `data/events.json` and push to update the device.

## Setup
- Copy `src/secrets.example.h` to `src/secrets.h` and set your Wi-Fi credentials (git-ignored).
- `data/f1.json` (calendar, sessions, standings) is rebuilt every 3 h by `.github/workflows/update-f1-data.yml` from the Jolpica F1 API (`tools/build_f1_json.py`).
- Swipe left/right to change view (next GP, sessions, calendar, drivers, constructors); tap opens unread news.

## Refreshing profile data
`data/profiles.json` (driver/constructor details shown when tapping a standings row) is refreshed manually:
give an AI agent the prompt in `prompts/refresh-profiles.md`; it researches the data, writes the file and validates it with
`python3 -I tools/validate_profiles.py`. After the final race the app shows only the standings until the next calendar is published.
