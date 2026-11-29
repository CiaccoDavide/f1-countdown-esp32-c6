# F1 Countdown for the ESP32-C6 Touch LCD

A standalone Formula 1 dashboard for the **Waveshare ESP32-C6-Touch-LCD-1.47**. It counts down to the next Grand Prix, tracks race-weekend sessions, shows the calendar and championship standings, presents qualifying and race podiums, displays driver and team profiles, and delivers official F1 news, all on a 1.47" touchscreen.

![Board](https://img.shields.io/badge/board-Waveshare_ESP32--C6--Touch--LCD--1.47-E10600)
![Framework](https://img.shields.io/badge/framework-PlatformIO_%2B_Arduino-F5822A)
![Display](https://img.shields.io/badge/display-172x320_JD9853-1F6FEB)
![Data](https://img.shields.io/badge/data-Jolpica_F1_API-2EA043)
![CI](https://img.shields.io/badge/data_refresh-GitHub_Actions_every_30_min-6E7681)

> [!NOTE]
> This is an unofficial fan project. It is not affiliated with, endorsed by, or sponsored by Formula 1, the FIA, or any team. See [Credits and legal](#credits-and-legal).

---

## Contents

1. [Features](#features)
2. [Screenshots](#screenshots)
3. [Usage](#usage)
4. [Hardware](#hardware)
5. [Getting started](#getting-started)
6. [Configuration](#configuration)
7. [Architecture](#architecture)
8. [Data files](#data-files)
9. [Operations and maintenance](#operations-and-maintenance)
10. [Development](#development)
11. [Troubleshooting](#troubleshooting)
12. [Project structure](#project-structure)
13. [Credits and legal](#credits-and-legal)

---

## Features

| Area | Capability |
|---|---|
| **Boot sequence** | Five start lights, lights-out flash, animated F1 logo reveal, then a three-step connection indicator (Wi-Fi, clock, data). |
| **Countdown** | Seven-segment `DAYS : HRS : MIN : SEC` to the next Grand Prix, round number, local race time, weekend progress bar and an animated outline of the circuit. After lights-out it shows an elapsed race timer. |
| **Sessions** | FP1, FP2, FP3, Sprint Qualifying, Sprint, Qualifying and Race with local times, per-session countdowns and `LIVE` / `DONE` states. |
| **Calendar** | Every round of the season, sprint weekends flagged, past races dimmed, next race highlighted; scrolls automatically or by touch. |
| **Standings** | Drivers' and constructors' championships with team colours, gaps to the leader and points bars. |
| **Podium panels** | From the end of qualifying until lights-out the default screen shows the qualifying top three with the race countdown still visible. For the day after a race it shows the race podium. |
| **Detail panels** | Tap a standings row for driver (age, height, nationality, titles, wins, podiums, poles) or constructor (base, principal, power unit, titles, chassis) details. |
| **News** | Polls the official F1 RSS feed, indicates unread items with a badge and presents them in a vertically scrolling reader. Read state persists across reboots. |
| **Season-end mode** | After the final race only the standings remain, with champion podiums, until the next season's calendar is published. The full interface then restores itself. |
| **Automated data** | A GitHub Action rebuilds calendar, sessions, standings and results every 30 minutes. Profile data is refreshed with a documented agent prompt. |

---

## Screenshots

All images and animations are captured from the running board. A debug firmware build freezes animation time, simulates the date and dumps the framebuffer over USB (see [Regenerating screenshots and GIFs](#regenerating-screenshots-and-gifs)). Dates differ between images so that each state is represented.

### Animations

| Boot sequence | Live countdown |
|:--:|:--:|
| ![Boot sequence](docs/gifs/boot.gif) | ![Live countdown](docs/gifs/countdown.gif) |
| **Swiping through the views** | **News reader** |
| ![Swiping through the views](docs/gifs/views.gif) | ![News reader](docs/gifs/news-reader.gif) |
| **Calendar auto-scroll** | **Season-end standings** (podium scrolls away) |
| ![Calendar auto-scroll](docs/gifs/calendar.gif) | ![Season-end standings](docs/gifs/season-over.gif) |

### Boot and connection

| Start lights | Logo reveal |
|:--:|:--:|
| ![Boot lights](docs/screens/boot-lights.png) | ![Logo reveal](docs/screens/boot-logo.png) |
| **Connecting** (Wi-Fi, time, data) | **No signal** (retrying) |
| ![Connecting](docs/screens/connecting.png) | ![No signal](docs/screens/no-signal.png) |

### Race weekend

| Countdown to the next Grand Prix | Weekend sessions |
|:--:|:--:|
| ![Next GP](docs/screens/next-gp.png) | ![Sessions](docs/screens/sessions.png) |
| **Lights out** | **Race in progress** |
| ![Lights out](docs/screens/lights-out.png) | ![Race live](docs/screens/race-live.png) |

### Podium panels

| Qualifying top three (countdown remains visible) | Race podium (day after the race) |
|:--:|:--:|
| ![Qualifying podium](docs/screens/podium-quali.png) | ![Race podium](docs/screens/podium-race.png) |

### Calendar, standings and details

| Calendar | Drivers' standings |
|:--:|:--:|
| ![Calendar](docs/screens/calendar.png) | ![Drivers](docs/screens/drivers.png) |
| **Constructors' standings** | **Driver detail** |
| ![Constructors](docs/screens/constructors.png) | ![Driver detail](docs/screens/detail-driver.png) |
| **Team detail** | **News reader** |
| ![Team detail](docs/screens/detail-team.png) | ![News reader](docs/screens/news-reader.png) |

### Season-end mode

| Drivers' champion podium | Constructors' champion podium |
|:--:|:--:|
| ![Season over, drivers](docs/screens/season-over-drivers.png) | ![Season over, constructors](docs/screens/season-over-constructors.png) |

---

## Usage

### Gestures

| Gesture | Action |
|---|---|
| Swipe left | Next view |
| Swipe right | Previous view |
| Swipe up / down | Scroll the calendar or standings by hand (automatic scrolling pauses for 10 s) |
| Tap a row in Drivers or Constructors | Open the detail panel for that driver or team |
| Tap the bottom strip, or anywhere on other views | Open the next unread news item; tap again to close it and mark it read |
| Swipe left / right inside a detail panel | Move to the next or previous driver or team |

### View order

Views wrap around:

```
[Podium*] -> Next GP -> Sessions -> Calendar -> Drivers -> Constructors -> (back to start)

* Only present while a qualifying or race podium window is active; it then becomes the default view.
```

### Behaviour notes

- **Next Grand Prix.** The first race whose start time plus three hours is still in the future, so the race remains visible while it is in progress.
- **Podium windows.** The qualifying podium is the default from 90 minutes after qualifying starts until the race starts. The race podium is the default from two hours until 26 hours after the race starts. A podium is only shown if its results are present in the data.
- **Session states.** `LIVE` is derived from assumed durations (FP 60 min, Sprint Qualifying 45, Sprint 30, Qualifying 60, Race 120).
- **Season over.** When no race remains, only the podium window (if active), Drivers and Constructors are available. Calendar-dependent views return automatically when a future race appears in `data/f1.json`.
- **Connectivity.** The LIVE / OFFLINE indicator in the header reflects the last data poll. The board continues counting down from cached data while offline.

---

## Hardware

| Item | Specification |
|---|---|
| Board | Waveshare ESP32-C6-Touch-LCD-1.47 (RISC-V 160 MHz, Wi-Fi 6 on 2.4 GHz, Bluetooth 5) |
| Display | 172 x 320, 262K colours, JD9853 controller (driven with the ST7789 driver and a 34 px column offset) |
| Touch | AXS5106L capacitive controller, I2C address `0x63` |
| Orientation | Landscape 320 x 172, mirrored (`rotation 7`) |
| Flash layout | `huge_app.csv` partition table (3 MB application) |

### Pin assignments

Defined in `src/config.h` (from Waveshare's documentation):

| Function | GPIO | Function | GPIO |
|---|:--:|---|:--:|
| LCD SCLK | 1 | Touch SDA | 18 |
| LCD MOSI | 2 | Touch SCL | 19 |
| LCD CS | 14 | Touch RST | 20 |
| LCD DC | 15 | Touch INT | 21 |
| LCD RST | 22 | | |
| LCD backlight | 23 | | |

> [!WARNING]
> The non-touch ESP32-C6-LCD-1.47 uses different pins and an ST7789 panel. Do not mix the two configurations.

---

## Getting started

### Prerequisites

- PlatformIO Core or the PlatformIO IDE extension
- A data-capable USB-C cable
- A 2.4 GHz Wi-Fi network with internet access

### 1. Clone and install tooling

```bash
brew install platformio          # macOS; alternatively: pip install platformio
git clone https://github.com/CiaccoDavide/f1-countdown-esp32-c6.git
cd f1-countdown-esp32-c6
```

### 2. Configure Wi-Fi credentials

```bash
cp src/secrets.example.h src/secrets.h
# edit src/secrets.h and set WIFI_SSID and WIFI_PASS
```

> [!IMPORTANT]
> `src/secrets.h` is excluded from version control. Never commit it.

### 3. Build

```bash
pio run
```

The first build downloads the pioarduino platform (required for ESP32-C6 Arduino support) and the libraries, and can take several minutes.

### 4. Flash

```bash
pio device list                                            # identify the port, e.g. /dev/cu.usbmodemXXXX
pio run -t upload --upload-port /dev/cu.usbmodemXXXX
```

If the board does not enumerate, try another cable or port, or enter download mode by holding **BOOT** while connecting USB and releasing it afterwards.

### 5. Monitor

```bash
pio device monitor -p /dev/cu.usbmodemXXXX                # 115200 baud
```

A healthy start logs lines such as `GET -> 200`, `f1: 23 races, 25 drivers, 11 teams`, `news: 10 items, N unread` and `profiles: 25 drivers, 11 teams`.

---

## Configuration

All settings are in `src/config.h`; credentials are in `src/secrets.h`.

| Setting | Default | Description |
|---|---|---|
| `WIFI_SSID`, `WIFI_PASS` | (secrets.h) | Wi-Fi credentials |
| `ENDPOINT_URL` | raw `data/f1.json` | Calendar, sessions, standings and results |
| `POLL_INTERVAL_MS` | 15 min | Interval for refetching `f1.json` |
| `NEWS_URL` | `formula1.com/en/latest/all.xml` | RSS feed |
| `NEWS_POLL_MS` | 30 min | News polling interval |
| `NEWS_MAX_ITEMS` | 10 | News items kept in memory |
| `NEWS_INITIAL_UNREAD` | 3 | On the first ever run only the newest N items are unread |
| `PROFILES_URL` | raw `data/profiles.json` | Driver and constructor profiles |
| `PROFILES_POLL_MS` | 24 h | Profile refetch interval |
| `NTP_SERVER` | `pool.ntp.org` | Clock synchronisation |
| `TZ_INFO` | `CET-1CEST,M3.5.0,M10.5.0/3` | POSIX timezone for **displayed** times (Europe/Rome). Example for London: `GMT0BST,M3.5.0/1,M10.5.0` |
| `TOUCH_SWAP_XY`, `TOUCH_INVERT_X`, `TOUCH_INVERT_Y` | `1`, `0`, `0` | Maps touch coordinates to the mirrored landscape display |
| `TOUCH_DEBUG` | `1` | Print raw and mapped touch coordinates on serial; set to `0` once calibrated |
| `PANEL_BGR` (`src/theme.h`) | `1` | The panel renders red and blue swapped, so colours are built in BGR order. Set to `0` if reds appear blue on a different unit |

Build-time options (`platformio.ini`): USB CDC on boot (serial over the USB-C connector) and the `huge_app.csv` partition table (the default 1.3 MB application slot was 99% full).

Optional compile flags, passed through `PLATFORMIO_BUILD_FLAGS`:

| Flag | Purpose |
|---|---|
| `-DDEBUG_TIME_OFFSET=<seconds>` | Shifts the clock for testing (for example season-end behaviour) |
| `-DDEBUG_CONSOLE` | Enables the serial debug console used by the screenshot tool |

> [!WARNING]
> Debug flags are compiled into the firmware. Reflash a normal build afterwards, otherwise the board keeps running with a shifted clock or the debug console enabled.

---

## Architecture

```mermaid
flowchart LR
    subgraph GH["GitHub"]
      ACT["Action (every 30 min)<br/>tools/build_f1_json.py"] --> F1["data/f1.json"]
      AGENT["Agent run<br/>prompts/refresh-profiles.md"] --> PR["data/profiles.json"]
    end
    JOLPICA["Jolpica F1 API"] --> ACT
    RSS["formula1.com RSS"] --> BOARD
    F1 -->|raw URL, 15 min| BOARD
    PR -->|raw URL, 24 h| BOARD
    subgraph BOARD["ESP32-C6"]
      NET["Network task<br/>Wi-Fi, NTP, HTTPS"] --> UI["UI loop, ~30 fps<br/>canvas to panel"]
      TOUCH["Touch gestures"] --> UI
    end
```

### Design notes

- **Rendering.** Everything is drawn into a 320 x 172 RGB565 framebuffer (about 110 KB) and flushed to the panel, which keeps animation flicker-free. Backgrounds, glows, fades and the logo (an 8-bit alpha mask) are blended per pixel.
- **Concurrency.** A FreeRTOS network task performs all HTTPS and NTP work and publishes results under a mutex, so animation never stalls during a fetch. The Arduino `loop()` handles touch input and drawing at roughly 30 frames per second.
- **Time.** NTP provides UTC. All data files use UTC; local times are rendered through `TZ_INFO`.
- **Touch.** The AXS5106L is polled over I2C every 15 ms. A swipe is recognised as soon as the finger travels 40 px horizontally or 30 px vertically; a short stationary touch is a tap.
- **TLS.** Certificate verification is disabled (`setInsecure()`) for simplicity. All fetched data is public.
- **Footprint.** About 83 KB RAM in use, roughly 160 KB heap free after all fetches, and about 42% of the 3 MB application partition.

---

## Data files

### `data/f1.json` (generated; do not edit by hand)

```jsonc
{
  "season": 2026, "standings_season": 2026,
  "races":   [{"r": 23, "name": "Abu Dhabi GP", "loc": "Abu Dhabi", "circuit": "ae-2009",
               "race": "2026-12-06T13:00:00Z", "fp1": "...", "fp2": "...", "fp3": "...", "q": "..."}],
  "drivers": [{"p": 1, "code": "ANT", "name": "ANTONELLI", "team": "mercedes", "pts": 402}],
  "teams":   [{"p": 1, "id": "mercedes", "name": "Mercedes", "pts": 666}],
  "results": {
    "race":  {"round": 21, "season": 2026, "podium": [{"code": "VER", "name": "VERSTAPPEN", "team": "red_bull"}]},
    "quali": {"round": 22, "season": 2026, "podium": [{"code": "RUS", "name": "RUSSELL", "team": "mercedes"}]}
  }
}
```

- Sprint weekends carry `sq` (sprint qualifying) and `s` (sprint) in place of FP2 and FP3.
- `circuit` is the identifier used by `src/circuits.h`; unknown identifiers render as "no track data".
- `standings_season` differs from `season` between the end of one season and the first points of the next; the board then shows the previous season's final standings.
- `results.race` is the latest completed race; `results.quali` is the qualifying result of the upcoming race, when available.

### `data/profiles.json` (maintained with the agent prompt)

Drivers are keyed by `code` (for example `ANT`) and teams by constructor `id` (for example `red_bull`). Unknown values are `null` and render as `--`. Age is computed on the device from `dob`, so it never becomes stale. The full schema is documented in [`prompts/refresh-profiles.md`](prompts/refresh-profiles.md).

> [!NOTE]
> Driver weights are currently `null` for all drivers because available sources disagree or do not publish them. A few heights and team statistics are also intentionally empty: values are never estimated.

---

## Operations and maintenance

### Calendar, standings and results (automated)

`.github/workflows/update-f1-data.yml` runs every 30 minutes and on demand. It executes `tools/build_f1_json.py` and commits `data/f1.json` only if the content changed.

```bash
python3 -I tools/build_f1_json.py            # run locally
gh workflow run update-f1-data.yml           # trigger the Action
gh run list --workflow update-f1-data.yml    # inspect recent runs
```

Behaviour across seasons: the script reads Jolpica's `current` season. When every race is in the past it probes the following season and switches to its calendar as soon as it exists. If the new season has no standings yet, the previous season's final standings are kept.

> [!NOTE]
> After a new file is first pushed, `raw.githubusercontent.com` can serve a cached 404 for several minutes. The board simply retries. Fetching by commit SHA works immediately and is useful for diagnosis.

### Driver and team profiles (manual, agent-assisted)

Refresh after the final race, when the next season's grid is confirmed, and around mid-season.

1. Open an agent that can browse the web and edit files in this repository.
2. Instruct it to follow `prompts/refresh-profiles.md`.
3. It researches the data, writes `data/profiles.json` and runs the validator:
   ```bash
   python3 -I tools/validate_profiles.py     # must print OK
   ```
4. Review `git diff data/profiles.json`, commit (`Update profiles`) and push. The board picks up the change within 24 hours; reboot it to fetch immediately.

The validator checks types, ASCII-only text, plausible ranges, source URLs, and that every driver and team in `data/f1.json` has an entry.

### Adding or changing circuits

```bash
curl -L -o /tmp/f1-circuits.geojson \
  https://raw.githubusercontent.com/bacinger/f1-circuits/master/f1-circuits.geojson
# add the circuit to WANT/SHORT in tools/gen_circuits.py and to CIRCUIT in tools/build_f1_json.py
python3 -I tools/gen_circuits.py /tmp/f1-circuits.geojson     # regenerates src/circuits.h
```

### Regenerating the logo

```bash
brew install librsvg imagemagick
python3 -I tools/gen_logo.py       # tools/f1.svg -> src/assets_logo.h (two alpha-mask sizes)
```

### Team colours

Add the constructor `id` of a new or renamed team to `teamColor()` and `teamCode()` in `src/ui.cpp`. Unknown teams fall back to grey.

### Secrets hygiene

Only `src/secrets.example.h` is tracked. If real credentials are ever committed, change the Wi-Fi password; rewriting history does not undo a leak from a public repository.

---

## Development

### Where to change what

| Goal | Location |
|---|---|
| Colour palette | `src/theme.h` |
| Screen layouts | `src/ui.cpp`: `viewNext`, `viewSessions`, `viewCalendar`, `viewDrivers`, `viewTeams`, `viewPodium`, `screenDetail`, `screenReader` |
| Scroll speed and linger times | `listOffset()` for lists; `ENTRY`, `LINGER`, `SPEED`, `PAUSE_END` in `screenReader()` |
| Podium windows | `PODIUM_QUALI_DELAY`, `PODIUM_RACE_FROM`, `PODIUM_RACE_TO` in `src/ui.cpp` |
| Gesture thresholds | `touch_poll()` in `src/touch.cpp` |
| Data fields | `tools/build_f1_json.py`, then the parser in `src/f1data.*`, then the view that displays it |
| Polling intervals | `src/config.h` |

### Testing without waiting for the real calendar

```bash
# +8 days: past the final race, exercises season-end mode
PLATFORMIO_BUILD_FLAGS="-DDEBUG_TIME_OFFSET=691200" pio run -t upload --upload-port /dev/cu.usbmodemXXXX
```

Reflash a normal build when finished.

### Regenerating screenshots and GIFs

A firmware built with `-DDEBUG_CONSOLE` exposes a small serial console (`now <epoch>`, `view <n>`, `nav <dir>`, `detail <kind> <idx>`, `freeze <ms>`, `snap`, and others). `tools/screenshots.py` uses it to capture PNG screenshots and `tools/record_gifs.py` to record animations: the animation clock is frozen and advanced frame by frame, so the GIFs are smooth and deterministic even though each frame travels over USB serial.

```bash
PLATFORMIO_BUILD_FLAGS="-DDEBUG_CONSOLE" pio run -t upload --upload-port /dev/cu.usbmodemXXXX
python3 -m venv /tmp/venv && /tmp/venv/bin/pip install pyserial pillow
/tmp/venv/bin/python tools/screenshots.py /dev/cu.usbmodemXXXX     # writes docs/screens/*.png
/tmp/venv/bin/python tools/record_gifs.py /dev/cu.usbmodemXXXX      # writes docs/gifs/*.gif (optionally pass names, e.g. boot views)
pio run -t upload --upload-port /dev/cu.usbmodemXXXX                # reflash a normal build
```

Screenshots make layout regressions (overlapping text, clipped rows) easy to spot; retake them after interface changes.

### Verification checklist

- [ ] `pio run` succeeds and RAM and flash usage are reasonable
- [ ] Serial shows `GET -> 200`, `f1:`, `news:` and `profiles:` lines
- [ ] Swipe left and right cycle views in the expected direction
- [ ] Tapping a standings row opens a panel; tapping again closes it; tapping the bottom strip opens news
- [ ] Lists never overlap the header or footer
- [ ] Colours render correctly (reds are red)

---

## Troubleshooting

| Symptom | Likely cause and resolution |
|---|---|
| No `/dev/cu.usbmodem*` port | Charge-only cable or faulty port or hub. Try another cable, or hold **BOOT** while connecting. `ioreg -p IOUSB -l \| grep -i jtag` shows whether macOS detects the board. |
| Reds appear blue, or the reverse | Panel colour order. Change `PANEL_BGR` in `src/theme.h`. |
| Image mirrored or upside down | Adjust the `rotation` argument in `ui_begin()` (`src/ui.cpp`): 1 is landscape, 3 is landscape rotated 180 degrees, 7 is the current mirrored landscape (5 is the other mirrored variant). |
| Swipes go the wrong way or taps hit the wrong row | Toggle `TOUCH_SWAP_XY`, `TOUCH_INVERT_X` and `TOUCH_INVERT_Y` in `src/config.h`. With `TOUCH_DEBUG 1` the serial monitor prints raw and mapped coordinates. |
| Stuck on "NO SIGNAL, RETRYING" | Wrong credentials, a 5 GHz-only network or no internet access. Check `src/secrets.h`. |
| `GET -> 404` for a data file | File not pushed yet, or raw GitHub is serving a cached 404; wait a few minutes. |
| Times off by one hour | `TZ_INFO` does not match the local timezone or daylight saving rules. |
| News badge never appears | All items are already read (state is stored in flash) or the feed is unreachable. The first run marks only the newest three items as unread. |
| Build error about flash size | Keep `board_build.partitions = huge_app.csv`. |
| Interface seems frozen during fetches | Networking runs in its own task and should not block drawing. Check the free heap in the serial log (`poll OK, heap ...`); low heap causes TLS failures. |
| Board shows "season over" or a wrong date | A debug build with `DEBUG_TIME_OFFSET` is flashed. Reflash a normal build. |
| `ssl_client ... Certificate verification was skipped` in the log | Expected; TLS verification is disabled by design. |

---

## Project structure

```
.
├── platformio.ini                 Board, platform, libraries, partition table, USB CDC flags
├── src/
│   ├── main.cpp                   Setup and loop, network task, data snapshots, gesture routing
│   ├── ui.cpp, ui.h               Canvas renderer: boot, connection, all views, reader, panels
│   ├── theme.h                    Colour palette and PANEL_BGR switch
│   ├── f1data.cpp, f1data.h       Race, standings, podium and profile models and JSON parsing
│   ├── news.cpp, news.h           RSS fetch and parse, unread tracking (NVS)
│   ├── touch.cpp, touch.h         AXS5106L driver, tap and swipe detection
│   ├── config.h                   All tunable settings
│   ├── secrets.h                  Wi-Fi credentials (git-ignored); secrets.example.h is the template
│   ├── assets_logo.h              Generated: F1 logo alpha masks
│   └── circuits.h                 Generated: circuit outlines
├── data/
│   ├── f1.json                    Generated by the GitHub Action
│   └── profiles.json              Produced with the agent prompt
├── tools/
│   ├── build_f1_json.py           Jolpica API to data/f1.json
│   ├── validate_profiles.py       Profile data validator
│   ├── gen_circuits.py            GeoJSON to src/circuits.h
│   ├── gen_logo.py, f1.svg        SVG to src/assets_logo.h
│   ├── screenshots.py             Board to docs/screens/*.png (requires a DEBUG_CONSOLE build)
│   ├── record_gifs.py             Board to docs/gifs/*.gif (requires a DEBUG_CONSOLE build)
│   └── boardcap.py                Serial helpers shared by the two capture tools
├── prompts/refresh-profiles.md    Agent prompt for profile refreshes
├── docs/screens/, docs/gifs/      README screenshots and animations captured from the board
└── .github/workflows/update-f1-data.yml
```

---

## Credits and legal

- Schedule, results and standings: [Jolpica F1 API](https://github.com/jolpica/jolpica-f1) (Ergast-compatible).
- News: the official Formula 1 RSS feed.
- Circuit outlines: [bacinger/f1-circuits](https://github.com/bacinger/f1-circuits) (MIT licence).
- Graphics library: [Arduino_GFX](https://github.com/moononournation/Arduino_GFX). JSON parsing: [ArduinoJson](https://arduinojson.org/).
- Touch controller protocol reference: Waveshare's AXS5106L Arduino library, via the `axs5106l` Rust port.
- **Trademarks.** F1, FORMULA 1, the F1 logo and related marks are trademarks of Formula One Licensing BV. The logo (sourced from Wikimedia Commons) is used in this personal, non-commercial, unofficial project. Do not distribute devices or builds that present themselves as official.
- **Data accuracy.** Facts in `data/profiles.json` come from the public sources listed per entry (`sources`); verify them before relying on them.
- **Licence.** No licence has been specified for this repository yet.
