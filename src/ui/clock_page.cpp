#include <Arduino.h>
#include <lvgl.h>
#include <stdlib.h>
#include <time.h>

#include "../config.h"
#include "../hal/hal.h"
#include "format.h"
#include "screens.h"
#include "theme.h"

// Empty-sky screen and the day's figures.
namespace ui {
namespace {

constexpr uint32_t EMPTY_MS = 60000;  // quiet time before the clock takes over
constexpr int MAX_DAY = 512;          // aircraft remembered per day

uint32_t seenToday[MAX_DAY];
int seenCount = 0;
float closestKm = -1;
int day = -1;
uint32_t emptySince = 0;

lv_obj_t* timeLabel = nullptr;
lv_obj_t* dateLabel = nullptr;
lv_obj_t* stats = nullptr;

void record(const Snapshot& s) {
  tm now;
  if (localTime(now) && now.tm_yday != day) {
    day = now.tm_yday;
    seenCount = 0;
    closestKm = -1;
  }
  for (int i = 0; i < s.count; ++i) {
    const uint32_t id = strtoul(s.planes[i].hex, nullptr, 16);
    bool known = false;
    for (int k = 0; k < seenCount && !known; ++k) known = seenToday[k] == id;
    if (!known && seenCount < MAX_DAY) seenToday[seenCount++] = id;
    if (closestKm < 0 || s.planes[i].distanceKm < closestKm) closestKm = s.planes[i].distanceKm;
  }
}

void refreshClock(lv_timer_t*) {
  static const char* const DAYS[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  static const char* const MONTHS[] = {"January", "February", "March",     "April",   "May",      "June",
                                       "July",    "August",   "September", "October", "November", "December"};
  tm now;
  if (localTime(now)) {
    lv_label_set_text_fmt(timeLabel, "%02d:%02d", now.tm_hour, now.tm_min);
    lv_label_set_text_fmt(dateLabel, "%s %d %s", DAYS[now.tm_wday], now.tm_mday, MONTHS[now.tm_mon]);
  }
  char closest[16] = "-";
  if (closestKm >= 0) formatDistance(closest, sizeof(closest), closestKm);
  lv_label_set_text_fmt(stats, "Today: %d%s aircraft, closest %s", seenCount, seenCount == MAX_DAY ? "+" : "",
                        closest);
}

}  // namespace

void trackSky() {
  const Snapshot& s = data();
  if (s.link == Link::Online) record(s);

  config::Settings prefs;
  static bool enabled = false;
  static uint32_t checked = 0;
  if (checked == 0 || millis() - checked > 3000) {
    checked = millis() | 1;
    config::load(prefs);
    enabled = prefs.idleClock;
  }
  const bool empty = s.link == Link::Online && planesInRange() == 0;
  if (!empty) {
    emptySince = 0;
    if (currentPage() == Page::Clock) go(Page::Radar);
    return;
  }
  if (!emptySince) emptySince = millis() | 1;
  tm now;
  if (enabled && currentPage() == Page::Radar && millis() - emptySince > EMPTY_MS && localTime(now)) go(Page::Clock);
}

void showClock() {
  lv_obj_t* scr = newScreen();
  const int H = hal::height();
  timeLabel = paragraph(scr, H / 2 - 62, "--:--", &lv_font_montserrat_48, theme::TEXT);
  dateLabel = paragraph(scr, H / 2 - 4, "", &lv_font_montserrat_14, theme::MUTED);
  paragraph(scr, H / 2 + 28, "No aircraft in range", &lv_font_montserrat_12, theme::ACCENT);
  stats = paragraph(scr, H - 24, "", &lv_font_montserrat_10, theme::MUTED);
  lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(
      scr,
      [](lv_event_t*) {
        emptySince = millis() | 1;  // stay on the radar for a while
        go(Page::Radar);
      },
      LV_EVENT_CLICKED, nullptr);
  refreshClock(nullptr);
  showScreen(scr);
  every(scr, 1000, refreshClock);
}

}  // namespace ui
