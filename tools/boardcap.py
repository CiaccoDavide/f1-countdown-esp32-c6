"""Helpers to talk to a board running a firmware built with -DDEBUG_CONSOLE (see src/main.cpp).

Used by tools/screenshots.py and tools/record_gifs.py."""
import calendar, time
import serial
from PIL import Image


def ep(s):
    """'2026-12-03T10:14:07Z' -> epoch seconds"""
    return calendar.timegm(time.strptime(s, "%Y-%m-%dT%H:%M:%SZ"))


class Board:
    def __init__(self, port):
        self.ser = serial.Serial(port, 115200, timeout=0.2)

    def send(self, cmd, wait=0.0, timeout=5):
        self.ser.reset_input_buffer()
        self.ser.write((cmd + "\n").encode())
        end = time.time() + timeout
        while time.time() < end:
            if self.ser.readline().strip() == b"OK":
                break
        time.sleep(wait)

    def grab(self, tries=4):
        """Return the current 320x172 framebuffer as an RGB PIL image (true colours)."""
        for _ in range(tries):
            try:
                return self._grab()
            except AssertionError as e:
                print("retry:", e)
                time.sleep(1)
        raise SystemExit("snapshot failed")

    def _grab(self):
        self.ser.reset_input_buffer()
        self.ser.write(b"snap\n")
        w = h = None
        rows = []
        end = time.time() + 60
        while time.time() < end:
            line = self.ser.readline().decode(errors="ignore").strip()
            if line.startswith("SNAP-END"):
                break
            if line.startswith("SNAP "):
                _, w, h = line.split()
                w, h = int(w), int(h)
                continue
            if w and len(line) == w * 4 and all(c in "0123456789ABCDEF" for c in line):
                rows.append(line)
        assert w and len(rows) == h, f"got {len(rows)} rows"
        img = Image.new("RGB", (w, h))
        px = img.load()
        for y, row in enumerate(rows):
            for x in range(w):
                v = int(row[x * 4:x * 4 + 4], 16)
                # firmware builds colours as BGR for this panel: high 5 bits = blue, low 5 bits = red
                b = (v >> 11) & 31
                g = (v >> 5) & 63
                r = v & 31
                px[x, y] = ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))
        return img
