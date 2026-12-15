// LVGL base check and memory gate: themed screen, touch and rotation, then Wi-Fi plus a
// parse of a large synthetic aircraft.json while heap is measured.
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <lvgl.h>

#include "hal/hal.h"
#include "net/tar1090_parse.h"
#include "ui/lv_port.h"
#include "ui/theme.h"

namespace {

constexpr int FAKE_AIRCRAFT = 200;

// Generates aircraft.json on the fly, so the test data itself uses no heap.
class FakeFeed : public Stream {
 public:
  int available() override { return fill() ? len_ - pos_ : 0; }
  int peek() override { return fill() ? buf_[pos_] : -1; }
  int read() override { return fill() ? buf_[pos_++] : -1; }
  size_t write(uint8_t) override { return 0; }

 private:
  bool fill() {
    if (pos_ < len_) return true;
    if (next_ > FAKE_AIRCRAFT + 1) return false;
    if (next_ == 0) {
      len_ = snprintf(buf_, sizeof(buf_), "{\"now\":1.0,\"messages\":1,\"aircraft\":[");
    } else if (next_ <= FAKE_AIRCRAFT) {
      len_ = snprintf(buf_, sizeof(buf_),
                      "%s{\"hex\":\"%06x\",\"type\":\"adsb_icao\",\"flight\":\"TST%04d \",\"alt_baro\":34000,"
                      "\"alt_geom\":34500,\"gs\":431.2,\"ias\":250,\"tas\":430,\"mach\":0.74,\"track\":123.4,"
                      "\"baro_rate\":-640,\"squawk\":\"1000\",\"emergency\":\"none\",\"category\":\"A3\","
                      "\"nav_qnh\":1013.2,\"lat\":52.%04d,\"lon\":4.9041,\"nic\":8,\"rc\":186,\"seen_pos\":1.2,"
                      "\"version\":2,\"mlat\":[],\"tisb\":[],\"messages\":1234,\"seen\":0.3,\"rssi\":-12.5}",
                      next_ > 1 ? "," : "", next_, next_, next_);
    } else {
      len_ = snprintf(buf_, sizeof(buf_), "]}");
    }
    pos_ = 0;
    ++next_;
    return true;
  }

  char buf_[512];
  int len_ = 0, pos_ = 0, next_ = 0;
};

int orientation = 0;
lv_obj_t* stats = nullptr;
size_t lowFree = SIZE_MAX, lowBlock = SIZE_MAX;
int parsed = 0;
uint32_t parseMs = 0;

size_t freeHeap() { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
size_t largestBlock() { return heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }

void report(const char* step) {
  Serial.printf("heap %-14s free=%u largest=%u\n", step, (unsigned)freeHeap(), (unsigned)largestBlock());
}

void sample(const Aircraft&, void*) {
  const size_t f = freeHeap();
  if (f < lowFree) {
    lowFree = f;
    lowBlock = largestBlock();
  }
}

void build();

void onRotate(lv_event_t*) {
  orientation = (orientation + 1) % 4;
  ui::setOrientation(orientation);
  build();
}

void onRange(lv_event_t* e) {
  static int i = 0;
  const char* names[] = {"10 km", "25 km", "50 km", "100 km"};
  i = (i + 1) % 4;
  lv_label_set_text(lv_obj_get_child(static_cast<lv_obj_t*>(lv_event_get_current_target(e)), 0), names[i]);
}

void showStats() {
  if (!stats) return;
  lv_label_set_text_fmt(stats, "free %u k\nblock %u k\nparse %d\nin %u ms\nwifi %s", (unsigned)(lowFree / 1024),
                        (unsigned)(lowBlock / 1024), parsed, (unsigned)parseMs,
                        WiFi.status() == WL_CONNECTED ? "on" : "off");
}

void build() {
  lv_obj_t* scr = lv_screen_active();
  lv_obj_clean(scr);
  theme::screen(scr);
  const int w = hal::width(), h = hal::height();
  const bool land = w > h;
  const int r = 112, cx = land ? 118 : w / 2, cy = land ? h / 2 : 152;
  for (int ring : {r, r * 2 / 3, r / 3}) {
    lv_obj_t* c = theme::card(scr, cx - ring, cy - ring, ring * 2, ring * 2);
    lv_obj_set_style_radius(c, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(c, theme::color(theme::SCOPE), 0);
    lv_obj_set_style_border_color(c, theme::color(theme::LINE), 0);
    lv_obj_set_style_border_width(c, 1, 0);
  }
  theme::label(scr, cx - 4, cy - r + 2, "N", &lv_font_montserrat_10, theme::MUTED);
  theme::label(scr, cx + 24, cy - 40, "TST0042", &lv_font_montserrat_10, theme::TEXT);
  lv_obj_t* range = theme::button(scr, land ? 236 : w - 76, land ? 6 : 4, land ? 78 : 70, land ? 32 : 30, "10 km", onRange);
  lv_obj_set_style_text_color(range, theme::color(theme::AMBER), 0);
  stats = theme::label(scr, land ? 236 : 8, land ? 48 : h - 92, "", &lv_font_montserrat_12, theme::MUTED);
  theme::button(scr, land ? 236 : w - 90, land ? 196 : h - 48, land ? 78 : 82, 38, "Rotate", onRotate);
  showStats();
}

void connectIfConfigured() {
  Preferences prefs;
  prefs.begin("planeradar", true);
  const String ssid = prefs.getString("ssid", ""), pass = prefs.getString("pass", "");
  prefs.end();
  WiFi.mode(WIFI_STA);
  if (ssid.isEmpty()) {
    WiFi.scanNetworks();  // allocates the radio buffers without credentials
    WiFi.scanDelete();
    Serial.println("no saved Wi-Fi: scanned only");
    return;
  }
  WiFi.begin(ssid.c_str(), pass.c_str());
  const uint32_t started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < 15000) delay(100);
  Serial.printf("Wi-Fi %s\n", WiFi.status() == WL_CONNECTED ? "connected" : "not connected");
}

}  // namespace

void setup() {
  Serial.begin(115200);
  hal::begin();
  report("boot");
  theme::use(theme::Id::Modern);
  ui::begin();
  ui::setOrientation(orientation);
  build();
  ui::loop();
  report("lvgl screen");
  connectIfConfigured();
  report("wifi");
}

void loop() {
  static uint32_t lastParse = 0;
  ui::loop();
  if (millis() - lastParse >= 5000) {
    lastParse = millis();
    FakeFeed feed;
    const uint32_t started = millis();
    parsed = tar1090::parse(feed, sample, nullptr);
    parseMs = millis() - started;
    showStats();
    Serial.printf("parsed %d in %u ms, low free=%u largest=%u\n", parsed, (unsigned)parseMs, (unsigned)lowFree,
                  (unsigned)lowBlock);
  }
  delay(5);
}
