#include "theme.h"

namespace theme {
namespace {

struct Palette {
  uint32_t bg, panel, scope, line, text, muted, accent, amber, red, blue, low, stale;
};
constexpr Palette PALETTES[] = {
    // modern dark
    {0x0B1220, 0x152036, 0x0E1A2F, 0x25406A, 0xE6EDF7, 0x93A8C6, 0x38D6C4, 0xFFB648, 0xFF7A7A, 0x7FB2FF, 0xFF9F5A, 0x41567A},
    // green scope
    {0x000000, 0x0A1F10, 0x04140A, 0x1D6B36, 0xC9FFD6, 0x6FBF85, 0x39FF7A, 0xF2E94E, 0xFF6B5E, 0x7FE8FF, 0xFFB347, 0x2F5A3D},
    // high contrast
    {0x000000, 0x202020, 0x000000, 0x8A8A8A, 0xFFFFFF, 0xD0D0D0, 0x00FFFF, 0xFFD400, 0xFF5050, 0x80A8FF, 0xFF8C00, 0x666666},
};

}  // namespace

void use(Id id) {
  const Palette& p = PALETTES[static_cast<int>(id) % static_cast<int>(Id::Count)];
  BG = p.bg;
  PANEL = p.panel;
  SCOPE = p.scope;
  LINE = p.line;
  TEXT = p.text;
  MUTED = p.muted;
  ACCENT = p.accent;
  AMBER = p.amber;
  RED = p.red;
  BLUE = p.blue;
  LOW_ALT = p.low;
  STALE = p.stale;
}

void screen(lv_obj_t* scr) {
  lv_obj_set_style_bg_color(scr, color(BG), 0);
  lv_obj_set_style_text_color(scr, color(TEXT), 0);
  lv_obj_set_style_text_font(scr, &lv_font_montserrat_12, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
}

lv_obj_t* card(lv_obj_t* parent, int x, int y, int w, int h) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, color(PANEL), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, 8, 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  return o;
}

lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, const char* text, lv_event_cb_t onClick) {
  lv_obj_t* o = card(parent, x, y, w, h);
  lv_obj_set_style_bg_color(o, color(LINE), LV_STATE_PRESSED);
  lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
  if (onClick) lv_obj_add_event_cb(o, onClick, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* l = lv_label_create(o);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  return o;
}

lv_obj_t* label(lv_obj_t* parent, int x, int y, const char* text, const lv_font_t* font, uint32_t hex) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, text);
  lv_obj_set_pos(l, x, y);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, color(hex), 0);
  return l;
}

}  // namespace theme
