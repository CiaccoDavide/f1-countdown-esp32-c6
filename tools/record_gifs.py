#!/usr/bin/env python3
"""Record animated GIFs from a board running a firmware built with -DDEBUG_CONSOLE.

The board's animation clock is frozen and advanced frame by frame (`freeze <ms>`), so the GIFs are
smooth and deterministic even though each frame is transferred over USB serial.

  PLATFORMIO_BUILD_FLAGS="-DDEBUG_CONSOLE" pio run -t upload --upload-port /dev/cu.usbmodemXXXX
  /tmp/venv/bin/python tools/record_gifs.py /dev/cu.usbmodemXXXX [name ...]   # writes docs/gifs/*.gif

Reflash a normal build afterwards (without the flag)."""
import os, sys, time
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from boardcap import Board, ep

PORT = sys.argv[1]
ONLY = set(sys.argv[2:])
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "docs", "gifs")
os.makedirs(OUT, exist_ok=True)
board = Board(PORT)
send = board.send
PODIUM, NEXT, SESS, CAL, DRV, TEAMS = range(6)
F0 = 100000          # starting animation time (ms)
SETTLE = 0.12        # let the firmware render at least one frame after a clock change
SCALE = 2


def save_gif(name, frames):
    """frames: list of (PIL image, duration_ms)"""
    imgs = [f.resize((320 * SCALE, 172 * SCALE), Image.NEAREST).quantize(colors=128, dither=Image.Dither.NONE)
            for f, _ in frames]
    path = os.path.join(OUT, name + ".gif")
    imgs[0].save(path, save_all=True, append_images=imgs[1:], duration=[d for _, d in frames],
                 loop=0, optimize=True, disposal=1)
    print(f"saved {name}.gif ({len(frames)} frames, {os.path.getsize(path) // 1024} KB)")


def run_screen(now, view=None):
    send("netlive"); send("freeze %d" % F0); send("phase 3 9000"); send("nodetail"); send("noreader")
    send("now %d" % ep(now), 0.7)
    if view is not None:
        send("view %d" % view, 0.4)


def stepped(n, step_ms, per_frame=None, start=F0, duration=None):
    out = []
    for i in range(n):
        t = start + i * step_ms
        send("freeze %d" % t)
        if per_frame:
            per_frame(i, t)
        time.sleep(SETTLE)
        out.append((board.grab(), duration or step_ms))
        print(f"  frame {i + 1}/{n}", end="\r")
    print()
    return out


def wanted(name):
    return not ONLY or name in ONLY


# 1. Boot sequence: start lights -> logo -> connection steps
if wanted("boot"):
    send("netlive"); send("freeze %d" % F0); send("net 0 0 0"); send("phase 0 0", 0.3)
    def boot_step(i, t):
        ms = t - F0
        if ms >= 5000: send("net 2 0 0")
        elif ms >= 4200: send("net 1 0 0")
    save_gif("boot", stepped(58, 100, boot_step))

# 2. Live countdown ticking
if wanted("countdown"):
    base = ep("2026-12-03T10:14:55Z")
    run_screen("2026-12-03T10:14:55Z", NEXT)
    last = [None]
    def tick(i, t):
        sec = base + (t - F0) // 1000
        if sec != last[0]:
            send("now %d" % sec); last[0] = sec
    save_gif("countdown", stepped(40, 100, tick))

# 3. Swiping through the views
if wanted("views"):
    run_screen("2026-12-03T10:14:55Z", NEXT)
    frames = [(board.grab(), 1200)]
    t = F0
    for _ in range(5):
        send("freeze %d" % t); send("nav 1")
        for k in range(1, 8):
            send("freeze %d" % (t + k * 45)); time.sleep(SETTLE)
            frames.append((board.grab(), 45))
        t += 600
        send("freeze %d" % t); time.sleep(SETTLE)
        frames.append((board.grab(), 1200))
        print("  view", _ + 1, end="\r")
    print()
    save_gif("views", frames)

# 4. News reader crawl
if wanted("news-reader"):
    run_screen("2026-11-29T14:00:00Z", NEXT)
    send("reader", 0.3)
    save_gif("news-reader", stepped(58, 160))
    send("noreader")

# 5. Calendar auto-scroll
if wanted("calendar"):
    run_screen("2026-05-10T09:00:00Z", CAL)
    save_gif("calendar", stepped(50, 180))

# 6. Season-end drivers: podium header scrolls away
if wanted("season-over"):
    run_screen("2026-12-10T12:00:00Z", DRV)
    save_gif("season-over", stepped(50, 180))

send("live")
print("done")
