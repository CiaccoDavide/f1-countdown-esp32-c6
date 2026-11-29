#pragma once
#include <Arduino.h>

void news_begin();
bool news_fetch();               // call from the network task
int  news_unread();
bool news_isOpen();
bool news_openNewest();          // open newest unread item; false if none
void news_current(char *title, size_t tn, char *desc, size_t dn);
void news_closeCurrent();        // marks it read (persisted)
#ifdef DEBUG_CONSOLE
bool news_debugOpen();   // open the newest item regardless of read state
void news_debugClose();
#endif
