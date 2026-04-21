#pragma once

// WS2812 RGB LED on Cardputer GPIO 21. Maps gState.persona to a color/pattern:
//   attention: 2Hz orange blink
//   heart:     steady soft green
//   busy:      slow cyan breathe
//   else:      off

void ledInit();
void ledUpdate();  // safe to call every loop tick; internally throttled
