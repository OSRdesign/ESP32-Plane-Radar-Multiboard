#include <Arduino.h>
#include <WiFi.h>

#include "../config.h"
#include "../hal/hal.h"
#include "../version.h"
#include "lv_port.h"
#include "screens.h"
#include "theme.h"

namespace ui {
namespace {

constexpr uint32_t ARM_TIMEOUT_MS = 4000;

lv_obj_t* reset = nullptr;
uint32_t armedMs = 0;

const char* const kOrientLabels[4] = {"Landscape", "Portrait", "Flipped", "Portrait flip"};

void onOrientation(lv_event_t* e) {
  const int n = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  setOrientation(n);
  config::saveRotation(n);
  powerSettingsChanged();
  go(Page::Display);  // rebuild in the new shape
}

// Needs two taps: the first only turns the button red.
void onReset(lv_event_t*) {
  if (!armedMs) {
    armedMs = millis() | 1;
    lv_obj_set_style_bg_color(reset, theme::color(0xB3261E), 0);
    lv_label_set_text(lv_obj_get_child(reset, 0), "Tap again to erase");
    return;
  }
  config::clear();
  restartWith("Settings erased");
}

void disarm(lv_timer_t*) {
  if (!armedMs || millis() - armedMs < ARM_TIMEOUT_MS) return;
  armedMs = 0;
  lv_obj_set_style_bg_color(reset, theme::color(theme::PANEL), 0);
  lv_label_set_text(lv_obj_get_child(reset, 0), "Erase all settings");
}

}  // namespace

void showSettings() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, "Settings", [](lv_event_t*) { go(Page::Radar); });

  struct Item {
    const char* text;
    Page page;
  };
  const Item items[] = {{LV_SYMBOL_WIFI "\nWi-Fi", Page::WifiList},
                        {LV_SYMBOL_DOWNLOAD "\nReceiver", Page::ReceiverFind},
                        {LV_SYMBOL_GPS "\nLocation", Page::Location},
                        {LV_SYMBOL_IMAGE "\nScreen", Page::Display},
                        {LV_SYMBOL_SHUFFLE "\nUnits", Page::Units},
                        {LV_SYMBOL_BELL "\nAlerts", Page::Alerts},
                        {LV_SYMBOL_EDIT "\nTouch", Page::Calibrate},
                        {LV_SYMBOL_LIST "\nAbout", Page::About}};
  const int columns = W > H ? 4 : 2, rows = (8 + columns - 1) / columns;
  const int bw = (W - 8 * (columns + 1)) / columns, bh = (H - 40 - 8 * rows) / rows;
  int cell = 0;
  for (const Item& item : items) {
    if (item.page == Page::Calibrate && !hal::canCalibrateTouch()) continue;
    lv_obj_t* b = link(scr, 8 + (cell % columns) * (bw + 8), 40 + (cell / columns) * (bh + 8), bw, bh, item.text,
                       item.page);
    lv_obj_set_style_text_align(lv_obj_get_child(b, 0), LV_TEXT_ALIGN_CENTER, 0);
    ++cell;
  }
  showScreen(scr);
}

void showDisplay() {
  config::Settings s;
  config::load(s);
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, "Screen", [](lv_event_t*) { go(wizard() ? Page::Location : Page::Settings); }, 4);

  const int columns = W > H ? 4 : 2, bw = (W - 6 * (columns + 1)) / columns;
  for (int i = 0; i < 4; ++i) {
    lv_obj_t* b = theme::button(scr, 6 + (i % columns) * (bw + 6), 46 + (i / columns) * 50, bw, 44, kOrientLabels[i],
                                nullptr);
    lv_obj_add_event_cb(b, onOrientation, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    lv_obj_set_style_text_font(b, &lv_font_montserrat_10, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, theme::color(i == s.rotation ? theme::ACCENT : theme::LINE), 0);
    if (i == s.rotation) lv_obj_set_style_text_color(b, theme::color(theme::ACCENT), 0);
  }

  const int y = 46 + (4 / columns) * 50 + 10;
  theme::label(scr, 10, y, "Brightness", &lv_font_montserrat_12, theme::MUTED);
  lv_obj_t* slider = lv_slider_create(scr);
  lv_obj_set_pos(slider, 18, y + 28);
  lv_obj_set_size(slider, W - 36, 8);
  lv_slider_set_range(slider, 10, 100);
  lv_slider_set_value(slider, s.brightness, LV_ANIM_OFF);
  lv_obj_add_event_cb(
      slider,
      [](lv_event_t* e) {
        hal::setBrightness(lv_slider_get_value(static_cast<lv_obj_t*>(lv_event_get_current_target(e))));
      },
      LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(
      slider,
      [](lv_event_t* e) {
        config::saveBrightness(lv_slider_get_value(static_cast<lv_obj_t*>(lv_event_get_current_target(e))));
        powerSettingsChanged();
      },
      LV_EVENT_RELEASED, nullptr);

  if (wizard()) {
    primary(link(scr, 8, H - 44, W - 16, 38, "Start radar", Page::Radar));
  } else {
    const bool picture = hal::pictureCount() > 1;
    const int count = picture ? 3 : 2, bw = (W - 8 * (count + 1)) / count;
    link(scr, 8, H - 44, bw, 38, "Theme", Page::Themes);
    link(scr, 16 + bw, H - 44, bw, 38, "Night", Page::Night);
    if (picture) link(scr, 24 + 2 * bw, H - 44, bw, 38, "Picture", Page::Picture);
  }
  showScreen(scr);
}

void showAbout() {
  config::Settings s;
  config::load(s);
  lv_obj_t* scr = newScreen();
  header(scr, "About", [](lv_event_t*) { go(Page::Settings); });
  lv_obj_t* text = theme::label(scr, 10, 42, "", &lv_font_montserrat_12, theme::TEXT);
  const bool online = WiFi.status() == WL_CONNECTED;
  lv_label_set_text_fmt(text, "Plane Radar %s\nWi-Fi: %s\nAddress: %s\nReceiver: %s\nScreen: %s\nFree memory: %u KB",
                        FIRMWARE_VERSION, s.ssid.c_str(), online ? WiFi.localIP().toString().c_str() : "not connected",
                        s.receiver.c_str(), hal::panelName(), static_cast<unsigned>(ESP.getFreeHeap() / 1024));
  link(scr, 8, hal::height() - 90, hal::width() - 16, 38, "Update firmware", Page::Update);
  armedMs = 0;
  reset = theme::button(scr, 8, hal::height() - 46, hal::width() - 16, 38, "Erase all settings", onReset);
  showScreen(scr);
  every(scr, 500, disarm);
}

}  // namespace ui
