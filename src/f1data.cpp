#include "f1data.h"
#include <ArduinoJson.h>

time_t parseTimestamp(const char *s) {
  if (!s) return 0;
  int Y, M, D, h = 0, m = 0, sec = 0;
  if (sscanf(s, "%d-%d-%dT%d:%d:%d", &Y, &M, &D, &h, &m, &sec) < 3 &&
      sscanf(s, "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &sec) < 3) return 0;
  static const int cum[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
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

bool f1_parse(Stream &s, F1Data &out) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, s);
  if (err) { Serial.println(err.c_str()); return false; }

  out = F1Data();
  out.season = doc["season"] | 0;
  static const char *keys[S_N] = {"fp1", "fp2", "fp3", "sq", "s", "q", "race"};
  for (JsonObject r : doc["races"].as<JsonArray>()) {
    if (out.nRaces >= MAX_RACES) break;
    Race &d = out.races[out.nRaces++];
    d.round = r["r"] | 0;
    strlcpy(d.name, r["name"] | "", sizeof(d.name));
    strlcpy(d.loc, r["loc"] | "", sizeof(d.loc));
    strlcpy(d.circuit, r["circuit"] | "", sizeof(d.circuit));
    for (int i = 0; i < S_N; i++) d.t[i] = parseTimestamp(r[keys[i]] | (const char *)nullptr);
  }
  for (JsonObject r : doc["drivers"].as<JsonArray>()) {
    if (out.nDrivers >= MAX_DRIVERS) break;
    Driver &d = out.drivers[out.nDrivers++];
    d.pos = r["p"] | 0; d.pts = r["pts"] | 0;
    strlcpy(d.code, r["code"] | "", sizeof(d.code));
    strlcpy(d.name, r["name"] | "", sizeof(d.name));
    strlcpy(d.team, r["team"] | "", sizeof(d.team));
  }
  for (JsonObject r : doc["teams"].as<JsonArray>()) {
    if (out.nTeams >= MAX_TEAMS) break;
    Team &d = out.teams[out.nTeams++];
    d.pos = r["p"] | 0; d.pts = r["pts"] | 0;
    strlcpy(d.id, r["id"] | "", sizeof(d.id));
    strlcpy(d.name, r["name"] | "", sizeof(d.name));
  }
  return out.nRaces > 0;
}
