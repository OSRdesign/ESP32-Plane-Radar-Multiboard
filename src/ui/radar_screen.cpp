#include <Arduino.h>
#include <lvgl.h>
#include <math.h>
#include <string.h>

#include "../hal/hal.h"
#include "screens.h"
#include "theme.h"

namespace ui {
namespace {

constexpr int R = 112;
constexpr uint32_t HOLD_MENU_MS = 5000;
constexpr float RANGES[] = {10, 25, 50, 100};
constexpr uint32_t STALE_GREY = 0x41567A;

Snapshot data;
int rangeIndex = 0;
uint32_t pressMs = 0;

struct Widgets {
  lv_obj_t* screen;
  lv_obj_t* planes;
  lv_obj_t* range;
  lv_obj_t* dot;
  lv_obj_t* status;
  lv_obj_t* counts;
  lv_obj_t* overhead;
  lv_obj_t* overheadName;
  lv_obj_t* overheadInfo;
  lv_obj_t* banner;
  lv_obj_t* bannerTitle;
  lv_obj_t* bannerText;
} w;

uint32_t planeColor(const Plane& p) {
  if (data.link != Link::Online) return STALE_GREY;
  if (p.distanceKm <= OVERHEAD_KM) return theme::AMBER;
  if (p.altitudeFt > 30000) return theme::BLUE;
  return theme::ACCENT;
}

void drawPlanes(lv_event_t* e) {
  lv_obj_t* obj = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
  lv_layer_t* layer = lv_event_get_layer(e);
  lv_area_t box;
  lv_obj_get_coords(obj, &box);
  const float cx = box.x1 + R, cy = box.y1 + R, range = RANGES[rangeIndex];

  lv_area_t used[10];  // label boxes, to skip labels that would overlap
  int labels = 0;
  // Nearest planes are first in the list: they get their labels first.
  for (int i = 0; i < data.count; ++i) {
    const Plane& p = data.planes[i];
    if (p.distanceKm > range) break;
    const float b = p.bearingDeg * DEG_TO_RAD, d = p.distanceKm / range * (R - 4);
    const float x = cx + sinf(b) * d, y = cy - cosf(b) * d;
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

    if (labels >= 10) continue;
    lv_point_t size;
    lv_text_get_size(&size, p.label, &lv_font_montserrat_10, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_area_t a;
    a.x1 = static_cast<int32_t>(x) + 8;
    if (a.x1 + size.x > box.x2) a.x1 = static_cast<int32_t>(x) - 8 - size.x;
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
    text.color = theme::color(data.link == Link::Online ? theme::TEXT : STALE_GREY);
    lv_draw_label(layer, &text, &a);
  }
}

const char* rangeText() {
  static char text[8];
  snprintf(text, sizeof(text), "%d km", static_cast<int>(RANGES[rangeIndex]));
  return text;
}

void refresh() {
  if (!w.screen) return;
  lv_label_set_text(lv_obj_get_child(w.range, 0), rangeText());

  const bool online = data.link == Link::Online;
  lv_obj_set_style_bg_color(w.dot, theme::color(online ? theme::ACCENT : theme::RED), 0);
  const char* status = "Offline";
  if (online) status = "Online";
  else if (data.link == Link::Connecting || data.link == Link::Starting) status = "Starting";
  lv_label_set_text(w.status, status);

  const int battery = hal::batteryPercent();
  if (battery >= 0) lv_label_set_text_fmt(w.counts, "%d aircraft\nBattery %d%%", data.total, battery);
  else lv_label_set_text_fmt(w.counts, "%d aircraft", data.total);

  // Nearest aircraft with a callsign within 2 km.
  const Plane* over = nullptr;
  for (int i = 0; i < data.count && data.planes[i].distanceKm <= OVERHEAD_KM; ++i) {
    if (data.planes[i].hasCallsign) {
      over = &data.planes[i];
      break;
    }
  }
  lv_obj_set_style_border_width(w.overhead, over ? 1 : 0, 0);
  lv_label_set_text(w.overheadName, over ? over->label : "---");
  if (!over) lv_label_set_text(w.overheadInfo, "");
  else if (over->altitudeFt > 0) {
    lv_label_set_text_fmt(w.overheadInfo, "%d m\n%d.%d km", static_cast<int>(over->altitudeFt * 0.3048f),
                          static_cast<int>(over->distanceKm), static_cast<int>(over->distanceKm * 10) % 10);
  } else {
    lv_label_set_text_fmt(w.overheadInfo, "%d.%d km", static_cast<int>(over->distanceKm),
                          static_cast<int>(over->distanceKm * 10) % 10);
  }

  const char* title = nullptr;
  char text[64] = "";
  switch (data.link) {
    case Link::Connecting:
      title = "Connecting to Wi-Fi...";
      if (data.attempt > 1) snprintf(text, sizeof(text), "Attempt %d", data.attempt);
      break;
    case Link::WifiLost:
      title = "Wi-Fi lost, reconnecting";
      snprintf(text, sizeof(text), "Attempt %d", data.attempt);
      break;
    case Link::NoAnswer:
      title = "Receiver not answering";
      if (data.httpStatus > 0) snprintf(text, sizeof(text), "HTTP error %d", data.httpStatus);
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

void openMenu(void*) { showMenu(); }

// Tap anywhere: next range. Hold 5 s and release: menu.
void onScreenTouch(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
    pressMs = millis();
  } else if (millis() - pressMs >= HOLD_MENU_MS) {
    lv_async_call(openMenu, nullptr);
  } else {
    cycleRange();
  }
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

  // Range, status, overhead aircraft and menu: right column, or above and below in portrait.
  const int bx = land ? 236 : W - 76;
  w.range = theme::button(scr, bx, land ? 6 : 4, land ? 78 : 70, 30, rangeText(), [](lv_event_t*) { cycleRange(); });
  lv_obj_set_style_text_color(w.range, theme::color(theme::AMBER), 0);
  lv_obj_set_style_text_font(w.range, &lv_font_montserrat_14, 0);

  const int sx = land ? 238 : 10, sy = land ? 46 : 6;
  w.dot = theme::card(scr, sx, sy + 3, 8, 8);
  lv_obj_set_style_radius(w.dot, LV_RADIUS_CIRCLE, 0);
  w.status = theme::label(scr, sx + 12, sy, "", &lv_font_montserrat_12, theme::TEXT);
  w.counts = theme::label(scr, sx, sy + 17, "", &lv_font_montserrat_12, theme::MUTED);

  w.overhead = land ? theme::card(scr, 234, 90, 82, 96) : theme::card(scr, 8, H - 50, W - 66, 46);
  lv_obj_set_style_border_color(w.overhead, theme::color(theme::AMBER), 0);
  lv_obj_remove_flag(w.overhead, LV_OBJ_FLAG_CLICKABLE);
  theme::label(w.overhead, 6, 4, "Over head", &lv_font_montserrat_10, theme::MUTED);
  w.overheadName = theme::label(w.overhead, 6, land ? 20 : 22, "---", &lv_font_montserrat_14, theme::AMBER);
  w.overheadInfo = theme::label(w.overhead, land ? 6 : 96, land ? 44 : 10, "", &lv_font_montserrat_12, theme::TEXT);

  lv_event_cb_t menu = [](lv_event_t*) { lv_async_call(openMenu, nullptr); };
  if (land) theme::button(scr, 236, 196, 78, 38, LV_SYMBOL_LIST " Menu", menu);
  else theme::button(scr, W - 50, H - 50, 42, 46, LV_SYMBOL_LIST, menu);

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

void updateRadar(const Snapshot& snapshot) {
  data = snapshot;
  refresh();
}

}  // namespace ui
