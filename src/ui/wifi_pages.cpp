#include <Arduino.h>
#include <WiFi.h>

#include "../config.h"
#include "../hal/hal.h"
#include "../net/portal.h"
#include "screens.h"
#include "../i18n/i18n.h"
#include "theme.h"

namespace ui {
namespace {

constexpr int MAX_NETWORKS = 12;
constexpr uint32_t JOIN_TIMEOUT_MS = 15000;

String ssid, password;
String networks[MAX_NETWORKS];
lv_obj_t* list = nullptr;
lv_obj_t* status = nullptr;
lv_obj_t* input = nullptr;
uint32_t joinStarted = 0;

void back(lv_event_t*) { go(wizard() ? Page::WifiList : Page::Settings); }
void backToList(lv_event_t*) { go(Page::WifiList); }

void pickNetwork(lv_event_t* e) {
  ssid = networks[reinterpret_cast<intptr_t>(lv_event_get_user_data(e))];
  password = "";
  go(Page::WifiPassword);
}

void pollScan(lv_timer_t* timer) {
  const int found = WiFi.scanComplete();
  if (found == WIFI_SCAN_RUNNING) return;
  lv_timer_pause(timer);
  int count = 0;
  for (int i = 0; i < found && count < MAX_NETWORKS; ++i) {  // strongest first
    const String name = WiFi.SSID(i);
    bool seen = name.isEmpty();
    for (int k = 0; k < count; ++k) seen |= networks[k] == name;
    if (seen) continue;
    const int rssi = WiFi.RSSI(i);
    networks[count] = name;
    const int width = lv_obj_get_width(list);
    lv_obj_t* b = theme::button(list, 0, count * 40, width, 36, "", nullptr);
    lv_obj_add_event_cb(b, pickNetwork, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(count)));
    lv_obj_t* label = lv_obj_get_child(b, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_width(label, width - 90);
    lv_label_set_text(label, name.c_str());
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 10, 0);
    lv_obj_t* signal = lv_label_create(b);
    lv_label_set_text(signal, rssi > -60 ? TR("Strong") : rssi > -72 ? TR("Good") : TR("Weak"));
    lv_obj_set_style_text_color(signal, theme::color(theme::MUTED), 0);
    lv_obj_align(signal, LV_ALIGN_RIGHT_MID, -10, 0);
    ++count;
  }
  WiFi.scanDelete();
  lv_label_set_text(status, count ? "" : TR("No networks found"));
}

void listPage() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, TR("Choose Wi-Fi"), wizard() ? nullptr : back, 1);

  list = theme::card(scr, 8, 40, W - 16, H - 40 - 46);
  lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_update_layout(list);
  status = paragraph(scr, 80, TR("Scanning..."), theme::font(12), theme::MUTED);

  const int bw = (W - 32) / 3;
  link(scr, 8, H - 42, bw, 36, TR("Rescan"), Page::WifiList);
  link(scr, 16 + bw, H - 42, bw, 36, TR("Other"), Page::WifiName);
  lv_obj_set_style_text_color(link(scr, 24 + 2 * bw, H - 42, bw, 36, TR("Phone"), Page::Phone),
                              theme::color(theme::ACCENT), 0);
  showScreen(scr);

  if (WiFi.getMode() != WIFI_STA) WiFi.mode(WIFI_STA);
  WiFi.scanDelete();
  WiFi.scanNetworks(true);
  every(scr, 300, pollScan);
}

