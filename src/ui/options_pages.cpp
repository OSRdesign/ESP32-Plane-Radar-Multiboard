#include <Arduino.h>
#include <lvgl.h>

#include "../config.h"
#include "../core/watchlist.h"
#include "../hal/hal.h"
#include "format.h"
#include "screens.h"
#include "theme.h"

namespace ui {
namespace {

void backToSettings(lv_event_t*) { go(Page::Settings); }

void mark(lv_obj_t* button, bool on) {
  lv_obj_set_style_border_width(button, 1, 0);
  lv_obj_set_style_border_color(button, theme::color(on ? theme::ACCENT : theme::LINE), 0);
  lv_obj_set_style_text_color(button, theme::color(on ? theme::ACCENT : theme::MUTED), 0);
}

// ---- units ----

void onUnits(lv_event_t* e) {
  currentUnits = static_cast<Units>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  config::saveUnits(currentUnits);
  go(Page::Units);
}

// ---- alerts ----

struct Toggle {
  uint8_t bit;
  const char* name;
};
constexpr Toggle TOGGLES[] = {{ALERT_EMERGENCY, "Emergency pop-up"},
                              {ALERT_WATCHED, "Watched pop-up"},
                              {ALERT_OVERHEAD, "Overhead signal"},
                              {ALERT_SOUND, "Sound"}};

void onToggle(lv_event_t* e) {
  config::Settings s;
  config::load(s);
  const uint8_t bits = s.alerts ^ static_cast<uint8_t>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  config::saveAlerts(bits);
  setAlertOptions(bits);
  go(Page::Alerts);
}

}  // namespace

void showUnits() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width();
  header(scr, "Units", backToSettings);
  const char* const names[] = {"Metric\nkm, m, km/h", "Aviation\nNM, ft, kt", "Imperial\nmi, ft, mph"};
  for (int i = 0; i < 3; ++i) {
    lv_obj_t* b = theme::button(scr, 8, 42 + i * 60, W - 16, 52, names[i], nullptr);
    lv_obj_add_event_cb(b, onUnits, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    lv_obj_set_style_text_align(lv_obj_get_child(b, 0), LV_TEXT_ALIGN_CENTER, 0);
    mark(b, static_cast<int>(currentUnits) == i);
  }
  showScreen(scr);
}

void showAlerts() {
  config::Settings s;
  config::load(s);
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, "Alerts", backToSettings);

  const int columns = W > H ? 2 : 1, bw = (W - 8 * (columns + 1)) / columns;
  int bottom = 0;
  for (int i = 0; i < 4; ++i) {
    const bool on = s.alerts & TOGGLES[i].bit;
    const int y = 40 + (i / columns) * 46;
    lv_obj_t* b = theme::button(scr, 8 + (i % columns) * (bw + 8), y, bw, 40, "", nullptr);
    lv_obj_add_event_cb(b, onToggle, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(TOGGLES[i].bit)));
    lv_label_set_text_fmt(lv_obj_get_child(b, 0), "%s: %s", TOGGLES[i].name, on ? "on" : "off");
    mark(b, on);
    bottom = y + 40;
  }

  lv_obj_t* info = theme::label(scr, 10, bottom + 10, "", &lv_font_montserrat_10, theme::MUTED);
  lv_label_set_text_fmt(info, "Watching %d of %d. Add from an aircraft's details.", watchlist::count(),
                        watchlist::MAX_ENTRIES);
  lv_obj_set_width(info, W - 20);

  const int half = (W - 24) / 2;
  theme::button(scr, 8, H - 42, half, 36, "Test signal", [](lv_event_t*) { testAlert(); });
  theme::button(scr, 16 + half, H - 42, half, 36, "Clear watchlist", [](lv_event_t*) {
    watchlist::clear();
    go(Page::Alerts);
  });
  showScreen(scr);
}

}  // namespace ui
