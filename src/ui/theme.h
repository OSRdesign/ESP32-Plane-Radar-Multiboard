#pragma once
#include <lvgl.h>

// Colours and widget styles of the v2 design (see the canvas linked in docs/PLAN_V2.md).
namespace theme {

enum class Id : uint8_t { Modern, Scope, Contrast, Count };

// The active palette. Change it with use(), then rebuild the screen.
inline uint32_t BG, PANEL, SCOPE, LINE, TEXT, MUTED, ACCENT, AMBER, RED, BLUE, LOW_ALT, STALE;

void use(Id id);
inline lv_color_t color(uint32_t hex) { return lv_color_hex(hex); }

// Plain screen background and default text.
void screen(lv_obj_t* scr);
// Rounded panel with no scrolling.
lv_obj_t* card(lv_obj_t* parent, int x, int y, int w, int h);
// Card that reacts to taps, with a centred label.
lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, const char* text, lv_event_cb_t onClick);
lv_obj_t* label(lv_obj_t* parent, int x, int y, const char* text, const lv_font_t* font, uint32_t hex);

}  // namespace theme
