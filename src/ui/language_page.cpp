#include <Arduino.h>
#include <lvgl.h>

#include "../config.h"
#include "../hal/hal.h"
#include "../i18n/i18n.h"
#include "screens.h"
#include "theme.h"

// Choose the language. The list comes from src/i18n, so a new language needs no change here.
namespace ui {
namespace {

void choose(lv_event_t* e) {
  const int index = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  if (i18n::set(index)) config::saveLanguage(static_cast<uint8_t>(index));
  go(Page::About);  // rebuilt in the new language
}

}  // namespace

void showLanguage() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, TR("Language"), [](lv_event_t*) { go(Page::About); });

  // One wide button per language, scrolling when there are many.
  const int rowH = 44, gap = 6, top = 44;
  lv_obj_t* list = theme::card(scr, 0, top, W, H - top);
  lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(list, 0, 0);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  for (int i = 0; i < i18n::count(); ++i) {
    lv_obj_t* b = theme::button(list, 8, i * (rowH + gap), W - 16, rowH, i18n::language(i).name, nullptr);
    lv_obj_add_event_cb(b, choose, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    const bool on = i == i18n::current();
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, theme::color(on ? theme::ACCENT : theme::LINE), 0);
    if (on) lv_obj_set_style_text_color(b, theme::color(theme::ACCENT), 0);
  }
  showScreen(scr);
}

}  // namespace ui
