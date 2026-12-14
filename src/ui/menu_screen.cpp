#include <Arduino.h>
#include <lvgl.h>

#include "../config.h"
#include "../hal/hal.h"
#include "lv_port.h"
#include "screens.h"
#include "theme.h"

namespace ui {
namespace {

constexpr uint32_t ARM_TIMEOUT_MS = 4000;
const char* const kOrientLabels[4] = {"Landscape", "Portrait", "Landscape flip", "Portrait flip"};

int orientation = 0;
lv_obj_t* rerun = nullptr;
lv_timer_t* armTimer = nullptr;

void disarm() {
  if (armTimer) {
    lv_timer_delete(armTimer);
    armTimer = nullptr;
  }
  if (!rerun) return;
  lv_obj_set_style_bg_color(rerun, theme::color(theme::PANEL), 0);
  lv_label_set_text(lv_obj_get_child(rerun, 0), "Re-run setup");
}

void restart(lv_timer_t*) { ESP.restart(); }

// Needs two taps: the first only turns the button red.
void onRerun(lv_event_t*) {
  if (!armTimer) {
    lv_obj_set_style_bg_color(rerun, theme::color(0xB3261E), 0);
    lv_label_set_text(lv_obj_get_child(rerun, 0), "Tap again");
    armTimer = lv_timer_create([](lv_timer_t*) { disarm(); }, ARM_TIMEOUT_MS, nullptr);
    return;
  }
  config::clear();
  showMessage("Setup cleared", "Restarting...");
  lv_timer_create(restart, 800, nullptr);
}

void rebuild(void*) { showMenu(); }

void onOrientation(lv_event_t* e) {
  const int n = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  if (n != orientation) {
    ui::setOrientation(n);
    config::saveRotation(n);
    lv_async_call(rebuild, nullptr);  // not from inside an event of the screen being replaced
  }
}

void back(void*) { showRadar(); }

void forget(lv_event_t* e) {
  // Only when this screen still owns the pointers (a rebuild creates the new one first).
  if (rerun && lv_obj_get_parent(rerun) == lv_event_get_current_target(e)) {
    disarm();
    rerun = nullptr;
  }
}

}  // namespace

void showMenu() {
  config::Settings s;
  config::load(s);
  orientation = s.rotation;
  disarm();
  rerun = nullptr;

  lv_obj_t* old = lv_screen_active();
  lv_obj_t* scr = lv_obj_create(nullptr);
  theme::screen(scr);
  lv_obj_add_event_cb(scr, forget, LV_EVENT_DELETE, nullptr);

  const int W = hal::width(), H = hal::height(), gap = 8, bw = (W - 3 * gap) / 2;
  theme::label(scr, gap, 10, "Menu", &lv_font_montserrat_16, theme::TEXT);
  for (int i = 0; i < 4; ++i) {
    lv_obj_t* b = theme::button(scr, gap + (i & 1) * (bw + gap), 38 + (i >> 1) * 52, bw, 44, kOrientLabels[i], nullptr);
    lv_obj_add_event_cb(b, onOrientation, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, theme::color(i == orientation ? theme::ACCENT : theme::LINE), 0);
    if (i == orientation) lv_obj_set_style_text_color(b, theme::color(theme::ACCENT), 0);
  }
  rerun = theme::button(scr, gap, H - gap - 44, bw, 44, "Re-run setup", onRerun);
  theme::button(scr, gap * 2 + bw, H - gap - 44, bw, 44, "Back", [](lv_event_t*) { lv_async_call(back, nullptr); });

  lv_screen_load(scr);
  if (old && old != scr) lv_obj_delete(old);
}

void showMessage(const char* title, const char* text) {
  lv_obj_t* old = lv_screen_active();
  lv_obj_t* scr = lv_obj_create(nullptr);
  theme::screen(scr);
  const int H = hal::height();
  const char* lines[] = {title, text};
  for (int i = 0; i < 2; ++i) {
    lv_obj_t* l = theme::label(scr, 8, H / 2 - 30 + i * 34, lines[i], i ? &lv_font_montserrat_12 : &lv_font_montserrat_20,
                               i ? theme::MUTED : theme::TEXT);
    lv_obj_set_width(l, hal::width() - 16);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  }
  lv_screen_load(scr);
  if (old && old != scr) lv_obj_delete(old);
}

}  // namespace ui
