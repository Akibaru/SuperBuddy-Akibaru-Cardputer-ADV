#include <Arduino.h>
#include <ArduinoJson.h>
#include <M5Cardputer.h>
#include <esp_mac.h>
#include <memory>
#include <string.h>
#include <vector>

#include "adv_keyboard.h"
#include "app_config.h"
#include "ble_bridge.h"
#include "led.h"
#include "settings.h"
#include "sound.h"
#include "state.h"
#include "ui.h"

static char btName[20] = SUPERBUDDY_BLE_PREFIX "ADV";
static char lineBuf[2048];
static size_t lineLen = 0;

static void sendRaw(const char* s) {
  bleWrite((const uint8_t*)s, strlen(s));
}

static void sendAck(const char* cmd, bool ok, const char* error = nullptr) {
  char buf[160];
  int n = 0;
  if (error && !ok) {
    n = snprintf(buf, sizeof(buf),
                 "{\"ack\":\"%s\",\"ok\":false,\"n\":0,\"error\":\"%s\"}\n",
                 cmd, error);
  } else {
    n = snprintf(buf, sizeof(buf),
                 "{\"ack\":\"%s\",\"ok\":%s,\"n\":0}\n",
                 cmd, ok ? "true" : "false");
  }
  if (n > 0) sendRaw(buf);
}

static void sendStatus() {
  int pct = M5.Power.getBatteryLevel();
  int mv = M5.Power.getBatteryVoltage();
  int ma = M5.Power.getBatteryCurrent();
  bool usb = M5.Power.isCharging() != m5::Power_Class::is_discharging;
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;

  char buf[384];
  int n = snprintf(buf, sizeof(buf),
    "{\"ack\":\"status\",\"ok\":true,\"n\":0,\"data\":{"
    "\"name\":\"" SUPERBUDDY_APP_NAME "\",\"owner\":\"" SUPERBUDDY_AUTHOR "\",\"sec\":false,"
    "\"bat\":{\"pct\":%d,\"mV\":%d,\"mA\":%d,\"usb\":%s},"
    "\"sys\":{\"up\":%lu,\"heap\":%u},"
    "\"stats\":{\"appr\":0,\"deny\":0,\"vel\":0,\"nap\":0,\"lvl\":%lu}"
    "}}\n",
    pct, mv, ma, usb ? "true" : "false",
    (unsigned long)(millis() / 1000), ESP.getFreeHeap(),
    (unsigned long)(gState.tokens / 50000));
  if (n > 0) sendRaw(buf);
}

static bool handleCommandLine(const char* s, size_t n) {
  JsonDocument doc;
  if (deserializeJson(doc, s, n)) return false;

  const char* cmd = doc["cmd"] | nullptr;
  if (!cmd) return false;

  if (strcmp(cmd, "status") == 0) {
    sendStatus();
    return true;
  }
  if (strcmp(cmd, "name") == 0 || strcmp(cmd, "owner") == 0) {
    sendAck(cmd, true);
    return true;
  }
  if (strcmp(cmd, "unpair") == 0) {
    bleClearBonds();
    sendAck(cmd, true);
    return true;
  }
  return false;
}

static void handleLine(const char* s, size_t n) {
  Serial.print("[rx] ");
  Serial.write((const uint8_t*)s, n);
  Serial.println();

  if (!handleCommandLine(s, n)) {
    stateApplyJson(s, n);
  }
  uiInvalidate();
}

static void drainBle() {
  while (bleAvailable()) {
    int c = bleRead();
    if (c < 0) break;
    if (c == '\n' || c == '\r') {
      if (lineLen > 0) {
        lineBuf[lineLen] = '\0';
        handleLine(lineBuf, lineLen);
        lineLen = 0;
      }
    } else if (lineLen < sizeof(lineBuf) - 1) {
      lineBuf[lineLen++] = (char)c;
    } else {
      lineLen = 0;
      Serial.println("[rx] line overflow, reset");
    }
  }
}

static void sendPermission(const char* decision) {
  if (!gState.hasPrompt || !gState.promptId[0]) return;

  char buf[200];
  int n = snprintf(buf, sizeof(buf),
                   "{\"cmd\":\"permission\",\"id\":\"%s\",\"decision\":\"%s\"}\n",
                   gState.promptId, decision);
  if (n <= 0) return;

  bleWrite((const uint8_t*)buf, (size_t)n);
  Serial.printf("[tx] %s -> %s\n", decision, gState.promptId);

  if (strcmp(decision, "once") == 0) {
    stateOnApproved();
    soundCue(SOUND_APPROVE);
  } else if (strcmp(decision, "deny") == 0) {
    soundCue(SOUND_DENY);
  }

  gState.hasPrompt = false;
  gState.promptId[0] = '\0';
  uiInvalidate();
}

