#include "ui.h"
#include <Arduino_GFX_Library.h>
#include <math.h>
#include "config.h"
#include "theme.h"
#include "assets_logo.h"
#include "circuits.h"

static const int W = 320, H = 172;

static Arduino_DataBus *bus;
static Arduino_GFX *panel;
static Arduino_Canvas *cv;
static uint16_t *fb;

static uint32_t t0;                 // boot time
static uint32_t dbgFreezeMs = 0;    // debug: >0 freezes animation time (screenshots / GIFs)
static inline uint32_t nowMs() { return dbgFreezeMs ? dbgFreezeMs : millis(); }
static uint32_t transStart = 0;     // when RUN transition started
enum Phase { P_BOOT, P_CONNECT, P_TRANS, P_RUN };
static Phase phase = P_BOOT;

// ---------- helpers ----------
static inline uint16_t blend(uint16_t bg, uint16_t fg, uint8_t a) {
  uint32_t s = a >> 3;
  uint32_t b = (bg | ((uint32_t)bg << 16)) & 0x07E0F81F;
  uint32_t f = (fg | ((uint32_t)fg << 16)) & 0x07E0F81F;
  uint32_t r = (((f - b) * s >> 5) + b) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}

static void blitMask(int x, int y, const uint8_t *mask, int w, int h, uint16_t color, int clipW = 9999, uint8_t amul = 255) {
  for (int j = 0; j < h; j++) {
    int py = y + j;
    if (py < 0 || py >= H) continue;
    for (int i = 0; i < w && i < clipW; i++) {
      int px = x + i;
      if (px < 0 || px >= W) continue;
      uint8_t a = mask[j * w + i];
      if (!a) continue;
      a = (a * amul) >> 8;
      uint16_t *p = &fb[py * W + px];
      *p = blend(*p, color, a);
    }
  }
}

static void paintBg(int y0, int y1) {
  for (int y = y0; y < y1; y++) {
    uint16_t *row = fb + y * W;
    for (int x = 0; x < W; x++) row[x] = (((x + y) & 3) == 0) ? C_BG1 : C_BG0;
    if (y < 14) {  // faint vignette at the top
      uint8_t a = 90 - y * 6;
      for (int x = 0; x < W; x++) row[x] = blend(row[x], 0, a);
    }
  }
}

static void drawBackground(uint32_t ms) { paintBg(0, H); (void)ms; }

static void scanline(uint32_t ms) {
  int y = (ms / 18) % (H + 40) - 20;
  for (int k = 0; k < 6; k++) {
    int yy = y + k;
    if (yy < 0 || yy >= H) continue;
    uint8_t a = 26 - k * 4;
    for (int x = 0; x < W; x++) { uint16_t *p = &fb[yy * W + x]; *p = blend(*p, C_WHITE, a); }
  }
}

static void text(int x, int y, const char *s, int size, uint16_t c) {
  cv->setTextSize(size);
  cv->setTextColor(c);
  cv->setCursor(x, y);
  cv->print(s);
}
static void textC(int cx, int y, const char *s, int size, uint16_t c) {
  int w = strlen(s) * 6 * size;
  text(cx - w / 2, y, s, size, c);
}

static void checker(uint32_t ms, int y, int h = 8) {
  int off = (ms / 60) % 16;
  for (int j = 0; j < h; j += 4)
    for (int x = -16; x < W; x += 4) {
      int cx = x + off;
      bool on = (((cx / 4) + (j / 4)) & 1);
      if (cx < 0 || cx + 4 > W) continue;
      cv->fillRect(cx, y + j, 4, 4, on ? C_DIM : C_BG0);
    }
}

// ---------- start lights ----------
static void light(int cx, int cy, int r, bool lit, bool strong = true) {
  cv->fillCircle(cx, cy, r + 2, RGB(4, 4, 6));
  cv->drawCircle(cx, cy, r + 2, C_DIM);
  if (lit) {
    cv->fillCircle(cx, cy, r + 4, C_RED_DIM);
    cv->fillCircle(cx, cy, r, strong ? C_RED : C_RED_MID);
    cv->fillCircle(cx - r / 3, cy - r / 3, r / 3, RGB(255, 140, 140));
  } else {
    cv->fillCircle(cx, cy, r, RGB(22, 6, 8));
    cv->drawCircle(cx, cy, r, RGB(40, 12, 14));
  }
}

static void gantry(int x, int y, int w, int h, int lit, bool flash, uint32_t ms) {
  cv->fillRoundRect(x, y, w, h, 8, RGB(12, 12, 16));
  cv->drawRoundRect(x, y, w, h, 8, C_DIM);
  int r = 9;
  int step = w / 5;
  bool on = !flash || ((ms / 250) & 1);
  for (int i = 0; i < 5; i++) light(x + step / 2 + i * step, y + h / 2, r, i < lit && on);
}

// ---------- seven-segment (slanted) ----------
static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
struct DigitStyle { int w, h, t, pitch; float shear; };
static const DigitStyle DS_BIG = {15, 46, 4, 19, 0.18f};

static void segQuad(const DigitStyle &st, float x0, float y0, float x1, float y1, int ox, int oy, uint16_t c) {
  auto sx = [&](float x, float y) { return (int)(ox + x + (st.h - y) * st.shear); };
  int ax = sx(x0, y0), bx = sx(x1, y0), cx = sx(x1, y1), dx = sx(x0, y1);
  int ay = oy + (int)y0, by = oy + (int)y1;
  cv->fillTriangle(ax, ay, bx, ay, cx, by, c);
  cv->fillTriangle(ax, ay, cx, by, dx, by, c);
}

static void digit(const DigitStyle &st, int ox, int oy, int d, uint16_t on) {
  const float w = st.w, h = st.h, t = st.t, m = h / 2;
  struct S { float x0, y0, x1, y1; } s[7] = {
    {2, 0, w - 2, t}, {w - t, 2, w, m - 1}, {w - t, m + 1, w, h - 2}, {2, h - t, w - 2, h},
    {0, m + 1, t, h - 2}, {0, 2, t, m - 1}, {2, m - t / 2, w - 2, m + t / 2}};
  uint8_t mask = SEG[d % 10];
  for (int i = 0; i < 7; i++)
    segQuad(st, s[i].x0, s[i].y0, s[i].x1, s[i].y1, ox, oy, (mask & (1 << i)) ? on : C_GHOST);
}

static void group(const DigitStyle &st, int ox, int oy, int v, uint16_t col, const char *label) {
  digit(st, ox, oy, (v / 10) % 10, col);
  digit(st, ox + st.pitch, oy, v % 10, col);
  text(ox + 2, oy + st.h + 6, label, 1, C_GREY);
}

static void sep(int x, int y, int h, uint32_t ms) {
  uint16_t c = ((ms / 500) & 1) ? C_RED : C_RED_MID;
  cv->fillRect(x + 4, y + h / 3 - 1, 3, 3, c);
  cv->fillRect(x + 1, y + 2 * h / 3 - 1, 3, 3, c);
}

// ---------- circuit ----------
static const Circuit *findCircuit(const char *id) {
  for (int i = 0; i < CIRCUIT_COUNT; i++) if (!strcmp(CIRCUITS[i].id, id)) return &CIRCUITS[i];
  return nullptr;
}

