#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "touch.h"

// AXS5106L: write reg 0x01, read 14 bytes: d[1]=touch count, point0: x=((d[2]&0xF)<<8)|d[3], y=((d[4]&0xF)<<8)|d[5]
static const uint8_t ADDR = 0x63;

static bool pressed = false, fired = false;
static int sx0, sy0, sx, sy;
static uint32_t t0, lastRead;
static int emptyReads = 0;
static int tapX = 0, tapY = 0;
int touch_tapX() { return tapX; }
int touch_tapY() { return tapY; }

void touch_begin() {
  pinMode(TP_RST, OUTPUT);
  digitalWrite(TP_RST, LOW); delay(20);
  digitalWrite(TP_RST, HIGH); delay(200);
  Wire.begin(TP_SDA, TP_SCL);
  Wire.setClock(400000);
}

static bool readPoint(int &x, int &y, bool &down) {
  Wire.beginTransmission(ADDR);
  Wire.write(0x01);
  if (Wire.endTransmission(true) != 0) return false;
  if (Wire.requestFrom((int)ADDR, 14) != 14) return false;
  uint8_t d[14];
  for (int i = 0; i < 14; i++) d[i] = Wire.read();
  down = d[1] != 0;
  if (down) {
    int rx = ((d[2] & 0x0F) << 8) | d[3];
    int ry = ((d[4] & 0x0F) << 8) | d[5];
#if TOUCH_SWAP_XY
    x = ry; y = rx;
#else
    x = rx; y = ry;
#endif
#if TOUCH_INVERT_X
    x = 319 - x;
#endif
#if TOUCH_INVERT_Y
    y = 171 - y;
#endif
#if TOUCH_DEBUG
    Serial.printf("touch raw x=%d y=%d -> %d,%d\n", rx, ry, x, y);
#endif
  }
  return true;
}

TouchEvent touch_poll() {
  uint32_t now = millis();
  if (now - lastRead < 15) return TE_NONE;
  lastRead = now;

  int x = 0, y = 0; bool down = false;
  if (!readPoint(x, y, down)) return TE_NONE;

  if (down) {
    emptyReads = 0;
    if (!pressed) { pressed = true; fired = false; sx0 = x; sy0 = y; t0 = now; }
    sx = x; sy = y;
    if (!fired) {
      int dx = sx - sx0, dy = sy - sy0;
      if (abs(dx) >= 40 && abs(dx) > abs(dy)) { fired = true; return dx < 0 ? TE_LEFT : TE_RIGHT; }
      if (abs(dy) >= 30 && abs(dy) > abs(dx)) { fired = true; return dy < 0 ? TE_UP : TE_DOWN; }
    }
  } else if (pressed && ++emptyReads >= 2) {
    pressed = false;
    if (!fired && abs(sx - sx0) < 25 && abs(sy - sy0) < 25 && now - t0 < 900) { tapX = sx; tapY = sy; Serial.printf("touch: tap at %d,%d\n", sx, sy); return TE_TAP; }
  }
  return TE_NONE;
}
