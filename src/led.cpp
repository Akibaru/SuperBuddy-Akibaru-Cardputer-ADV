#include "led.h"
#include "state.h"
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <math.h>

// Cardputer's onboard WS2812 is on GPIO 21 (single pixel, GRB ordering).
static constexpr uint8_t LED_PIN = 21;

static Adafruit_NeoPixel pixel(1, LED_PIN, NEO_GRB + NEO_KHZ800);
static uint32_t lastUpdateMs = 0;

static inline void writeRGB(uint8_t r, uint8_t g, uint8_t b) {
  pixel.setPixelColor(0, pixel.Color(r, g, b));
  pixel.show();
}

void ledInit() {
  pixel.begin();
  pixel.clear();
  pixel.show();
}

void ledUpdate() {
  // Throttle to 20Hz — WS2812 writes are cheap but blink cadence needs
  // only ~10Hz to look clean.
  uint32_t now = millis();
  if (now - lastUpdateMs < 50) return;
  lastUpdateMs = now;

  switch (gState.persona) {
    case PS_ATTENTION: {
      // 2Hz bright orange blink — the big visual signal in the money shot.
      bool on = ((now / 250) % 2) == 0;
      if (on) writeRGB(255, 110, 0);
      else    writeRGB(0, 0, 0);
      break;
    }
    case PS_HEART:
      // Steady soft green for the 3s heart window after a fast approve.
      writeRGB(0, 160, 30);
      break;
    case PS_CELEBRATE: {
      // 5Hz rainbow cycle — maximum party energy for the 50K level-up.
      int phase = (now / 200) % 6;
      switch (phase) {
        case 0: writeRGB(255,  0,   0 ); break;  // red
        case 1: writeRGB(255, 120,  0 ); break;  // orange
        case 2: writeRGB(255, 220,  0 ); break;  // yellow
        case 3: writeRGB(0,   220, 40 ); break;  // green
        case 4: writeRGB(0,   120, 255); break;  // blue
        case 5: writeRGB(180, 0,   220); break;  // purple
      }
      break;
    }
    case PS_DIZZY: {
      // 10Hz cyan/yellow flicker — woozy visual
      bool on = ((now / 100) % 2) == 0;
      if (on) writeRGB(0,   200, 200);
      else    writeRGB(200, 200, 0  );
      break;
    }
    case PS_BUSY: {
      // Slow cyan breathe while CC is working.
      float phase = (sinf((float)now / 400.0f) + 1.0f) / 2.0f;
      int b = 10 + (int)(25.0f * phase);
      writeRGB(0, b, b);
      break;
    }
    case PS_SLEEP:
    case PS_IDLE:
    default:
      writeRGB(0, 0, 0);
      break;
  }
}
