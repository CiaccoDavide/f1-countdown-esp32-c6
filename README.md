<div align="center">

# 🏁 F1 Countdown for the ESP32-C6 Touch LCD

**A pocket-sized Formula 1 pit-wall: countdown to lights-out, race-weekend sessions, the full calendar, live-ish standings, driver & team profiles and F1 news — all on a 1.47" touchscreen.**

![Board](https://img.shields.io/badge/board-Waveshare_ESP32--C6--Touch--LCD--1.47-E10600?style=for-the-badge)
![Framework](https://img.shields.io/badge/PlatformIO-Arduino-F5822A?style=for-the-badge)
![Display](https://img.shields.io/badge/display-172x320_JD9853-1E90FF?style=for-the-badge)
![Data](https://img.shields.io/badge/data-Jolpica_F1_API-2EA043?style=for-the-badge)
![Updates](https://img.shields.io/badge/data_refresh-every_3h_via_GitHub_Actions-F2C94C?style=for-the-badge)

*Unofficial fan project. Not affiliated with Formula 1, the FIA, or any team.*

</div>

---

## 🎨 How to read this README

| Colour | Means | Where you'll see it |
|:--:|---|---|
| 🔴 | **Firmware** – the C++ that runs on the board | `src/` |
| 🟡 | **Data** – JSON the board downloads | `data/` |
| 🟢 | **Tools & automation** – Python scripts, GitHub Action, prompts | `tools/`, `prompts/`, `.github/` |
| 🔵 | **Hardware & setup** – wiring, flashing, config | board, USB, `platformio.ini` |
| ⚪ | **Good to know** | notes and tips |
| 🟠 | **Careful!** | pitfalls and gotchas |

---

## 📚 Table of contents

1. [✨ What it does](#-what-it-does)
2. [📸 Screenshots](#-screenshots)
3. [🧭 Using it: views & gestures](#-using-it-views--gestures)
4. [🔵 Hardware](#-hardware)
5. [🚀 Quick start](#-quick-start)
6. [⚙️ Configuration reference](#️-configuration-reference)
7. [🧠 How it works](#-how-it-works)
8. [🟡 The data files](#-the-data-files)
9. [🟢 Maintaining the project](#-maintaining-the-project)
10. [🔴 Hacking on the firmware](#-hacking-on-the-firmware)
11. [🩺 Troubleshooting](#-troubleshooting)
12. [🗂️ Project layout](#️-project-layout)
13. [⚖️ Credits & legal](#️-credits--legal)

---

## ✨ What it does

- 🔴 **Boot sequence** – five start lights, lights-out flash, the F1 logo wipes in, then a three-step connect bar (Wi-Fi → clock → data).
- 🔴 **Countdown to the next Grand Prix** – slanted 7-segment `DAYS : HRS : MIN : SEC`, round number, local race time, weekend-progress bar and an animated **outline of the actual circuit** with a car lapping it.
- 🔴 **Race weekend sessions** – FP1/FP2/FP3, Sprint Qualifying, Sprint, Qualifying and Race with local times, live countdowns, `LIVE` and `DONE` badges.
- 🔴 **Full calendar** – every round, sprint weekends flagged with an `S`, past races dimmed, next race highlighted, auto-scrolling.
- 🔴 **Drivers' & constructors' standings** – team colours, gaps to the leader, points bars.
- 🔴 **Detail panels** – tap a row for age, height, nationality, titles, wins, podiums, poles (drivers) or base, principal, power unit, titles, chassis (teams).
- 🔴 **News** – polls the official F1 RSS feed; a pulsing red dot says *"3 NEWS, TAP TO READ"*, the reader crawls title + description Star-Wars style. Read state survives reboots.
- 🔴 **Podium panels** – from the end of qualifying until lights-out the default screen is the **qualifying top 3** (with the race countdown still visible); for the day after a race it is the **race podium**. After the final race both standings open with a champion podium.
- 🔴 **Season-end mode** – after the final race only the standings stay (with a `CHAMPION` tag) until the next calendar is published, then everything returns by itself.
- 🟢 **Self-updating data** – a GitHub Action rebuilds the calendar and standings every 30 minutes; profile data is refreshed with a saved AI-agent prompt.

---

## 📸 Screenshots

> ⚪ Captured **from the real board**: a debug build can freeze animation time, fake the date and dump the framebuffer over USB (see [Screenshots tool](#-regenerating-these-screenshots)). Dates differ per shot on purpose, to show every state.

### 🎬 Boot & connecting
| Start lights | Logo reveal |
|:--:|:--:|
| ![Boot lights](docs/screens/boot-lights.png) | ![Logo reveal](docs/screens/boot-logo.png) |
| **Connecting** (Wi-Fi → time → data) | **No signal** (retrying) |
| ![Connecting](docs/screens/connecting.png) | ![No signal](docs/screens/no-signal.png) |

### 🏎️ Race weekend
| Countdown to the next GP | Race weekend sessions |
|:--:|:--:|
| ![Next GP](docs/screens/next-gp.png) | ![Sessions](docs/screens/sessions.png) |
| **Lights out!** | **Race live** (elapsed timer) |
| ![Lights out](docs/screens/lights-out.png) | ![Race live](docs/screens/race-live.png) |

### 🏆 Podium panels
| Qualifying top 3 (until lights-out, countdown stays) | Race podium (the day after) |
|:--:|:--:|
| ![Qualifying podium](docs/screens/podium-quali.png) | ![Race podium](docs/screens/podium-race.png) |

### 📊 Calendar & standings
| Calendar | Drivers |
|:--:|:--:|
| ![Calendar](docs/screens/calendar.png) | ![Drivers](docs/screens/drivers.png) |
| **Constructors** | **Driver detail** (tap a row) |
| ![Constructors](docs/screens/constructors.png) | ![Driver detail](docs/screens/detail-driver.png) |
| **Team detail** (tap a row) | **News reader** |
| ![Team detail](docs/screens/detail-team.png) | ![News reader](docs/screens/news-reader.png) |

### 🏁 After the final race (season-over mode)
| Drivers' champion podium | Constructors' champion podium |
|:--:|:--:|
| ![Season over drivers](docs/screens/season-over-drivers.png) | ![Season over constructors](docs/screens/season-over-constructors.png) |

---

## 🧭 Using it: views & gestures

| Gesture | What happens |
|---|---|
| 👈 **Swipe left** | Next view |
| 👉 **Swipe right** | Previous view |
| ☝️ **Swipe up / down** | Scroll the calendar or drivers list by hand (auto-scroll pauses for 10 s) |
| 👆 **Tap** on the bottom strip (or any non-standings view) | Open the next unread news item; tap again to close it and count it as read |
| 👆 **Tap a row** in Drivers / Constructors | Open that driver's / team's detail panel |
| 👈👉 **Swipe inside a detail panel** | Previous / next driver or team |

**View order** (it wraps around):

```
 🏎  NEXT GP  ──►  🕒 SESSIONS  ──►  📅 CALENDAR  ──►  🧑‍✈️ DRIVERS  ──►  🛞 CONSTRUCTORS  ──┐
   ▲                                                                                      │
   └──────────────────────────────────────────────────────────────────────────────────────┘
```

> 🟠 **Season over?** When no race is left, the first three views disappear and you only get **Drivers** and **Constructors** (page dots show 2). They return automatically once a future race shows up in `data/f1.json`.

⚪ The **LIVE / OFFLINE** dot in the top-right shows whether the last data poll worked; the board keeps counting down from cached data when offline.

---

## 🔵 Hardware

| Item | Value |
|---|---|
| Board | **Waveshare ESP32-C6-Touch-LCD-1.47** (RISC-V 160 MHz, Wi-Fi 6 on 2.4 GHz, BLE 5) |
| Display | 172×320, 262K colours, **JD9853** controller (driven as ST7789 with a 34 px column offset) |
| Touch | **AXS5106L** capacitive, I²C address `0x63` |
| Orientation | landscape **320×172**, mirrored (`rotation 7`) |

**Pin map** (from Waveshare's docs, defined in `src/config.h`):

| Function | GPIO | | Function | GPIO |
|---|:--:|---|---|:--:|
| LCD SCLK | 1 | | Touch SDA | 18 |
| LCD MOSI | 2 | | Touch SCL | 19 |
| LCD CS | 14 | | Touch RST | 20 |
| LCD DC | 15 | | Touch INT | 21 |
| LCD RST | 22 | | | |
| LCD backlight | 23 | | | |

🟠 The *non-touch* ESP32-C6-LCD-1.47 uses **different pins and an ST7789**. Don't mix the two up.

---

## 🚀 Quick start

### 1️⃣ Install the tools 🔵

```bash
brew install platformio          # macOS; or: pip install platformio
git clone https://github.com/CiaccoDavide/f1-countdown-esp32-c6.git
cd f1-countdown-esp32-c6
```

### 2️⃣ Add your Wi-Fi credentials 🔵

```bash
cp src/secrets.example.h src/secrets.h
$EDITOR src/secrets.h            # set WIFI_SSID and WIFI_PASS
```

🟠 `src/secrets.h` is **git-ignored on purpose**. Never commit it. The ESP32-C6 only does **2.4 GHz** Wi-Fi.

### 3️⃣ Build 🔴

```bash
pio run
```

The first build downloads the pioarduino platform (needed for ESP32-C6 Arduino support) and the libraries, so give it a few minutes.

### 4️⃣ Flash 🔵

Plug the board in with a **data-capable** USB-C cable and find its port:

```bash
pio device list                  # look for /dev/cu.usbmodemXXXX
pio run -t upload --upload-port /dev/cu.usbmodemXXXX
```

If no port shows up: try another cable (many are charge-only), another USB port, or put the board in download mode — **hold BOOT, plug in USB, release BOOT**.

### 5️⃣ Watch it live 🔵

```bash
pio device monitor -p /dev/cu.usbmodemXXXX      # 115200 baud
```

You should see lines like `GET -> 200`, `f1: 23 races, 25 drivers, 11 teams`, `news: 10 items, N unread`, `profiles: 25 drivers, 11 teams`.

---

## ⚙️ Configuration reference

All knobs live in 🔴 `src/config.h` (secrets in `src/secrets.h`).

| Setting | Default | What it does |
|---|---|---|
| `WIFI_SSID`, `WIFI_PASS` | *(secrets.h)* | Wi-Fi credentials |
| `ENDPOINT_URL` | raw `data/f1.json` | calendar + sessions + standings |
| `POLL_INTERVAL_MS` | 15 min | how often `f1.json` is re-fetched |
| `NEWS_URL` | `formula1.com/en/latest/all.xml` | RSS feed |
| `NEWS_POLL_MS` | 30 min | news polling interval |
| `NEWS_MAX_ITEMS` | 10 | items kept in memory |
| `NEWS_INITIAL_UNREAD` | 3 | on the very first run only the newest N items are "unread" |
| `PROFILES_URL` | raw `data/profiles.json` | driver/team details |
| `PROFILES_POLL_MS` | 24 h | profile re-fetch interval |
| `NTP_SERVER` | `pool.ntp.org` | clock sync |
| `TZ_INFO` | `CET-1CEST,M3.5.0,M10.5.0/3` | POSIX timezone for **displayed** times (Europe/Rome). Change it for your city, e.g. `GMT0BST,M3.5.0/1,M10.5.0` for London |
| `TOUCH_SWAP_XY`, `TOUCH_INVERT_X/Y` | `1`, `0`, `0` | maps touch coordinates to the mirrored landscape screen |
| `TOUCH_DEBUG` | `1` | print raw touch coordinates on serial (set `0` once everything works) |
| `PANEL_BGR` (`src/theme.h`) | `1` | this panel shows red/blue swapped, so colours are built BGR. Flip to `0` if reds look blue on another unit |

🔵 Build flags (`platformio.ini`): USB-CDC on boot (serial over the USB-C port) and the **`huge_app.csv` partition** (the default 1.3 MB app slot was 99 % full).

---

## 🧠 How it works

```mermaid
flowchart LR
    subgraph GH["🟢 GitHub"]
      ACT["Action (every 30 min)<br/>tools/build_f1_json.py"] --> F1["🟡 data/f1.json"]
      AGENT["🤖 You + agent prompt<br/>prompts/refresh-profiles.md"] --> PR["🟡 data/profiles.json"]
    end
    JOLPICA["Jolpica F1 API"] --> ACT
    RSS["formula1.com RSS"] --> BOARD
    F1 -->|raw URL, 15 min| BOARD
    PR -->|raw URL, 24 h| BOARD
    subgraph BOARD["🔴 ESP32-C6"]
      NET["net task<br/>(Wi-Fi, NTP, HTTPS)"] --> UI["UI loop 30 fps<br/>canvas → panel"]
      TOUCH["touch gestures"] --> UI
    end
```

- 🔴 **Rendering** – everything is drawn into a 320×172 RGB565 framebuffer (≈110 KB) and flushed to the panel, so animation is flicker-free. Backgrounds, glow, fades and the logo (an 8-bit alpha mask) are blended per pixel.
- 🔴 **Threads** – a FreeRTOS **net task** does all the networking (so animations never freeze during a fetch) and publishes data under a mutex; the Arduino `loop()` handles touch + drawing.
- 🔴 **Time** – NTP gives UTC; the data files are all UTC; local times are displayed through `TZ_INFO`.
- 🔴 **"Next GP"** – the first race whose start + 3 h is still in the future (so you keep seeing the race while it's on). At zero you get *LIGHTS OUT*, then *RACE LIVE* with an elapsed timer.
- 🔴 **Touch** – the AXS5106L is polled over I²C every 15 ms. A swipe fires as soon as the finger travels ≥ 40 px (horizontal) / 30 px (vertical); a short, still touch is a tap.
- 🔴 **TLS** – certificate checking is **disabled** (`setInsecure()`) to keep things simple; all fetched data is public.
- ⚪ Typical memory: ~82 KB RAM used, ~160 KB heap free after all fetches; flash ~42 % of the 3 MB app partition.

---

## 🟡 The data files

### `data/f1.json` — calendar + standings *(generated, don't edit by hand)*

```jsonc
{
  "season": 2026, "standings_season": 2026,
  "races":   [{"r":23,"name":"Abu Dhabi GP","loc":"Abu Dhabi","circuit":"ae-2009",
               "race":"2026-12-06T13:00:00Z","fp1":"…","fp2":"…","fp3":"…","q":"…"}],
  "drivers": [{"p":1,"code":"ANT","name":"ANTONELLI","team":"mercedes","pts":402}],
  "teams":   [{"p":1,"id":"mercedes","name":"Mercedes","pts":666}]
}
```

Sprint weekends carry `sq` (sprint qualifying) and `s` (sprint) instead of FP2/FP3. `circuit` is the id used by `src/circuits.h`. `standings_season` differs from `season` between a season's end and the first points of the next one (the board then shows the last final standings).

### `data/profiles.json` — details for the tap panels *(agent-maintained)*

Drivers keyed by `code` (`ANT`), teams keyed by constructor `id` (`red_bull`). Unknown values are `null` and render as `--` on screen. Age is **computed on the device** from `dob`, so it never goes stale. Schema: see [`prompts/refresh-profiles.md`](prompts/refresh-profiles.md).

⚪ Currently **driver weights are all `null`** (sources disagree/don't publish them) and a handful of heights/team stats are empty on purpose: *no guessing*.

---

## 🟢 Maintaining the project

### 🔁 Calendar & standings (automatic)

`.github/workflows/update-f1-data.yml` runs **every 30 minutes** (and on demand), executes `tools/build_f1_json.py`, and commits `data/f1.json` **only if it changed**.

```bash
python3 -I tools/build_f1_json.py            # run it locally
gh workflow run update-f1-data.yml           # trigger the Action now
gh run list --workflow update-f1-data.yml    # check recent runs
```

What the script does across seasons: it reads Jolpica's `current` season; when every race is in the past it probes `/{season+1}` and switches to the new calendar the moment it exists; if the new season has no standings yet it keeps the previous season's final standings.

🟠 **Raw-GitHub caching:** after pushing a brand-new file, `raw.githubusercontent.com` may serve a cached **404** for several minutes. The board just retries (10 min). Fetching by commit SHA works immediately for debugging.

### 🧑‍✈️ Driver & team profiles (manual, with an AI agent)

Run this **after the final race**, **when the next grid is confirmed**, and **mid-season**:

1. Open an agent that can browse the web and edit files in this repo (e.g. Claude Code).
2. Give it: *"Follow `prompts/refresh-profiles.md`."*
3. It researches, writes `data/profiles.json`, and runs the validator:
   ```bash
   python3 -I tools/validate_profiles.py     # must print OK
   ```
4. Review `git diff data/profiles.json`, commit (`Update profiles`) and push. The board picks it up within 24 h (reboot it to fetch instantly).

The validator checks types, ASCII-only text, plausible ranges, source URLs, and that **every driver/team in `data/f1.json` has an entry**.

### 🏟️ A new circuit appears (or you want different outlines)

```bash
curl -L -o /tmp/f1-circuits.geojson \
  https://raw.githubusercontent.com/bacinger/f1-circuits/master/f1-circuits.geojson
# add the circuit to WANT/SHORT in tools/gen_circuits.py and to CIRCUIT in tools/build_f1_json.py
python3 -I tools/gen_circuits.py /tmp/f1-circuits.geojson     # regenerates src/circuits.h
```

If a race's `circuit` id is unknown, the board shows "NO TRACK DATA" instead of an outline.

### 🖼️ Regenerate the logo (rarely needed)

```bash
brew install librsvg imagemagick
python3 -I tools/gen_logo.py       # tools/f1.svg → src/assets_logo.h (two alpha-mask sizes)
```

### 🎨 Team colours

New or renamed constructor? Add its `id` to `teamColor()` in `src/ui.cpp` (unknown teams fall back to grey).

### 🔐 Secrets hygiene

Only `src/secrets.example.h` is tracked. If you ever commit real credentials by mistake, **change your Wi-Fi password** — rewriting git history doesn't un-leak a public repo.

---

## 🔴 Hacking on the firmware

| I want to… | Look at |
|---|---|
| Change colours / palette | `src/theme.h` |
| Tweak a screen's layout | `src/ui.cpp` → `viewNext`, `viewSessions`, `viewCalendar`, `viewDrivers`, `viewTeams`, `screenDetail`, `screenReader` |
| Change scroll speed / linger times | `listOffset()` (lists) and the `ENTRY/LINGER/SPEED/PAUSE_END` constants in `screenReader()` |
| Change gesture thresholds | `touch_poll()` in `src/touch.cpp` (40 px / 30 px) |
| Add a data field | `tools/build_f1_json.py` → `src/f1data.*` parser → the view that shows it |
| Change polling intervals | `src/config.h` |

### 🧪 Test without waiting for the real calendar

Pretend it's later by shifting the clock (seconds) at build time:

```bash
# +8 days → past the final race → standings-only "season over" mode
PLATFORMIO_BUILD_FLAGS="-DDEBUG_TIME_OFFSET=691200" pio run -t upload --upload-port /dev/cu.usbmodemXXXX
```

🟠 **Reflash a normal build afterwards** — the flag is baked into the flashed firmware, so the board keeps living in the future (and will show "season over") until you do.

### 📸 Regenerating these screenshots

A firmware built with `-DDEBUG_CONSOLE` exposes a tiny serial console (`now <epoch>`, `view <n>`, `detail <kind> <idx>`, `freeze <ms>`, `snap`, …) used by `tools/screenshots.py` to dump the framebuffer and turn it into PNGs.

```bash
PLATFORMIO_BUILD_FLAGS="-DDEBUG_CONSOLE" pio run -t upload --upload-port /dev/cu.usbmodemXXXX
python3 -m venv /tmp/venv && /tmp/venv/bin/pip install pyserial pillow
/tmp/venv/bin/python tools/screenshots.py /dev/cu.usbmodemXXXX     # writes docs/screens/*.png
pio run -t upload --upload-port /dev/cu.usbmodemXXXX                # 🟠 reflash a NORMAL build afterwards
```

Screenshots make layout regressions obvious (overlapping text, clipped rows) — re-take them after UI changes.

### ✅ Verification checklist after changes

- [ ] `pio run` builds; RAM/flash look sane
- [ ] Serial shows `GET -> 200`, `f1:`, `news:`, `profiles:` lines
- [ ] Swipe left/right cycles views, in the right direction
- [ ] Tap a standings row → panel; tap → closes; tap the bottom strip → news
- [ ] Lists never overlap header/footer
- [ ] Colours look right (reds are red!)

---

## 🩺 Troubleshooting

| Symptom | Likely cause → fix |
|---|---|
| 🔌 **No `/dev/cu.usbmodem*` port** | Charge-only cable, bad port/hub. Try another cable; hold **BOOT** while plugging in. `ioreg -p IOUSB -l \| grep -i jtag` shows whether macOS sees the board at all. |
| 🔴 **Everything red looks blue** (or vice-versa) | Panel colour order. Flip `PANEL_BGR` in `src/theme.h`. |
| 🪞 **Image mirrored / upside-down** | Change the `rotation` argument in `ui_begin()` (`src/ui.cpp`): 1 = landscape, 3 = landscape rotated 180°, 7 = the current mirrored landscape (5 is the other mirrored variant). |
| 👆 **Swipe goes the wrong way / taps hit the wrong row** | Toggle `TOUCH_SWAP_XY` / `TOUCH_INVERT_X` / `TOUCH_INVERT_Y` in `src/config.h`; with `TOUCH_DEBUG 1` the serial monitor prints raw and mapped coordinates. |
| 📶 **Stuck on "NO SIGNAL – RETRYING"** | Wrong credentials, 5 GHz-only network, or no internet. Check `src/secrets.h`. |
| 🕳️ **`GET -> 404` for a data file** | File not pushed yet, or raw-GitHub cached a 404 — wait a few minutes. |
| ⏱️ **Times are off by an hour** | `TZ_INFO` doesn't match your timezone / DST rules. |
| 🗞️ **News never shows a badge** | All items already read (state is stored in flash), or the feed is unreachable. First run marks only the newest 3 as unread. |
| 🧱 **Build error about flash size** | Keep `board_build.partitions = huge_app.csv`. |
| ❄️ **UI feels frozen during fetches** | It shouldn't — networking runs in its own task. If it does, check the free heap in the serial log (`poll OK, heap …`); low heap makes TLS fetches fail. |
| `ssl_client … Certificate verification was skipped` in the log | Expected: TLS verification is deliberately off. |

---

## 🗂️ Project layout

```
.
├── 🔵 platformio.ini              # board, platform, libs, partition table, USB-CDC flags
├── 🔴 src/
│   ├── main.cpp                   # setup/loop, net task, data snapshots, gesture routing
│   ├── ui.cpp / ui.h              # canvas renderer: boot, connect, all views, reader, panels
│   ├── theme.h                    # colour palette (+ PANEL_BGR switch)
│   ├── f1data.cpp / .h            # races, standings & profile models + JSON parsing
│   ├── news.cpp / .h              # RSS fetch/parse, unread tracking (NVS)
│   ├── touch.cpp / .h             # AXS5106L driver + tap/swipe detection
│   ├── config.h                   # all tunables
│   ├── secrets.h                  # 🔒 your Wi-Fi (git-ignored)   ·  secrets.example.h = template
│   ├── assets_logo.h              # generated – F1 logo alpha masks
│   └── circuits.h                 # generated – 25 circuit outlines
├── 🟡 data/
│   ├── f1.json                    # generated by the Action
│   └── profiles.json              # produced by the agent prompt
├── 🟢 tools/
│   ├── build_f1_json.py           # Jolpica → data/f1.json
│   ├── validate_profiles.py       # profiles.json checker
│   ├── gen_circuits.py            # GeoJSON → src/circuits.h
│   ├── gen_logo.py + f1.svg       # SVG → src/assets_logo.h
│   ├── screenshots.py             # board → docs/screens/*.png (needs a -DDEBUG_CONSOLE build)
├── 🖼️ docs/screens/               # README screenshots, captured from the real board
├── 🟢 prompts/refresh-profiles.md # the agent prompt for profile refreshes
└── 🟢 .github/workflows/update-f1-data.yml
```

---

## ⚖️ Credits & legal

- 🟡 Schedule & standings: [Jolpica F1 API](https://github.com/jolpica/jolpica-f1) (Ergast-compatible, free).
- 🟡 News: official Formula 1 RSS feed.
- 🟢 Circuit outlines: [bacinger/f1-circuits](https://github.com/bacinger/f1-circuits) (MIT).
- 🔴 Graphics: [Arduino_GFX](https://github.com/moononournation/Arduino_GFX), JSON: [ArduinoJson](https://arduinojson.org/).
- 🔴 Touch protocol reference: Waveshare's AXS5106L Arduino library (via the `axs5106l` Rust port).
- ⚠️ **F1, FORMULA 1, the F1 logo and related marks are trademarks of Formula One Licensing BV.** The logo (from Wikimedia Commons) is used here for a personal, non-commercial, unofficial fan project. Don't redistribute devices or builds that present themselves as official.
- Driver/team facts in `data/profiles.json` come from public sources listed per entry (`sources`); double-check before relying on them.

<div align="center">

**Lights out and away we go! 🏁**

</div>
