#pragma once
#include <stdint.h>
#include <stddef.h>

// Parsed snapshot of the latest heartbeat from Claude Desktop, plus derived
// UI state. Heartbeat schema defined in upstream REFERENCE.md.

enum Screen : uint8_t {
  SCR_HOME,
  SCR_APPROVAL,
};

// Seven persona states matching upstream's pet state machine. Priority when
// multiple apply: attention > heart > busy > idle > sleep.
// celebrate / dizzy triggers come in Phase 3 (tokens-threshold, keyboard mash).
enum PersonaState : uint8_t {
  PS_SLEEP,
  PS_IDLE,
  PS_BUSY,
  PS_ATTENTION,
  PS_CELEBRATE,
  PS_DIZZY,
  PS_HEART,
};

struct SuperBuddyState {
  bool     connected;        // BLE link up
  bool     everSnapshotted;  // have we seen a heartbeat yet

  // From heartbeat
  int      total;
  int      running;
  int      waiting;
  char     msg[96];
  uint32_t tokens;
  uint32_t tokensToday;

  // Pending permission prompt (if present in last heartbeat)
  bool     hasPrompt;
  bool     promptJustArrived;
  char     promptId[40];
  char     promptTool[32];
  char     promptHint[160];
  uint32_t promptArrivedMs;

  // Timing
  uint32_t lastHeartbeatMs;
  uint32_t heartUntilMs;         // show heart pet-state until this millis()
  uint32_t celebrateUntilMs;     // show celebrate pet-state until this millis()
  uint32_t dizzyUntilMs;         // show dizzy pet-state until this millis()
  uint32_t lastCelebratedLevel;  // highest tokens/50000 level we already celebrated

  // Derived
  Screen       screen;
  PersonaState persona;
};

extern SuperBuddyState gState;

// Call from main.cpp when we send a successful approve; if latency < 5s
// from prompt arrival, triggers the heart state for 3 seconds.
void stateOnApproved();

// Call on every key press; the state module buffers the last 5 timestamps
// and sets the dizzy pet-state for 3s when 5 presses land within 1 second.
void stateOnKeyPress();

void stateInit();
// Feed one newline-delimited JSON line from BLE; updates gState.
void stateApplyJson(const char* line, size_t len);
// Called on BLE connect/disconnect so the UI reflects it immediately.
void stateSetConnected(bool c);
// Derive gState.screen from current fields. Call every tick.
void stateTick();
