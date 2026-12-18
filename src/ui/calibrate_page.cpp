#include <Arduino.h>
#include <string.h>

#include "../config.h"
#include "../hal/hal.h"
#include "screens.h"
#include "../i18n/i18n.h"
#include "theme.h"

namespace ui {
namespace {

constexpr int MARGIN = 20;
constexpr uint32_t CONFIRM_MS = 15000;
constexpr uint32_t GIVE_UP_MS = 30000;

int screenX[4], screenY[4], rawX[4], rawY[4];
int step = 0;
long sumX = 0, sumY = 0;
int samples = 0;
bool armed = false;  // the finger has been lifted since the page opened
int16_t previous[4];
uint32_t phaseStarted = 0;
lv_obj_t* cross = nullptr;
lv_obj_t* note = nullptr;

void placeCross() { lv_obj_set_pos(cross, screenX[step] - 12, screenY[step] - 12); }

void revert() {
  hal::setTouchCalibration(previous);
  go(Page::Settings);
}

// The new calibration is on trial: without a tap on Save it is dropped, so a bad one
// cannot lock the user out.
void showTest() {
  lv_obj_t* scr = newScreen();
  const int W = hal::width(), H = hal::height();
  paragraph(scr, 40, TR("Check the new calibration"), theme::font(14), theme::TEXT);
  note = paragraph(scr, 66, "", theme::font(12), theme::MUTED);
  primary(theme::button(scr, W / 2 - 80, H / 2 - 20, 160, 44, TR("Save"), [](lv_event_t*) {
    int16_t now[4];
    hal::getTouchCalibration(now);
    config::saveCalibration(now);
    go(Page::Settings);
  }));
  theme::button(scr, W / 2 - 80, H / 2 + 34, 160, 40, TR("Cancel"), [](lv_event_t*) { revert(); });
  phaseStarted = millis();
  showScreen(scr);
  every(scr, 250, [](lv_timer_t* timer) {
    const uint32_t elapsed = millis() - phaseStarted;
    if (elapsed >= CONFIRM_MS) {
      lv_timer_pause(timer);
      revert();
      return;
    }
    lv_label_set_text_fmt(note, TR("Undone in %u s"), static_cast<unsigned>((CONFIRM_MS - elapsed) / 1000 + 1));
  });
}

// Collects raw readings while the finger is down and moves on when it lifts.
void sample(lv_timer_t* timer) {
  int x = 0, y = 0;
  if (hal::touchRaw(x, y)) {
    if (!armed) return;
    sumX += x;
    sumY += y;
    ++samples;
    return;
  }
  armed = true;
  const bool enough = samples >= 3;
  if (enough) {
    rawX[step] = sumX / samples;
    rawY[step] = sumY / samples;
  }
  samples = 0;
  sumX = sumY = 0;
  if (!enough) {
    if (millis() - phaseStarted > GIVE_UP_MS) {  // nothing usable from this panel
      lv_timer_pause(timer);
      revert();
    }
    return;
  }
  phaseStarted = millis();
  if (++step < 4) {
    placeCross();
    return;
  }
  lv_timer_pause(timer);
  int16_t result[4];
  if (hal::calibrateTouch(screenX, screenY, rawX, rawY, 4, result)) showTest();
  else go(Page::Calibrate);  // readings did not fit: start again
}

}  // namespace

void showCalibrate() {
  const int W = hal::width(), H = hal::height();
  const int xs[4] = {MARGIN, W - 1 - MARGIN, W - 1 - MARGIN, MARGIN};
  const int ys[4] = {MARGIN, MARGIN, H - 1 - MARGIN, H - 1 - MARGIN};
  memcpy(screenX, xs, sizeof(xs));
  memcpy(screenY, ys, sizeof(ys));
  step = samples = 0;
  sumX = sumY = 0;
  armed = false;
  phaseStarted = millis();
  hal::getTouchCalibration(previous);

  lv_obj_t* scr = newScreen();
  paragraph(scr, H / 2 - 16, TR("Press and release\neach cross"), theme::font(14), theme::TEXT);
  cross = theme::card(scr, 0, 0, 25, 25);
  lv_obj_set_style_bg_opa(cross, LV_OPA_TRANSP, 0);
  for (bool horizontal : {true, false}) {
    lv_obj_t* bar = theme::card(cross, horizontal ? 0 : 12, horizontal ? 12 : 0, horizontal ? 25 : 1,
                                horizontal ? 1 : 25);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_bg_color(bar, theme::color(theme::ACCENT), 0);
  }
  placeCross();
  showScreen(scr);
  every(scr, 20, sample);
}

}  // namespace ui
