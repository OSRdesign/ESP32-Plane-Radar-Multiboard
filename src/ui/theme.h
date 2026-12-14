#pragma once
#include <lvgl.h>

// Colours and widget styles of the v2 design (see the canvas linked in docs/PLAN_V2.md).
namespace theme {

constexpr uint32_t BG = 0x0B1220, PANEL = 0x152036, SCOPE = 0x0E1A2F, LINE = 0x25406A, TEXT = 0xE6EDF7,
                   MUTED = 0x93A8C6, ACCENT = 0x38D6C4, AMBER = 0xFFB648, RED = 0xFF7A7A, BLUE = 0x7FB2FF,
                   LOW_ALT = 0xFF9F5A, STALE = 0x41567A;

inline lv_color_t color(uint32_t hex) { return lv_color_hex(hex); }

// Plain dark screen background and default text.
void screen(lv_obj_t* scr);
// Rounded panel with no scrolling.
lv_obj_t* card(lv_obj_t* parent, int x, int y, int w, int h);
// Card that reacts to taps, with a centred label.
lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, const char* text, lv_event_cb_t onClick);
lv_obj_t* label(lv_obj_t* parent, int x, int y, const char* text, const lv_font_t* font, uint32_t hex);

}  // namespace theme
