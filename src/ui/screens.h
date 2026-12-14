#pragma once
#include "../core/snapshot.h"

namespace ui {

// Radar with status panel. Tap: next range. Menu button or a 5 s hold: menu.
void showRadar();
// Redraws the radar screen from new data (kept for when the screen is rebuilt).
void updateRadar(const Snapshot& snapshot);

// Orientation and re-run setup.
void showMenu();

// Two centred lines, used while the setup portal is open.
void showMessage(const char* title, const char* text);

}  // namespace ui
