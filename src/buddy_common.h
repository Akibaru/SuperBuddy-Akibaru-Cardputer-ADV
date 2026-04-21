#pragma once
#include <stdint.h>

// Shared helpers for upstream-compat ASCII species files. Species lives in
// src/buddies/<name>.cpp and defines 7 state functions (one per PersonaState).
//
// Ported from anthropics/claude-desktop-buddy src/buddy_common.h + buddy.cpp.
// Simplified: no scale factor. Coordinates
// adjusted for 240x135 landscape left panel.

// Geometry
extern const int BUDDY_X_CENTER;    // horizontal center of left panel
extern const int BUDDY_CANVAS_W;    // width of pet drawing area
extern const int BUDDY_Y_BASE;      // top Y of the 5-line body sprite
extern const int BUDDY_Y_OVERLAY;   // top Y for overlay chars (Z, !, *, v)
extern const int BUDDY_CHAR_W;      // 6 at font size 1
extern const int BUDDY_CHAR_H;      // 8 at font size 1

// Common palette (RGB565)
extern const uint16_t BUDDY_BG;
extern const uint16_t BUDDY_HEART;
extern const uint16_t BUDDY_DIM;
extern const uint16_t BUDDY_YEL;
extern const uint16_t BUDDY_WHITE;
extern const uint16_t BUDDY_CYAN;
extern const uint16_t BUDDY_GREEN;
extern const uint16_t BUDDY_PURPLE;
extern const uint16_t BUDDY_RED;
extern const uint16_t BUDDY_BLUE;

// Print one line centered around BUDDY_X_CENTER (with optional x-offset).
void buddyPrintLine(const char* line, int yPx, uint16_t color, int xOff = 0);

// Print an N-line sprite block. `yOffset` is added to BUDDY_Y_BASE for top row.
void buddyPrintSprite(const char* const* lines, uint8_t nLines,
                      int yOffset, uint16_t color, int xOff = 0);

// Ad-hoc particle drawing helpers
void buddySetCursor(int x, int y);
void buddySetColor(uint16_t fg);
void buddyPrint(const char* s);

// Per-species state function signature — takes global tick count.
typedef void (*StateFn)(uint32_t t);

struct Species {
  const char* name;
  uint16_t    bodyColor;
  StateFn     states[7];   // index = PersonaState (0=sleep .. 6=heart)
};
