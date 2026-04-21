#pragma once
#include <M5Cardputer.h>

// Global off-screen canvas. All SuperBuddy drawing targets this sprite; uiDraw()
// pushes it to the display in one shot. Cardputer-ADV has no PSRAM, so the
// 240x135x16-bit buffer stays in internal RAM.
extern M5Canvas gCanvas;

void renderInit();
void renderPush();
