#include "news.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <vector>
#include "config.h"

struct NewsItem { uint32_t id; String title, desc; bool read; };

static std::vector<NewsItem> items;
static SemaphoreHandle_t mtx;
static const int MAX_READ = 40;
static uint32_t readIds[MAX_READ];
static int readCount = 0;
static bool haveState = false;
static bool opened = false;
static uint32_t openId = 0;
static String curTitle, curDesc;
static Preferences prefs;

static uint32_t fnv1a(const String &s) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < s.length(); i++) { h ^= (uint8_t)s[i]; h *= 16777619u; }
  return h;
}

static bool isRead(uint32_t id) {
  for (int i = 0; i < readCount; i++) if (readIds[i] == id) return true;
  return false;
}
static void saveRead() { prefs.putBytes("read", readIds, readCount * sizeof(uint32_t)); }
static void addRead(uint32_t id) {
  if (isRead(id)) return;
  if (readCount == MAX_READ) { memmove(readIds, readIds + 1, (MAX_READ - 1) * sizeof(uint32_t)); readCount--; }
  readIds[readCount++] = id;
}

void news_begin() {
  mtx = xSemaphoreCreateMutex();
  prefs.begin("news", false);
  size_t n = prefs.getBytesLength("read");
  if (n > 0 && n <= sizeof(readIds)) { prefs.getBytes("read", readIds, n); readCount = n / sizeof(uint32_t); haveState = true; }
  Serial.printf("news: %d read ids stored\n", readCount);
}

// ---- text cleanup: CDATA, entities, tags, UTF-8 -> ASCII, whitespace ----
static const char *LATIN1 = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";

static String clean(String s, size_t maxLen) {
  s.replace("<![CDATA[", ""); s.replace("]]>", "");
  // decode entities
  String d; d.reserve(s.length());
  for (size_t i = 0; i < s.length(); i++) {
    if (s[i] == '&') {
      int e = s.indexOf(';', i);
      if (e > 0 && e - (int)i <= 8) {
        String ent = s.substring(i + 1, e);
        const char *r = nullptr; char buf[2] = {0, 0};
        if (ent == "amp") r = "&"; else if (ent == "lt") r = "<"; else if (ent == "gt") r = ">";
        else if (ent == "quot") r = "\""; else if (ent == "apos") r = "'"; else if (ent == "nbsp") r = " ";
        else if (ent == "ndash" || ent == "mdash") r = "-";
        else if (ent == "rsquo" || ent == "lsquo") r = "'"; else if (ent == "rdquo" || ent == "ldquo") r = "\"";
        else if (ent[0] == '#') {
          long v = (ent[1] == 'x' || ent[1] == 'X') ? strtol(ent.c_str() + 2, nullptr, 16) : strtol(ent.c_str() + 1, nullptr, 10);
          if (v == 8211 || v == 8212) r = "-"; else if (v == 8216 || v == 8217) r = "'"; else if (v == 8220 || v == 8221) r = "\"";
          else if (v >= 32 && v < 127) { buf[0] = (char)v; r = buf; } else r = "?";
        }
        if (r) { d += r; i = e; continue; }
      }
    }
    d += s[i];
  }
  // strip tags, map UTF-8, collapse whitespace
  String o; o.reserve(d.length());
  bool inTag = false, lastSpace = true;
  for (size_t i = 0; i < d.length() && o.length() < maxLen; i++) {
    uint8_t c = d[i];
    if (c == '<') { inTag = true; continue; }
    if (c == '>' && inTag) { inTag = false; if (!lastSpace) { o += ' '; lastSpace = true; } continue; }
    if (inTag) continue;
    char out = 0; const char *multi = nullptr;
    if (c < 0x80) out = (c < 32) ? ' ' : c;
    else if (c == 0xE2 && i + 2 < d.length()) {
      uint8_t b1 = d[i + 1], b2 = d[i + 2]; i += 2;
      if (b1 == 0x80 && (b2 == 0x93 || b2 == 0x94)) out = '-';
      else if (b1 == 0x80 && (b2 == 0x98 || b2 == 0x99)) out = '\'';
      else if (b1 == 0x80 && (b2 == 0x9C || b2 == 0x9D)) out = '"';
      else if (b1 == 0x80 && b2 == 0xA6) multi = "...";
      else out = '?';
    } else if (c == 0xC3 && i + 1 < d.length()) {
      uint8_t b = d[++i]; out = (b >= 0x80 && b <= 0xBF) ? LATIN1[b - 0x80] : '?';
    } else if (c >= 0xC0) { // other multibyte lead: skip continuation bytes
      int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1; i += extra; out = '?';
    } else continue;  // stray continuation byte
    if (multi) { o += multi; lastSpace = false; continue; }
    if (out == ' ') { if (!lastSpace) { o += ' '; lastSpace = true; } }
    else { o += out; lastSpace = false; }
  }
  o.trim();
  return o;
}

