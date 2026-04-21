#include "render.h"

M5Canvas gCanvas(&M5Cardputer.Display);

void renderInit() {
  M5Cardputer.Display.setRotation(1);
  M5Cardputer.Display.setBrightness(128);
  gCanvas.setColorDepth(16);
  gCanvas.createSprite(240, 135);
  gCanvas.setTextWrap(false);
  gCanvas.fillSprite(0x0000);
  gCanvas.pushSprite(0, 0);
}

void renderPush() {
  gCanvas.pushSprite(0, 0);
}