static void circuitPanel(const Circuit *c, int px, int py, int pw, int ph, uint32_t ms) {
  // brackets
  uint16_t b = C_GREY;
  int L = 9;
  cv->drawFastHLine(px, py, L, b); cv->drawFastVLine(px, py, L, b);
  cv->drawFastHLine(px + pw - L, py, L, b); cv->drawFastVLine(px + pw - 1, py, L, b);
  cv->drawFastHLine(px, py + ph - 1, L, b); cv->drawFastVLine(px, py + ph - L, L, b);
  cv->drawFastHLine(px + pw - L, py + ph - 1, L, b); cv->drawFastVLine(px + pw - 1, py + ph - L, L, b);

  const int S = 78;
  int ox = px + (pw - S) / 2, oy = py + 10;
  if (!c) {
    textC(px + pw / 2, py + 40, "NO TRACK", 1, C_GREY);
    textC(px + pw / 2, py + 52, "DATA", 1, C_GREY);
    return;
  }
  int n = c->n;
  uint8_t maxx = 0, maxy = 0;
  for (int i = 0; i < n; i++) { maxx = max(maxx, c->xy[2 * i]); maxy = max(maxy, c->xy[2 * i + 1]); }
  int ax = ox + (S - maxx * S / 255) / 2, ay = oy + (S - maxy * S / 255) / 2;
  auto X = [&](int i) { return ax + c->xy[2 * i] * S / 255; };
  auto Y = [&](int i) { return ay + c->xy[2 * i + 1] * S / 255; };

  // glow + line
  for (int i = 0; i + 1 < n; i++) {
    int x0 = X(i), y0 = Y(i), x1 = X(i + 1), y1 = Y(i + 1);
    cv->drawLine(x0 + 1, y0, x1 + 1, y1, C_RED_DIM);
    cv->drawLine(x0, y0 + 1, x1, y1 + 1, C_RED_DIM);
    cv->drawLine(x0 - 1, y0, x1 - 1, y1, C_RED_DIM);
    cv->drawLine(x0, y0 - 1, x1, y1 - 1, C_RED_DIM);
  }
  for (int i = 0; i + 1 < n; i++) cv->drawLine(X(i), Y(i), X(i + 1), Y(i + 1), C_RED);

  // start/finish marker
  cv->fillRect(X(0) - 2, Y(0) - 2, 4, 4, C_WHITE);

  // car with trail along path (by arclength)
  float segLen[64]; float total = 0;
  for (int i = 0; i + 1 < n; i++) { segLen[i] = hypotf(X(i + 1) - X(i), Y(i + 1) - Y(i)); total += segLen[i]; }
  if (total > 1) {
    float d = fmodf(ms / 7000.0f, 1.0f) * total;
    for (int k = 7; k >= 0; k--) {
      float dd = d - k * 3.0f; if (dd < 0) dd += total;
      float acc = 0; int i = 0;
      while (i + 1 < n - 1 && acc + segLen[i] < dd) { acc += segLen[i]; i++; }
      float f = segLen[i] > 0 ? (dd - acc) / segLen[i] : 0;
      int cx = X(i) + (int)((X(i + 1) - X(i)) * f), cy = Y(i) + (int)((Y(i + 1) - Y(i)) * f);
      if (k == 0) { cv->fillCircle(cx, cy, 3, C_RED_MID); cv->fillCircle(cx, cy, 2, C_WHITE); }
      else cv->fillRect(cx - 1, cy - 1, 2, 2, blend(C_RED, C_WHITE, 255 - k * 30));
    }
  }
  textC(px + pw / 2, py + ph - 14, c->name, 1, C_GREY);
}

// ---------- screens ----------
static void topBar(const UiModel &m, uint32_t ms, const char *title) {
  blitMask(8, 7, LOGO_SMALL, LOGO_SMALL_W, LOGO_SMALL_H, C_RED);
  char t[20]; strncpy(t, title, 15); t[15] = 0;
  for (char *p = t; *p; p++) *p = toupper(*p);
  text(72, 6, t, 2, C_WHITE);
  bool off = !m.lastOk;
  const char *st = off ? "OFFLINE" : "LIVE";
  uint16_t sc = off ? C_RED : C_GREEN;
  int w = strlen(st) * 6;
  cv->fillCircle(W - 10, 13, 3, ((ms / 600) & 1) || off ? sc : blend(sc, C_BG0, 140));
  text(W - 18 - w, 9, st, 1, sc);
  // accent line with angled cap and moving highlight
  cv->fillRect(0, 26, W - 40, 2, C_RED);
  cv->fillTriangle(W - 40, 26, W - 40, 28, W - 28, 26, C_RED);
  int hx = (ms / 5) % (W + 40) - 20;
  for (int i = 0; i < 20; i++) {
    int x = hx + i; if (x < 0 || x >= W - 40) continue;
    uint16_t *p = &fb[26 * W + x]; *p = blend(*p, C_WHITE, i * 12);
    p = &fb[27 * W + x]; *p = blend(*p, C_WHITE, i * 12);
  }
}

static void badge(const UiModel &m, uint32_t ms) {
  if (m.unread <= 0) return;
  uint8_t a = 120 + (uint8_t)(135 * (0.5f + 0.5f * sinf(ms / 250.0f)));
  cv->fillCircle(13, 163, 5, blend(C_BG0, C_RED, a / 2));
  cv->fillCircle(13, 163, 3, blend(C_BG0, C_RED, a));
  char b[40]; snprintf(b, sizeof(b), "%d NEWS, TAP TO READ", m.unread);
  if (m.unread == 1) snprintf(b, sizeof(b), "1 NEWS, TAP TO READ");
  text(24, 159, b, 1, C_WHITE);
}

// ---------- news reader (vertical "crawl") ----------
static uint32_t readerStart = 0;
static bool readerWasOpen = false;
static const int RD_TOP = 30, RD_BOT = 150;          // scroll window between header and footer
static const int T_LH = 21, D_LH = 18;               // title / description line heights
static char tBuf[96], dBuf[420];
static const char *tLine[8], *dLine[28];
static int tLen[8], dLen[28], tN = 0, dN = 0;
static int contentH = 0;

static int wrapText(const char *src, char *buf, size_t bn, int cols, const char **lines, int *lens, int maxLines) {
  strlcpy(buf, src, bn);
  int n = 0;
  const char *p = buf;
  while (*p && n < maxLines) {
    while (*p == ' ') p++;
    if (!*p) break;
    int len = 0, lastSp = -1;
    while (p[len] && len < cols) { if (p[len] == ' ') lastSp = len; len++; }
    if (p[len] && lastSp > 0) len = lastSp;
    lines[n] = p; lens[n] = len; n++;
    p += len;
  }
  return n;
}

static void drawLineN(int x, int y, const char *s, int n, int size, uint16_t c) {
  char tmp[64]; n = min(n, 63);
  memcpy(tmp, s, n); tmp[n] = 0;
  text(x, y, tmp, size, c);
}

