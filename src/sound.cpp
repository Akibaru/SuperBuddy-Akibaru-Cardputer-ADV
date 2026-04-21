#include "sound.h"
#include <M5Cardputer.h>

static uint8_t currentVolume = 72;
static bool speakerReady = false;

void soundInit(uint8_t volume) {
  currentVolume = volume;
  M5Cardputer.Speaker.begin();
  M5Cardputer.Speaker.setAllChannelVolume(255);
  M5Cardputer.Speaker.setVolume(currentVolume);
  speakerReady = M5Cardputer.Speaker.isEnabled();
}

void soundSetVolume(uint8_t volume) {
  currentVolume = volume;
  if (speakerReady) {
    M5Cardputer.Speaker.setVolume(currentVolume);
  }
}
void soundCue(SoundCue cue) {
  if (!speakerReady || currentVolume == 0) return;

  switch (cue) {
    case SOUND_CONNECT:
      M5Cardputer.Speaker.tone(1320, 45, 0, true);
      break;
    case SOUND_PROMPT:
      M5Cardputer.Speaker.tone(1760, 70, 0, true);
      break;
    case SOUND_APPROVE:
      M5Cardputer.Speaker.tone(1568, 45, 0, true);
      break;
    case SOUND_DENY:
      M5Cardputer.Speaker.tone(440, 90, 0, true);
      break;
    case SOUND_ADJUST:
    default:
      M5Cardputer.Speaker.tone(1047, 30, 0, true);
      break;
  }
}
