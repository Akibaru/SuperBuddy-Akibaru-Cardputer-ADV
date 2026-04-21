#include "pet.h"
#include "state.h"
#include "buddy_common.h"
#include "render.h"
#include <Arduino.h>

// Available species (v1 default = clawdie pixel pet; capybara kept as
// a port from upstream for character-pack selector in Phase 3+)
extern const Species CLAWDIE_SPECIES;
extern const Species CAPYBARA_SPECIES;

static const Species* currentSpecies = &CLAWDIE_SPECIES;

// Animation tick — advances every TICK_MS so species pose sequences look
// like the upstream original. uiDraw calls petDraw at ~10Hz; petDraw
// only increments the tick every 200ms so poses cycle at 5fps.
static uint32_t tickCount  = 0;
static uint32_t nextTickAt = 0;
static const uint32_t TICK_MS = 200;

void petDraw() {
  uint32_t now = millis();
  if ((int32_t)(now - nextTickAt) >= 0) {
    nextTickAt = now + TICK_MS;
    tickCount++;
  }

  // ui.cpp's uiDraw already fillSprite'd the canvas before calling us,
  // so no clear is needed here.
  uint8_t idx = (uint8_t)gState.persona;
  if (idx >= 7) idx = PS_IDLE;
  if (currentSpecies && currentSpecies->states[idx]) {
    currentSpecies->states[idx](tickCount);
  }
}
