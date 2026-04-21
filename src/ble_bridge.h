#pragma once
#include <stdint.h>
#include <stddef.h>

// Nordic UART Service-compatible BLE bridge for Claude Desktop / Claude Code.
// Wire-level protocol matches anthropics/claude-desktop-buddy REFERENCE.md.
//
// Service UUID  6e400001-b5a3-f393-e0a9-e50e24dcca9e
// RX char       6e400002-b5a3-f393-e0a9-e50e24dcca9e   (desktop -> device, WRITE)
// TX char       6e400003-b5a3-f393-e0a9-e50e24dcca9e   (device -> desktop, NOTIFY)
//
// Phase 1 scope: unencrypted link (acceptable per spec, security in Phase 2+).
// bleWrite() chunks to the negotiated MTU so long JSON notifications survive.

void bleInit(const char* deviceName);
bool bleConnected();
void bleClearBonds();
size_t bleAvailable();
int bleRead();
size_t bleWrite(const uint8_t* data, size_t len);
