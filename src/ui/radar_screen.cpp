#include <Arduino.h>
#include <lvgl.h>
#include <math.h>
#include <string.h>

#include "../hal/hal.h"
#include "format.h"
#include "screens.h"
#include "theme.h"

namespace ui {
namespace {

constexpr int R = 112;
constexpr uint32_t HOLD_MENU_MS = 5000;
// In the chosen distance unit; all stay within MAX_RANGE_KM.
constexpr int RANGES[3][4] = {{10, 25, 50, 100}, {5, 10, 25, 50}, {5, 15, 30, 60}};
constexpr int TAP_RADIUS = 18;  // how close a tap must be to pick an aircraft

Snapshot store;
char selected[8] = "";
char overheadHex[8] = "";
int rangeIndex = 0;
uint32_t pressMs = 0;

struct Widgets {
  lv_obj_t* screen;
  lv_obj_t* planes;
  lv_obj_t* range;
  lv_obj_t* dot;
  lv_obj_t* status;
  lv_obj_t* counts;
  lv_obj_t* card;
  lv_obj_t* cardTitle;
  lv_obj_t* cardName;
  lv_obj_t* cardInfo;
  lv_obj_t* banner;
  lv_obj_t* bannerTitle;
  lv_obj_t* bannerText;
} w;

int rangeValue() { return RANGES[static_cast<int>(currentUnits)][rangeIndex]; }
float rangeKm() { return rangeValue() * kmPerDistanceUnit(); }

struct ScreenPoint {
  float x, y;
};

// Position in the scope from km east/north of the centre; false when out of range.
bool toScope(float cx, float cy, float eastKm, float northKm, ScreenPoint& out) {
  const float range = rangeKm();
  if (eastKm * eastKm + northKm * northKm > range * range) return false;
  const float scale = (R - 4) / range;
  out = {cx + eastKm * scale, cy - northKm * scale};
  return true;
}

bool planePoint(float cx, float cy, const Plane& p, ScreenPoint& out) {
  const float b = p.bearingDeg * DEG_TO_RAD;
  return toScope(cx, cy, sinf(b) * p.distanceKm, cosf(b) * p.distanceKm, out);
}

uint32_t planeColor(const Plane& p) {
  return store.link == Link::Online ? altitudeColor(p.altitudeFt) : theme::STALE;
}

void drawLine(lv_layer_t* layer, ScreenPoint a, ScreenPoint b, uint32_t hex, lv_opa_t opa) {
  lv_draw_line_dsc_t line;
  lv_draw_line_dsc_init(&line);
  line.color = theme::color(hex);
  line.width = 2;
  line.opa = opa;
  line.p1.x = static_cast<lv_value_precise_t>(lroundf(a.x));
  line.p1.y = static_cast<lv_value_precise_t>(lroundf(a.y));
  line.p2.x = static_cast<lv_value_precise_t>(lroundf(b.x));
  line.p2.y = static_cast<lv_value_precise_t>(lroundf(b.y));
  lv_draw_line(layer, &line);
}

void drawRing(lv_layer_t* layer, ScreenPoint at, int radius, uint32_t hex) {
  lv_draw_arc_dsc_t arc;
  lv_draw_arc_dsc_init(&arc);
  arc.color = theme::color(hex);
  arc.width = 2;
  arc.center.x = lroundf(at.x);
  arc.center.y = lroundf(at.y);
  arc.radius = radius;
  arc.start_angle = 0;
  arc.end_angle = 360;
  lv_draw_arc(layer, &arc);
}

void drawPlanes(lv_event_t* e) {
  lv_obj_t* obj = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
  lv_layer_t* layer = lv_event_get_layer(e);
  lv_area_t box;
  lv_obj_get_coords(obj, &box);
  const float cx = box.x1 + R, cy = box.y1 + R;

  // Trails first, so no trail covers another aircraft.
  for (int i = 0; i < store.count; ++i) {
    const Plane& p = store.planes[i];
    ScreenPoint from, to;
    if (!planePoint(cx, cy, p, from)) continue;
    for (int k = 0; k < p.trailCount; ++k) {
      if (!toScope(cx, cy, p.trail[k].east * 0.01f, p.trail[k].north * 0.01f, to)) break;
      drawLine(layer, from, to, planeColor(p), static_cast<lv_opa_t>(170 - k * 18));
      from = to;
    }
  }

  lv_area_t used[10];  // label boxes, to skip labels that would overlap
  int labels = 0;
  // Nearest planes are first in the list: they get their labels first.
  for (int i = 0; i < store.count; ++i) {
    const Plane& p = store.planes[i];
    ScreenPoint at;
    if (!planePoint(cx, cy, p, at)) continue;
    const float x = at.x, y = at.y;
    const float t = p.trackDeg * DEG_TO_RAD, s = sinf(t), c = cosf(t);

    lv_draw_triangle_dsc_t tri;
    lv_draw_triangle_dsc_init(&tri);
    tri.color = theme::color(planeColor(p));
    const float shape[3][2] = {{0, -8}, {-5, 6}, {5, 6}};  // nose up, turned to the track
    for (int k = 0; k < 3; ++k) {
      tri.p[k].x = static_cast<lv_value_precise_t>(lroundf(x + shape[k][0] * c - shape[k][1] * s));
      tri.p[k].y = static_cast<lv_value_precise_t>(lroundf(y + shape[k][0] * s + shape[k][1] * c));
    }
    lv_draw_triangle(layer, &tri);
    const bool isSelected = strcmp(p.hex, selected) == 0;
    if (isSelected) drawRing(layer, at, 13, theme::AMBER);
    else if (p.distanceKm <= OVERHEAD_KM) drawRing(layer, at, 11, theme::TEXT);

    if (labels >= 10) continue;
    lv_point_t size;
    lv_text_get_size(&size, p.label, &lv_font_montserrat_10, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_area_t a;
    a.x1 = static_cast<int32_t>(x) + 9;
    if (a.x1 + size.x > box.x2) a.x1 = static_cast<int32_t>(x) - 9 - size.x;
    a.y1 = static_cast<int32_t>(y) - size.y / 2;
    a.x2 = a.x1 + size.x;
    a.y2 = a.y1 + size.y;
    bool clash = false;
    for (int k = 0; k < labels; ++k) {
      clash |= a.x1 <= used[k].x2 && a.x2 >= used[k].x1 && a.y1 <= used[k].y2 && a.y2 >= used[k].y1;
    }
    if (clash) continue;
    used[labels++] = a;
    lv_draw_label_dsc_t text;
    lv_draw_label_dsc_init(&text);
    text.text = p.label;
    text.text_local = 1;
    text.font = &lv_font_montserrat_10;
    text.color = theme::color(store.link == Link::Online ? (isSelected ? theme::AMBER : theme::TEXT) : theme::STALE);
    lv_draw_label(layer, &text, &a);
  }
}

const char* rangeText() {
  static char text[8];
  snprintf(text, sizeof(text), "%d %s", rangeValue(), distanceUnit());
  return text;
}

// The card shows the selected aircraft, or else the one overhead.
void refreshCard() {
  const bool land = hal::width() > hal::height();
  const Plane* p = findPlane(selected);
  if (!p) selected[0] = '\0';  // gone from the data

  // Nearest aircraft with a callsign within 2 km.
  const Plane* over = nullptr;
  for (int i = 0; i < store.count && store.planes[i].distanceKm <= OVERHEAD_KM; ++i) {
    if (store.planes[i].hasCallsign) {
      over = &store.planes[i];
      break;
    }
  }
  strlcpy(overheadHex, over ? over->hex : "", sizeof(overheadHex));

  const Plane* shown = p ? p : over;
  lv_label_set_text(w.cardTitle, p ? "Selected  " LV_SYMBOL_RIGHT : "Over head");
  lv_label_set_text(w.cardName, shown ? shown->label : "---");
  lv_obj_set_style_border_width(w.card, shown ? 1 : 0, 0);
  if (!shown) {
    lv_label_set_text(w.cardInfo, "");
    return;
  }
  char distance[16], altitude[16];
  formatDistance(distance, sizeof(distance), shown->distanceKm);
  formatAltitude(altitude, sizeof(altitude), shown->altitudeFt);
  if (land && p) {
    char speed[16];
    formatSpeed(speed, sizeof(speed), shown->speedKt);
    lv_label_set_text_fmt(w.cardInfo, "%s\n%s\n%s %s", altitude, speed, distance, compassPoint(shown->bearingDeg));
  } else {
    lv_label_set_text_fmt(w.cardInfo, "%s\n%s", altitude, distance);
  }
}

void refresh() {
  if (!w.screen) return;
  lv_label_set_text(lv_obj_get_child(w.range, 0), rangeText());

  const bool online = store.link == Link::Online;
  lv_obj_set_style_bg_color(w.dot, theme::color(online ? theme::ACCENT : theme::RED), 0);
  const char* status = "Offline";
  if (online) status = "Online";
  else if (store.link == Link::Connecting || store.link == Link::Starting) status = "Starting";
  lv_label_set_text(w.status, status);

  const int battery = hal::batteryPercent();
  // Portrait has no room below: the battery shares the line there.
  if (battery >= 0 && hal::width() > hal::height())
    lv_label_set_text_fmt(w.counts, "%d aircraft\nBattery %d%%", store.total, battery);
  else if (battery >= 0)
    lv_label_set_text_fmt(w.counts, "%d aircraft  " LV_SYMBOL_BATTERY_FULL " %d%%", store.total, battery);
  else lv_label_set_text_fmt(w.counts, "%d aircraft", store.total);

  refreshCard();

  const char* title = nullptr;
  char text[64] = "";
  switch (store.link) {
    case Link::Connecting:
      title = "Connecting to Wi-Fi...";
      if (store.attempt > 1) snprintf(text, sizeof(text), "Attempt %d", store.attempt);
      break;
    case Link::WifiLost:
      title = "Wi-Fi lost, reconnecting";
      snprintf(text, sizeof(text), "Attempt %d", store.attempt);
      break;
    case Link::NoAnswer:
      title = "Receiver not answering";
      if (store.httpStatus > 0) snprintf(text, sizeof(text), "HTTP error %d", store.httpStatus);
      else snprintf(text, sizeof(text), "Check the receiver address");
      break;
    case Link::BadData:
      title = "Unreadable data";
      snprintf(text, sizeof(text), "Is it a tar1090 receiver?");
      break;
    case Link::NoMemory:
      title = "Out of memory";
      break;
    default:
      break;
  }
  if (title) {
    lv_label_set_text(w.bannerTitle, title);
    lv_label_set_text(w.bannerText, text);
    lv_obj_remove_flag(w.banner, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(w.banner, LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_invalidate(w.planes);
}

void cycleRange() {
  rangeIndex = (rangeIndex + 1) % 4;
  refresh();
}

// The aircraft nearest to a tap on the scope, or null.
const Plane* planeAt(const lv_point_t& tap) {
  lv_area_t box;
  lv_obj_get_coords(w.planes, &box);
  const float cx = box.x1 + R, cy = box.y1 + R;
  const Plane* best = nullptr;
  float bestSq = TAP_RADIUS * TAP_RADIUS;
  for (int i = 0; i < store.count; ++i) {
    ScreenPoint at;
    if (!planePoint(cx, cy, store.planes[i], at)) continue;
    const float dx = at.x - tap.x, dy = at.y - tap.y, sq = dx * dx + dy * dy;
    if (sq <= bestSq) {
      bestSq = sq;
      best = &store.planes[i];
    }
  }
  return best;
}

// Tap an aircraft: select it. Tap elsewhere: drop the selection, else next range.
// Hold 5 s and release: settings.
void onScreenTouch(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
    pressMs = millis();
    return;
  }
  if (millis() - pressMs >= HOLD_MENU_MS) {
    go(Page::Settings);
    return;
  }
  lv_point_t tap;
  lv_indev_get_point(lv_indev_active(), &tap);
  if (const Plane* p = planeAt(tap)) {
    strlcpy(selected, p->hex, sizeof(selected));
    refresh();
  } else if (selected[0]) {
    selected[0] = '\0';
    refresh();
  } else {
    cycleRange();
  }
}

void onCard(lv_event_t*) {
  if (selected[0]) showDetails(selected, Page::Radar);
  else if (overheadHex[0]) showDetails(overheadHex, Page::Radar);
}

void listen(lv_obj_t* o) {
  lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(o, onScreenTouch, LV_EVENT_PRESSED, nullptr);
  lv_obj_add_event_cb(o, onScreenTouch, LV_EVENT_RELEASED, nullptr);
}

lv_obj_t* clear(lv_obj_t* parent, int x, int y, int width, int height) {
  lv_obj_t* o = theme::card(parent, x, y, width, height);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  return o;
}

void forget(lv_event_t* e) {
  if (lv_event_get_current_target(e) == w.screen) w = Widgets{};
}

}  // namespace

Snapshot& data() { return store; }

const Plane* findPlane(const char* hex) {
  if (!hex[0]) return nullptr;
  for (int i = 0; i < store.count; ++i) {
    if (strcmp(store.planes[i].hex, hex) == 0) return &store.planes[i];
  }
  return nullptr;
}

int planesInRange() {
  int n = 0;
  while (n < store.count && store.planes[n].distanceKm <= rangeKm()) ++n;
  return n;
}

void dataChanged() {
  setEpoch(store.epoch);
  refresh();
  checkAlerts();
  trackSky();
}

void showRadar() {
  lv_obj_t* old = lv_screen_active();
  lv_obj_t* scr = lv_obj_create(nullptr);
  theme::screen(scr);
  listen(scr);
  w = Widgets{};
  w.screen = scr;
  lv_obj_add_event_cb(scr, forget, LV_EVENT_DELETE, nullptr);

  const int W = hal::width(), H = hal::height();
  const bool land = W > H;
  const int cx = land ? 118 : W / 2, cy = land ? H / 2 : 152;

  for (int ring : {R, R * 2 / 3, R / 3}) {
    lv_obj_t* c = theme::card(scr, cx - ring, cy - ring, ring * 2, ring * 2);
    lv_obj_set_style_radius(c, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(c, theme::color(theme::SCOPE), 0);
    lv_obj_set_style_border_color(c, theme::color(theme::LINE), 0);
    lv_obj_set_style_border_width(c, 1, 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE);
  }
  for (bool horizontal : {true, false}) {
    lv_obj_t* l = theme::card(scr, horizontal ? cx - R : cx, horizontal ? cy : cy - R, horizontal ? R * 2 : 1,
                              horizontal ? 1 : R * 2);
    lv_obj_set_style_bg_color(l, theme::color(theme::LINE), 0);
    lv_obj_set_style_radius(l, 0, 0);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
  }
  theme::label(scr, cx + 3, cy - R + 3, "N", &lv_font_montserrat_10, theme::MUTED);
  theme::label(scr, cx + 3, cy + R - 14, "S", &lv_font_montserrat_10, theme::MUTED);
  theme::label(scr, cx + R - 11, cy - 13, "E", &lv_font_montserrat_10, theme::MUTED);
  theme::label(scr, cx - R + 4, cy - 13, "W", &lv_font_montserrat_10, theme::MUTED);
  lv_obj_t* centre = theme::card(scr, cx - 3, cy - 3, 6, 6);
  lv_obj_set_style_bg_color(centre, theme::color(theme::TEXT), 0);
  lv_obj_set_style_radius(centre, LV_RADIUS_CIRCLE, 0);
  lv_obj_remove_flag(centre, LV_OBJ_FLAG_CLICKABLE);

  w.planes = clear(scr, cx - R, cy - R, R * 2 + 1, R * 2 + 1);
  lv_obj_add_event_cb(w.planes, drawPlanes, LV_EVENT_DRAW_MAIN, nullptr);

  // Range, status, aircraft card and buttons: right column, or above and below in portrait.
  const int bx = land ? 236 : W - 76;
  w.range = theme::button(scr, bx, land ? 6 : 4, land ? 78 : 70, 30, rangeText(), [](lv_event_t*) { cycleRange(); });
  lv_obj_set_style_text_color(w.range, theme::color(theme::AMBER), 0);
  lv_obj_set_style_text_font(w.range, &lv_font_montserrat_14, 0);

  const int sx = land ? 238 : 10, sy = land ? 46 : 6;
  w.dot = theme::card(scr, sx, sy + 3, 8, 8);
  lv_obj_set_style_radius(w.dot, LV_RADIUS_CIRCLE, 0);
  w.status = theme::label(scr, sx + 12, sy, "", &lv_font_montserrat_12, theme::TEXT);
  w.counts = theme::label(scr, sx, sy + 17, "", &lv_font_montserrat_12, theme::MUTED);

  w.card = land ? theme::card(scr, 234, 96, 82, 92) : theme::card(scr, 4, H - 50, W - 96, 46);
  lv_obj_set_style_border_color(w.card, theme::color(theme::AMBER), 0);
  lv_obj_set_style_bg_color(w.card, theme::color(theme::LINE), LV_STATE_PRESSED);
  lv_obj_add_event_cb(w.card, onCard, LV_EVENT_CLICKED, nullptr);
  w.cardTitle = theme::label(w.card, 6, 4, "", &lv_font_montserrat_10, theme::MUTED);
  w.cardName = theme::label(w.card, 6, land ? 20 : 22, "---", land ? &lv_font_montserrat_14 : &lv_font_montserrat_12,
                            theme::AMBER);
  w.cardInfo = theme::label(w.card, land ? 6 : 80, land ? 42 : 12, "", &lv_font_montserrat_10, theme::TEXT);

  lv_event_cb_t list = [](lv_event_t*) { go(Page::List); };
  lv_event_cb_t menu = [](lv_event_t*) { go(Page::Settings); };
  if (land) {
    theme::button(scr, 234, 194, 39, 42, LV_SYMBOL_LIST, list);
    theme::button(scr, 277, 194, 39, 42, LV_SYMBOL_SETTINGS, menu);
  } else {
    theme::button(scr, W - 88, H - 50, 40, 46, LV_SYMBOL_LIST, list);
    theme::button(scr, W - 44, H - 50, 40, 46, LV_SYMBOL_SETTINGS, menu);
  }

  w.banner = theme::card(scr, cx - 108, cy + 24, 216, 46);
  lv_obj_set_style_border_color(w.banner, theme::color(theme::AMBER), 0);
  lv_obj_set_style_border_width(w.banner, 1, 0);
  lv_obj_remove_flag(w.banner, LV_OBJ_FLAG_CLICKABLE);
  w.bannerTitle = theme::label(w.banner, 10, 7, "", &lv_font_montserrat_12, theme::AMBER);
  w.bannerText = theme::label(w.banner, 10, 25, "", &lv_font_montserrat_10, theme::MUTED);

  refresh();
  lv_screen_load(scr);
  if (old && old != scr) lv_obj_delete(old);
}

}  // namespace ui
