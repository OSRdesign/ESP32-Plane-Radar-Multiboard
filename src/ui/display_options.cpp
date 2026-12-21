#include <Arduino.h>
#include <lvgl.h>

#include "../config.h"
#include "../hal/hal.h"
#include "format.h"
#include "screens.h"
#include "../i18n/i18n.h"
#include "theme.h"
#include "timezones.h"

// Theme, night dimming, sleep, clock and time zone.
namespace ui {
namespace {

void backToScreen(lv_event_t*) { go(Page::Display); }

void onTheme(lv_event_t* e) {
  const auto id = static_cast<theme::Id>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  config::saveTheme(static_cast<uint8_t>(id));
  theme::use(id);
  go(Page::Themes);
}

enum Option { NIGHT, FROM, TO, SLEEP, CLOCK, ZONE, OPTIONS };
constexpr uint8_t SLEEP_CHOICES[] = {0, 10, 30, 60};

void onOption(lv_event_t* e) {
  const int option = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  if (option == ZONE) {
    go(Page::TimeZones);
    return;
  }
  config::Settings s;
  config::load(s);
  switch (option) {
    case NIGHT: s.nightDim = !s.nightDim; break;
    case FROM: s.nightFrom = (s.nightFrom + 1) % 24; break;
    case TO: s.nightTo = (s.nightTo + 1) % 24; break;
    case SLEEP: {
      int next = 0;
      for (int i = 0; i < 4; ++i) {
        if (SLEEP_CHOICES[i] == s.sleepMinutes) next = (i + 1) % 4;
      }
      s.sleepMinutes = SLEEP_CHOICES[next];
      break;
    }
    default: s.idleClock = !s.idleClock; break;
  }
  config::saveScreenOptions(s);
  powerSettingsChanged();
  go(Page::Night);
}

}  // namespace

void showThemes() {
  config::Settings s;
  config::load(s);
  lv_obj_t* scr = newScreen();
  const int W = hal::width();
  header(scr, TR("Theme"), backToScreen);
  const char* const names[] = {N_("Modern dark"), N_("Green scope"), N_("High contrast")};
  for (int i = 0; i < 3; ++i) {
    lv_obj_t* b = theme::button(scr, 8, 42 + i * 48, W - 16, 42, TR(names[i]), nullptr);
    lv_obj_add_event_cb(b, onTheme, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    lv_obj_set_style_border_width(b, i == s.theme ? 2 : 0, 0);
    lv_obj_set_style_border_color(b, theme::color(theme::ACCENT), 0);
  }
  lv_obj_t* labels = theme::button(scr, 8, 42 + 3 * 48 + 6, W - 16, 42, "", [](lv_event_t*) {
    altitudeLabels = !altitudeLabels;
    config::saveAltitudeLabels(altitudeLabels);
    go(Page::Themes);
  });
  lv_label_set_text_fmt(lv_obj_get_child(labels, 0), TR("Altitude labels: %s"), altitudeLabels ? TR("on") : TR("off"));
  showScreen(scr);
}

void showNight() {
  config::Settings s;
  config::load(s);
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, TR("Night and idle"), backToScreen);

  const int columns = W > H ? 2 : 1, bw = (W - 8 * (columns + 1)) / columns;
  for (int i = 0; i < OPTIONS; ++i) {
    lv_obj_t* b = theme::button(scr, 8 + (i % columns) * (bw + 8), 40 + (i / columns) * 46, bw, 40, "", nullptr);
    lv_obj_add_event_cb(b, onOption, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    lv_obj_t* l = lv_obj_get_child(b, 0);
    switch (i) {
      case NIGHT: lv_label_set_text_fmt(l, TR("Night dimming: %s"), s.nightDim ? TR("on") : TR("off")); break;
      case FROM: lv_label_set_text_fmt(l, TR("Night from %02d:00"), s.nightFrom); break;
      case TO: lv_label_set_text_fmt(l, TR("Night until %02d:00"), s.nightTo); break;
      case SLEEP:
        if (s.sleepMinutes) lv_label_set_text_fmt(l, TR("Sleep after %d min"), s.sleepMinutes);
        else lv_label_set_text(l, TR("Sleep: never"));
        break;
      case CLOCK: lv_label_set_text_fmt(l, TR("Empty-sky clock: %s"), s.idleClock ? TR("on") : TR("off")); break;
      default: lv_label_set_text(l, TIMEZONES[s.timezone % TIMEZONE_COUNT].name); break;
    }
  }
  paragraph(scr, H - 20, TR("Time comes from your receiver"), theme::font(10), theme::MUTED);
  showScreen(scr);
}

void showTimeZones() {
  config::Settings s;
  config::load(s);
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, TR("Time zone"), [](lv_event_t*) { go(Page::Night); });
  lv_obj_t* list = theme::card(scr, 6, 40, W - 12, H - 44);
  lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
  lv_obj_set_style_radius(list, 0, 0);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_t* current = nullptr;
  for (int i = 0; i < TIMEZONE_COUNT; ++i) {
    lv_obj_t* b = theme::button(list, 0, i * 38, W - 12, 34, TIMEZONES[i].name, nullptr);
    lv_obj_add_event_cb(
        b,
        [](lv_event_t* e) {
          config::Settings now;
          config::load(now);
          now.timezone = static_cast<uint8_t>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
          config::saveScreenOptions(now);
          powerSettingsChanged();
          go(Page::Night);
        },
        LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    if (i == s.timezone) {
      lv_obj_set_style_text_color(b, theme::color(theme::ACCENT), 0);
      current = b;
    }
  }
  showScreen(scr);
  if (current) lv_obj_scroll_to_view(current, LV_ANIM_OFF);
}

}  // namespace ui
