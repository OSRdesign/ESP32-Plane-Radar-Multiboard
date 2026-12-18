#ifdef BOARD_JC3248
#include "hal.h"

#include <Arduino_GFX_Library.h>
#include <SD.h>
#include <SPI.h>
#include <Wire.h>

// Guition JC3248W535C: ESP32-S3, 3.5" 320x480 IPS, AXS15231B display on QSPI, AXS15231B capacitive touch
// on I2C. LovyanGFX has no driver for this controller, and the controller only updates reliably with
// whole-frame writes. So the app draws into a 320x480 sprite in PSRAM (through LovyanGFX, like the other
// boards) and present() sends the finished frame to the panel through Arduino_GFX.
// Pins and touch protocol were checked on the board with tools/hwcheck_jc3248.

namespace {
constexpr int PIN_CS = 45, PIN_SCK = 47, PIN_D0 = 21, PIN_D1 = 48, PIN_D2 = 40, PIN_D3 = 39;
constexpr int PIN_BL = 1;
constexpr int PIN_SDA = 4, PIN_SCL = 8;
constexpr int PIN_BAT = 5;          // battery voltage through a divider (GPIO5)
constexpr float BAT_DIVIDER = 1.67f;  // battery V = pin V * this (measured: 4.08 V on a multimeter read 2.44 V on the pin)
constexpr uint8_t TOUCH_ADDR = 0x3B;
constexpr int NATIVE_W = 320, NATIVE_H = 480;  // panel orientation at rotation 0 (portrait)
constexpr int kDefaultRotation = 1;            // landscape 480x320

Arduino_DataBus* bus = nullptr;
Arduino_AXS15231B* panel = nullptr;
lgfx::LGFX_Sprite frame;
int rotation = kDefaultRotation;
int brightness = 100;

// Raw touch position in native panel coordinates. False when nothing touches the glass.
// The controller sometimes answers a read with junk (all 0x01, or 0xFF...) when it is not ready. A real
// reply starts with 0x00. Junk keeps the previous state for a moment instead of counting as a press.
bool readNative(int& nx, int& ny) {
  static int lastX = 0, lastY = 0;
  static bool lastDown = false;
  static uint32_t lastGood = 0;
  static const uint8_t cmd[8] = {0xB5, 0xAB, 0xA5, 0x5A, 0x00, 0x00, 0x00, 0x08};
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(cmd, sizeof(cmd));
  bool ok = Wire.endTransmission() == 0 && Wire.requestFrom(TOUCH_ADDR, (uint8_t)8) == 8;
  uint8_t d[8] = {0xFF};
  if (ok)
    for (auto& b : d) b = Wire.read();
  if (!ok || d[0] != 0x00 || d[1] > 5) {  // no reply or junk
    if (lastDown && millis() - lastGood < 60) {
      nx = lastX;
      ny = lastY;
      return true;
    }
    lastDown = false;
    return false;
  }
  lastGood = millis();
  if (d[1] == 0) {
    lastDown = false;
    return false;
  }
  lastX = nx = ((d[2] & 0x0F) << 8) | d[3];  // first touch point
  lastY = ny = ((d[4] & 0x0F) << 8) | d[5];
  lastDown = nx < NATIVE_W && ny < NATIVE_H;
  return lastDown;
}
}  // namespace

