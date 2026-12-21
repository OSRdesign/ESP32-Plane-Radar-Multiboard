#include <Arduino.h>
#include <lvgl.h>
#include <math.h>
#include <string.h>

#include "../core/airlines.h"
#include "../core/glide.h"
#include "../hal/hal.h"
#include "../net/lookup.h"
#include "format.h"
#include "screens.h"
#include "../i18n/i18n.h"
#include "theme.h"

namespace ui {
namespace {

int R = 112;  // scope radius in pixels; build() sizes it to the screen (112 on 320x240)
constexpr uint32_t HOLD_MENU_MS = 5000;
// In the chosen distance unit; all stay within MAX_RANGE_KM.
constexpr int RANGES[3][4] = {{10, 25, 50, 100}, {5, 10, 25, 50}, {5, 15, 30, 60}};
constexpr int TAP_RADIUS = 18;  // how close a tap must be to pick an aircraft
constexpr float EDGE_FACTOR = 1.6f;  // planes this far past the range get an arrow on the rim
constexpr int TREND_FPM = 300;       // faster than this is shown as climbing or descending
#ifdef BOARD_JC3248
constexpr uint32_t GLIDE_MS = 100;  // how often the planes move
#else
constexpr uint32_t GLIDE_MS = 0;  // no gliding: the redraws made touch sluggish on the CYD and the Core2
#endif

Snapshot store;
// Where each plane of store.planes is drawn: its estimated position now.
struct Drawn {
  char hex[8];
  glide::Point at, error;  // error: how far the last drawing was from the new data, eased away
};
Drawn drawn[MAX_PLANES];
int drawnCount = 0;
uint32_t drawnData = 0;  // dataMs the errors belong to
uint32_t drawnMs = 0;    // last update
long drawnPixels = 0;    // changes when a plane moved by a pixel
char selected[8] = "";
int infoTop = 0, infoLine = 0;  // where the card's text lines start, and their height
int infoBottom = 0;             // the card's height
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
  lv_obj_t* cardModel;  // airline, and on large screens maker and model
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

// Moves the planes to where they are now. Without a connection they stay where they were.
void updateGlide() {
  static Drawn before[MAX_PLANES];
  const uint32_t now = millis();
  const bool online = store.link == Link::Online;
  const bool newData = store.dataMs != drawnData;
  // After a while on another page the old places say nothing: no easing from them.
  const bool recent = now - drawnMs < 2000;
  memcpy(before, drawn, sizeof(drawn));
  const int beforeCount = drawnCount;
  const float age = (now - store.dataMs) / 1000.0f;
  for (int i = 0; i < store.count; ++i) {
    const Plane& p = store.planes[i];
    const Drawn* was = nullptr;
    for (int k = 0; k < beforeCount && !was; ++k) {
      if (strcmp(before[k].hex, p.hex) == 0) was = &before[k];
    }
    Drawn& d = drawn[i];
    strlcpy(d.hex, p.hex, sizeof(d.hex));
    if (!online && was) {
      d.at = was->at;
      d.error = {0, 0};
      continue;
    }
    const float b = p.bearingDeg * DEG_TO_RAD;
    const glide::Point fix = {sinf(b) * p.distanceKm, cosf(b) * p.distanceKm};
    const glide::Point to = glide::estimate(fix, p.speedKt, p.trackDeg, online ? p.seenPosSec + age : p.seenPosSec);
    if (!newData && was) d.error = was->error;
    else if (GLIDE_MS && was && recent) d.error = {was->at.east - to.east, was->at.north - to.north};
    else d.error = {0, 0};
    const glide::Point left = glide::ease(d.error, age);
    d.at = {to.east + left.east, to.north + left.north};
  }
  drawnCount = store.count;
  drawnData = store.dataMs;
  drawnMs = now;
}

// Plane i on the scope; false when it is outside the range.
bool planePoint(float cx, float cy, int i, ScreenPoint& out) {
  return toScope(cx, cy, drawn[i].at.east, drawn[i].at.north, out);
}

// Place of the rim arrow for plane i when it is just outside the range.
bool edgePoint(float cx, float cy, int i, ScreenPoint& out) {
  const float east = drawn[i].at.east, north = drawn[i].at.north, km = hypotf(east, north);
  if (km <= rangeKm() || km > rangeKm() * EDGE_FACTOR) return false;
  out = {cx + east / km * (R - 6), cy - north / km * (R - 6)};
  return true;
}

// Redraws the scope only when a plane has moved by a pixel.
void onGlide(lv_timer_t*) {
  updateGlide();
  const float scale = (R - 4) / rangeKm();
  long pixels = 0;
  for (int i = 0; i < drawnCount; ++i) {
    pixels = pixels * 31 + lroundf(drawn[i].at.east * scale);
    pixels = pixels * 31 + lroundf(drawn[i].at.north * scale);
  }
  if (pixels != drawnPixels) lv_obj_invalidate(w.planes);
  drawnPixels = pixels;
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
    if (!planePoint(cx, cy, i, from)) continue;
    for (int k = 0; k < p.trailCount; ++k) {
      if (!toScope(cx, cy, p.trail[k].east * 0.01f, p.trail[k].north * 0.01f, to)) break;
      drawLine(layer, from, to, planeColor(p), static_cast<lv_opa_t>(170 - k * 18));
      from = to;
    }
  }

