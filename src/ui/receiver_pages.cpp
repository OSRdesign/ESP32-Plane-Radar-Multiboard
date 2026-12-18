#include <Arduino.h>
#include <WiFi.h>

#include "../config.h"
#include "../hal/hal.h"
#include "../net/discover.h"
#include "screens.h"
#include "../i18n/i18n.h"
#include "theme.h"

namespace ui {
namespace {

discover::State found;
int shown = 0;
lv_obj_t* status = nullptr;
lv_obj_t* input = nullptr;
lv_obj_t* second = nullptr;
lv_obj_t* keyboard = nullptr;
bool scanStarted = false;
double readLat = 0, readLon = 0;

void leave(lv_event_t*) { go(wizard() ? Page::WifiList : Page::Settings); }

// The Wi-Fi may not be up yet when setup resumes after a restart.
bool ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  static uint32_t lastTry = 0;
  if (lastTry == 0 || millis() - lastTry > 10000) {
    lastTry = millis() | 1;
    config::Settings s;
    config::load(s);
    if (WiFi.getMode() != WIFI_STA) WiFi.mode(WIFI_STA);
    WiFi.begin(s.ssid.c_str(), s.pass.c_str());
  }
  return false;
}

void savedReceiver(const char* host, const char* path) {
  config::saveReceiver(host, path);
  if (wizard()) go(Page::Location);
  else restartWith(TR("Receiver saved"));
}

void useFound(lv_event_t* e) {
  const discover::Found& f = found.found[reinterpret_cast<intptr_t>(lv_event_get_user_data(e))];
  savedReceiver(f.host, f.path);
}

void pollSearch(lv_timer_t*) {
  if (!ensureWifi()) {
    lv_label_set_text(status, TR("Waiting for Wi-Fi..."));
    return;
  }
  if (!scanStarted) {
    scanStarted = true;
    discover::start();
  }
  discover::read(found);
  if (found.running) lv_label_set_text_fmt(status, TR("Scanning the network... %d%%"), found.percent);
  else lv_label_set_text(status, found.count ? TR("Tap your receiver") : TR("None found. Type its address."));
  for (; shown < found.count; ++shown) {
    const discover::Found& f = found.found[shown];
    lv_obj_t* b = theme::button(lv_screen_active(), 8, 60 + shown * 44, hal::width() - 16, 40, "", nullptr);
    lv_obj_add_event_cb(b, useFound, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(shown)));
    lv_label_set_text_fmt(lv_obj_get_child(b, 0), TR("%s  -  %d aircraft"), f.host, f.aircraft);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, theme::color(theme::ACCENT), 0);
  }
}

void findPage() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height(), bw = (W - 24) / 2;
  header(scr, TR("Find your receiver"), leave, 2);
  status = paragraph(scr, 42, TR("Starting..."), theme::font(12), theme::MUTED);
  shown = 0;
  scanStarted = false;
  link(scr, 8, H - 44, bw, 38, TR("Scan again"), Page::ReceiverFind);
  link(scr, 16 + bw, H - 44, bw, 38, TR("Type address"), Page::ReceiverType);
  showScreen(scr);
  every(scr, 300, pollSearch);
}

lv_obj_t* field(lv_obj_t* scr, int x, int y, int w, const char* value, const char* hint) {
  lv_obj_t* t = lv_textarea_create(scr);
  lv_textarea_set_one_line(t, true);
  lv_textarea_set_max_length(t, 80);
  lv_textarea_set_text(t, value);
  lv_textarea_set_placeholder_text(t, hint);
  lv_obj_set_pos(t, x, y);
  lv_obj_set_width(t, w);
  return t;
}