static void screenReader(const UiModel &m, uint32_t ms) {
  if (!readerWasOpen) {
    readerStart = ms; readerWasOpen = true;
    tN = wrapText(m.newsTitle, tBuf, sizeof(tBuf), 25, tLine, tLen, 8);   // size 2 -> 25 cols
    dN = wrapText(m.newsDesc, dBuf, sizeof(dBuf), 25, dLine, dLen, 28);   // size 2 -> 25 cols
    contentH = tN * T_LH + 22 + dN * D_LH;
  }
  const int win = RD_BOT - RD_TOP;
  uint32_t t = ms - readerStart;

  // offset of content relative to window top: starts below the window, slides in, lingers, then crawls up
  const uint32_t ENTRY = 900, LINGER = 3500, PAUSE_END = 3000;
  const int SPEED = 16;                                // px per second
  int maxScroll = max(0, contentH - win);
  uint32_t scrollMs = maxScroll * 1000u / SPEED;
  uint32_t cycle = ENTRY + LINGER + scrollMs + PAUSE_END;
  uint32_t c = t % cycle;
  int off;                                             // content y = RD_TOP - off
  if (c < ENTRY) { float p = c / (float)ENTRY; p = 1 - (1 - p) * (1 - p); off = (int)(-win * (1 - p)); }
  else if (c < ENTRY + LINGER) off = 0;
  else if (c < ENTRY + LINGER + scrollMs) off = (c - ENTRY - LINGER) * SPEED / 1000;
  else off = maxScroll;

  int y = RD_TOP - off;
  for (int i = 0; i < tN; i++, y += T_LH) {
    if (y + T_LH < RD_TOP || y > RD_BOT) continue;
    drawLineN(8, y + 2, tLine[i], tLen[i], 2, C_WHITE);
  }
  y += 4;
  cv->fillRect(8, y, 36, 2, C_RED);
  y += 12;
  for (int i = 0; i < dN; i++, y += D_LH) {
    if (y + D_LH < RD_TOP || y > RD_BOT) continue;
    drawLineN(8, y, dLine[i], dLen[i], 2, RGB(170, 175, 186));
  }

  // fade the text into the header/footer edges (crawl effect)
  const bool moving = c < ENTRY || (c >= ENTRY + LINGER && c < ENTRY + LINGER + scrollMs);
  const bool fadeTop = moving && off > 0, fadeBot = moving && off < maxScroll;
  for (int k = 0; k < 14; k++) {
    uint8_t a = 255 - k * 18;
    int yt = RD_TOP + k, yb = RD_BOT - 1 - k;
    for (int x = 0; x < W; x++) {
      if (fadeTop) { uint16_t *p = &fb[yt * W + x]; *p = blend(*p, C_BG0, a); }
      if (fadeBot) { uint16_t *p = &fb[yb * W + x]; *p = blend(*p, C_BG0, a); }
    }
  }

  // header + footer (opaque) so text never overlaps them
  cv->fillRect(0, 0, W, RD_TOP, C_BG0);
  blitMask(8, 7, LOGO_SMALL, LOGO_SMALL_W, LOGO_SMALL_H, C_RED);
  text(72, 6, "NEWS", 2, C_WHITE);
  char cnt[24]; snprintf(cnt, sizeof(cnt), "%d UNREAD", m.unread);
  text(W - 8 - strlen(cnt) * 6, 9, cnt, 1, C_RED);
  cv->fillRect(0, 26, W - 40, 2, C_RED);
  cv->fillTriangle(W - 40, 26, W - 40, 28, W - 28, 26, C_RED);
  cv->fillRect(0, RD_BOT, W, H - RD_BOT, C_BG0);
  cv->drawFastHLine(8, RD_BOT, W - 16, C_DIM);
  if ((ms / 600) & 1) textC(W / 2, 156, "TAP TO CLOSE", 1, C_RED);
  checker(ms, H - 4, 4);
}

// ---------- views ----------
enum View { V_PODIUM, V_NEXT, V_SESSIONS, V_CALENDAR, V_DRIVERS, V_TEAMS, V_COUNT };
static int view = V_NEXT;
static uint32_t viewT0 = 0;
static int viewDir = 1;

struct ListState { float off = 0; uint32_t holdUntil = 0; bool init = false; bool moving = false; };
static ListState lists[3];   // 0 = calendar, 1 = drivers, 2 = constructors (season-over podium layout)

static const int WIN_TOP = 34, WIN_BOT = 156;
static const int DRV_ROW = 22, TEAM_ROW = 11, TEAM_Y0 = 33;
static bool seasonOver = false;
static const F1Data *curData = nullptr;
static const Profiles *curProf = nullptr;
static int detailKind = 0, detailIdx = 0;      // 0 none, 1 driver, 2 constructor
static int podiumMode = 0;                     // 0 none, 1 qualifying podium, 2 race podium
static const Podium *curPod = nullptr;
static const Race *curPodRace = nullptr;
static const uint32_t PODIUM_QUALI_DELAY = 90 * 60;           // qualifying considered over this long after it starts
static const uint32_t PODIUM_RACE_FROM = 2 * 3600, PODIUM_RACE_TO = 26 * 3600;   // "the day after" the race
static bool viewAllowed(int v) {
  if (v == V_PODIUM) return podiumMode != 0;
  return !seasonOver || v == V_DRIVERS || v == V_TEAMS;
}

void ui_nav(int dir) {
  int v = view;
  do { v = (v + dir + V_COUNT) % V_COUNT; } while (!viewAllowed(v));
  view = v;
  viewDir = dir; viewT0 = nowMs();
  lists[0].init = lists[1].init = lists[2].init = false;
}
void ui_scroll(int dir) {
  ListState *l = view == V_CALENDAR ? &lists[0] : view == V_DRIVERS ? &lists[1] : (view == V_TEAMS && seasonOver) ? &lists[2] : nullptr;
  if (!l) return;
  l->off += dir * 72; if (l->off < 0) l->off = 0;
  l->holdUntil = nowMs() + 10000;
}

static const Race *nextRace(const UiModel &m, int *idx = nullptr) {
  if (!m.data) return nullptr;
  for (int i = 0; i < m.data->nRaces; i++)
    if (m.data->races[i].t[S_RACE] + 3 * 3600 > m.now) { if (idx) *idx = i; return &m.data->races[i]; }
  return nullptr;
}

static void upper(char *s) { for (; *s; s++) *s = toupper(*s); }

static void dots(uint32_t ms) {
  int n = 0, pos = 0;
  for (int i = 0; i < V_COUNT; i++) if (viewAllowed(i)) { if (i == view) pos = n; n++; }
  for (int i = 0; i < n; i++) {
    int x = W - 12 - (n - 1 - i) * 10;
    if (i == pos) cv->fillCircle(x, 163, 3, C_RED); else cv->fillCircle(x, 163, 2, C_DIM);
  }
  (void)ms;
}

// Auto-scrolling list helper: returns current pixel offset
static float listOffset(ListState &l, int total, int win, float startOff, uint32_t ms) {
  static uint32_t lastMs = 0;
  float dt = lastMs ? (ms - lastMs) / 1000.0f : 0; if (dt < 0) dt = 0; if (dt > 0.2f) dt = 0.033f; lastMs = ms;
  float maxOff = max(0, total - win);
  if (!l.init) { l.init = true; l.off = min(startOff, maxOff); l.holdUntil = ms + 2500; }
  l.moving = ms >= l.holdUntil && l.off < maxOff;
  if (ms >= l.holdUntil) {
    l.off += 16 * dt;
    if (l.off >= maxOff) { l.off = maxOff; l.holdUntil = ms + 3500; if (maxOff > 0) { l.init = false; } }
  }
  if (l.off > maxOff) l.off = maxOff;
  return l.off;
}

static void fadeEdges(bool top = true, bool bottom = true) {
  for (int k = 0; k < 10; k++) {
    uint8_t a = 255 - k * 25;
    int yt = WIN_TOP + k, yb = WIN_BOT - 1 - k;
    for (int x = 0; x < W; x++) {
      if (top) { uint16_t *p = &fb[yt * W + x]; *p = blend(*p, C_BG0, a); }
      if (bottom) { uint16_t *p = &fb[yb * W + x]; *p = blend(*p, C_BG0, a); }
    }
  }
}

