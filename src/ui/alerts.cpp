#include <Arduino.h>
#include <lvgl.h>
#include <string.h>

#include "../core/watchlist.h"
#include "../hal/hal.h"
#include "format.h"
#include "screens.h"
#include "../i18n/i18n.h"
#include "theme.h"

namespace ui {
namespace {

constexpr uint32_t POPUP_MS = 20000;
constexpr uint32_t FORGET_MS = 10 * 60 * 1000;  // the same aircraft alerts again after this long away
constexpr int MEMORY = 12;

enum class Kind : uint8_t { Overhead, Watched, Emergency };

struct Seen {
  char hex[8];
  Kind kind;
  uint32_t ms;
};
Seen seen[MEMORY];

uint8_t options = ALERT_DEFAULTS;
lv_obj_t* popup = nullptr;
char popupHex[8] = "";
lv_timer_t* expiry = nullptr;

lv_timer_t* blinker = nullptr;
int blinks = 0;  // remaining on/off steps
bool red = false, green = false, blue = false;

void blinkStep(lv_timer_t* timer) {
  --blinks;
  const bool on = blinks > 0 && (blinks & 1);
  hal::setLed(on && red, on && green, on && blue);
  if (blinks <= 0) lv_timer_pause(timer);
}

void blink(bool r, bool g, bool b, int times) {
  red = r;
  green = g;
  blue = b;
  blinks = times * 2;
  if (!blinker) blinker = lv_timer_create(blinkStep, 250, nullptr);
  lv_timer_resume(blinker);
}

// True the first time, or after the aircraft was gone for a while.
bool isNew(const char* hex, Kind kind) {
  const uint32_t now = millis();
  int oldest = 0;
  for (int i = 0; i < MEMORY; ++i) {
    if (seen[i].kind == kind && strcmp(seen[i].hex, hex) == 0) {
      const bool again = now - seen[i].ms > FORGET_MS;
      seen[i].ms = now;
      return again;
    }
    if (!seen[i].hex[0] || now - seen[i].ms > now - seen[oldest].ms) oldest = i;
  }
  strlcpy(seen[oldest].hex, hex, sizeof(seen[oldest].hex));
  seen[oldest].kind = kind;
  seen[oldest].ms = now;
  return true;
}

void show(const Plane& p, Kind kind) {
  wake();
  dismissAlert();
  const bool emergency = kind == Kind::Emergency;
  const uint32_t tint = emergency ? theme::RED : theme::BLUE;
  const int W = hal::width(), H = hal::height();
  // Wider where the text is larger, but never wider than the screen.
  const int wanted = 224 * theme::lineHeight(theme::font(10)) / 11;  // 224 on 320x240
  const int popupW = wanted < W - 12 ? wanted : W - 12;
  popup = theme::card(lv_layer_top(), (W - popupW) / 2, (H - 148) / 2, popupW, 148);
  lv_obj_set_style_border_color(popup, theme::color(tint), 0);
  lv_obj_set_style_border_width(popup, 2, 0);
  lv_obj_set_style_text_color(popup, theme::color(theme::TEXT), 0);
  lv_obj_set_style_text_font(popup, theme::font(12), 0);

  char text[40];
  if (emergency) snprintf(text, sizeof(text), TR("EMERGENCY  -  SQUAWK %s"), p.squawk);
  else snprintf(text, sizeof(text), "%s", TR("WATCHED AIRCRAFT"));
  theme::label(popup, 12, 10, text, theme::font(10), tint);
  theme::label(popup, 12, 30, p.label, theme::font(24), theme::TEXT);
  char altitude[16], distance[16];
  formatAltitude(altitude, sizeof(altitude), p.altitudeFt);
  formatDistance(distance, sizeof(distance), p.distanceKm);
  snprintf(text, sizeof(text), "%s  -  %s %s", altitude, distance, compassPoint(p.bearingDeg));
  theme::label(popup, 12, 64, text, theme::font(12), theme::MUTED);

  strlcpy(popupHex, p.hex, sizeof(popupHex));
  lv_obj_t* view = theme::button(popup, 12, 94, 100, 40, TR("Show"), [](lv_event_t*) {
    char hex[8];
    strlcpy(hex, popupHex, sizeof(hex));
    dismissAlert();
    showDetails(hex, Page::Radar);
  });
  lv_obj_set_style_bg_color(view, theme::color(tint), 0);
  lv_obj_set_style_text_color(view, theme::color(theme::BG), 0);
  lv_obj_t* close = theme::button(popup, 120, 94, 90, 40, TR("Dismiss"), [](lv_event_t*) { dismissAlert(); });
  lv_obj_set_style_bg_color(close, theme::color(theme::LINE), 0);

  expiry = lv_timer_create([](lv_timer_t*) { dismissAlert(); }, POPUP_MS, nullptr);
  blink(emergency, false, !emergency, 10);
  if (options & ALERT_SOUND) hal::beep(emergency ? 2400 : 1600, 300);
}

}  // namespace

void setAlertOptions(uint8_t bits) {
  options = bits;
}

void testAlert() {
  blink(true, true, false, 4);
  if (options & ALERT_SOUND) hal::beep(1600, 300);
}

void dismissAlert() {
  if (expiry) {
    lv_timer_delete(expiry);
    expiry = nullptr;
  }
  if (popup) {
    lv_obj_delete_async(popup);  // may be called from one of its own buttons
    popup = nullptr;
  }
}

void checkAlerts() {
  const Snapshot& s = data();
  if (s.link != Link::Online) return;
  const Plane* emergency = nullptr;
  const Plane* watched = nullptr;
  bool overhead = false;
  for (int i = 0; i < s.count; ++i) {
    const Plane& p = s.planes[i];
    if (p.distanceKm > MAX_RANGE_KM) continue;  // listed, but too far away to raise an alert
    if (isEmergency(p.squawk) && isNew(p.hex, Kind::Emergency)) emergency = &p;
    if (watchlist::contains(p.hex) && isNew(p.hex, Kind::Watched)) watched = &p;
    if (p.distanceKm <= OVERHEAD_KM && isNew(p.hex, Kind::Overhead)) overhead = true;
  }
  if (emergency && (options & ALERT_EMERGENCY)) {
    show(*emergency, Kind::Emergency);
  } else if (watched && (options & ALERT_WATCHED)) {
    show(*watched, Kind::Watched);
  } else if (overhead && (options & ALERT_OVERHEAD)) {
    blink(true, true, false, 3);
    if (options & ALERT_SOUND) hal::beep(1200, 120);
  }
}

}  // namespace ui
