#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include "config.h"
#include "f1data.h"
#include "ui.h"
#include "touch.h"
#include "news.h"

static F1Data shared;                       // written by net task under dataMutex
static F1Data snapshot;                     // read by UI loop
static Profiles profShared, profSnap;
static uint32_t profSharedVer = 0, profSnapVer = 0;
#ifndef DEBUG_TIME_OFFSET
#define DEBUG_TIME_OFFSET 0
#endif
static uint32_t sharedVersion = 0, snapVersion = 0;
static SemaphoreHandle_t dataMutex;
static volatile NetStage netStage = NET_WIFI;
static volatile bool netReady = false, netFailing = false, netLastOk = false;
static volatile time_t lastPollTime = 0;

static bool connectWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) vTaskDelay(pdMS_TO_TICKS(250));
  return WiFi.status() == WL_CONNECTED;
}

static bool syncTime() {
  configTzTime(TZ_INFO, NTP_SERVER);
  unsigned long t0 = millis();
  while (time(nullptr) < 1700000000 && millis() - t0 < 15000) vTaskDelay(pdMS_TO_TICKS(250));
  return time(nullptr) >= 1700000000;
}

static bool fetchData() {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, ENDPOINT_URL)) return false;
  int code = http.GET();
  Serial.printf("GET -> %d\n", code);
  if (code != 200) { http.end(); return false; }

  static F1Data tmp;
  bool ok = f1_parse(http.getStream(), tmp);
  http.end();
  if (!ok) return false;
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  shared = tmp;
  sharedVersion++;
  xSemaphoreGive(dataMutex);
  Serial.printf("f1: %u races, %u drivers, %u teams\n", tmp.nRaces, tmp.nDrivers, tmp.nTeams);
  return true;
}

static bool fetchProfiles() {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, PROFILES_URL)) return false;
  int code = http.GET();
  Serial.printf("profiles GET -> %d\n", code);
  if (code != 200) { http.end(); return false; }
  static Profiles tmp;
  bool ok = profiles_parse(http.getStream(), tmp);
  http.end();
  if (!ok) return false;
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  profShared = tmp;
  profSharedVer++;
  xSemaphoreGive(dataMutex);
  Serial.printf("profiles: %u drivers, %u teams\n", tmp.nD, tmp.nT);
  return true;
}

static bool pollOnce() {
  netStage = NET_WIFI;
  if (!connectWifi()) return false;
  netStage = NET_TIME;
  if (time(nullptr) < 1700000000 && !syncTime()) return false;
  netStage = NET_FETCH;
  bool ok = fetchData();
  if (ok) lastPollTime = time(nullptr);
  netStage = NET_DONE;
  return ok;
}