static void noData(const UiModel &m, uint32_t ms, const char *title) {
  topBar(m, ms, title);
  textC(W / 2, 80, m.data ? "NOTHING TO SHOW" : "NO DATA YET", 2, C_GREY);
}

static uint16_t teamColor(const char *id);

// ----- podium -----
static const Race *upcomingRace(const UiModel &m) {
  if (!m.data) return nullptr;
  for (int i = 0; i < m.data->nRaces; i++) if (m.data->races[i].t[S_RACE] > m.now) return &m.data->races[i];
  return nullptr;
}

static int computePodiumMode(const UiModel &m, const Podium **pod, const Race **race) {
  if (!m.data) return 0;
  const F1Data *d = m.data;
  const Race *up = upcomingRace(m);
  if (up && d->qualiPodium.valid && d->qualiPodium.round == up->round && up->t[S_Q] &&
      m.now >= up->t[S_Q] + PODIUM_QUALI_DELAY && m.now < up->t[S_RACE]) { *pod = &d->qualiPodium; *race = up; return 1; }
  if (d->racePodium.valid)
    for (int i = 0; i < d->nRaces; i++) {
      const Race &r = d->races[i];
      if (r.round == d->racePodium.round && m.now >= r.t[S_RACE] + PODIUM_RACE_FROM && m.now < r.t[S_RACE] + PODIUM_RACE_TO) {
        *pod = &d->racePodium; *race = &r; return 2;
      }
    }
  return 0;
}

static void crown(int cx, int y) {
  uint16_t g = RGB(255, 196, 32);
  cv->fillRect(cx - 8, y + 6, 17, 4, g);
  cv->fillTriangle(cx - 8, y + 6, cx - 8, y, cx - 3, y + 6, g);
  cv->fillTriangle(cx - 4, y + 6, cx, y - 2, cx + 4, y + 6, g);
  cv->fillTriangle(cx + 3, y + 6, cx + 8, y, cx + 8, y + 6, g);
}

// Three-step podium (P2 left, P1 centre, P3 right). compact = smaller version for the standings header.
static void drawPodium(const char *code[3], const char *name[3], const char *team[3], const int *pts,
                       int cx, int baseY, bool compact, const char *topTag) {
  static const int order[3] = {1, 0, 2};
  const int stepW = compact ? 82 : 88, gap = 4;
  const int hs[2][3] = {{50, 38, 28}, {34, 26, 20}};
  for (int k = 0; k < 3; k++) {
    int rank = order[k];
    int x = cx - stepW / 2 + (k - 1) * (stepW + gap);
    int h = hs[compact][rank], top = baseY - h;
    uint16_t tc = teamColor(team[rank]);
    cv->fillRect(x, top, stepW, h, blend(C_BG0, tc, 90));
    cv->fillRect(x, top, stepW, 3, tc);
    char nb[2] = {(char)('1' + rank), 0};
    int ns = compact ? 2 : 3, nh = ns * 8;
    textC(x + stepW / 2, top + 3 + (h - 3 - nh) / 2, nb, ns, C_WHITE);
    int mid = x + stepW / 2;
    if (compact) {
      if (pts) { char pb[12]; snprintf(pb, sizeof(pb), "%d PTS", pts[rank]); textC(mid, top - 9, pb, 1, C_GREY); }
      textC(mid, top - 25, code[rank], 2, C_WHITE);
      if (rank == 0 && topTag) textC(mid, top - 36, topTag, 1, C_RED);
    } else {
      textC(mid, top - 18, code[rank], 2, C_WHITE);
      char nm[16]; strlcpy(nm, name[rank], sizeof(nm));
      textC(mid, top - 28, nm, 1, C_GREY);
      if (rank == 0) crown(mid, top - 40);
    }
  }
}

static void viewPodium(const UiModel &m, uint32_t ms) {
  const Podium *pd = curPod; const Race *pr = curPodRace;
  if (!pd || !pr) { noData(m, ms, "PODIUM"); return; }
  topBar(m, ms, podiumMode == 1 ? "QUALI TOP 3" : "RACE PODIUM");
  char cap[32]; strlcpy(cap, pr->name, sizeof(cap)); upper(cap);
  textC(160, 32, cap, 1, C_GREY);
  const char *code[3], *name[3], *team[3];
  for (int i = 0; i < 3; i++) { code[i] = pd->p[i].code; name[i] = pd->p[i].name; team[i] = pd->p[i].team; }
  drawPodium(code, name, team, nullptr, 160, 134, false, nullptr);

  // counter strip (keeps the countdown visible)
  const Race *up = upcomingRace(m);
  if (up) {
    long d = (long)(up->t[S_RACE] - m.now);
    cv->fillRect(8, 138, 304, 18, C_RED_DIM);
    cv->fillRect(8, 138, 4, 18, C_RED);
    text(18, 143, podiumMode == 1 ? "RACE IN" : "NEXT GP IN", 1, C_GREY);
    char b[32];
    long dd = d / 86400, h = (d % 86400) / 3600, mi = (d % 3600) / 60, s = d % 60;
    if (dd > 0) snprintf(b, sizeof(b), "%ldD %02ld:%02ld:%02ld", dd, h, mi, s);
    else snprintf(b, sizeof(b), "%02ld:%02ld:%02ld", h, mi, s);
    text(86, 140, b, 2, C_WHITE);
    char nm[20]; strlcpy(nm, up->loc, sizeof(nm)); upper(nm);
    text(W - 14 - strlen(nm) * 6, 143, nm, 1, C_GREY);
  }
}

// ----- V_NEXT -----
static void viewNext(const UiModel &m, uint32_t ms) {
  int ri = 0;
  const Race *r = nextRace(m, &ri);
  if (!r) { noData(m, ms, m.data ? "SEASON OVER" : "STANDBY"); return; }
  char title[32]; strlcpy(title, r->name, sizeof(title)); upper(title);
  topBar(m, ms, title);
  circuitPanel(findCircuit(r->circuit), 214, 36, 100, 116, ms);

  long d = (long)(r->t[S_RACE] - m.now);
  const DigitStyle &st = DS_BIG;
  if (d <= 0) {
    long el = -d;
    if (el < 60) {
      bool f = (ms / 300) & 1;
      text(8, 46, "LIGHTS", 3, f ? C_WHITE : C_RED);
      text(8, 76, "OUT", 3, f ? C_RED : C_WHITE);
      text(110, 84, "AND AWAY WE GO", 1, C_GREY);
    } else {
      text(8, 44, "RACE", 3, C_WHITE);
      text(8, 74, "LIVE", 3, C_RED);
      char b[24]; snprintf(b, sizeof(b), "+%02ld:%02ld:%02ld", el / 3600, (el % 3600) / 60, el % 60);
      text(8, 112, b, 2, C_GREY);
    }
  } else {
    long days = d / 86400, h = (d % 86400) / 3600, mi = (d % 3600) / 60, s = d % 60;
    int oy = 40, x = 8, gw = st.pitch + st.w + 8;
    group(st, x, oy, days > 99 ? 99 : days, C_WHITE, "DAYS"); x += gw + 8; sep(x - 6, oy, st.h, ms); x += 4;
    group(st, x, oy, h, C_WHITE, "HRS");  x += gw + 8; sep(x - 6, oy, st.h, ms); x += 4;
    group(st, x, oy, mi, C_WHITE, "MIN"); x += gw + 8; sep(x - 6, oy, st.h, ms); x += 4;
    group(st, x, oy, s, C_RED, "SEC");

    // round tag + date
    char b[40];
    snprintf(b, sizeof(b), "ROUND %d / %d", r->round, m.data->nRaces);
    text(8, 103, b, 1, C_RED);
    struct tm lt; time_t rt = r->t[S_RACE]; localtime_r(&rt, &lt);
    strftime(b, sizeof(b), "%a %d %b  %H:%M", &lt); upper(b);
    text(8, 115, b, 2, C_WHITE);
    // weekend progress bar (first session -> race start)
    time_t start = r->t[S_FP1] ? r->t[S_FP1] : r->t[S_RACE] - 3 * 86400;
    float prog = m.now <= start ? 0 : min(1.0f, (m.now - start) / (float)(r->t[S_RACE] - start));
    cv->drawRect(8, 147, 196, 6, C_DIM);
    if (prog > 0) cv->fillRect(9, 148, (int)(194 * prog), 4, C_RED);
    text(8, 136, "WEEKEND PROGRESS", 1, C_GREY);
  }
}

