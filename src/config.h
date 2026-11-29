#pragma once

// ---- Edit these ----
#define WIFI_SSID      "YOUR_SSID"
#define WIFI_PASS      "YOUR_PASSWORD"
#define ENDPOINT_URL   "https://raw.githubusercontent.com/CiaccoDavide/f1-countdown-esp32-c6/main/data/events.json"  // [{"name":"...","timestamp":"2026-12-01T10:00:00Z"}]
#define POLL_INTERVAL_MS (15UL * 60UL * 1000UL)
#define NTP_SERVER     "pool.ntp.org"
#define TZ_INFO        "CET-1CEST,M3.5.0,M10.5.0/3"  // POSIX TZ for display (Europe/Rome)

// ---- Waveshare ESP32-C6-Touch-LCD-1.47 (JD9853, 172x320) ----
#define LCD_SCLK 1
#define LCD_MOSI 2
#define LCD_CS   14
#define LCD_DC   15
#define LCD_RST  22
#define LCD_BL   23
