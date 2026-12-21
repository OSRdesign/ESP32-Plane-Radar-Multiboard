#include <Arduino.h>
#include <WiFi.h>

#include "../config.h"
#include "../hal/hal.h"
#include "../i18n/i18n.h"
#include "../version.h"
#include "lv_port.h"
#include "screens.h"
#include "theme.h"

namespace ui {
namespace {

constexpr uint32_t ARM_TIMEOUT_MS = 4000;

lv_obj_t* reset = nullptr;
uint32_t armedMs = 0;

const char* const kOrientLabels[4] = {N_("Landscape"), N_("Portrait"), N_("Flipped"), N_("Portrait flip")};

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
    lv_label_set_text(lv_obj_get_child(reset, 0), TR("Tap again to erase"));
    return;
  }
  config::clear();
  restartWith(TR("Settings erased"));
}

void disarm(lv_timer_t*) {
  if (!armedMs || millis() - armedMs < ARM_TIMEOUT_MS) return;
  armedMs = 0;
  lv_obj_set_style_bg_color(reset, theme::color(theme::PANEL), 0);
  lv_label_set_text(lv_obj_get_child(reset, 0), TR("Erase all settings"));
}

}  // namespace

void showSettings() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, TR("Settings"), [](lv_event_t*) { go(Page::Radar); });

  struct Item {
    const char* symbol;
    const char* name;  // English, translated when the button is made
    Page page;
  };
  const Item items[] = {{LV_SYMBOL_WIFI, N_("Wi-Fi"), Page::WifiList},
                        {LV_SYMBOL_DOWNLOAD, N_("Receiver"), Page::ReceiverFind},
                        {LV_SYMBOL_GPS, N_("Location"), Page::Location},
                        {LV_SYMBOL_IMAGE, N_("Screen"), Page::Display},
                        {LV_SYMBOL_SHUFFLE, N_("Units"), Page::Units},
                        {LV_SYMBOL_BELL, N_("Alerts"), Page::Alerts},
                        {LV_SYMBOL_EDIT, N_("Touch"), Page::Calibrate},
                        {LV_SYMBOL_LIST, N_("About"), Page::About}};
  const int columns = W > H ? 4 : 2, rows = (8 + columns - 1) / columns;
  const int bw = (W - 8 * (columns + 1)) / columns, bh = (H - 40 - 8 * rows) / rows;
  int cell = 0;
  for (const Item& item : items) {
    if (item.page == Page::Calibrate && !hal::canCalibrateTouch()) continue;
    char text[48];
    snprintf(text, sizeof(text), "%s\n%s", item.symbol, TR(item.name));
    lv_obj_t* b = link(scr, 8 + (cell % columns) * (bw + 8), 40 + (cell / columns) * (bh + 8), bw, bh, text, item.page);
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
  header(scr, TR("Screen"), [](lv_event_t*) { go(wizard() ? Page::Location : Page::Settings); }, 4);

  const int columns = W > H ? 4 : 2, bw = (W - 6 * (columns + 1)) / columns;
  for (int i = 0; i < 4; ++i) {
    lv_obj_t* b = theme::button(scr, 6 + (i % columns) * (bw + 6), 46 + (i / columns) * 50, bw, 44, TR(kOrientLabels[i]), nullptr);
    lv_obj_add_event_cb(b, onOrientation, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    lv_obj_set_style_text_font(b, theme::font(10), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, theme::color(i == s.rotation ? theme::ACCENT : theme::LINE), 0);
    if (i == s.rotation) lv_obj_set_style_text_color(b, theme::color(theme::ACCENT), 0);
  }

  const int y = 46 + (4 / columns) * 50 + 10;
  theme::label(scr, 10, y, TR("Brightness"), theme::font(12), theme::MUTED);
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
    primary(link(scr, 8, H - 44, W - 16, 38, TR("Start radar"), Page::Radar));
  } else {
    const bool picture = hal::pictureCount() > 1;
    const int count = picture ? 3 : 2, bw = (W - 8 * (count + 1)) / count;
    link(scr, 8, H - 44, bw, 38, TR("Theme"), Page::Themes);
    link(scr, 16 + bw, H - 44, bw, 38, TR("Night"), Page::Night);
    if (picture) link(scr, 24 + 2 * bw, H - 44, bw, 38, TR("Picture"), Page::Picture);
  }
  showScreen(scr);
}

void showAbout() {
  config::Settings s;
  config::load(s);
  lv_obj_t* scr = newScreen();
  header(scr, TR("About"), [](lv_event_t*) { go(Page::Settings); });
  lv_obj_t* text = theme::label(scr, 10, 42, "", theme::font(12), theme::TEXT);
  const bool online = WiFi.status() == WL_CONNECTED;
  lv_label_set_text_fmt(text, TR("Plane Radar %s\nWi-Fi: %s\nAddress: %s\nReceiver: %s\nScreen: %s\nFree memory: %u KB"),
                        FIRMWARE_VERSION, s.ssid.c_str(), online ? WiFi.localIP().toString().c_str() : TR("not connected"),
                        s.receiver.c_str(), hal::panelName(), static_cast<unsigned>(ESP.getFreeHeap() / 1024));
  theme::label(scr, 10, hal::height() - 104, TR("Airline names: OpenFlights (ODbL)"), theme::font(10), theme::MUTED);
  // Update and language side by side, then the erase button.
  const bool languages = i18n::count() > 1;  // a board without room for translations shows no button
  const int half = languages ? (hal::width() - 24) / 2 : hal::width() - 16;
  link(scr, 8, hal::height() - 90, half, 38, TR("Update firmware"), Page::Update);
  if (languages) link(scr, 16 + half, hal::height() - 90, half, 38, TR("Language"), Page::Language);
  armedMs = 0;
  reset = theme::button(scr, 8, hal::height() - 46, hal::width() - 16, 38, TR("Erase all settings"), onReset);
  showScreen(scr);
  every(scr, 500, disarm);
}

}  // namespace ui