// ----- V_SESSIONS -----
struct Sess { const char *label; time_t t; int dur; };
static void fmtCountdown(char *out, size_t n, long d) {
  if (d >= 86400) snprintf(out, n, "%ldd %02ldh", d / 86400, (d % 86400) / 3600);
  else if (d >= 3600) snprintf(out, n, "%ldh %02ldm", d / 3600, (d % 3600) / 60);
  else snprintf(out, n, "%ldm %02lds", d / 60, d % 60);
}

static void viewSessions(const UiModel &m, uint32_t ms) {
  const Race *r = nextRace(m);
  if (!r) { noData(m, ms, "SESSIONS"); return; }
  char title[32]; snprintf(title, sizeof(title), "%s", r->name); upper(title);
  topBar(m, ms, title);

  static const char *LBL[S_N] = {"FP1", "FP2", "FP3", "SPRINT Q", "SPRINT", "QUALI", "RACE"};
  static const int DUR[S_N] = {60, 60, 60, 45, 30, 60, 120};
  Sess ss[S_N]; int n = 0;
  for (int i = 0; i < S_N; i++) if (r->t[i]) ss[n++] = {LBL[i], r->t[i], DUR[i] * 60};
  for (int i = 1; i < n; i++) for (int j = i; j > 0 && ss[j].t < ss[j - 1].t; j--) { Sess t = ss[j]; ss[j] = ss[j - 1]; ss[j - 1] = t; }
  int nextI = -1;
  for (int i = 0; i < n; i++) if (ss[i].t + ss[i].dur > m.now) { nextI = i; break; }

  const int rowH = 22, y0 = 38;
  for (int i = 0; i < n; i++) {
    int y = y0 + i * rowH;
    long d = (long)(ss[i].t - m.now);
    bool done = ss[i].t + ss[i].dur <= m.now, live = !done && d <= 0, nx = i == nextI;
    if (nx) {
      cv->fillRect(0, y - 1, W, rowH, C_RED_DIM);
      cv->fillRect(0, y - 1, 4, rowH, C_RED);
    }
    uint16_t c = done ? C_GREY : (nx ? C_WHITE : RGB(190, 194, 202));
    text(10, y + 4, ss[i].label, 2, done ? RGB(80, 84, 92) : c);
    struct tm lt; time_t tt = ss[i].t; localtime_r(&tt, &lt);
    char b[24]; strftime(b, sizeof(b), "%a %H:%M", &lt); upper(b);
    text(128, y + 8, b, 1, done ? RGB(80, 84, 92) : C_GREY);
    if (done) { text(W - 8 - 4 * 12, y + 4, "DONE", 2, RGB(70, 74, 82)); }
    else if (live) { if ((ms / 500) & 1) text(W - 8 - 4 * 12, y + 4, "LIVE", 2, C_GREEN); }
    else { fmtCountdown(b, sizeof(b), d); text(W - 8 - strlen(b) * 12, y + 4, b, 2, nx ? C_WHITE : C_GREY); }
  }
}

// ----- V_CALENDAR -----
static void viewCalendar(const UiModel &m, uint32_t ms) {
  if (!m.data || !m.data->nRaces) { noData(m, ms, "CALENDAR"); return; }
  int ni = -1; nextRace(m, &ni);
  const int rowH = 27, win = WIN_BOT - WIN_TOP;
  const int total = m.data->nRaces * rowH;
  float off = listOffset(lists[0], total, win, ni >= 0 ? ni * rowH : 0, ms);
  for (int i = 0; i < m.data->nRaces; i++) {
    int y = WIN_TOP + i * rowH - (int)off;
    if (y + rowH < WIN_TOP || y > WIN_BOT) continue;
    const Race &r = m.data->races[i];
    bool past = r.t[S_RACE] + 3 * 3600 <= m.now, nx = i == ni;
    if (nx) { cv->fillRect(0, y, W, rowH - 2, C_RED_DIM); cv->fillRect(0, y, 4, rowH - 2, C_RED); }
    uint16_t c = past ? RGB(80, 84, 92) : (nx ? C_WHITE : RGB(200, 204, 212));
    char b[32]; snprintf(b, sizeof(b), "%02d", r.round);
    text(10, y + 5, b, 2, past ? RGB(70, 74, 82) : C_RED);
    strlcpy(b, r.name, 19); upper(b);
    text(42, y + 1, b, 2, c);
    struct tm lt; time_t tt = r.t[S_RACE]; localtime_r(&tt, &lt);
    strftime(b, sizeof(b), "%d %b", &lt); upper(b);
    char b2[40]; snprintf(b2, sizeof(b2), "%s  %s", b, r.loc); upper(b2);
    text(42, y + 18, b2, 1, past ? RGB(70, 74, 82) : C_GREY);
    if (r.t[S_S]) { cv->fillRect(W - 24, y + 4, 14, 11, past ? RGB(60, 20, 22) : C_RED); text(W - 21, y + 6, "S", 1, C_WHITE); }
  }
  fadeEdges(lists[0].moving && off > 0.5f, lists[0].moving && off < max(0, total - win) - 0.5f);
  paintBg(0, WIN_TOP); paintBg(WIN_BOT, H);   // rows must never overlap header/footer
  topBar(m, ms, "CALENDAR");
}

// ----- standings -----
struct TeamCol { const char *id; uint16_t col; };
static uint16_t teamColor(const char *id) {
  static const TeamCol T[] = {
    {"mercedes", RGB(0, 210, 190)}, {"ferrari", RGB(232, 0, 32)}, {"red_bull", RGB(54, 113, 198)},
    {"mclaren", RGB(255, 128, 0)}, {"rb", RGB(100, 148, 255)}, {"alpine", RGB(255, 135, 188)},
    {"haas", RGB(182, 186, 189)}, {"audi", RGB(145, 20, 20)}, {"williams", RGB(0, 110, 255)},
    {"aston_martin", RGB(0, 135, 110)}, {"cadillac", RGB(235, 235, 240)}};
  for (auto &t : T) if (!strcmp(t.id, id)) return t.col;
  return C_GREY;
}

static void standingsTitle(char *out, size_t n, const UiModel &m, const char *normal, const char *shortName) {
  int y = m.data ? m.data->standingsSeason : 0;
  bool final = m.data && (m.data->standingsSeason != m.data->season || seasonOver);
  if (final && y) snprintf(out, n, "%d %s", y, shortName); else strlcpy(out, normal, n);
}

static const int PODIUM_HDR = 82;

