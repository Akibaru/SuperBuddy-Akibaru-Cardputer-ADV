#include "state.h"
#include <ArduinoJson.h>
#include <Arduino.h>
#include <string.h>

SuperBuddyState gState = {};

static void copyField(char* dst, size_t dstCap, const char* src) {
  if (!src) { dst[0] = '\0'; return; }
  size_t n = strlen(src);
  if (n >= dstCap) n = dstCap - 1;
  memcpy(dst, src, n);
  dst[n] = '\0';
}

void stateInit() {
  memset(&gState, 0, sizeof(gState));
  gState.screen = SCR_HOME;
  gState.persona = PS_SLEEP;
}

void stateOnApproved() {
  // "heart" state requires approval latency < 5s from prompt arrival; show
  // for 3s afterwards. Matches upstream's HEART trigger semantics.
  uint32_t latency = millis() - gState.promptArrivedMs;
  if (latency < 5000) {
    gState.heartUntilMs = millis() + 3000;
  }
}

// Ring buffer of the last 5 key-press timestamps. When all 5 fall within
// a 1-second window, the user is clearly mashing — fire dizzy for 3s.
// Replaces upstream's IMU-based shake trigger (Cardputer has no IMU).
void stateOnKeyPress() {
  static uint32_t mashTimes[5] = {0};
  static uint8_t  mashIdx = 0;

  uint32_t now = millis();
  mashTimes[mashIdx] = now;
  mashIdx = (mashIdx + 1) % 5;

  uint32_t oldest = now;
  for (int i = 0; i < 5; i++) {
    if (mashTimes[i] == 0) return;   // buffer not yet full
    if (mashTimes[i] < oldest) oldest = mashTimes[i];
  }
  if ((now - oldest) < 1000) {
    gState.dizzyUntilMs = now + 3000;
    for (int i = 0; i < 5; i++) mashTimes[i] = 0;  // reset to avoid re-trigger
    Serial.println("[dizzy] keyboard mash detected");
  }
}

void stateSetConnected(bool c) {
  gState.connected = c;
  if (!c) {
    // Desktop gone: drop any pending prompt so we don't keep showing
    // a stale approval screen against a dead link.
    gState.hasPrompt = false;
  }
}

void stateApplyJson(const char* line, size_t len) {
  // ArduinoJson v7 auto-sizes. Heartbeats with entries + prompt stay under 2KB.
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, line, len);
  if (err) {
    Serial.printf("[json] parse err: %s\n", err.c_str());
    return;
  }

  // Heartbeat snapshot (has "total" field)
  if (doc["total"].is<int>()) {
    bool wasFirstHeartbeat = !gState.everSnapshotted;
    gState.everSnapshotted = true;
    gState.lastHeartbeatMs = millis();

    gState.total   = doc["total"]   | 0;
    gState.running = doc["running"] | 0;
    gState.waiting = doc["waiting"] | 0;
    copyField(gState.msg, sizeof(gState.msg), doc["msg"] | "");
    gState.tokens      = doc["tokens"]       | 0;
    gState.tokensToday = doc["tokens_today"] | 0;

    // Level-up celebration: fire once each time tokens crosses a 50K
    // boundary (upstream convention). On the first heartbeat, sync the
    // baseline without firing — avoids an immediate celebrate if Desktop
    // was already mid-session when we connected.
    uint32_t level = gState.tokens / 50000;
    if (wasFirstHeartbeat) {
      gState.lastCelebratedLevel = level;
    } else if (level > gState.lastCelebratedLevel) {
      gState.celebrateUntilMs = millis() + 3000;
      gState.lastCelebratedLevel = level;
      Serial.printf("[celebrate] level up to %u (tokens=%u)\n",
                    (unsigned)level, (unsigned)gState.tokens);
    }

    JsonVariantConst p = doc["prompt"];
    if (!p.isNull()) {
      const char* newId = p["id"] | "";
      // Only reset arrival timer if the prompt id changed; a repeated
      // heartbeat with the same id shouldn't reset the user's clock.
      if (strcmp(newId, gState.promptId) != 0) {
        gState.promptArrivedMs = millis();
        gState.promptJustArrived = true;
      }
      copyField(gState.promptId,   sizeof(gState.promptId),   newId);
      copyField(gState.promptTool, sizeof(gState.promptTool), p["tool"] | "");
      copyField(gState.promptHint, sizeof(gState.promptHint), p["hint"] | "");
      gState.hasPrompt = true;
    } else {
      gState.hasPrompt = false;
      gState.promptId[0] = '\0';
    }
    return;
  }

  // Time sync one-shot: {"time":[epoch, tz_offset_seconds]}
  if (doc["time"].is<JsonArrayConst>()) {
    // Phase 2a: acknowledge by logging; actual RTC use is later
    Serial.printf("[time] epoch=%lld tz=%d\n",
                  (long long)(doc["time"][0] | 0),
                  (int)(doc["time"][1] | 0));
    return;
  }

  // Owner one-shot: {"cmd":"owner","name":"Felix"}
  // Status query: {"cmd":"status"}
  // Phase 2a: we don't persist owner yet, just log.
  const char* cmd = doc["cmd"] | "";
  if (cmd[0]) {
    Serial.printf("[cmd] %s (not handled yet)\n", cmd);
  }
}

void stateTick() {
  // Screen: approval pending forces that screen; otherwise home.
  gState.screen = gState.hasPrompt ? SCR_APPROVAL : SCR_HOME;

  // Persona priority: attention > celebrate > heart > dizzy > busy > idle > sleep.
  // Rarer/rewarding one-shots win over user-triggered gags and mundane busy.
  // Approval (hasPrompt) always wins — user needs to decide.
  uint32_t now = millis();
  if (!gState.connected) {
    gState.persona = PS_SLEEP;
  } else if (gState.hasPrompt) {
    gState.persona = PS_ATTENTION;
  } else if (now < gState.celebrateUntilMs) {
    gState.persona = PS_CELEBRATE;
  } else if (now < gState.heartUntilMs) {
    gState.persona = PS_HEART;
  } else if (now < gState.dizzyUntilMs) {
    gState.persona = PS_DIZZY;
  } else if (gState.running > 0) {
    gState.persona = PS_BUSY;
  } else {
    gState.persona = PS_IDLE;
  }
}
