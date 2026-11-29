#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Arduino_GFX_Library.h>
#include <time.h>
#include <vector>
#include <algorithm>
#include "config.h"

// Landscape 320x172
Arduino_DataBus *bus = new Arduino_ESP32SPI(LCD_DC, LCD_CS, LCD_SCLK, LCD_MOSI, GFX_NOT_DEFINED);
Arduino_GFX *gfx = new Arduino_ST7789(bus, LCD_RST, 1 /*rotation*/, false, 172, 320, 34, 0, 34, 0);

struct Event { String name; time_t ts; };
std::vector<Event> events;
bool lastPollOk = false;
bool everPolled = false;
unsigned long lastPoll = 0;
time_t lastPollTime = 0;

const uint16_t BG = RGB565_BLACK;

// Accepts epoch seconds/ms or ISO-8601 ("2026-12-01T10:00:00Z", optional +HH:MM offset or none = UTC)
time_t parseTimestamp(JsonVariant v) {
  if (v.is<long long>()) {
    long long n = v.as<long long>();
    return n > 100000000000LL ? n / 1000 : n;
  }
  const char *s = v.as<const char *>();
  if (!s) return 0;
  int Y, M, D, h = 0, m = 0, sec = 0;
  if (sscanf(s, "%d-%d-%dT%d:%d:%d", &Y, &M, &D, &h, &m, &sec) < 3 &&
      sscanf(s, "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &sec) < 3) return 0;
  struct tm t = {};
  t.tm_year = Y - 1900; t.tm_mon = M - 1; t.tm_mday = D;
  t.tm_hour = h; t.tm_min = m; t.tm_sec = sec;
  // timegm equivalent (ignores TZ env)
  static const int cum[] = {0,31,59,90,120,151,181,212,243,273,304,334};
  long days = (Y - 1970) * 365L + (Y - 1969) / 4 - (Y - 1901) / 100 + (Y - 1601) / 400 + cum[M - 1] + D - 1;
  if (M > 2 && ((Y % 4 == 0 && Y % 100 != 0) || Y % 400 == 0)) days++;
  time_t ts = days * 86400L + h * 3600L + m * 60L + sec;
  const char *tz = strpbrk(s + 10, "+-Z");
  if (tz && *tz != 'Z') {
    int oh = 0, om = 0;
    if (sscanf(tz + 1, "%d:%d", &oh, &om) >= 1) ts -= (*tz == '+' ? 1 : -1) * (oh * 3600L + om * 60L);
  }
  return ts;
}

bool connectWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(250);
  return WiFi.status() == WL_CONNECTED;
}

bool syncTime() {
  configTzTime(TZ_INFO, NTP_SERVER);
  unsigned long t0 = millis();
  while (time(nullptr) < 1700000000 && millis() - t0 < 15000) delay(250);
  return time(nullptr) >= 1700000000;
}

bool fetchEvents() {
  if (!connectWifi()) return false;
  if (time(nullptr) < 1700000000 && !syncTime()) return false;

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, ENDPOINT_URL)) return false;
  int code = http.GET();
  Serial.printf("GET -> %d\n", code);
  if (code != 200) { http.end(); return false; }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getStream());
  http.end();
  if (err) { Serial.println(err.c_str()); return false; }

  std::vector<Event> fresh;
  for (JsonVariant e : doc.as<JsonArray>()) {
    time_t ts = parseTimestamp(e["timestamp"]);
    if (ts > 0) fresh.push_back({String(e["name"] | "(unnamed)"), ts});
  }
  std::sort(fresh.begin(), fresh.end(), [](const Event &a, const Event &b) { return a.ts < b.ts; });
  events = fresh;
  Serial.printf("Parsed %u events\n", (unsigned)events.size());
  return true;
}

void poll() {
  lastPollOk = fetchEvents();
  everPolled = true;
  lastPoll = millis();
  lastPollTime = time(nullptr);
}

const Event *nextEvent(time_t now) {
  for (auto &e : events) if (e.ts > now) return &e;
  return nullptr;
}

String lastName; // to redraw title only when it changes

void draw() {
  time_t now = time(nullptr);
  const Event *ev = nextEvent(now);

  if (!ev) {
    if (lastName != "\x01none") {
      gfx->fillScreen(BG);
      gfx->setTextColor(RGB565_WHITE, BG);
      gfx->setTextSize(3);
      gfx->setCursor(20, 60);
      gfx->print(everPolled ? "No upcoming" : "Loading...");
      if (everPolled) { gfx->setCursor(20, 95); gfx->print("events"); }
      lastName = "\x01none";
    }
  } else {
    if (lastName != ev->name) {
      gfx->fillScreen(BG);
      gfx->setTextColor(RGB565_CYAN, BG);
      gfx->setTextSize(3);
      gfx->setCursor(8, 10);
      String n = ev->name;
      if (n.length() > 17) n = n.substring(0, 16) + "~";
      gfx->print(n);
      lastName = ev->name;
    }
    long d = ev->ts - now;
    char buf[24];
    long days = d / 86400, h = (d % 86400) / 3600, m = (d % 3600) / 60, s = d % 60;
    gfx->setTextColor(RGB565_WHITE, BG);
    gfx->setTextSize(4);
    snprintf(buf, sizeof(buf), "%ld day%s ", days, days == 1 ? "" : "s");
    gfx->setCursor(8, 50);
    gfx->print(buf);
    gfx->setTextSize(5);
    snprintf(buf, sizeof(buf), "%02ld:%02ld:%02ld", h, m, s);
    gfx->setCursor(8, 95);
    gfx->print(buf);
  }

  // footer
  gfx->setTextSize(1);
  gfx->setTextColor(lastPollOk ? RGB565_GREEN : RGB565_RED, BG);
  gfx->setCursor(8, 160);
  char f[40];
  struct tm lt;
  localtime_r(&lastPollTime, &lt);
  if (lastPollTime) snprintf(f, sizeof(f), "poll %s %02d:%02d   ", lastPollOk ? "OK" : "FAIL", lt.tm_hour, lt.tm_min);
  else snprintf(f, sizeof(f), "poll pending   ");
  gfx->print(f);
}

void setup() {
  Serial.begin(115200);
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, HIGH);
  gfx->begin();
  gfx->fillScreen(BG);
  gfx->setTextColor(RGB565_WHITE, BG);
  gfx->setTextSize(2);
  gfx->setCursor(8, 10);
  gfx->print("Connecting...");
  poll();
  lastName = "";
}

void loop() {
  static unsigned long lastDraw = 0;
  if (millis() - lastPoll >= POLL_INTERVAL_MS) poll();
  if (millis() - lastDraw >= 1000) { lastDraw = millis(); draw(); }
  delay(20);
}
