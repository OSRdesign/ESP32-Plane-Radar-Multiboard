#include <Arduino.h>
#include <lvgl.h>
#include <string.h>

#include "../core/watchlist.h"
#include "../hal/hal.h"
#include "format.h"
#include "screens.h"
#include "theme.h"

namespace ui {
namespace {

// ---- details ----

enum Field { ALTITUDE, SPEED, HEADING, DISTANCE, BEARING, CLIMB, FIELDS };
const char* const kNames[FIELDS] = {"Altitude", "Speed", "Heading", "Distance", "Bearing", "Climb"};

char shownHex[8] = "";
Page cameFrom = Page::Radar;
lv_obj_t* title = nullptr;
lv_obj_t* subtitle = nullptr;
lv_obj_t* footer = nullptr;
lv_obj_t* watch = nullptr;
lv_obj_t* values[FIELDS];

void leaveDetails(lv_event_t*) { go(cameFrom); }

// Values stay on screen after the aircraft leaves the data.
void refreshDetails(lv_timer_t*) {
  const Plane* p = findPlane(shownHex);
  if (!p) {
    lv_label_set_text(footer, "No longer received");
    return;
  }
  lv_label_set_text(title, p->label);
  if (p->type[0] && p->reg[0]) lv_label_set_text_fmt(subtitle, "%s  -  %s", p->type, p->reg);
  else if (p->type[0] || p->reg[0]) lv_label_set_text(subtitle, p->type[0] ? p->type : p->reg);
  else lv_label_set_text_fmt(subtitle, "ICAO %s", p->hex);

  char text[24];
  formatAltitude(text, sizeof(text), p->altitudeFt);
  lv_label_set_text(values[ALTITUDE], text);
  formatSpeed(text, sizeof(text), p->speedKt);
  lv_label_set_text(values[SPEED], text);
  lv_label_set_text_fmt(values[HEADING], "%d°", static_cast<int>(lroundf(p->trackDeg)) % 360);
  formatDistance(text, sizeof(text), p->distanceKm);
  lv_label_set_text(values[DISTANCE], text);
  lv_label_set_text_fmt(values[BEARING], "%d° %s", static_cast<int>(lroundf(p->bearingDeg)) % 360,
                        compassPoint(p->bearingDeg));
  formatClimb(text, sizeof(text), p->climbFpm);
  lv_label_set_text(values[CLIMB], text);

  const bool emergency = isEmergency(p->squawk);
  lv_obj_set_style_text_color(footer, theme::color(emergency ? theme::RED : theme::MUTED), 0);
  const unsigned age = static_cast<unsigned>((millis() - data().dataMs) / 1000 + p->seenPosSec);
  lv_label_set_text_fmt(footer, "Squawk %s\nposition %u s old", p->squawk[0] ? p->squawk : "----", age);
}

void showWatched() {
  const bool on = watchlist::contains(shownHex);
  lv_label_set_text(lv_obj_get_child(watch, 0), on ? "Unwatch" : "Watch");
  lv_obj_set_style_bg_color(watch, theme::color(on ? theme::PANEL : theme::ACCENT), 0);
  lv_obj_set_style_text_color(watch, theme::color(on ? theme::ACCENT : theme::BG), 0);
}

void onWatch(lv_event_t*) {
  if (watchlist::toggle(shownHex)) showWatched();
  else lv_label_set_text(lv_obj_get_child(watch, 0), "List full");
}

void detailsPage() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  const bool land = W > H;
  theme::button(scr, 6, 6, 44, 34, LV_SYMBOL_LEFT, leaveDetails);
  title = theme::label(scr, 60, 4, shownHex, &lv_font_montserrat_20, theme::AMBER);
  subtitle = theme::label(scr, 60, 29, "", &lv_font_montserrat_10, theme::MUTED);

