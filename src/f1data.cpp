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
  out.standingsSeason = doc["standings_season"] | out.season;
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
  auto readPodium = [](JsonObject o, Podium &pd) {
    if (o.isNull()) return;
    JsonArray a = o["podium"].as<JsonArray>();
    if (a.size() < 3) return;
    pd.round = o["round"] | 0; pd.season = o["season"] | 0;
    for (int i = 0; i < 3; i++) {
      strlcpy(pd.p[i].code, a[i]["code"] | "", sizeof(pd.p[i].code));
      strlcpy(pd.p[i].name, a[i]["name"] | "", sizeof(pd.p[i].name));
      strlcpy(pd.p[i].team, a[i]["team"] | "", sizeof(pd.p[i].team));
    }
    pd.valid = true;
  };
  readPodium(doc["results"]["race"].as<JsonObject>(), out.racePodium);
  readPodium(doc["results"]["quali"].as<JsonObject>(), out.qualiPodium);
  return out.nRaces > 0;
}

bool profiles_parse(Stream &st, Profiles &out) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, st);
  if (err) { Serial.println(err.c_str()); return false; }
  out = Profiles();
  for (JsonPair kv : doc["drivers"].as<JsonObject>()) {
    if (out.nD >= MAX_DPROF) break;
    JsonObject o = kv.value().as<JsonObject>();
    DriverProfile &d = out.d[out.nD++];
    strlcpy(d.code, kv.key().c_str(), sizeof(d.code));
    strlcpy(d.name, o["full_name"] | "", sizeof(d.name));
    strlcpy(d.nat, o["nationality"] | "", sizeof(d.nat));
    strlcpy(d.dob, o["dob"] | "", sizeof(d.dob));
    strlcpy(d.birthplace, o["birthplace"] | "", sizeof(d.birthplace));
    strlcpy(d.fact, o["fun_fact"] | "", sizeof(d.fact));
    d.number = o["number"] | -1; d.height = o["height_cm"] | -1; d.weight = o["weight_kg"] | -1;
    d.debut = o["debut_year"] | -1; d.titles = o["championships"] | -1;
    d.wins = o["wins"] | -1; d.podiums = o["podiums"] | -1; d.poles = o["poles"] | -1;
  }
  for (JsonPair kv : doc["teams"].as<JsonObject>()) {
    if (out.nT >= MAX_TPROF) break;
    JsonObject o = kv.value().as<JsonObject>();
    TeamProfile &t = out.t[out.nT++];
    strlcpy(t.id, kv.key().c_str(), sizeof(t.id));
    strlcpy(t.name, o["full_name"] | "", sizeof(t.name));
    strlcpy(t.base, o["base"] | "", sizeof(t.base));
    strlcpy(t.principal, o["principal"] | "", sizeof(t.principal));
    strlcpy(t.pu, o["power_unit"] | "", sizeof(t.pu));
    strlcpy(t.chassis, o["chassis"] | "", sizeof(t.chassis));
    strlcpy(t.fact, o["fun_fact"] | "", sizeof(t.fact));
    t.founded = o["founded"] | -1; t.titles = o["championships"] | -1; t.wins = o["wins"] | -1;
  }
  return out.nD > 0 || out.nT > 0;
}

const DriverProfile *findDriverProfile(const Profiles *p, const char *code) {
  if (p) for (int i = 0; i < p->nD; i++) if (!strcmp(p->d[i].code, code)) return &p->d[i];
  return nullptr;
}
const TeamProfile *findTeamProfile(const Profiles *p, const char *id) {
  if (p) for (int i = 0; i < p->nT; i++) if (!strcmp(p->t[i].id, id)) return &p->t[i];
  return nullptr;
}
