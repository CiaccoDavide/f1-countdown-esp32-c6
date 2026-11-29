#pragma once
enum TouchEvent { TE_NONE, TE_TAP, TE_LEFT, TE_RIGHT, TE_UP, TE_DOWN };
void touch_begin();
TouchEvent touch_poll();   // call often (every loop iteration); swipes fire while the finger is still moving
