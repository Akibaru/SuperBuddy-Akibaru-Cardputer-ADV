// "Clawdie" — pixel-art pet inspired by the retro creature mascot Anthropic
// community folks circulate. Painted as filled 8×8 blocks on a 12×8 grid,
// so at scale 8× the character is 96×64 px and fits the left panel nicely.
//
// Geometry/color deliberately not a 1:1 clone to leave room for an
// independent look if we productize later.

#include "../buddy_common.h"
#include "../render.h"
#include <Arduino.h>

namespace clawdie {

static constexpr int SCALE    = 8;
static constexpr int GRID_W   = 12;
static constexpr int GRID_H   = 8;
static constexpr int ORIGIN_X = 12;   // centered in left 120 panel (120 - 96)/2
static constexpr int ORIGIN_Y = 45;

static constexpr uint16_t COL_BODY = 0xDBAA;  // warm salmon-orange
static constexpr uint16_t COL_EYE  = 0x0000;

// 1 = body, 0 = transparent. Eyes are overpainted on row 1 cols 3 and 8.
static const uint8_t GRID[GRID_H][GRID_W] = {
  {0,0,1,1,1,1,1,1,1,1,0,0},
  {0,0,1,1,1,1,1,1,1,1,0,0},
  {0,0,1,1,1,1,1,1,1,1,0,0},
  {1,1,1,1,1,1,1,1,1,1,1,1},
  {1,1,1,1,1,1,1,1,1,1,1,1},
  {0,0,1,1,1,1,1,1,1,1,0,0},
  {0,0,1,0,1,0,0,1,0,1,0,0},
  {0,0,1,0,1,0,0,1,0,1,0,0},
};

static inline int col2x(int c, int xOff = 0) { return ORIGIN_X + c * SCALE + xOff; }
static inline int row2y(int r, int yOff = 0) { return ORIGIN_Y + r * SCALE + yOff; }

static void drawBody(int xOff = 0, int yOff = 0) {
  auto& d = gCanvas;
  for (int r = 0; r < GRID_H; r++) {
    for (int c = 0; c < GRID_W; c++) {
      if (GRID[r][c]) {
        d.fillRect(col2x(c, xOff), row2y(r, yOff), SCALE, SCALE, COL_BODY);
      }
    }
  }
}

static void drawEyesOpen(int xOff = 0, int yOff = 0) {
  auto& d = gCanvas;
  d.fillRect(col2x(3, xOff), row2y(1, yOff), SCALE, SCALE, COL_EYE);
  d.fillRect(col2x(8, xOff), row2y(1, yOff), SCALE, SCALE, COL_EYE);
}

static void drawEyesClosed(int xOff = 0, int yOff = 0) {
  auto& d = gCanvas;
  int y = row2y(1, yOff) + SCALE - 2;
  d.fillRect(col2x(3, xOff), y, SCALE, 2, COL_EYE);
  d.fillRect(col2x(8, xOff), y, SCALE, 2, COL_EYE);
}

static void drawEyesX(int xOff = 0, int yOff = 0) {
  auto& d = gCanvas;
  int ex[] = { col2x(3, xOff), col2x(8, xOff) };
  int ey = row2y(1, yOff);
  for (int i = 0; i < 2; i++) {
    d.fillRect(ex[i], ey, SCALE, SCALE, COL_EYE);
    d.drawLine(ex[i], ey, ex[i] + SCALE - 1, ey + SCALE - 1, BUDDY_WHITE);
    d.drawLine(ex[i], ey + SCALE - 1, ex[i] + SCALE - 1, ey, BUDDY_WHITE);
  }
}

// Small heart at (x,y)
static void drawHeart(int x, int y, uint16_t col) {
  auto& d = gCanvas;
  d.fillCircle(x - 2, y, 2, col);
  d.fillCircle(x + 2, y, 2, col);
  d.fillTriangle(x - 3, y + 1, x + 3, y + 1, x, y + 5, col);
}

// ─── SLEEP ───
static void doSleep(uint32_t t) {
  drawBody();
  drawEyesClosed();
  // Drifting Zzz above-right
  buddySetColor(BUDDY_CYAN);
  buddySetCursor(col2x(9) + 6 + (t % 6), 22 - (int)(t % 6));
  buddyPrint("Z");
  buddySetColor(BUDDY_DIM);
  buddySetCursor(col2x(9) + 14 + (int)((t+3) % 6), 16 - (int)((t+3) % 5));
  buddyPrint("z");
}

// ─── IDLE ───
static void doIdle(uint32_t t) {
  // Breathe: 1px bob every ~800ms
  int bob = (t % 8 < 4) ? 0 : 1;
  drawBody(0, bob);
  // Blink every ~16 ticks (3.2s) for 1 tick
  bool blink = (t % 16) == 0;
  if (blink) drawEyesClosed(0, bob);
  else       drawEyesOpen(0, bob);
}

// ─── BUSY ───
// Typing animation: body alternates ±3px (clear key press/release motion),
// a 6px-thick WHITE hook-arm stays fixed below-right (MacBook-profile
// silhouette), AND a thinking-dots ticker above the head. Three signals
// layered so the state is readable regardless of viewing distance.
static void doBusy(uint32_t t) {
  int bob = (t & 1) ? -3 : 3;
  drawBody(0, bob);
  drawEyesOpen(0, bob);

  // Thinking dots above head — size 2 (12×16 per char)
  static const char* DOTS[] = { ".  ", ".. ", "...", " ..", "  .", "   " };
  auto& d = gCanvas;
  d.setTextColor(BUDDY_WHITE, BUDDY_BG);
  d.setTextSize(2);
  d.setCursor(col2x(4), 16);
  d.print(DOTS[t % 6]);
  d.setTextSize(1);

  // Fixed MacBook-profile forearm (body bobs around it)
  int startX = ORIGIN_X + 10 * SCALE + 4;
  int startY = ORIGIN_Y + 4 * SCALE + 4;
  int midX   = startX + 14;
  int midY   = startY + 10;
  int endX   = midX   + 14;
  int endY   = midY   - 16;
  for (int dy = 0; dy < 6; dy++) {
    d.drawLine(startX, startY + dy, midX, midY + dy, BUDDY_WHITE);
    d.drawLine(midX,   midY + dy,   endX, endY + dy, BUDDY_WHITE);
  }
}

// ─── ATTENTION ───
static void doAttention(uint32_t t) {
  // Shake horizontally ±1 px
  int xOff = (t & 1) ? 1 : -1;
  drawBody(xOff, 0);
  // Wide eyes (1 px larger)
  auto& d = gCanvas;
  d.fillRect(col2x(3, xOff) - 1, row2y(1) - 1, SCALE + 2, SCALE + 2, COL_EYE);
  d.fillRect(col2x(8, xOff) - 1, row2y(1) - 1, SCALE + 2, SCALE + 2, COL_EYE);
  // Big blinking !
  if ((t / 2) & 1) {
    d.setTextColor(BUDDY_YEL, BUDDY_BG);
    d.setTextSize(3);
    d.setCursor(col2x(5), 12);
    d.print("!");
    d.setTextSize(1);
  }
}

// ─── CELEBRATE ───
static void doCelebrate(uint32_t t) {
  // Jump arc: 0 → -8 → 0 over 4 ticks (~800ms)
  int phase = t % 8;
  int bob = (phase < 4) ? -phase * 3 : -(7 - phase) * 3;
  drawBody(0, bob);
  drawEyesOpen(0, bob);
  // Confetti rain
  static const uint16_t cols[] = { BUDDY_YEL, BUDDY_HEART, BUDDY_CYAN, BUDDY_WHITE, BUDDY_GREEN };
  auto& d = gCanvas;
  for (int i = 0; i < 7; i++) {
    int p = (t * 2 + i * 5) % 24;
    int x = 8 + i * 16;
    int y = 16 + p;
    if (y > 50) continue;
    d.fillRect(x, y, 3, 3, cols[i % 5]);
  }
}

// ─── DIZZY ───
static void doDizzy(uint32_t t) {
  // Wobble left/right
  int xOff = (t / 2 & 1) ? -3 : 3;
  drawBody(xOff, 0);
  drawEyesX(xOff, 0);
  // Orbiting stars
  auto& d = gCanvas;
  static const int8_t OX[] = { 0, 8, 12, 8, 0, -8, -12, -8 };
  static const int8_t OY[] = { -10, -6, 0, 6, 10, 6, 0, -6 };
  uint8_t p1 = t % 8;
  uint8_t p2 = (t + 4) % 8;
  d.setTextColor(BUDDY_CYAN, BUDDY_BG);
  d.setCursor(col2x(6) + OX[p1], 30 + OY[p1]);
  d.print("*");
  d.setTextColor(BUDDY_YEL, BUDDY_BG);
  d.setCursor(col2x(6) + OX[p2], 30 + OY[p2]);
  d.print("*");
}

// ─── HEART ───
static void doHeart(uint32_t t) {
  int bob = (t & 1) ? 0 : 1;
  drawBody(0, bob);
  drawEyesClosed(0, bob);
  // 3 rising hearts
  for (int i = 0; i < 3; i++) {
    int phase = (t + i * 4) % 14;
    int y = 42 - phase * 3;
    if (y < 0 || y > 44) continue;
    int x = 20 + i * 30 + ((phase / 2) & 1) * 3;
    drawHeart(x, y, BUDDY_HEART);
  }
}

}  // namespace clawdie

extern const Species CLAWDIE_SPECIES = {
  "clawdie",
  0xDBAA,
  { clawdie::doSleep, clawdie::doIdle, clawdie::doBusy, clawdie::doAttention,
    clawdie::doCelebrate, clawdie::doDizzy, clawdie::doHeart }
};
