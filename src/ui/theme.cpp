#include "theme.h"

namespace theme {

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
