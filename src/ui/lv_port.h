#pragma once

// Connects LVGL to the board through hal.h: drawing, tick, touch and rotation.
namespace ui {

// Call once after hal::begin().
void begin();

// Call from loop(): updates the board and runs LVGL timers.
void loop();

// User orientation 0..3; resizes the LVGL display to match.
void setOrientation(int n);

}  // namespace ui