  const int columns = land ? 3 : 2, rows = FIELDS / columns;
  const int top = 48, tw = (W - 6 * (columns + 1)) / columns, th = (H - top - 38 - 6 * rows) / rows;
  for (int i = 0; i < FIELDS; ++i) {
    lv_obj_t* tile = theme::card(scr, 6 + (i % columns) * (tw + 6), top + (i / columns) * (th + 6), tw, th);
    theme::label(tile, 8, 7, kNames[i], &lv_font_montserrat_10, theme::MUTED);
    values[i] = theme::label(tile, 8, 26, "-", &lv_font_montserrat_14, theme::TEXT);
  }
  footer = theme::label(scr, 8, H - 32, "", &lv_font_montserrat_10, theme::MUTED);
  watch = theme::button(scr, W - 104, H - 38, 98, 34, "", onWatch);
  showWatched();
  refreshDetails(nullptr);
  showScreen(scr);
  every(scr, 1000, refreshDetails);
}

// ---- list ----

constexpr int ROWS = 20;
constexpr int ROW_H = 40;

enum class Sort : uint8_t { Distance, Altitude };
Sort sort = Sort::Distance;

struct Row {
  lv_obj_t* button;
  lv_obj_t* dot;
  lv_obj_t* name;
  lv_obj_t* altitude;
  lv_obj_t* distance;
  char hex[8];
};
Row rows[ROWS];
lv_obj_t* empty = nullptr;
lv_obj_t* sortLabel = nullptr;

void refreshList(lv_timer_t*) {
  const Snapshot& s = data();
  int order[MAX_PLANES];
  for (int i = 0; i < s.count; ++i) order[i] = i;  // already nearest first
  if (sort == Sort::Altitude) {                    // lowest first, unknown last
    auto key = [&s](int i) { return s.planes[i].altitudeFt > 0 ? s.planes[i].altitudeFt : 1000000; };
    for (int i = 1; i < s.count; ++i) {
      const int moved = order[i];
      int k = i;
      for (; k > 0 && key(order[k - 1]) > key(moved); --k) order[k] = order[k - 1];
      order[k] = moved;
    }
  }
  for (int i = 0; i < ROWS; ++i) {
    Row& r = rows[i];
    if (i >= s.count) {
      lv_obj_add_flag(r.button, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    const Plane& p = s.planes[order[i]];
    lv_obj_remove_flag(r.button, LV_OBJ_FLAG_HIDDEN);
    strlcpy(r.hex, p.hex, sizeof(r.hex));
    lv_obj_set_style_bg_color(r.dot, theme::color(altitudeColor(p.altitudeFt)), 0);
    lv_label_set_text(r.name, p.label);
    char text[24];
    formatAltitude(text, sizeof(text), p.altitudeFt);
    lv_label_set_text(r.altitude, text);
    formatDistance(text, sizeof(text), p.distanceKm);
    lv_label_set_text(r.distance, text);
  }
  if (s.count) lv_obj_add_flag(empty, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_remove_flag(empty, LV_OBJ_FLAG_HIDDEN);
  lv_label_set_text(sortLabel, sort == Sort::Distance ? "Distance" : "Altitude");
}

void openRow(lv_event_t* e) {
  showDetails(rows[reinterpret_cast<intptr_t>(lv_event_get_user_data(e))].hex, Page::List);
}

void listPage() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  const bool land = W > H;
  header(scr, land ? "Nearest aircraft" : "Aircraft", [](lv_event_t*) { go(Page::Radar); });
  lv_obj_t* toggle = theme::button(scr, W - 84, 4, 78, 30, "", [](lv_event_t*) {
    sort = sort == Sort::Distance ? Sort::Altitude : Sort::Distance;
    refreshList(nullptr);
  });
  sortLabel = lv_obj_get_child(toggle, 0);
  lv_obj_set_style_text_color(toggle, theme::color(theme::ACCENT), 0);

  lv_obj_t* list = theme::card(scr, 6, 40, W - 12, H - 44);
  lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
  lv_obj_set_style_radius(list, 0, 0);
  lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  const int width = W - 12;
  for (int i = 0; i < ROWS; ++i) {
    Row& r = rows[i];
    r.button = theme::card(list, 0, i * ROW_H, width, ROW_H - 4);
    lv_obj_add_flag(r.button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(r.button, theme::color(theme::LINE), LV_STATE_PRESSED);
    lv_obj_add_event_cb(r.button, openRow, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
    r.dot = theme::card(r.button, 8, 13, 10, 10);
    lv_obj_set_style_radius(r.dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_remove_flag(r.dot, LV_OBJ_FLAG_CLICKABLE);
    r.name = theme::label(r.button, 26, 11, "", &lv_font_montserrat_12, theme::TEXT);
    r.altitude = theme::label(r.button, land ? 122 : 102, 11, "", &lv_font_montserrat_12, theme::MUTED);
    r.distance = theme::label(r.button, 0, 0, "", &lv_font_montserrat_12, theme::TEXT);
    lv_obj_align(r.distance, LV_ALIGN_RIGHT_MID, -8, 0);
  }
  empty = paragraph(scr, H / 2, "No aircraft nearby", &lv_font_montserrat_12, theme::MUTED);
  refreshList(nullptr);
  showScreen(scr);
  every(scr, 2000, refreshList);
}

}  // namespace

void showDetails(const char* hex, Page from) {
  strlcpy(shownHex, hex, sizeof(shownHex));
  cameFrom = from;
  go(Page::Detail);
}

void showAircraft(Page page) {
  if (page == Page::List) listPage();
  else detailsPage();
}

}  // namespace ui