static void viewDrivers(const UiModel &m, uint32_t ms) {
  if (!m.data || !m.data->nDrivers) { noData(m, ms, "DRIVERS"); return; }
  const int rowH = DRV_ROW, win = WIN_BOT - WIN_TOP;
  const bool pod = seasonOver && m.data->nDrivers >= 3;
  const int hdr = pod ? PODIUM_HDR : 0, first = pod ? 3 : 0;
  const int total = hdr + (m.data->nDrivers - first) * rowH;
  float off = listOffset(lists[1], total, win, 0, ms);
  int lead = m.data->drivers[0].pts;
  if (pod) {
    const char *code[3], *name[3], *team[3]; int pts[3];
    for (int i = 0; i < 3; i++) { const Driver &d = m.data->drivers[i]; code[i] = d.code; name[i] = d.name; team[i] = d.team; pts[i] = d.pts; }
    drawPodium(code, name, team, pts, 160, WIN_TOP + PODIUM_HDR - 4 - (int)off, true, "CHAMPION");
  }
  for (int i = first; i < m.data->nDrivers; i++) {
    int y = WIN_TOP + hdr + (i - first) * rowH - (int)off;
    if (y + rowH < WIN_TOP || y > WIN_BOT) continue;
    const Driver &d = m.data->drivers[i];
    if (i < 3) cv->fillRect(0, y, W, rowH - 2, C_RED_DIM);
    char b[16]; snprintf(b, sizeof(b), "%d", d.pos);
    text(i < 9 ? 14 : 8, y + 3, b, 2, i < 3 ? C_RED : C_GREY);
    cv->fillRect(36, y + 1, 4, rowH - 4, teamColor(d.team));
    text(46, y + 3, d.code, 2, C_WHITE);
    strlcpy(b, d.name, 12);
    text(92, y + 7, b, 1, C_GREY);
    snprintf(b, sizeof(b), "%d", d.pts);
    text(W - 10 - strlen(b) * 12, y + 3, b, 2, C_WHITE);
    if (i > 0) { snprintf(b, sizeof(b), "-%d", lead - d.pts); text(W - 10 - strlen(b) * 6 - 62, y + 7, b, 1, C_GREY); }
    else if (seasonOver) text(W - 10 - 48 - 62, y + 7, "CHAMPION", 1, C_RED);
  }
  fadeEdges(lists[1].moving && off > 0.5f, lists[1].moving && off < max(0, total - win) - 0.5f);
  paintBg(0, WIN_TOP); paintBg(WIN_BOT, H);   // rows must never overlap header/footer
  char t[20]; standingsTitle(t, sizeof(t), m, "DRIVERS", "DRIVERS");
  topBar(m, ms, t);
}

static const char *teamCode(const char *id) {
  static const struct { const char *id, *code; } T[] = {
    {"mercedes", "MER"}, {"ferrari", "FER"}, {"red_bull", "RBR"}, {"mclaren", "MCL"}, {"rb", "RB"},
    {"alpine", "ALP"}, {"haas", "HAA"}, {"audi", "AUD"}, {"williams", "WIL"}, {"aston_martin", "AMR"}, {"cadillac", "CAD"}};
  for (auto &t : T) if (!strcmp(t.id, id)) return t.code;
  return "---";
}

static void teamRow(const UiModel &m, int i, int y, int mx) {
  const Team &t = m.data->teams[i];
  char b[24]; snprintf(b, sizeof(b), "%d", t.pos);
  text(i < 9 ? 14 : 8, y + 1, b, 1, i < 3 ? C_RED : C_GREY);
  strlcpy(b, t.name, 13); upper(b);
  text(28, y + 1, b, 1, (seasonOver && i == 0) ? C_RED : C_WHITE);
  int bw = (int)(150.0f * t.pts / mx);
  cv->fillRect(108, y + 1, 152, 7, C_DIM);
  if (bw > 0) cv->fillRect(108, y + 1, bw, 7, teamColor(t.id));
  snprintf(b, sizeof(b), "%d", t.pts);
  text(W - 8 - strlen(b) * 6, y + 1, b, 1, C_WHITE);
}

static void viewTeams(const UiModel &m, uint32_t ms) {
  char tt[20]; standingsTitle(tt, sizeof(tt), m, "CONSTRUCTORS", "TEAMS");
  topBar(m, ms, tt);
  if (!m.data || !m.data->nTeams) { noData(m, ms, "CONSTRUCTORS"); return; }
  const int rowH = TEAM_ROW;
  int mx = max(1, (int)m.data->teams[0].pts);
  if (!(seasonOver && m.data->nTeams >= 3)) {
    for (int i = 0; i < m.data->nTeams; i++) teamRow(m, i, TEAM_Y0 + i * rowH, mx);
    return;
  }
  // season over: champion podium header, remaining teams scroll below it
  const int win = WIN_BOT - WIN_TOP;
  const int total = PODIUM_HDR + (m.data->nTeams - 3) * rowH;
  float off = listOffset(lists[2], total, win, 0, ms);
  const char *code[3], *name[3], *team[3]; int pts[3];
  for (int i = 0; i < 3; i++) { const Team &t = m.data->teams[i]; code[i] = teamCode(t.id); name[i] = t.name; team[i] = t.id; pts[i] = t.pts; }
  drawPodium(code, name, team, pts, 160, WIN_TOP + PODIUM_HDR - 4 - (int)off, true, "CHAMPION");
  for (int i = 3; i < m.data->nTeams; i++) {
    int y = WIN_TOP + PODIUM_HDR + 4 + (i - 3) * rowH - (int)off;
    if (y + rowH < WIN_TOP || y > WIN_BOT) continue;
    teamRow(m, i, y, mx);
  }
  fadeEdges(lists[2].moving && off > 0.5f, lists[2].moving && off < max(0, total - win) - 0.5f);
  paintBg(0, WIN_TOP); paintBg(WIN_BOT, H);
  topBar(m, ms, tt);
}

// ---------- detail panels ----------
static int ageYears(const char *dob, time_t now) {
  int Y, M, D;
  if (!dob || sscanf(dob, "%d-%d-%d", &Y, &M, &D) != 3) return -1;
  struct tm t; gmtime_r(&now, &t);
  int age = t.tm_year + 1900 - Y;
  if (t.tm_mon + 1 < M || (t.tm_mon + 1 == M && t.tm_mday < D)) age--;
  return age;
}

static void fitText(int x, int y, int maxW, const char *s, uint16_t c) {
  if (!s || !*s) s = "--";
  int n = strlen(s);
  if (n * 12 <= maxW) { text(x, y, s, 2, c); return; }
  char b[28]; int mx = min(maxW / 6, (int)sizeof(b) - 1);
  strlcpy(b, s, mx + 1);
  if (n > mx && mx > 1) b[mx - 1] = '~';
  text(x, y + 5, b, 1, c);
}

static void cell(int x, int y, int w, const char *label, const char *val) {
  text(x, y, label, 1, C_RED);
  fitText(x, y + 11, w, val, C_WHITE);
}

static const char *numStr(char *b, size_t n, int v, const char *unit = "") {
  if (v < 0) return "--";
  snprintf(b, n, "%d%s", v, unit);
  return b;
}

static void detailFooter(const char *fact, uint32_t ms) {
  cv->fillRect(0, 150, W, 18, C_BG0);
  cv->drawFastHLine(8, 150, W - 16, C_DIM);
  if (fact && *fact) { char b[60]; strlcpy(b, fact, 54); text(8, 152, b, 1, C_GREY); }
  if ((ms / 700) & 1) textC(W / 2, 161, "TAP TO CLOSE   SWIPE FOR NEXT", 1, C_RED);
}

