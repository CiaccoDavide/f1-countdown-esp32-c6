# f1-countdown-esp32-c6

Countdown to the next F1 event on a Waveshare ESP32-C6-Touch-LCD-1.47.
Polls `data/events.json` (raw GitHub URL) every 15 minutes.

- Set `WIFI_SSID` / `WIFI_PASS` in `src/config.h`
- Build/flash: `pio run -t upload`
- Events: JSON array of `{ "name", "timestamp" }` (ISO-8601 UTC or epoch). Edit `data/events.json` and push to update the device.
