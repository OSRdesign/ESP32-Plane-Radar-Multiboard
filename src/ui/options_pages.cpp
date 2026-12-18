#include <Arduino.h>
#include <lvgl.h>

#include "../config.h"
#include "../core/watchlist.h"
#include "../hal/hal.h"
#include "format.h"
#include "screens.h"
#include "../i18n/i18n.h"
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
constexpr Toggle TOGGLES[] = {{ALERT_EMERGENCY, N_("Emergency pop-up")},
                              {ALERT_WATCHED, N_("Watched pop-up")},
                              {ALERT_OVERHEAD, N_("Overhead signal")},
                              {ALERT_SOUND, N_("Sound")}};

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
  header(scr, TR("Units"), backToSettings);
  const char* const names[] = {N_("Metric\nkm, m, km/h"), N_("Aviation\nNM, ft, kt"), N_("Imperial\nmi, ft, mph")};
  for (int i = 0; i < 3; ++i) {
    lv_obj_t* b = theme::button(scr, 8, 42 + i * 60, W - 16, 52, TR(names[i]), nullptr);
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
  header(scr, TR("Alerts"), backToSettings);

  const int columns = W > H ? 2 : 1, bw = (W - 8 * (columns + 1)) / columns;
  int bottom = 0;
  for (int i = 0; i < 4; ++i) {
    const bool on = s.alerts & TOGGLES[i].bit;
    const int y = 40 + (i / columns) * 46;
    lv_obj_t* b = theme::button(scr, 8 + (i % columns) * (bw + 8), y, bw, 40, "", nullptr);
    lv_obj_add_event_cb(b, onToggle, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(TOGGLES[i].bit)));
    lv_label_set_text_fmt(lv_obj_get_child(b, 0), "%s: %s", TR(TOGGLES[i].name), on ? TR("on") : TR("off"));
    mark(b, on);
    bottom = y + 40;
  }

  lv_obj_t* info = theme::label(scr, 10, bottom + 10, "", theme::font(10), theme::MUTED);
  lv_label_set_text_fmt(info, TR("Watching %d of %d. Add from an aircraft's details."), watchlist::count(),
                        watchlist::MAX_ENTRIES);
  lv_obj_set_width(info, W - 20);

  const int half = (W - 24) / 2;
  theme::button(scr, 8, H - 42, half, 36, TR("Test signal"), [](lv_event_t*) { testAlert(); });
  theme::button(scr, 16 + half, H - 42, half, 36, TR("Clear watchlist"), [](lv_event_t*) {
    watchlist::clear();
    go(Page::Alerts);
  });
  showScreen(scr);
}

}  // namespace ui