static void screenDetail(const UiModel &m, uint32_t ms) {
  char b[40], b2[40];
  if (!m.data) return;
  if (detailKind == 1) {
    if (detailIdx >= m.data->nDrivers) { detailKind = 0; return; }
    const Driver &d = m.data->drivers[detailIdx];
    const DriverProfile *p = findDriverProfile(m.prof, d.code);
    uint16_t tc = teamColor(d.team);
    strlcpy(b, d.name, 15);
    topBar(m, ms, b);
    cv->fillRect(8, 34, 84, 72, blend(C_BG0, tc, 100));
    cv->fillRect(8, 34, 4, 72, tc);
    if (p && p->number >= 0) { snprintf(b, sizeof(b), "%d", p->number); textC(54, 42, b, 5, C_WHITE); }
    textC(54, 88, d.code, 2, C_WHITE);
    const Team *tm = nullptr;
    for (int i = 0; i < m.data->nTeams; i++) if (!strcmp(m.data->teams[i].id, d.team)) tm = &m.data->teams[i];
    strlcpy(b, tm ? tm->name : d.team, 15); upper(b);
    text(8, 110, b, 1, tc);
    snprintf(b, sizeof(b), "P%d  %d PTS", d.pos, d.pts);
    text(8, 122, b, 1, C_WHITE);
    if (p && p->debut > 0) { snprintf(b, sizeof(b), "DEBUT %d", p->debut); text(8, 134, b, 1, C_GREY); }
    int age = p ? ageYears(p->dob, m.now) : -1;
    cell(104, 36, 100, "AGE", numStr(b, sizeof(b), age));
    cell(212, 36, 100, "HEIGHT", numStr(b2, sizeof(b2), p ? p->height : -1, " CM"));
    cell(104, 64, 100, "WEIGHT", numStr(b, sizeof(b), p ? p->weight : -1, " KG"));
    cell(212, 64, 100, "NATION", p ? p->nat : "");
    cell(104, 92, 100, "TITLES", numStr(b, sizeof(b), p ? p->titles : -1));
    cell(212, 92, 100, "WINS", numStr(b2, sizeof(b2), p ? p->wins : -1));
    cell(104, 120, 100, "PODIUMS", numStr(b, sizeof(b), p ? p->podiums : -1));
    cell(212, 120, 100, "POLES", numStr(b2, sizeof(b2), p ? p->poles : -1));
    detailFooter(p ? p->fact : "NO PROFILE DATA YET", ms);
  } else {
    if (detailIdx >= m.data->nTeams) { detailKind = 0; return; }
    const Team &t = m.data->teams[detailIdx];
    const TeamProfile *p = findTeamProfile(m.prof, t.id);
    uint16_t tc = teamColor(t.id);
    strlcpy(b, t.name, 15); upper(b);
    topBar(m, ms, b);
    cv->fillRect(8, 34, 84, 72, blend(C_BG0, tc, 100));
    cv->fillRect(8, 34, 4, 72, tc);
    snprintf(b, sizeof(b), "P%d", t.pos);
    textC(54, 46, b, 4, C_WHITE);
    snprintf(b, sizeof(b), "%d", t.pts);
    textC(54, 86, b, 2, C_WHITE);
    text(40, 100, "PTS", 1, C_GREY);
    if (p && p->name[0]) { strlcpy(b, p->name, 15); upper(b); text(8, 110, b, 1, tc); }
    // drivers of this team (from standings)
    char codes[32] = ""; 
    for (int i = 0; i < m.data->nDrivers; i++)
      if (!strcmp(m.data->drivers[i].team, t.id) && strlen(codes) + 5 < sizeof(codes)) {
        if (codes[0]) strlcat(codes, " ", sizeof(codes));
        strlcat(codes, m.data->drivers[i].code, sizeof(codes));
      }
    cell(104, 36, 100, "BASE", p ? p->base : "");
    cell(212, 36, 100, "PRINCIPAL", p ? p->principal : "");
    cell(104, 64, 100, "FOUNDED", numStr(b, sizeof(b), p ? p->founded : -1));
    cell(212, 64, 100, "POWER UNIT", p ? p->pu : "");
    cell(104, 92, 100, "TITLES", numStr(b, sizeof(b), p ? p->titles : -1));
    cell(212, 92, 100, "WINS", numStr(b2, sizeof(b2), p ? p->wins : -1));
    cell(104, 120, 100, "CHASSIS", p ? p->chassis : "");
    cell(212, 120, 100, "DRIVERS", codes);
    detailFooter(p ? p->fact : "NO PROFILE DATA YET", ms);
  }
}

bool ui_detailOpen() { return detailKind != 0; }
void ui_detailClose() { detailKind = 0; viewDir = -1; viewT0 = nowMs(); }
void ui_detailMove(int dir) {
  if (!curData) return;
  int n = detailKind == 1 ? curData->nDrivers : curData->nTeams;
  if (n <= 0) return;
  detailIdx = (detailIdx + dir + n) % n;
  viewDir = dir; viewT0 = nowMs();
}
bool ui_openDetailAt(int x, int y) {
  if (!curData || y < WIN_TOP || y >= 152) return false;
  if (view == V_DRIVERS && curData->nDrivers) {
    int cy = (int)(y - WIN_TOP + lists[1].off), i;
    if (seasonOver && curData->nDrivers >= 3) {
      if (cy < PODIUM_HDR) i = x < 107 ? 1 : (x < 213 ? 0 : 2);
      else i = 3 + (cy - PODIUM_HDR) / DRV_ROW;
    } else i = cy / DRV_ROW;
    if (i >= 0 && i < curData->nDrivers) { detailKind = 1; detailIdx = i; viewDir = 1; viewT0 = nowMs(); return true; }
  } else if (view == V_TEAMS && curData->nTeams && y >= TEAM_Y0) {
    int i;
    if (seasonOver && curData->nTeams >= 3) {
      int cy = (int)(y - WIN_TOP + lists[2].off);
      i = cy < PODIUM_HDR ? (x < 107 ? 1 : (x < 213 ? 0 : 2)) : 3 + (cy - PODIUM_HDR - 4) / TEAM_ROW;
      if (i < 3 && cy >= PODIUM_HDR) i = 3;
    } else i = (y - TEAM_Y0) / TEAM_ROW;
    if (i < curData->nTeams) { detailKind = 2; detailIdx = i; viewDir = 1; viewT0 = nowMs(); return true; }
  }
  return false;
}

static void screenRun(const UiModel &m, uint32_t ms) {
  if (m.reader) { screenReader(m, ms); return; }
  readerWasOpen = false;
  if (detailKind) { screenDetail(m, ms); checker(ms, H - 4, 4); return; }
  switch (view) {
    case V_PODIUM:   viewPodium(m, ms); break;
    case V_SESSIONS: viewSessions(m, ms); break;
    case V_CALENDAR: viewCalendar(m, ms); break;
    case V_DRIVERS:  viewDrivers(m, ms); break;
    case V_TEAMS:    viewTeams(m, ms); break;
    default:         viewNext(m, ms); break;
  }
  badge(m, ms);
  dots(ms);
  checker(ms, H - 4, 4);
}