namespace hal {
void begin() {
  pinMode(PIN_BL, OUTPUT);
  ledcAttach(PIN_BL, 5000, 8);
  ledcWrite(PIN_BL, 0);  // stay dark until the first frame is ready

  bus = new Arduino_ESP32QSPI(PIN_CS, PIN_SCK, PIN_D0, PIN_D1, PIN_D2, PIN_D3);
  panel = new Arduino_AXS15231B(bus, GFX_NOT_DEFINED, 0, false, NATIVE_W, NATIVE_H);
  panel->begin();

  frame.setColorDepth(16);
  frame.setPsram(true);
  frame.createSprite(NATIVE_W, NATIVE_H);
  frame.setRotation(rotation);
  frame.fillScreen(0);
  present();

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  setBrightness(100);
}
const char* panelName() { return "AXS15231B"; }
lgfx::LovyanGFX& display() { return frame; }
// The frame is in PSRAM, which the SPI hardware cannot read: for each 2 KB chunk the driver takes a temporary buffer
// from internal DMA memory, and asserts (crash) when there is none. That memory runs short for a moment while a secure
// connection is being set up (online lookups). So the frame is only sent when some is free, otherwise it stays pending
// and update() sends it a little later; the frame buffer keeps the picture meanwhile.
bool framePending = false;
bool pushFrame() {
  if (heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL) < 12 * 1024) return false;
  // LovyanGFX keeps 16-bit pixels big-endian in memory.
  panel->draw16bitBeRGBBitmap(0, 0, reinterpret_cast<uint16_t*>(frame.getBuffer()), NATIVE_W, NATIVE_H);
  return true;
}
void present() {
  if (!panel || !frame.getBuffer()) return;
  framePending = !pushFrame();
}
void update() {
  if (framePending && panel && frame.getBuffer()) framePending = !pushFrame();
}
int width() { return frame.width(); }
int height() { return frame.height(); }
fs::FS* storage() {
  // TF slot on its own SPI bus: CS 10, MOSI 11, SCK 12, MISO 13 (from the board listing; checked on hardware below).
  static bool tried = false, ok = false;
  static SPIClass sdSpi(HSPI);
  if (!tried) {
    tried = true;
    sdSpi.begin(12, 13, 11, 10);  // SCK, MISO, MOSI, CS
    ok = SD.begin(10, sdSpi, 20000000);
  }
  return ok ? &SD : nullptr;
}
int batteryPercent() {
  static uint32_t last = 0;
  static int cached = -1;
  if (last && millis() - last < 5000) return cached;
  last = millis();
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(PIN_BAT);
  const float volts = sum / 16 / 1000.0f * BAT_DIVIDER;
  if (volts < 2.5f) {  // pin floating or pulled down: no battery connected
    cached = -1;
    return cached;
  }
  // Typical single-cell LiPo discharge curve (resting voltage to percent).
  static const float v[] = {3.30f, 3.50f, 3.65f, 3.75f, 3.85f, 3.95f, 4.10f, 4.20f};
  static const int pc[] = {0, 5, 15, 35, 55, 75, 95, 100};
  int pct = 100;
  if (volts <= v[0]) pct = 0;
  else
    for (int i = 1; i < 8; i++)
      if (volts <= v[i]) {
        pct = pc[i - 1] + (int)((volts - v[i - 1]) / (v[i] - v[i - 1]) * (pc[i] - pc[i - 1]));
        break;
      }
  cached = pct;
  return cached;
}
bool touchDown() {
  int nx, ny;
  return readNative(nx, ny);
}
bool touchPoint(int& x, int& y) {
  int nx, ny;
  if (!readNative(nx, ny)) return false;
  switch (rotation & 3) {  // same turns as setRotation() in LovyanGFX / Adafruit_GFX
    case 0: x = nx;                y = ny;                break;
    case 1: x = ny;                y = NATIVE_W - 1 - nx; break;
    case 2: x = NATIVE_W - 1 - nx; y = NATIVE_H - 1 - ny; break;
    default: x = NATIVE_H - 1 - ny; y = nx;               break;
  }
  return true;
}
void setBrightness(int percent) {
  brightness = constrain(percent, 0, 100);
  ledcWrite(PIN_BL, brightness * 255 / 100);
}
int pictureCount() { return 1; }
int defaultPicture() { return 0; }
const char* firmwareTag() { return "PLANERADAR-FW:jc3248"; }
const char* pictureName(int) { return "Standard"; }
void setPicture(int) {}
void setLed(bool, bool, bool) {}
void beep(int, int) {}
bool canCalibrateTouch() { return false; }
bool touchRaw(int&, int&) { return false; }
bool calibrateTouch(const int*, const int*, const int*, const int*, int, int16_t*) { return false; }
void setTouchCalibration(const int16_t*) {}
void getTouchCalibration(int16_t* out) { out[0] = out[1] = out[2] = out[3] = 0; }
void setOrientation(int n) {
  rotation = (kDefaultRotation + (n & 3)) & 3;
  frame.setRotation(rotation);
  frame.fillScreen(0);
}
int defaultRotation() { return kDefaultRotation; }
}  // namespace hal
#endif
