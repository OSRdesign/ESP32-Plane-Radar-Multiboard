#include <Arduino.h>
#include <lvgl.h>
#include <stdlib.h>
#include <time.h>

#include "../config.h"
#include "../hal/hal.h"
#include "lv_port.h"
#include "screens.h"
#include "timezones.h"

// Backlight: night dimming by the clock and sleep after a quiet spell. The time comes
// from the receiver's data, so nothing leaves the local network.
namespace ui {
namespace {

constexpr int NIGHT_PERCENT = 12;

config::Settings prefs;
uint32_t epochAtBoot = 0;  // UTC seconds at millis() == 0; 0 until known
int applied = -1;
bool asleep = false;
bool swallowing = false;

// The touch that wakes the screen must not press anything.
bool filterTouch(bool pressed) {
  if (pressed && asleep) {
    swallowing = true;
    wake();
  }
  if (!pressed) swallowing = false;
  return pressed && !swallowing;
}

bool isNight() {
  tm now;
  if (!prefs.nightDim || !localTime(now)) return false;
  const int from = prefs.nightFrom, to = prefs.nightTo, h = now.tm_hour;
  return from <= to ? h >= from && h < to : h >= from || h < to;
}

}  // namespace

void powerSettingsChanged() {
  config::load(prefs);
  setenv("TZ", TIMEZONES[prefs.timezone % TIMEZONE_COUNT].rule, 1);
  tzset();
  setTouchFilter(filterTouch);
  applied = -1;
}

void setEpoch(uint32_t utc) {
  if (utc) epochAtBoot = utc - millis() / 1000;
}

uint32_t utcNow() { return epochAtBoot ? epochAtBoot + millis() / 1000 : 0; }

bool localTime(tm& out) {
  if (!epochAtBoot) return false;
  const time_t now = epochAtBoot + millis() / 1000;
  localtime_r(&now, &out);
  return true;
}

void wake() {
  asleep = false;
  lv_display_trigger_activity(nullptr);
  applied = -1;
}

void powerTick() {
  static uint32_t last = 0;
  if (applied >= 0 && millis() - last < 200) return;
  last = millis();
  asleep = prefs.sleepMinutes && lv_display_get_inactive_time(nullptr) > prefs.sleepMinutes * 60000UL;
  // While the Screen page is open its slider owns the backlight.
  if (currentPage() == Page::Display) {
    applied = -1;
    return;
  }
  int percent = prefs.brightness;
  if (isNight()) percent = min(percent, NIGHT_PERCENT);
  if (asleep) percent = 0;
  if (percent != applied) {
    applied = percent;
    hal::setBrightness(percent);
  }
}

}  // namespace ui