// One text field with a keyboard filling the rest of the screen.
void keyboardPage(const char* title, const char* value, bool secret, lv_event_cb_t ready) {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  header(scr, title, backToList, 1);
  input = lv_textarea_create(scr);
  lv_textarea_set_one_line(input, true);
  lv_textarea_set_max_length(input, secret ? 63 : 32);
  lv_textarea_set_password_mode(input, secret);
  lv_textarea_set_text(input, value);
  lv_obj_set_pos(input, 6, 38);
  lv_obj_set_width(input, secret ? W - 66 : W - 12);
  if (secret) {
    theme::button(scr, W - 56, 38, 50, 36, LV_SYMBOL_EYE_OPEN, [](lv_event_t*) {
      lv_textarea_set_password_mode(input, !lv_textarea_get_password_mode(input));
    });
  }
  lv_obj_t* keyboard = lv_keyboard_create(scr);
  lv_obj_set_size(keyboard, W, min(H - 80, theme::roomy() ? 230 : 180));
  lv_keyboard_set_textarea(keyboard, input);
  lv_obj_add_event_cb(keyboard, ready, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(keyboard, backToList, LV_EVENT_CANCEL, nullptr);
  showScreen(scr);
}

void pollJoin(lv_timer_t* timer) {
  if (WiFi.status() == WL_CONNECTED) {
    lv_timer_pause(timer);
    config::saveWifi(ssid, password);
    if (wizard()) go(Page::ReceiverFind);
    else restartWith(TR("Wi-Fi saved"));
  } else if (millis() - joinStarted > JOIN_TIMEOUT_MS) {
    lv_timer_pause(timer);
    WiFi.disconnect();
    lv_label_set_text(status, TR("Could not join.\nCheck the password."));
    link(lv_screen_active(), 8, hal::height() - 46, hal::width() - 16, 38, TR("Try again"), Page::WifiPassword);
  }
}

void joinPage() {
  lv_obj_t* scr = newScreen();
  header(scr, TR("Joining"), backToList, 1);
  paragraph(scr, 64, ssid.c_str(), theme::font(16), theme::TEXT);
  status = paragraph(scr, 100, TR("Connecting..."), theme::font(12), theme::MUTED);
  showScreen(scr);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  WiFi.begin(ssid.c_str(), password.c_str());
  joinStarted = millis();
  every(scr, 250, pollJoin);
}

void phonePage() {
  const String& key = portal::start();
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  const bool land = W > H;
  header(scr, TR("Set up by phone"), [](lv_event_t*) { ESP.restart(); });

  const String join = String("WIFI:T:WPA;S:") + portal::AP_SSID + ";P:" + key + ";;";
  lv_obj_t* qr = lv_qrcode_create(scr);
  const int qrSize = theme::roomy() ? 180 : 132, box = qrSize + 12;  // 144 incl. border on 320x240
  lv_qrcode_set_size(qr, qrSize);
  lv_qrcode_set_dark_color(qr, lv_color_black());
  lv_qrcode_set_light_color(qr, lv_color_white());
  lv_qrcode_update(qr, join.c_str(), join.length());
  lv_obj_set_style_border_color(qr, lv_color_white(), 0);
  lv_obj_set_style_border_width(qr, 6, 0);
  lv_obj_set_pos(qr, land ? 10 : (W - box) / 2, 42);

  const int x = land ? 10 + box + 10 : 16, y = land ? 46 : 42 + box + 8;
  lv_obj_t* text = theme::label(scr, x, y, "", theme::font(12), theme::TEXT);
  lv_label_set_text_fmt(text, TR("Scan to join, or:\n%s\nPassword %s\nthen open\n192.168.4.1"), portal::AP_SSID,
                        key.c_str());
  showScreen(scr);
}

}  // namespace

void showWifi(Page page) {
  switch (page) {
    case Page::WifiList: listPage(); break;
    case Page::WifiName:
      keyboardPage(TR("Network name"), "", false, [](lv_event_t*) {
        ssid = lv_textarea_get_text(input);
        password = "";
        if (!ssid.isEmpty()) go(Page::WifiPassword);
      });
      break;
    case Page::WifiPassword:
      keyboardPage(TR("Password"), password.c_str(), true, [](lv_event_t*) {
        password = lv_textarea_get_text(input);
        go(Page::WifiJoin);
      });
      break;
    case Page::WifiJoin: joinPage(); break;
    default: phonePage(); break;
  }
}

}  // namespace ui