  // Arrows on the rim, pointing out towards planes just past the range.
  for (int i = 0; i < store.count; ++i) {
    const Plane& p = store.planes[i];
    ScreenPoint at;
    if (!edgePoint(cx, cy, i, at)) continue;
    const float b = atan2f(drawn[i].at.east, drawn[i].at.north), s = sinf(b), c = cosf(b);
    lv_draw_triangle_dsc_t tri;
    lv_draw_triangle_dsc_init(&tri);
    tri.color = theme::color(planeColor(p));
    const float shape[3][2] = {{0, -6}, {-5, 3}, {5, 3}};
    for (int k = 0; k < 3; ++k) {
      tri.p[k].x = static_cast<lv_value_precise_t>(lroundf(at.x + shape[k][0] * c - shape[k][1] * s));
      tri.p[k].y = static_cast<lv_value_precise_t>(lroundf(at.y + shape[k][0] * s + shape[k][1] * c));
    }
    lv_draw_triangle(layer, &tri);
    if (strcmp(p.hex, selected) == 0) drawRing(layer, at, 10, theme::AMBER);
  }

  lv_area_t used[10];  // label boxes, to skip labels that would overlap
  int labels = 0;
  // Nearest planes are first in the list: they get their labels first.
  for (int i = 0; i < store.count; ++i) {
    const Plane& p = store.planes[i];
    ScreenPoint at;
    if (!planePoint(cx, cy, i, at)) continue;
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
    // Callsign with the altitude under it; the callsign alone where two lines would cover another label.
    char two[40] = "";
    if (altitudeLabels && p.altitudeFt > 0) {
      char altitude[16];
      formatAltitude(altitude, sizeof(altitude), p.altitudeFt);
      const char* trend = p.climbFpm > TREND_FPM ? " " LV_SYMBOL_UP : p.climbFpm < -TREND_FPM ? " " LV_SYMBOL_DOWN : "";
      snprintf(two, sizeof(two), "%s\n%s%s", p.label, altitude, trend);
    }
    const char* shownText = nullptr;
    lv_area_t a;
    for (const char* candidate : {static_cast<const char*>(two), p.label}) {
      if (!candidate[0]) continue;
      lv_point_t size;
      lv_text_get_size(&size, candidate, theme::font(10), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
      a.x1 = static_cast<int32_t>(x) + 9;
      if (a.x1 + size.x > box.x2) a.x1 = static_cast<int32_t>(x) - 9 - size.x;
      // The callsign stays level with the aircraft; a second line hangs below it.
      a.y1 = static_cast<int32_t>(y) - theme::lineHeight(theme::font(10)) / 2;
      a.x2 = a.x1 + size.x;
      a.y2 = a.y1 + size.y;
      bool clash = false;
      for (int k = 0; k < labels; ++k) {
        clash |= a.x1 <= used[k].x2 && a.x2 >= used[k].x1 && a.y1 <= used[k].y2 && a.y2 >= used[k].y1;
      }
      if (!clash) {
        shownText = candidate;
        break;
      }
    }
    if (!shownText) continue;
    used[labels++] = a;
    lv_draw_label_dsc_t text;
    lv_draw_label_dsc_init(&text);
    text.text = shownText;
    text.text_local = 1;
    text.font = theme::font(10);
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
  lv_label_set_text(w.cardTitle, p ? (String(TR("Selected")) + "  " LV_SYMBOL_RIGHT).c_str() : TR("Over head"));
  lv_label_set_text(w.cardName, shown ? shown->label : "---");
  lv_obj_set_style_border_width(w.card, shown ? 1 : 0, 0);
  if (!shown) {
    lv_label_set_text(w.cardInfo, "");
    lv_label_set_text(w.cardModel, "");
    return;
  }
  char distance[16], altitude[16], text[96];
  int lines = 2;
  formatDistance(distance, sizeof(distance), shown->distanceKm);
  formatAltitude(altitude, sizeof(altitude), shown->altitudeFt);
  if (land && p) {
    char speed[16];
    formatSpeed(speed, sizeof(speed), shown->speedKt);
    snprintf(text, sizeof(text), "%s\n%s\n%s %s", altitude, speed, distance, compassPoint(shown->bearingDeg));
    lines = 3;
  } else {
    snprintf(text, sizeof(text), "%s\n%s", altitude, distance);
  }
  // Route and aircraft model from the online lookup, where the card has room for them.
  lv_label_set_text(w.cardModel, "");
  char extra[96] = "";
  // The airline needs no network. The small portrait card has no line to spare.
  const char* airline = shown->hasCallsign && (land || theme::roomy()) ? airlines::name(shown->label) : nullptr;
  if (airline) strlcpy(extra, airline, sizeof(extra));
  if (theme::roomy()) {
    lookup::Brief b;
    if (!lookup::brief(shown->hex, b)) {  // not prefetched yet: ask for it now
      lookup::request(shown->hex, shown->hasCallsign ? shown->label : "", shown->reg, utcNow());
      b.route = lookup::Part::Idle;
    }
    if (b.route == lookup::Part::Found) {
      const size_t n = strlen(text);
      snprintf(text + n, sizeof(text) - n, "\n%s " LV_SYMBOL_RIGHT " %s", b.originCode, b.destCode);
      ++lines;
    }
    if (b.route != lookup::Part::Idle && b.model[0]) {
      const size_t n = strlen(extra);
      snprintf(extra + n, sizeof(extra) - n, "%s%s%s%s", n ? "\n" : "", b.manufacturer, b.manufacturer[0] ? " " : "",
               b.model);
    }
  }
  // Only as many whole lines as the card has left.
  const int y = infoTop + lines * infoLine + 2;
  const int room = (infoBottom - y) / infoLine;
  if (extra[0] && room > 0) {
    lv_obj_set_y(w.cardModel, y);
    lv_obj_set_height(w.cardModel, (room < 3 ? room : 3) * infoLine);
    lv_label_set_text(w.cardModel, extra);
  }
  lv_label_set_text(w.cardInfo, text);
}

void refresh() {
  if (!w.screen) return;
  lv_label_set_text(lv_obj_get_child(w.range, 0), rangeText());

  const bool online = store.link == Link::Online;
  lv_obj_set_style_bg_color(w.dot, theme::color(online ? theme::ACCENT : theme::RED), 0);
  const char* status = TR("Offline");
  if (online) status = TR("Online");
  else if (store.link == Link::Connecting || store.link == Link::Starting) status = TR("Starting");
  lv_label_set_text(w.status, status);

  const int battery = hal::batteryPercent();
  // Portrait has no room below: the battery shares the line there.
  if (battery >= 0 && hal::width() > hal::height())
    lv_label_set_text_fmt(w.counts, TR("%d aircraft\nBattery %d%%"), store.total, battery);
  else if (battery >= 0) {
    char planes[40];
    snprintf(planes, sizeof(planes), TR("%d aircraft"), store.total);
    lv_label_set_text_fmt(w.counts, "%s  " LV_SYMBOL_BATTERY_FULL " %d%%", planes, battery);
  }
  else lv_label_set_text_fmt(w.counts, TR("%d aircraft"), store.total);

  refreshCard();
  updateGlide();

  const char* title = nullptr;
  char text[64] = "";
  switch (store.link) {
    case Link::Connecting:
      title = TR("Connecting to Wi-Fi...");
      if (store.attempt > 1) snprintf(text, sizeof(text), TR("Attempt %d"), store.attempt);
      break;
    case Link::WifiLost:
      title = TR("Wi-Fi lost, reconnecting");
      snprintf(text, sizeof(text), TR("Attempt %d"), store.attempt);
      break;
    case Link::NoAnswer:
      title = TR("Receiver not answering");
      if (store.httpStatus > 0) snprintf(text, sizeof(text), TR("HTTP error %d"), store.httpStatus);
      else snprintf(text, sizeof(text), TR("Check the receiver address"));
      break;
    case Link::BadData:
      title = TR("Unreadable data");
      snprintf(text, sizeof(text), TR("Is it a tar1090 receiver?"));
      break;
    case Link::NoMemory:
      title = TR("Out of memory");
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
    if (!planePoint(cx, cy, i, at) && !edgePoint(cx, cy, i, at)) continue;
    const float dx = at.x - tap.x, dy = at.y - tap.y, sq = dx * dx + dy * dy;
    if (sq <= bestSq) {
      bestSq = sq;
      best = &store.planes[i];
    }
  }
  return best;
}

// Tap an aircraft: select it. Tap elsewhere: drop the selection. The range changes only from the range pill.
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

// Looks up route and aircraft of every plane in sight in the background, nearest first.
void prefetchNearby() {
  if (store.link != Link::Online) return;
  lookup::Target t[MAX_PLANES];
  int n = 0;
  for (int i = 0; i < store.count && n < MAX_PLANES; ++i, ++n) {
    const Plane& p = store.planes[i];
    strlcpy(t[n].hex, p.hex, sizeof(t[n].hex));
    strlcpy(t[n].callsign, p.hasCallsign ? p.label : "", sizeof(t[n].callsign));
    strlcpy(t[n].reg, p.reg, sizeof(t[n].reg));
  }
  lookup::prefetch(t, n, utcNow());
}

void dataChanged() {
  setEpoch(store.epoch);
  prefetchNearby();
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
  // Designed on 320x240 / 240x320. The scope grows with the screen and the landscape side column takes
  // the rest, which gives the original numbers on those sizes (R 112, centre x 118, column x 234 / 82 wide).
  R = ((land ? H : W) - 16) / 2;
  const int cx = land ? R + 6 : W / 2, cy = land ? H / 2 : 152 + (H - 320) / 2;
  const int colX = cx + R + 4, colW = W - colX - 4;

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
  // Font sizes and the offsets that depend on them come from theme::font(); on 320x240 they are the old ones.
  const lv_font_t* small = theme::font(10);
  const lv_font_t* medium = theme::font(12);
  const lv_font_t* large = theme::font(14);
  const int smallH = theme::lineHeight(small), mediumH = theme::lineHeight(medium);
  theme::label(scr, cx + 3, cy - R + 3, "N", small, theme::MUTED);
  theme::label(scr, cx + 3, cy + R - (smallH + 3), "S", small, theme::MUTED);
  theme::label(scr, cx + R - smallH, cy - (smallH + 2), "E", small, theme::MUTED);
  theme::label(scr, cx - R + 4, cy - (smallH + 2), "W", small, theme::MUTED);
  lv_obj_t* centre = theme::card(scr, cx - 3, cy - 3, 6, 6);
  lv_obj_set_style_bg_color(centre, theme::color(theme::TEXT), 0);
  lv_obj_set_style_radius(centre, LV_RADIUS_CIRCLE, 0);
  lv_obj_remove_flag(centre, LV_OBJ_FLAG_CLICKABLE);

  w.planes = clear(scr, cx - R, cy - R, R * 2 + 1, R * 2 + 1);
  lv_obj_add_event_cb(w.planes, drawPlanes, LV_EVENT_DRAW_MAIN, nullptr);

  // Range, status, aircraft card and buttons: right column, or above and below in portrait.
  const int bx = land ? colX + 2 : W - 76;
  w.range = theme::button(scr, bx, land ? 6 : 4, land ? colW - 4 : 70, 30, rangeText(), [](lv_event_t*) { cycleRange(); });
  lv_obj_set_style_text_color(w.range, theme::color(theme::AMBER), 0);
  lv_obj_set_style_text_font(w.range, large, 0);

  const int sx = land ? colX + 4 : 10, sy = land ? 46 : 6;
  w.dot = theme::card(scr, sx, sy + (mediumH - 8) / 2, 8, 8);
  lv_obj_set_style_radius(w.dot, LV_RADIUS_CIRCLE, 0);
  w.status = theme::label(scr, sx + 12, sy, "", medium, theme::TEXT);
  w.counts = theme::label(scr, sx, sy + mediumH + 2, "", medium, theme::MUTED);

  // Landscape card fills the column; the portrait one is 46 px high, or taller when the text needs it.
  const int nameFontH = theme::lineHeight(land ? large : medium);
  const int cardNameY = land ? 4 + smallH + 5 : 4 + smallH + 7;
  // Landscape: below the status and the two-line count (y 96 on 320x240), down to just above the buttons.
  const int statusEnd = sy + 3 * mediumH + 5;
  const int cardY = statusEnd > 96 ? statusEnd : 96;
  int portraitH = cardNameY + nameFontH + 4 > 46 ? cardNameY + nameFontH + 4 : 46;
  if (theme::roomy() && 12 + 4 * smallH + 8 > portraitH) portraitH = 12 + 4 * smallH + 8;  // room for route and model
  const int cardH = land ? H - 52 - cardY : portraitH;
  w.card = land ? theme::card(scr, colX, cardY, colW, cardH) : theme::card(scr, 4, H - 4 - cardH, W - 96, cardH);
  lv_obj_set_style_border_color(w.card, theme::color(theme::AMBER), 0);
  lv_obj_set_style_bg_color(w.card, theme::color(theme::LINE), LV_STATE_PRESSED);
  lv_obj_add_event_cb(w.card, onCard, LV_EVENT_CLICKED, nullptr);
  w.cardTitle = theme::label(w.card, 6, 4, "", small, theme::MUTED);
  w.cardName = theme::label(w.card, 6, cardNameY, "---", land ? large : medium, theme::AMBER);
  w.cardInfo = theme::label(w.card, land ? 6 : 80 * smallH / 11, land ? cardNameY + nameFontH + 6 : 12, "", small,
                            theme::TEXT);

  infoTop = land ? cardNameY + nameFontH + 6 : 12;
  infoLine = smallH;
  infoBottom = cardH;
  w.cardModel = theme::label(w.card, 6, infoTop, "", small, theme::MUTED);
  lv_obj_set_width(w.cardModel, (land ? colW : W - 96) - 12);
  lv_label_set_long_mode(w.cardModel, LV_LABEL_LONG_DOT);

  lv_event_cb_t list = [](lv_event_t*) { go(Page::List); };
  lv_event_cb_t menu = [](lv_event_t*) { go(Page::Settings); };
  if (land) {
    const int bw = (colW - 4) / 2;
    theme::button(scr, colX, H - 46, bw, 42, LV_SYMBOL_LIST, list);
    theme::button(scr, colX + bw + 4, H - 46, bw, 42, LV_SYMBOL_SETTINGS, menu);
  } else {
    theme::button(scr, W - 88, H - 50, 40, 46, LV_SYMBOL_LIST, list);
    theme::button(scr, W - 44, H - 50, 40, 46, LV_SYMBOL_SETTINGS, menu);
  }

  const int bannerTextY = 7 + mediumH + 3;
  const int bannerW = 216 * smallH / 11 < W - 8 ? 216 * smallH / 11 : W - 8;
  w.banner = theme::card(scr, cx - bannerW / 2, cy + 24, bannerW, bannerTextY + smallH + 10);
  lv_obj_set_style_border_color(w.banner, theme::color(theme::AMBER), 0);
  lv_obj_set_style_border_width(w.banner, 1, 0);
  lv_obj_remove_flag(w.banner, LV_OBJ_FLAG_CLICKABLE);
  w.bannerTitle = theme::label(w.banner, 10, 7, "", medium, theme::AMBER);
  w.bannerText = theme::label(w.banner, 10, bannerTextY, "", small, theme::MUTED);

  refresh();
  if (GLIDE_MS) every(scr, GLIDE_MS, onGlide);
  lv_screen_load(scr);
  if (old && old != scr) lv_obj_delete(old);
}

}  // namespace ui
