#pragma once

// ---- Edit these ----
#include "secrets.h"   // WIFI_SSID / WIFI_PASS (see secrets.example.h)
#define ENDPOINT_URL   "https://raw.githubusercontent.com/CiaccoDavide/f1-countdown-esp32-c6/main/data/f1.json"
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

// ---- News (RSS) ----
#define NEWS_URL            "https://www.formula1.com/en/latest/all.xml"
#define NEWS_POLL_MS        (30UL * 60UL * 1000UL)
#define NEWS_MAX_ITEMS      10
#define NEWS_INITIAL_UNREAD 3   // on first ever run, only the newest N items count as unread

// ---- Touch (AXS5106L) ----
#define TP_SDA 18
#define TP_SCL 19
#define TP_RST 20
#define TP_INT 21

// Touch -> screen mapping (landscape 320x172, mirrored). Tune from "touch raw" serial logs.
#define TOUCH_SWAP_XY  1
#define TOUCH_INVERT_X 0
#define TOUCH_INVERT_Y 0
#define TOUCH_DEBUG    1

// ---- Profiles (driver/constructor details, refreshed manually via prompts/refresh-profiles.md) ----
#define PROFILES_URL     "https://raw.githubusercontent.com/CiaccoDavide/f1-countdown-esp32-c6/main/data/profiles.json"
#define PROFILES_POLL_MS (24UL * 60UL * 60UL * 1000UL)