static void screenConnect(const UiModel &m, uint32_t ms, float logoReveal) {
  int lw = LOGO_BIG_W, lh = LOGO_BIG_H;
  int lx = (W - lw) / 2, ly = 22;
  int clip = (int)(lw * logoReveal);
  blitMask(lx, ly, LOGO_BIG, lw, lh, C_RED, clip);
  if (logoReveal < 1.0f) {
    // speed streaks + sweeping edge
    for (int i = 0; i < 5; i++) {
      int yy = ly + 3 + i * 6, len = 12 + ((i * 37) % 28);
      cv->fillRect(lx + clip - len, yy, len, 1, blend(C_BG0, C_RED, 200 - i * 25));
    }
    cv->drawLine(lx + clip + 3, ly, lx + clip - 4, ly + lh, C_WHITE);
  }
  if (logoReveal < 1.0f) return;

  static const char *labels[3] = {"WI-FI", "TIME", "DATA"};
  int bx = 34, bw = 76, gap = 8, by = 78;
  for (int i = 0; i < 3; i++) {
    int x = bx + i * (bw + gap);
    bool done = m.stage > i, cur = m.stage == i;
    uint16_t col = done ? C_RED : (cur ? C_RED_MID : C_DIM);
    cv->fillTriangle(x, by, x + bw, by, x + bw - 6, by + 8, col);
    cv->fillTriangle(x, by, x + bw - 6, by + 8, x - 6, by + 8, col);
    if (cur && !m.failing) {   // sweeping highlight
      int hx = x + ((ms / 8) % (bw + 20)) - 10;
      for (int k = 0; k < 10; k++) {
        int xx = hx + k;
        if (xx >= x - 3 && xx < x + bw - 6) cv->drawFastVLine(xx, by, 8, blend(C_RED_MID, C_WHITE, k * 20));
      }
    }
    textC(x + bw / 2 - 3, by + 14, labels[i], 1, done ? C_WHITE : C_GREY);
  }
  const char *msg = m.stage == NET_WIFI ? "LINKING WI-FI" : m.stage == NET_TIME ? "SYNCING CLOCK" : "LOADING CALENDAR";
  uint16_t mc = C_WHITE;
  if (m.failing) { msg = "NO SIGNAL - RETRYING"; mc = C_RED; }
  textC(W / 2, 116, msg, 2, mc);
  const char *ch[4] = {"", ">", ">>", ">>>"};
  textC(W / 2, 136, m.failing ? "" : ch[(ms / 250) % 4], 2, C_RED);
  checker(ms, H - 4, 4);
}

static void screenBoot(uint32_t t, uint32_t ms) {
  int gx = 60, gy = 52, gw = 200, gh = 50;
  int lit = 0;
  for (int i = 0; i < 5; i++) if (t > 300u + i * 450u) lit = i + 1;
  if (t >= 3000) lit = 0;
  gantry(gx, gy, gw, gh, lit, false, ms);
  textC(W / 2, 118, t < 3000 ? "SYSTEM CHECK" : "", 1, C_GREY);
  int pct = min((uint32_t)100, (uint32_t)(t * 100 / 3000));
  cv->drawRect(100, 134, 120, 6, C_DIM);
  cv->fillRect(101, 135, 118 * pct / 100, 4, C_RED);
  if (t >= 3000 && t < 3090) {  // lights out flash
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { uint16_t *p = &fb[y * W + x]; *p = blend(*p, C_WHITE, 70); }
  }
}

// ---------- API ----------
bool ui_ready() { return phase == P_RUN; }

void ui_begin() {
  bus = new Arduino_ESP32SPI(LCD_DC, LCD_CS, LCD_SCLK, LCD_MOSI, GFX_NOT_DEFINED);
  panel = new Arduino_ST7789(bus, LCD_RST, 7 /*rotation (mirrored landscape)*/, false, 172, 320, 34, 0, 34, 0);
  cv = new Arduino_Canvas(W, H, panel);
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, HIGH);
  if (!cv->begin()) { Serial.println("canvas alloc failed"); while (1) delay(1000); }
  fb = cv->getFramebuffer();
  cv->fillScreen(C_BG0);
  cv->flush();
  t0 = nowMs();
}

void ui_frame(const UiModel &m) {
  uint32_t ms = nowMs();
  curData = m.data; curProf = m.prof;
  seasonOver = m.data && m.data->nRaces > 0 && !nextRace(m);
  {
    const Podium *pod = nullptr; const Race *pr = nullptr;
    int pm = computePodiumMode(m, &pod, &pr);
    curPod = pod; curPodRace = pr;
    if (pm != podiumMode) {
      podiumMode = pm; detailKind = 0;
      if (pm) { view = V_PODIUM; viewDir = 1; viewT0 = ms; }
      else if (view == V_PODIUM) view = seasonOver ? V_DRIVERS : V_NEXT;
    }
  }
  if ((seasonOver && !viewAllowed(view)) || (!viewAllowed(view))) view = seasonOver ? V_DRIVERS : V_NEXT;
  if (!m.data) detailKind = 0;
  uint32_t t = ms - t0;
  drawBackground(ms);

  switch (phase) {
    case P_BOOT:
      screenBoot(t, ms);
      if (t >= 3100) phase = P_CONNECT;
      break;
    case P_CONNECT: {
      float rev = min(1.0f, (t - 3100) / 800.0f);
      screenConnect(m, ms, rev);
      if (m.ready && rev >= 1.0f && t > 4600) { phase = P_TRANS; transStart = ms; }
      break;
    }
    case P_TRANS: {
      float p = min(1.0f, (ms - transStart) / 450.0f);
      screenRun(m, ms);
      int wx = (int)(p * (W + 20));
      if (wx < W) {
        cv->fillRect(wx, 0, W - wx, H, C_BG0);
        cv->fillTriangle(wx, 0, wx + 8, 0, wx - 6, H, C_RED);
        cv->fillTriangle(wx + 8, 0, wx + 2, H, wx - 6, H, C_RED);
      }
      if (p >= 1.0f) phase = P_RUN;
      break;
    }
    case P_RUN: {
      screenRun(m, ms);
      uint32_t vt = ms - viewT0;
      if (viewT0 && vt < 300 && !m.reader) {
        float p = vt / 300.0f;
        int bx = viewDir > 0 ? (int)(W * (1 - p)) : (int)(W * p);
        if (viewDir > 0) cv->fillRect(0, 0, bx, H, C_BG0); else cv->fillRect(bx, 0, W - bx, H, C_BG0);
        cv->fillTriangle(bx, 0, bx + 8, 0, bx - 6, H, C_RED);
        cv->fillTriangle(bx + 8, 0, bx + 2, H, bx - 6, H, C_RED);
      }
      break;
    }
  }
  scanline(ms);
  cv->flush();
}

#ifdef DEBUG_CONSOLE
// ---- debug hooks used by tools/screenshots.py (build with -DDEBUG_CONSOLE) ----
void ui_debugFreeze(uint32_t ms) { dbgFreezeMs = ms; }
void ui_debugView(int v) { view = v; viewT0 = 0; }
void ui_debugPhase(int ph, uint32_t t) { phase = (Phase)ph; t0 = nowMs() - t; }
void ui_debugDetail(int kind, int idx) { detailKind = kind; detailIdx = idx; viewT0 = 0; }
void ui_debugSnap() {
  Serial.printf("SNAP %d %d\n", W, H);
  char line[W * 4 + 2];
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) snprintf(line + x * 4, 5, "%04X", fb[y * W + x]);
    line[W * 4] = '\n'; line[W * 4 + 1] = 0;
    Serial.write((const uint8_t *)line, W * 4 + 1);
  }
  Serial.println("SNAP-END");
}
#endif
