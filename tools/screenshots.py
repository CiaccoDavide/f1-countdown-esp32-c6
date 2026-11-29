#!/usr/bin/env python3
"""Capture README screenshots from a real board running a firmware built with -DDEBUG_CONSOLE.

  PLATFORMIO_BUILD_FLAGS="-DDEBUG_CONSOLE" pio run -t upload --upload-port /dev/cu.usbmodemXXXX
  python3 -m venv /tmp/venv && /tmp/venv/bin/pip install pyserial pillow
  /tmp/venv/bin/python tools/screenshots.py /dev/cu.usbmodemXXXX

The debug console (src/main.cpp) can freeze animation time, fake the current date, jump to a view and dump
the framebuffer. Reflash a normal build afterwards (without the flag)."""
import os, sys, time
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from boardcap import Board, ep

PORT = sys.argv[1]
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "docs", "screens")
os.makedirs(OUT, exist_ok=True)
board = Board(PORT)
send = board.send

def snap(name):
    img = board.grab().resize((320 * 3, 172 * 3), Image.NEAREST)
    framed = Image.new("RGB", (img.width + 32, img.height + 32), (24, 24, 28))
    framed.paste(img, (16, 16))
    mask = Image.new("L", framed.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, framed.width - 1, framed.height - 1], 28, fill=255)
    out = Image.new("RGBA", framed.size, (0, 0, 0, 0)); out.paste(framed, (0, 0), mask)
    out.save(os.path.join(OUT, name + ".png"), optimize=True)
    print("saved", name)

FREEZE = 100500   # even/odd choice makes blinking separators "on"
def run_screen(name, now, view=None, extra=(), wait=0.5):
    send("netlive"); send("freeze %d" % FREEZE); send("phase 3 9000"); send("nodetail")
    send("now %d" % ep(now), 0.7)
    if view is not None: send("view %d" % view, 0.4)
    for c in extra: send(c, 0.4)
    time.sleep(wait); snap(name)

PODIUM, NEXT, SESS, CAL, DRV, TEAMS = range(6)
time.sleep(12)   # let the board boot, connect and fetch data

# boot + connecting
send("freeze 100000")
send("phase 0 1500"); send("net 0 0 0", 0.4); snap("boot-lights")
send("phase 1 3600"); snap("boot-logo")
send("phase 1 7000"); send("net 0 0 0", 0.4); snap("connecting")
send("net 0 1 0", 0.4); snap("no-signal")

# main views
run_screen("next-gp", "2026-12-03T10:14:07Z", NEXT)
run_screen("lights-out", "2026-11-29T16:00:20Z", NEXT)
run_screen("race-live", "2026-11-29T16:41:05Z", NEXT)
run_screen("sessions", "2026-12-05T10:45:00Z", SESS)
run_screen("calendar", "2026-06-01T09:00:00Z", CAL)
run_screen("drivers", "2026-11-26T12:00:00Z", DRV)
run_screen("constructors", "2026-11-26T12:00:00Z", TEAMS)

# podium panels
run_screen("podium-quali", "2026-11-29T14:44:45Z", PODIUM)
run_screen("podium-race", "2026-11-22T12:00:00Z", PODIUM)

# season over: standings with champion podiums
run_screen("season-over-drivers", "2026-12-10T12:00:00Z", DRV)
run_screen("season-over-constructors", "2026-12-10T12:00:00Z", TEAMS)

# detail panels
run_screen("detail-driver", "2026-11-26T12:00:00Z", DRV, ["detail 1 1"])
run_screen("detail-team", "2026-11-26T12:00:00Z", TEAMS, ["detail 2 1"])

# news reader (needs real animation time)
send("nodetail"); send("live"); send("phase 3 9000"); time.sleep(0.5)
send("reader"); time.sleep(3.2); snap("news-reader"); send("noreader")
send("live")
print("done")