static void netTask(void *) {
  uint32_t nextEv = 0, nextNews = 0, nextProf = 0;
  for (;;) {
    if ((int32_t)(millis() - nextEv) >= 0) {
      bool ok = pollOnce();
      netLastOk = ok;
      netFailing = !ok;
      if (ok) netReady = true;
      Serial.printf("poll %s, heap %u\n", ok ? "OK" : "FAIL", (unsigned)ESP.getFreeHeap());
      nextEv = millis() + (ok ? POLL_INTERVAL_MS : (netReady ? 60000 : 10000));
    }
    if (netReady && WiFi.status() == WL_CONNECTED && (int32_t)(millis() - nextNews) >= 0) {
      bool ok = news_fetch();
      nextNews = millis() + (ok ? NEWS_POLL_MS : 5 * 60 * 1000UL);
    }
    if (netReady && WiFi.status() == WL_CONNECTED && (int32_t)(millis() - nextProf) >= 0) {
      bool ok = fetchProfiles();
      nextProf = millis() + (ok ? PROFILES_POLL_MS : 10 * 60 * 1000UL);
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

#ifdef DEBUG_CONSOLE
static time_t dbgNow = 0;
static bool dbgNet = false; static int dbgStage = 0; static bool dbgFailing = false;
static void debugConsole() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n') { if (c != '\r') line += c; continue; }
    const char *l = line.c_str();
    int a = 0, b = 0, d = 0;
    if (!strncmp(l, "now ", 4)) dbgNow = atol(l + 4);
    else if (!strncmp(l, "freeze ", 7)) ui_debugFreeze(strtoul(l + 7, nullptr, 10));
    else if (!strncmp(l, "view ", 5)) ui_debugView(atoi(l + 5));
    else if (sscanf(l, "phase %d %d", &a, &b) == 2) ui_debugPhase(a, b);
    else if (sscanf(l, "net %d %d %d", &a, &b, &d) == 3) { dbgNet = true; dbgStage = a; dbgFailing = b; }
    else if (!strcmp(l, "netlive")) dbgNet = false;
    else if (sscanf(l, "detail %d %d", &a, &b) == 2) ui_debugDetail(a, b);
    else if (!strcmp(l, "nodetail")) ui_debugDetail(0, 0);
    else if (!strcmp(l, "reader")) news_debugOpen();
    else if (!strcmp(l, "noreader")) news_debugClose();
    else if (!strncmp(l, "nav ", 4)) ui_nav(atoi(l + 4));
    else if (!strcmp(l, "snap")) ui_debugSnap();
    else if (!strcmp(l, "live")) { dbgNow = 0; ui_debugFreeze(0); dbgNet = false; }
    Serial.println("OK");
    line = "";
  }
}
#endif

void setup() {
  Serial.begin(115200);
  dataMutex = xSemaphoreCreateMutex();
  news_begin();
  touch_begin();
  ui_begin();
  Serial.printf("heap after UI init: %u (largest %u)\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
  xTaskCreate(netTask, "net", 12288, nullptr, 1, nullptr);
}

void loop() {
#ifdef DEBUG_CONSOLE
  debugConsole();
#endif
  TouchEvent te = touch_poll();
  if (te != TE_NONE && ui_ready()) {
    if (news_isOpen()) {
      if (te == TE_TAP) news_closeCurrent();
    } else if (ui_detailOpen()) {
      if (te == TE_TAP) ui_detailClose();
      else if (te == TE_LEFT) ui_detailMove(+1);
      else if (te == TE_RIGHT) ui_detailMove(-1);
    } else switch (te) {
      case TE_TAP:
        if (!ui_openDetailAt(touch_tapX(), touch_tapY()) && news_unread() > 0) news_openNewest();
        break;
      case TE_LEFT:  ui_nav(+1); break;
      case TE_RIGHT: ui_nav(-1); break;
      case TE_UP:    ui_scroll(+1); break;
      case TE_DOWN:  ui_scroll(-1); break;
      default: break;
    }
  }

  static uint32_t last = 0;
  if (millis() - last < 33) { delay(2); return; }
  last = millis();

  if (sharedVersion != snapVersion) {
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    snapshot = shared;
    snapVersion = sharedVersion;
    xSemaphoreGive(dataMutex);
  }
  if (profSharedVer != profSnapVer) {
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    profSnap = profShared;
    profSnapVer = profSharedVer;
    xSemaphoreGive(dataMutex);
  }

  UiModel m = {};
  m.stage = netStage;
  m.ready = netReady;
  m.failing = netFailing;
  m.lastOk = netLastOk;
  m.lastPollTime = lastPollTime;
  m.now = time(nullptr) + DEBUG_TIME_OFFSET;
  m.prof = profSnapVer ? &profSnap : nullptr;
#ifdef DEBUG_CONSOLE
  if (dbgNow) m.now = dbgNow;
  if (dbgNet) { m.ready = false; m.stage = (NetStage)dbgStage; m.failing = dbgFailing; }
#endif
  m.data = snapVersion ? &snapshot : nullptr;
  m.unread = news_unread();
  m.reader = news_isOpen();
  if (m.reader) news_current(m.newsTitle, sizeof(m.newsTitle), m.newsDesc, sizeof(m.newsDesc));
  ui_frame(m);
}
