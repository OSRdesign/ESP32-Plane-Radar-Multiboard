#include <Arduino.h>

#include "../config.h"
#include "../hal/hal.h"
#include "../net/discover.h"
#include "../net/feed.h"
#include "../net/lookup.h"
#include "../net/ota.h"
#include "screens.h"
#include "../i18n/i18n.h"
#include "theme.h"

namespace ui {
namespace {

bool firstSetup = false;
Page active = Page::Radar;

void open(void* data) {
  const Page page = static_cast<Page>(reinterpret_cast<intptr_t>(data));
  if (page != Page::ReceiverFind) discover::cancel();
  const bool entering = active != page;
  active = page;
  if (page != Page::Update) ota::stop();
  switch (page) {
    case Page::Radar: {
      config::Settings s;
      config::load(s);
      firstSetup = false;
      feed::pause(false);
      feed::begin(s);
      lookup::begin();
      showRadar();
      break;
    }
    case Page::Settings:
      dismissAlert();
      feed::pause(true);
      showSettings();
      break;
    case Page::About: showAbout(); break;
    case Page::Units: showUnits(); break;
    case Page::Alerts: showAlerts(); break;
    case Page::Themes: showThemes(); break;
    case Page::Night: showNight(); break;
    case Page::TimeZones: showTimeZones(); break;
    case Page::Clock: showClock(); break;
    case Page::Update: showUpdate(); break;
    case Page::Picture: showPicture(entering); break;
    case Page::Display: showDisplay(); break;
    case Page::Calibrate: showCalibrate(); break;
    case Page::Photo: showPhoto(); break;
    case Page::Language: showLanguage(); break;
    case Page::Detail:
    case Page::List: showAircraft(page); break;
    case Page::WifiList:
    case Page::WifiName:
    case Page::WifiPassword:
    case Page::WifiJoin:
    case Page::Phone: showWifi(page); break;
    default: showReceiver(page); break;
  }
}

void timerGone(lv_event_t* e) { lv_timer_delete(static_cast<lv_timer_t*>(lv_event_get_user_data(e))); }

}  // namespace

void go(Page page) { lv_async_call(open, reinterpret_cast<void*>(static_cast<intptr_t>(page))); }

Page currentPage() { return active; }
bool wizard() { return firstSetup; }
void setWizard(bool on) { firstSetup = on; }

lv_obj_t* newScreen() {
  lv_obj_t* scr = lv_obj_create(nullptr);
  theme::screen(scr);
  return scr;
}

void showScreen(lv_obj_t* screen) {
  lv_obj_t* old = lv_screen_active();
  lv_screen_load(screen);
  if (old && old != screen) lv_obj_delete(old);
}

void header(lv_obj_t* screen, const char* title, lv_event_cb_t back, int step) {
  int x = 10;
  if (back) {
    theme::button(screen, 6, 4, 44, 30, LV_SYMBOL_LEFT, back);
    x = 58;
  }
  const int titleH = theme::lineHeight(theme::font(14));  // 16 on 320x240, buttons are 30 high from y 4
  theme::label(screen, x, 4 + (30 - titleH) / 2, title, theme::font(14), theme::TEXT);
  if (step && firstSetup) {
    const int stepH = theme::lineHeight(theme::font(10));
    lv_obj_t* l = theme::label(screen, hal::width() - 40 * stepH / 11, 13 - (stepH - 11) / 2, "", theme::font(10),
                               theme::MUTED);
    lv_label_set_text_fmt(l, "%d of 4", step);
  }
}

lv_obj_t* link(lv_obj_t* parent, int x, int y, int w, int h, const char* text, Page page) {
  lv_obj_t* b = theme::button(parent, x, y, w, h, text, nullptr);
  lv_obj_add_event_cb(
      b, [](lv_event_t* e) { go(static_cast<Page>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)))); },
      LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(page)));
  return b;
}

lv_obj_t* primary(lv_obj_t* button) {
  lv_obj_set_style_bg_color(button, theme::color(theme::ACCENT), 0);
  lv_obj_set_style_text_color(button, theme::color(theme::BG), 0);
  return button;
}

lv_obj_t* paragraph(lv_obj_t* screen, int y, const char* text, const lv_font_t* font, uint32_t color) {
  lv_obj_t* l = theme::label(screen, 8, y, text, font, color);
  lv_obj_set_width(l, hal::width() - 16);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  return l;
}

void every(lv_obj_t* screen, uint32_t ms, lv_timer_cb_t callback) {
  lv_timer_t* timer = lv_timer_create(callback, ms, nullptr);
  lv_obj_add_event_cb(screen, timerGone, LV_EVENT_DELETE, timer);
}

void restartWith(const char* title) {
  lv_obj_t* scr = newScreen();
  paragraph(scr, hal::height() / 2 - 26, title, theme::font(20), theme::TEXT);
  paragraph(scr, hal::height() / 2 + 8, TR("Restarting..."), theme::font(12), theme::MUTED);
  showScreen(scr);
  every(scr, 1000, [](lv_timer_t*) { ESP.restart(); });
}

}  // namespace ui
