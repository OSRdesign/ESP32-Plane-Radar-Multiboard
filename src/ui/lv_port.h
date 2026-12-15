#pragma once
#include <lvgl.h>

// Connects LVGL to the board through hal.h: drawing, tick, touch and rotation.
namespace ui {

// Call once after hal::begin().
void begin();

// Call from loop(): updates the board and runs LVGL timers.
void loop();

// Lets the caller hide touches from the interface (used to wake the screen).
void setTouchFilter(bool (*filter)(bool pressed));

// Also hands every drawn area to tap (RGB565 pixels); used for screenshots.
void setFlushTap(void (*tap)(const lv_area_t* area, const uint8_t* pixels));

// User orientation 0..3; resizes the LVGL display to match.
void setOrientation(int n);

}  // namespace ui