static bool wordHasFreshAny(const std::vector<char>& current, const std::vector<char>& previous, const char* chars) {
  for (const char* p = chars; *p; ++p) {
    bool now = false;
    bool before = false;
    for (char c : current) {
      if (c == *p) {
        now = true;
        break;
      }
    }
    for (char c : previous) {
      if (c == *p) {
        before = true;
        break;
      }
    }
    if (now && !before) return true;
  }
  return false;
}

static bool wordsEqual(const std::vector<char>& a, const std::vector<char>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (a[i] != b[i]) return false;
  }
  return true;
}

static void handleKeyboard() {
  static std::vector<char> lastWord;
  static bool lastPressed = false;
  static bool lastFn = false;
  static bool lastEnter = false;
  static bool lastDel = false;

  bool prs = M5Cardputer.Keyboard.isPressed();
  auto st = M5Cardputer.Keyboard.keysState();
  bool changed = (prs != lastPressed) ||
                 (st.fn != lastFn) ||
                 (st.enter != lastEnter) ||
                 (st.del != lastDel) ||
                 !wordsEqual(st.word, lastWord);
  if (!changed) return;

  Serial.printf("[kbd] change! isPressed=%d\n", (int)prs);

  auto updateSnapshot = [&]() {
    lastPressed = prs;
    lastFn = st.fn;
    lastWord = st.word;
    lastEnter = st.enter;
    lastDel = st.del;
  };

  if (!prs) {
    updateSnapshot();
    return;
  }

  stateOnKeyPress();
  {
    char wbuf[16] = {0};
    size_t wn = st.word.size(); if (wn > 15) wn = 15;
    for (size_t i = 0; i < wn; i++) wbuf[i] = st.word[i];
    Serial.printf("[kbd] fn=%d enter=%d del=%d word='%s'\n",
                  (int)st.fn, (int)st.enter, (int)st.del, wbuf);
  }

  if (st.fn) {
    if (wordHasFreshAny(st.word, lastWord, "+=")) {
      settingsAdjustTextScale(+1);
      updateSnapshot();
      uiInvalidate();
      return;
    }
    if (wordHasFreshAny(st.word, lastWord, "-_")) {
      settingsAdjustTextScale(-1);
      updateSnapshot();
      uiInvalidate();
      return;
    }
    if (wordHasFreshAny(st.word, lastWord, ">.")) {
      settingsAdjustVolume(+16);
      updateSnapshot();
      uiInvalidate();
      return;
    }
    if (wordHasFreshAny(st.word, lastWord, "<,")) {
      settingsAdjustVolume(-16);
      updateSnapshot();
      uiInvalidate();
      return;
    }
    if (wordHasFreshAny(st.word, lastWord, "Ll")) {
      settingsToggleLanguage();
      updateSnapshot();
      uiInvalidate();
      return;
    }
  }

  if (gState.screen != SCR_APPROVAL) {
    updateSnapshot();
    return;
  }

  if (st.enter && !lastEnter) {
    sendPermission("once");
    updateSnapshot();
    return;
  }

  bool denyPressed = (st.del && !lastDel) || wordHasFreshAny(st.word, lastWord, "\x1B");
  if (denyPressed) {
    sendPermission("deny");
    updateSnapshot();
    return;
  }

  updateSnapshot();
}

void setup() {
  Serial.begin(115200);
  delay(100);

  auto cfg = M5.config();
  M5Cardputer.begin(cfg, false);
  M5Cardputer.Keyboard.begin(std::unique_ptr<KeyboardReader>(new AdvPollingTCA8418KeyboardReader()));
  Serial.println();
  Serial.println("[boot] " SUPERBUDDY_PROJECT_NAME " by " SUPERBUDDY_AUTHOR);

  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_BT);
  snprintf(btName, sizeof(btName), SUPERBUDDY_BLE_PREFIX "%02X%02X", mac[4], mac[5]);

  settingsInit();
  soundInit(gSettings.volume);
  stateInit();
  uiInit();
  ledInit();
  bleInit(btName);
  uiDraw();
}

void loop() {
  M5Cardputer.update();
  M5Cardputer.Keyboard.updateKeyList();
  M5Cardputer.Keyboard.updateKeysState();

  bool nowConn = bleConnected();
  if (nowConn != gState.connected) {
    stateSetConnected(nowConn);
    if (nowConn) soundCue(SOUND_CONNECT);
    uiInvalidate();
  }

  drainBle();
  if (gState.promptJustArrived) {
    gState.promptJustArrived = false;
    soundCue(SOUND_PROMPT);
  }
  handleKeyboard();
  stateTick();
  ledUpdate();

  static uint32_t lastDraw = 0;
  uint32_t now = millis();
  if (now - lastDraw > 100) {
    uiDraw();
    lastDraw = now;
  }

  delay(10);
}
