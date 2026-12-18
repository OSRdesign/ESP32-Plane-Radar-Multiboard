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

// True on screens with 320 px or more on the short side (e.g. 480x320); the 320x240 boards are not.
bool roomy();
// Font for a design size of 10, 12, 14, 16, 20 or 24. Unchanged on small screens; one step larger on roomy ones
// (10 -> 14, 12 -> 16, 14 -> 20, 16 -> 20, 20 -> 24; 24 stays), since those panels are denser and their text would look tiny.
const lv_font_t* font(int size);
// Height of a line in that font, for placing things under text without hardcoding pixels.
inline int lineHeight(const lv_font_t* f) { return lv_font_get_line_height(f); }

}  // namespace theme
