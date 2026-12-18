// Screenshot firmware: draws the real screens with made-up aircraft and sends the pixels
// over serial. No Wi-Fi, no saved location, so the pictures can be published.
// Use with tools/screenshot.py.
#include <Arduino.h>
#include <lvgl.h>
#include <math.h>

#include "hal/hal.h"
#include "i18n/i18n.h"
#include "ui/format.h"
#include "ui/lv_port.h"
#include "ui/screens.h"
#include "ui/theme.h"

namespace {

struct Demo {
  const char* label;
  const char* hex;
  float km, bearing, track, knots;
  int feet;
  const char* type;
  const char* reg;
};
const Demo DEMO[] = {{"KLM1023", "4840d6", 3.4f, 300, 115, 251, 6200, "B738", "PH-DEMO"},
                     {"AFR1234", "39c4a1", 5.8f, 48, 250, 431, 34000, "A320", "F-DEMO"},
                     {"EZY48K", "4400ab", 7.1f, 215, 300, 390, 17800, "A319", "G-DEMO"},
                     {"DLH9F", "3c65a1", 8.6f, 160, 20, 455, 39000, "A20N", "D-DEMO"},
                     {"RYR81QD", "4ca9b2", 9.3f, 265, 80, 402, 21000, "B738", "EI-DEMO"}};

void fill() {
  Snapshot& s = ui::data();
  s.link = Link::Online;
  s.total = 14;
  s.count = sizeof(DEMO) / sizeof(DEMO[0]);
  s.dataMs = millis() | 1;
  for (int i = 0; i < s.count; ++i) {
    const Demo& d = DEMO[i];
    Plane& p = s.planes[i];
    p = Plane{};
    strlcpy(p.label, d.label, sizeof(p.label));
    strlcpy(p.hex, d.hex, sizeof(p.hex));
    strlcpy(p.type, d.type, sizeof(p.type));
    strlcpy(p.reg, d.reg, sizeof(p.reg));
    strlcpy(p.squawk, "1000", sizeof(p.squawk));
    p.hasCallsign = true;
    p.distanceKm = d.km;
    p.bearingDeg = d.bearing;
    p.trackDeg = d.track;
    p.speedKt = d.knots;
    p.altitudeFt = d.feet;
    p.climbFpm = d.feet < 10000 ? -900 : 0;
    p.seenPosSec = 1;
    const float b = d.bearing * DEG_TO_RAD, t = d.track * DEG_TO_RAD;
    for (int k = 0; k < TRAIL_POINTS; ++k) {
      const float back = 0.28f * (k + 1);
      p.trail[k] = {static_cast<int16_t>((sinf(b) * d.km - sinf(t) * back) * 100),
                    static_cast<int16_t>((cosf(b) * d.km - cosf(t) * back) * 100)};
    }
    p.trailCount = TRAIL_POINTS;
  }
}

void send(const lv_area_t* area, const uint8_t* pixels) {
  const int w = lv_area_get_width(area), h = lv_area_get_height(area);
  Serial.printf("AREA %d %d %d %d\n", static_cast<int>(area->x1), static_cast<int>(area->y1), w, h);
  Serial.write(pixels, static_cast<size_t>(w) * h * 2);
}

void capture() {
  lv_obj_invalidate(lv_screen_active());
  Serial.printf("BEGIN %d %d\n", hal::width(), hal::height());
  ui::setFlushTap(send);
  lv_refr_now(nullptr);
  ui::setFlushTap(nullptr);
  Serial.println("END");
}

void settle() {
  for (int i = 0; i < 30; ++i) {
    ui::loop();
    delay(5);
  }
}

// One command per line: r radar, l list, s settings, d details, o<0-3> orientation,
// t<0-2> theme, a about, g<n> language (0 English, 1 French), L language page, c capture. Each answers OK.
void run(const String& command) {
  const char what = command[0];
  const int value = command.length() > 1 ? command.substring(1).toInt() : 0;
  if (what == 'c') {
    capture();
  } else if (what == 'r') {
    ui::showRadar();
  } else if (what == 'l') {
    ui::go(ui::Page::List);
  } else if (what == 's') {
    ui::go(ui::Page::Settings);
  } else if (what == 'd') {
    ui::showDetails(DEMO[1].hex, ui::Page::Radar);
  } else if (what == 'o') {
    ui::setOrientation(value);
    ui::showRadar();
  } else if (what == 'a') {
    ui::go(ui::Page::About);
  } else if (what == 'L') {
    ui::go(ui::Page::Language);
  } else if (what == 'g') {
    i18n::set(value);
    ui::showRadar();
  } else if (what == 't') {
    theme::use(static_cast<theme::Id>(value));
    ui::showRadar();
  }
  settle();
  Serial.println("OK");
}

}  // namespace

void setup() {
  Serial.begin(921600);
  hal::begin();
  theme::use(theme::Id::Modern);
  ui::begin();
  ui::setOrientation(0);
  fill();
  ui::showRadar();
  Serial.println("READY");
}

void loop() {
  ui::loop();
  if (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim();
    if (!command.isEmpty()) run(command);
  }
  delay(5);
}
