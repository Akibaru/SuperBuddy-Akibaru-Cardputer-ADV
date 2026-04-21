#include "settings.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "sound.h"

SuperBuddySettings gSettings = {};

static void copyToast(const char* text) {
  if (!text) text = "";
  strncpy(gSettings.toast, text, sizeof(gSettings.toast) - 1);
  gSettings.toast[sizeof(gSettings.toast) - 1] = '\0';
  gSettings.toastUntilMs = millis() + 1800;
}

void settingsInit() {
  gSettings.language = LANG_EN;
  gSettings.textScale = 2;
  gSettings.volume = 72;
  gSettings.toastUntilMs = 0;
  gSettings.toast[0] = '\0';
}

void settingsToggleLanguage() {
  gSettings.language = (gSettings.language == LANG_EN) ? LANG_ZH : LANG_EN;
  copyToast(gSettings.language == LANG_EN ? "Language: English" : "Language: Chinese");
  soundCue(SOUND_ADJUST);
}

void settingsAdjustTextScale(int delta) {
  int next = (int)gSettings.textScale + delta;
  if (next < 1) next = 1;
  if (next > 3) next = 3;
  gSettings.textScale = (uint8_t)next;

  char buf[32];
  snprintf(buf, sizeof(buf), "Text: %u", gSettings.textScale);
  copyToast(buf);
  soundCue(SOUND_ADJUST);
}

void settingsAdjustVolume(int delta) {
  int next = (int)gSettings.volume + delta;
  if (next < 0) next = 0;
  if (next > 255) next = 255;
  gSettings.volume = (uint8_t)next;
  soundSetVolume(gSettings.volume);

  char buf[40];
  snprintf(buf, sizeof(buf), "Volume: %u", gSettings.volume);
  copyToast(buf);
  soundCue(SOUND_ADJUST);
}

void settingsShowToast(const char* text) {
  copyToast(text);
}

const char* settingsLanguageName() {
  return gSettings.language == LANG_EN ? "EN" : "ZH";
}
