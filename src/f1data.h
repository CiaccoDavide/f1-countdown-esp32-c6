#pragma once
#include <Arduino.h>
#include <time.h>

enum SessionIdx { S_FP1, S_FP2, S_FP3, S_SQ, S_S, S_Q, S_RACE, S_N };

struct Race {
  uint8_t round;
  char name[24], loc[16], circuit[12];
  time_t t[S_N];            // 0 = session not present
};
struct Driver { uint8_t pos; char code[4], name[16], team[16]; uint16_t pts; };
struct Team   { uint8_t pos; char id[16], name[20]; uint16_t pts; };

#define MAX_RACES 26
#define MAX_DRIVERS 28
#define MAX_TEAMS 12

struct PodiumEntry { char code[4], name[16], team[16]; };
struct Podium { bool valid = false; uint8_t round = 0; uint16_t season = 0; PodiumEntry p[3]; };

struct F1Data {
  uint8_t nRaces = 0, nDrivers = 0, nTeams = 0;
  uint16_t season = 0, standingsSeason = 0;
  Race races[MAX_RACES];
  Driver drivers[MAX_DRIVERS];
  Team teams[MAX_TEAMS];
  Podium racePodium, qualiPodium;   // latest completed race / upcoming race's qualifying
};

time_t parseTimestamp(const char *s);        // ISO-8601 ("...Z" or +HH:MM; none = UTC)
bool f1_parse(Stream &s, F1Data &out);       // parse data/f1.json

struct DriverProfile {
  char code[4], name[28], nat[16], dob[11], birthplace[28], fact[64];
  int16_t number, height, weight, debut, titles, wins, podiums, poles;   // -1 = unknown
};
struct TeamProfile {
  char id[16], name[32], base[28], principal[24], pu[16], chassis[12], fact[64];
  int16_t founded, titles, wins;                                         // -1 = unknown
};
#define MAX_DPROF 28
#define MAX_TPROF 12
struct Profiles {
  uint8_t nD = 0, nT = 0;
  DriverProfile d[MAX_DPROF];
  TeamProfile t[MAX_TPROF];
};

bool profiles_parse(Stream &s, Profiles &out);
const DriverProfile *findDriverProfile(const Profiles *p, const char *code);
const TeamProfile *findTeamProfile(const Profiles *p, const char *id);