lv_obj_t* addKeyboard(lv_obj_t* scr, lv_keyboard_mode_t mode, lv_event_cb_t ready, lv_event_cb_t cancel, int top) {
  lv_obj_t* k = lv_keyboard_create(scr);
  lv_keyboard_set_mode(k, mode);
  lv_obj_set_size(k, hal::width(), min(hal::height() - top, theme::roomy() ? 230 : 180));
  lv_obj_add_event_cb(k, ready, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(k, cancel, LV_EVENT_CANCEL, nullptr);
  return k;
}

void typeReceiverPage() {
  config::Settings s;
  config::load(s);
  lv_obj_t* scr = newScreen();
  header(scr, TR("Receiver address"), [](lv_event_t*) { go(Page::ReceiverFind); }, 2);
  input = field(scr, 6, 38, hal::width() - 12, s.receiver.c_str(), "192.168.1.50");
  keyboard = addKeyboard(
      scr, LV_KEYBOARD_MODE_TEXT_LOWER,
      [](lv_event_t*) {
        String host, path;
        if (config::parseReceiver(lv_textarea_get_text(input), host, path)) savedReceiver(host.c_str(), path.c_str());
      },
      [](lv_event_t*) { go(Page::ReceiverFind); }, 80);
  lv_keyboard_set_textarea(keyboard, input);
  showScreen(scr);
}

void savedLocation(double lat, double lon) {
  config::saveLocation(lat, lon);
  if (wizard()) go(Page::Display);
  else restartWith(TR("Location saved"));
}

void locationBack(lv_event_t*) { go(wizard() ? Page::ReceiverFind : Page::Settings); }

void readFromReceiver(lv_timer_t* timer) {
  if (!ensureWifi()) return;
  lv_timer_pause(timer);
  config::Settings s;
  config::load(s);
  if (!discover::location(s.receiver, s.path, readLat, readLon)) {
    lv_label_set_text(status, TR("Your receiver does not\npublish its position."));
    return;
  }
  char text[40];
  snprintf(text, sizeof(text), "%.4f, %.4f", readLat, readLon);
  lv_label_set_text(status, TR("From your receiver:"));
  paragraph(lv_screen_active(), 68, text, theme::font(20), theme::TEXT);
  primary(theme::button(lv_screen_active(), 8, 104, hal::width() - 16, 40, TR("Use this location"),
                        [](lv_event_t*) { savedLocation(readLat, readLon); }));
}

void locationPage() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height(), bw = (W - 24) / 2;
  header(scr, TR("Radar centre"), locationBack, 3);
  status = paragraph(scr, 44, TR("Asking your receiver..."), theme::font(12), theme::MUTED);
  link(scr, 8, H - 44, bw, 38, TR("Type it"), Page::LocationType);
  link(scr, 16 + bw, H - 44, bw, 38, TR("Use phone"), Page::Phone);
  showScreen(scr);
  every(scr, 200, readFromReceiver);
}

void typeLocationPage() {
  config::Settings s;
  config::load(s);
  char lat[16] = "", lon[16] = "";
  if (s.hasLocation) {
    snprintf(lat, sizeof(lat), "%.5f", s.lat);
    snprintf(lon, sizeof(lon), "%.5f", s.lon);
  }
  lv_obj_t* scr = newScreen();
  const int half = (hal::width() - 18) / 2;
  header(scr, TR("Latitude, longitude"), [](lv_event_t*) { go(Page::Location); }, 3);
  input = field(scr, 6, 38, half, lat, "52.3676");
  second = field(scr, 12 + half, 38, half, lon, "4.9041");
  keyboard = addKeyboard(
      scr, LV_KEYBOARD_MODE_NUMBER,
      [](lv_event_t*) {
        double la = 0, lo = 0;
        const bool latOk = config::parseCoord(lv_textarea_get_text(input), -90, 90, la);
        const bool lonOk = config::parseCoord(lv_textarea_get_text(second), -180, 180, lo);
        lv_obj_set_style_border_color(input, theme::color(latOk ? theme::ACCENT : theme::RED), 0);
        lv_obj_set_style_border_color(second, theme::color(lonOk ? theme::ACCENT : theme::RED), 0);
        if (latOk && lonOk) savedLocation(la, lo);
      },
      [](lv_event_t*) { go(Page::Location); }, 80);
  lv_keyboard_set_textarea(keyboard, input);
  for (lv_obj_t* t : {input, second}) {
    lv_obj_add_event_cb(
        t, [](lv_event_t* e) { lv_keyboard_set_textarea(keyboard, static_cast<lv_obj_t*>(lv_event_get_current_target(e))); },
        LV_EVENT_CLICKED, nullptr);
  }
  showScreen(scr);
}

}  // namespace

void showReceiver(Page page) {
  switch (page) {
    case Page::ReceiverFind: findPage(); break;
    case Page::ReceiverType: typeReceiverPage(); break;
    case Page::Location: locationPage(); break;
    default: typeLocationPage(); break;
  }
}

}  // namespace ui
