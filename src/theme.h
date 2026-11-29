#pragma once
#include <stdint.h>

// The JD9853 panel on this board shows red/blue swapped with the ST7789 init, so build colors as BGR.
#define PANEL_BGR 1
#if PANEL_BGR
#define RGB(r, g, b) ((uint16_t)((((b) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((r) >> 3)))
#else
#define RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#endif

static const uint16_t C_BG0     = RGB(8, 8, 11);
static const uint16_t C_BG1     = RGB(16, 16, 21);
static const uint16_t C_RED     = RGB(238, 0, 0);     // F1 red
static const uint16_t C_RED_MID = RGB(130, 0, 0);
static const uint16_t C_RED_DIM = RGB(52, 0, 0);
static const uint16_t C_WHITE   = RGB(244, 244, 246);
static const uint16_t C_GREY    = RGB(118, 124, 136);
static const uint16_t C_DIM     = RGB(30, 32, 38);
static const uint16_t C_GHOST   = RGB(24, 10, 12);    // unlit 7-seg segments
static const uint16_t C_CYAN    = RGB(0, 190, 220);
static const uint16_t C_GREEN   = RGB(0, 210, 100);
