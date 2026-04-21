#include "buddy_common.h"
#include "render.h"
#include <string.h>

// Geometry — left panel of 240x135 landscape. Body sprite is 5 lines ×
// 12 chars (72×40 px at font size 1); BUDDY_Y_BASE leaves room for
// overlay glyphs above (Z's, !'s, confetti) and sits below the 14px header.
const int BUDDY_X_CENTER   = 60;
const int BUDDY_CANVAS_W   = 120;
const int BUDDY_Y_BASE     = 55;
const int BUDDY_Y_OVERLAY  = 22;
const int BUDDY_CHAR_W     = 6;
const int BUDDY_CHAR_H     = 8;

// Colors (RGB565) — match upstream so species data ports 1:1
const uint16_t BUDDY_BG     = 0x0000;
const uint16_t BUDDY_HEART  = 0xF810;
const uint16_t BUDDY_DIM    = 0x8410;
const uint16_t BUDDY_YEL    = 0xFFE0;
const uint16_t BUDDY_WHITE  = 0xFFFF;
const uint16_t BUDDY_CYAN   = 0x07FF;
const uint16_t BUDDY_GREEN  = 0x07E0;
const uint16_t BUDDY_PURPLE = 0xA01F;
const uint16_t BUDDY_RED    = 0xF800;
const uint16_t BUDDY_BLUE   = 0x041F;

void buddyPrintLine(const char* line, int yPx, uint16_t color, int xOff) {
  auto& d = gCanvas;
  int len = (int)strlen(line);
  int w = len * BUDDY_CHAR_W;
  int x = BUDDY_X_CENTER - w / 2 + xOff;
  d.setFont(&fonts::Font0);
  d.setTextSize(1);
  d.setTextColor(color, BUDDY_BG);
  d.setCursor(x, yPx);
  for (int i = 0; i < len; i++) d.print(line[i]);
}

void buddyPrintSprite(const char* const* lines, uint8_t nLines,
                      int yOffset, uint16_t color, int xOff) {
  for (uint8_t i = 0; i < nLines; i++) {
    buddyPrintLine(lines[i],
                   BUDDY_Y_BASE + yOffset + i * BUDDY_CHAR_H,
                   color, xOff);
  }
}

void buddySetCursor(int x, int y) { gCanvas.setCursor(x, y); }
void buddySetColor(uint16_t fg)   { gCanvas.setFont(&fonts::Font0); gCanvas.setTextColor(fg, BUDDY_BG); }
void buddyPrint(const char* s)    { gCanvas.setFont(&fonts::Font0); gCanvas.setTextSize(1); gCanvas.print(s); }
