#ifdef BOARD_CORE2
#include "hal.h"

namespace hal {
namespace {
constexpr int kDefaultRotation = 1;
}
void begin() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(kDefaultRotation);  // landscape 320x240
}
void update() { M5.update(); }
const char* panelName() { return "ILI9342C"; }
void setBrightness(int percent) { M5.Display.setBrightness(constrain(percent, 0, 100) * 255 / 100); }
int pictureCount() { return 1; }
int defaultPicture() { return 0; }
const char* firmwareTag() { return "PLANERADAR-FW:core2"; }
const char* pictureName(int) { return "Standard"; }
void setPicture(int) {}
void setLed(bool, bool, bool) {}
void beep(int frequency, int ms) { M5.Speaker.tone(frequency, ms); }
bool canCalibrateTouch() { return false; }
bool touchRaw(int&, int&) { return false; }
bool calibrateTouch(const int*, const int*, const int*, const int*, int, int16_t*) { return false; }
void setTouchCalibration(const int16_t*) {}
void getTouchCalibration(int16_t* out) { out[0] = out[1] = out[2] = out[3] = 0; }
lgfx::LovyanGFX& display() { return M5.Display; }
void present() {}
int width() { return M5.Display.width(); }
int height() { return M5.Display.height(); }
fs::FS* storage() { return nullptr; }
int batteryPercent() {
  int32_t p = M5.Power.getBatteryLevel();
  if (p < 0) return 0;
  return p > 100 ? 100 : (int)p;
}
bool touchDown() { return M5.Touch.getCount() > 0; }
bool touchPoint(int& x, int& y) {
  if (M5.Touch.getCount() == 0) return false;
  auto t = M5.Touch.getDetail(0);  // coordinates already follow the display rotation
  x = t.x;
  y = t.y;
  return true;
}
void setOrientation(int n) { M5.Display.setRotation((kDefaultRotation + (n & 3)) & 3); }
int defaultRotation() { return kDefaultRotation; }
}  // namespace hal
#endif
