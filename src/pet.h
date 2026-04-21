#pragma once

// SuperBuddy built-in pet renderer: geometric primitives drawn into the
// left half of the landscape display (roughly (0,18)-(120,135)).
// Reads gState.persona. Called from ui.cpp's drawHome().
//
// This is SuperBuddy's own character, not a port of upstream's 18 ASCII
// species. Keeping it simple lets us own the brand visuals and animate
// cleanly at 10fps without dragging TFT_eSPI compat forward.

void petDraw();
