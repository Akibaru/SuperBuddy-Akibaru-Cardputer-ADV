#pragma once

// Landscape UI (240x135) for Home + Approval screens.
// Phase 2a: text-only + simple face emoticon. Full ASCII pet sprite in 2b.

void uiInit();
// Idempotent render; call on state change or at low frequency (e.g. 2Hz).
void uiDraw();
// Force full clear on next uiDraw() — used after screen-type switch.
void uiInvalidate();