static bool tagText(const String &s, const char *tag, int from, int to, String &out) {
  String open = String("<") + tag;
  int p = from;
  while (true) {
    p = s.indexOf(open, p);
    if (p < 0 || p >= to) return false;
    char nx = s[p + open.length()];
    if (nx == '>' || nx == ' ') break;
    p += open.length();
  }
  int gt = s.indexOf('>', p);
  int end = s.indexOf(String("</") + tag + ">", gt);
  if (gt < 0 || end < 0 || end > to) return false;
  out = s.substring(gt + 1, end);
  return true;
}

bool news_fetch() {
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http; http.setTimeout(10000);
  http.setUserAgent("Mozilla/5.0");
  if (!http.begin(client, NEWS_URL)) return false;
  int code = http.GET();
  Serial.printf("news GET -> %d\n", code);
  if (code != 200) { http.end(); return false; }
  int len = http.getSize();
  if (len > 120000) { http.end(); return false; }
  String body = http.getString();
  http.end();

  std::vector<NewsItem> fresh;
  int pos = 0;
  while ((int)fresh.size() < NEWS_MAX_ITEMS) {
    int a = body.indexOf("<item>", pos);
    if (a < 0) break;
    int b = body.indexOf("</item>", a);
    if (b < 0) break;
    String t, d, g;
    if (tagText(body, "title", a, b, t)) {
      if (!tagText(body, "guid", a, b, g) && !tagText(body, "link", a, b, g)) g = t;
      tagText(body, "description", a, b, d);
      g.trim();
      fresh.push_back({fnv1a(g), clean(t, 90), clean(d, 400), false});
    }
    pos = b + 7;
  }
  if (fresh.empty()) return false;

  xSemaphoreTake(mtx, portMAX_DELAY);
  if (!haveState) {  // first run: only the newest few are unread
    for (size_t i = NEWS_INITIAL_UNREAD; i < fresh.size(); i++) addRead(fresh[i].id);
    haveState = true; saveRead();
  }
  for (auto &it : fresh) it.read = isRead(it.id);
  items = fresh;
  xSemaphoreGive(mtx);
  Serial.printf("news: %u items, %d unread\n", (unsigned)fresh.size(), news_unread());
  return true;
}

int news_unread() {
  int n = 0;
  xSemaphoreTake(mtx, portMAX_DELAY);
  for (auto &it : items) if (!it.read) n++;
  xSemaphoreGive(mtx);
  return n;
}

bool news_isOpen() { return opened; }

bool news_openNewest() {
  bool ok = false;
  xSemaphoreTake(mtx, portMAX_DELAY);
  for (auto &it : items) if (!it.read) { openId = it.id; curTitle = it.title; curDesc = it.desc; ok = true; break; }
  xSemaphoreGive(mtx);
  opened = ok;
  return ok;
}

void news_current(char *title, size_t tn, char *desc, size_t dn) {
  strlcpy(title, curTitle.c_str(), tn);
  strlcpy(desc, curDesc.c_str(), dn);
}

void news_closeCurrent() {
  if (!opened) return;
  xSemaphoreTake(mtx, portMAX_DELAY);
  for (auto &it : items) if (it.id == openId) it.read = true;
  addRead(openId); saveRead();
  xSemaphoreGive(mtx);
  opened = false;
}

#ifdef DEBUG_CONSOLE
bool news_debugOpen() {
  bool ok = false;
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (!items.empty()) { openId = items[0].id; curTitle = items[0].title; curDesc = items[0].desc; ok = true; }
  xSemaphoreGive(mtx);
  opened = ok;
  return ok;
}
void news_debugClose() { opened = false; }
#endif
