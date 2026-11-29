#pragma once
#include <Arduino.h>
#include <time.h>
#include "f1data.h"

enum NetStage : uint8_t { NET_WIFI = 0, NET_TIME = 1, NET_FETCH = 2, NET_DONE = 3 };

struct UiModel {
  NetStage stage;
  bool ready;        // events fetched at least once
  bool failing;      // last attempt failed
  bool lastOk;
  time_t lastPollTime;
  time_t now;
  const F1Data *data;   // null until the first successful fetch
  const Profiles *prof; // null until profiles.json is fetched
  int unread;
  bool reader;          // news reader overlay open
  char newsTitle[96];
  char newsDesc[420];
};

void ui_begin();
void ui_frame(const UiModel &m);
void ui_nav(int dir);      // +1 = next view (swipe left), -1 = previous
void ui_scroll(int dir);   // +1 = scroll list down (swipe up), -1 = up
bool ui_detailOpen();
bool ui_openDetailAt(int x, int y);   // tap on a standings row -> detail panel (true if opened)
void ui_detailClose();
void ui_detailMove(int dir);          // next/previous driver or team
bool ui_ready();   // true once the boot/connect sequence is done
#ifdef DEBUG_CONSOLE
void ui_debugFreeze(uint32_t ms);
void ui_debugView(int v);
void ui_debugPhase(int ph, uint32_t t);
void ui_debugDetail(int kind, int idx);
void ui_debugSnap();
#endif
