#include "lv_port.h"

#include <Arduino.h>
#include <lvgl.h>

#include "../hal/hal.h"

namespace ui {
namespace {

// One partial buffer, wide enough for the long side of the screen.
constexpr int BUF_PIXELS = 320 * 24;
alignas(4) uint8_t drawBuf[BUF_PIXELS * 2];
lv_display_t* display = nullptr;
bool (*touchFilter)(bool) = nullptr;
void (*flushTap)(const lv_area_t*, const uint8_t*) = nullptr;

uint32_t tick() { return millis(); }

void flush(lv_display_t* disp, const lv_area_t* area, uint8_t* pixels) {
  auto& d = hal::display();
  d.startWrite();
  d.pushImage(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area),
              reinterpret_cast<const lgfx::rgb565_t*>(pixels));
  d.endWrite();
  if (lv_display_flush_is_last(disp)) hal::present();
  if (flushTap) flushTap(area, pixels);
  lv_display_flush_ready(disp);
}

void readTouch(lv_indev_t*, lv_indev_data_t* data) {
  int x = 0, y = 0;
  bool pressed = hal::touchPoint(x, y);
  if (touchFilter) pressed = touchFilter(pressed);
  if (pressed) {
    data->point.x = x;
    data->point.y = y;
    data->state = LV_INDEV_STATE_PRESSED;
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
  }
}

}  // namespace

void begin() {
  lv_init();
  lv_tick_set_cb(tick);
  display = lv_display_create(hal::width(), hal::height());
  lv_display_set_flush_cb(display, flush);
  lv_display_set_buffers(display, drawBuf, nullptr, sizeof(drawBuf), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_indev_t* touch = lv_indev_create();
  lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(touch, readTouch);
}

void loop() {
  hal::update();
  lv_timer_handler();
}

void setTouchFilter(bool (*filter)(bool)) { touchFilter = filter; }

void setFlushTap(void (*tap)(const lv_area_t*, const uint8_t*)) { flushTap = tap; }

void setOrientation(int n) {
  hal::setOrientation(n);
  lv_display_set_resolution(display, hal::width(), hal::height());
}

}  // namespace ui
