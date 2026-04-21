#pragma once
#include <stdint.h>

enum UiLanguage : uint8_t {
  LANG_EN = 0,
  LANG_ZH = 1,
};

struct SuperBuddySettings {
  UiLanguage language;
  uint8_t textScale;
  uint8_t volume;
  uint32_t toastUntilMs;
  char toast[64];
};

extern SuperBuddySettings gSettings;

void settingsInit();
void settingsToggleLanguage();
void settingsAdjustTextScale(int delta);
void settingsAdjustVolume(int delta);
void settingsShowToast(const char* text);
const char* settingsLanguageName();
