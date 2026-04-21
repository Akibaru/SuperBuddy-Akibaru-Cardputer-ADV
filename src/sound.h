#pragma once
#include <stdint.h>

enum SoundCue : uint8_t {
  SOUND_CONNECT,
  SOUND_PROMPT,
  SOUND_APPROVE,
  SOUND_DENY,
  SOUND_ADJUST,
};

void soundInit(uint8_t volume);
void soundSetVolume(uint8_t volume);
void soundCue(SoundCue cue);
