#ifdef BOARD_CYD
#include "hal.h"

#include <SD.h>
#include <SPI.h>

// ESP32-2432S028 ("CYD"). Display on HSPI (SPI2_HOST), touch on software SPI (leaves VSPI to the SD slot).
// Two hardware versions share the pins; the panel is detected from its ID at boot:
//   one USB port    ILI9341
//   two USB ports   ST7789
// Build flags: -DCYD_FORCE_ILI9341 / -DCYD_FORCE_ST7789 skip detection, -DCYD_INVERT inverts colours,
// -DCYD_ROTATION=n overrides the landscape rotation (0-3 normal, 4-7 mirrored).

namespace {
#ifdef CYD_INVERT
constexpr bool kInvert = true;
#else
constexpr bool kInvert = false;
#endif

constexpr int PIN_SCLK = 14, PIN_MOSI = 13, PIN_MISO = 12, PIN_CS = 15, PIN_DC = 2;
constexpr int PIN_LED_R = 4, PIN_LED_G = 16, PIN_LED_B = 17;  // active low
constexpr int PIN_SPEAKER = 26;
constexpr uint32_t ID_ST7789 = 0x858552;  // also matched on the low bytes 0x81B3 (two-USB boards)

// Raw XPT2046 readings at screen x = 20 / 299 and y = 20 / 219 in rotation 1. Raw axes are swapped.
struct TouchCal {
  int16_t rawYatX20, rawYatX299, rawXatY20, rawXatY219;
};
constexpr TouchCal kCalIli = {3486, 382, 3521, 574};
constexpr TouchCal kCalSt = {3667, 598, 3489, 530};
constexpr int CAL_X0 = 20, CAL_X1 = 299, CAL_Y0 = 20, CAL_Y1 = 219;
constexpr int LAND_W = 320, LAND_H = 240;

// Ask the screen chip for its ID (command 0x04) by hand, before the driver takes the pins.
uint32_t readPanelId() {
  for (int pin : {PIN_SCLK, PIN_MOSI, PIN_CS, PIN_DC}) pinMode(pin, OUTPUT);
  pinMode(PIN_MISO, INPUT);
  digitalWrite(PIN_SCLK, LOW);
  digitalWrite(PIN_CS, LOW);
  digitalWrite(PIN_DC, LOW);
  auto tick = [](int level) {
    digitalWrite(PIN_SCLK, level);
    delayMicroseconds(2);
  };
  for (int i = 7; i >= 0; --i) {
    digitalWrite(PIN_MOSI, (0x04 >> i) & 1);
    tick(HIGH);
    tick(LOW);
  }
  digitalWrite(PIN_DC, HIGH);
  uint32_t id = 0;
  for (int i = 0; i < 25; ++i) {  // one dummy bit, then three bytes
    tick(HIGH);
    if (i) id = (id << 1) | digitalRead(PIN_MISO);
    tick(LOW);
  }
  digitalWrite(PIN_CS, HIGH);
  return id;
}

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 _ili;
  lgfx::Panel_ST7789 _st;
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
  lgfx::Touch_XPT2046 _touch;

 public:
  void configure(bool st7789) {
    lgfx::Panel_LCD& panel = st7789 ? static_cast<lgfx::Panel_LCD&>(_st) : static_cast<lgfx::Panel_LCD&>(_ili);
    {
      auto cfg = _bus.config();
      cfg.spi_host = SPI2_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = 40000000;
      cfg.freq_read = 16000000;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = PIN_SCLK;
      cfg.pin_mosi = PIN_MOSI;
      cfg.pin_miso = PIN_MISO;
      cfg.pin_dc = PIN_DC;
      _bus.config(cfg);
      panel.setBus(&_bus);
    }
    {
      auto cfg = panel.config();
      cfg.pin_cs = PIN_CS;
      cfg.pin_rst = -1;
      cfg.pin_busy = -1;
      cfg.panel_width = 240;
      cfg.panel_height = 320;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.readable = true;
      cfg.invert = kInvert;
      cfg.rgb_order = st7789;  // after the reset in begin(), this panel has red and blue swapped
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;
      panel.config(cfg);
    }
    {
      auto cfg = _light.config();
      cfg.pin_bl = 21;
      cfg.invert = false;
      cfg.freq = 44100;
      cfg.pwm_channel = 7;
      _light.config(cfg);
      panel.setLight(&_light);
    }
    {
      auto cfg = _touch.config();
      cfg.pin_int = 36;
      cfg.bus_shared = false;
      cfg.spi_host = -1;  // software SPI
      cfg.freq = 1000000;
      cfg.pin_sclk = 25;
      cfg.pin_mosi = 32;
      cfg.pin_miso = 39;
      cfg.pin_cs = 33;
      _touch.config(cfg);
      panel.setTouch(&_touch);
    }
    setPanel(&panel);
  }

  void command(uint8_t c, int data = -1) {
    startWrite();
    writeCommand(c);
    if (data >= 0) writeData(data);
    endWrite();
  }

  void sequence(uint8_t c, std::initializer_list<uint8_t> data) {
    startWrite();
    writeCommand(c);
    for (uint8_t byte : data) writeData(byte);
    endWrite();
  }
};

LGFX lcd;
bool isSt7789 = false;
int baseRotation = 3;
TouchCal cal = kCalIli;

// The usual ST7789 start-up settings draw stripes on this panel: go back to the chip's own.
void resetSt7789() {
  const int rotation = lcd.getRotation();
  lcd.command(0x01);  // reset
  delay(150);
  lcd.command(0x11);  // wake
  delay(150);
  lcd.command(0x3A, 0x55);  // 16-bit colour
  if (kInvert) lcd.command(0x21);
  lcd.setRotation(rotation);
  lcd.command(0x29);  // display on
}

const char* const kStPictures[] = {"Standard", "Gamma 2.5", "Gamma curve", "Strong", "Deep", "Deeper"};
const char* const kIliPictures[] = {"Standard", "Gamma fix"};

// ST7789 registers: 26h preset gamma, E0h/E1h gamma tables, C3h panel voltage swing,
// BBh common voltage (sets the black level). All are lost again at reset.
void stPicture(int preset) {
  resetSt7789();
  if (preset == 1) lcd.command(0x26, 0x04);
  if (preset >= 2) {
    lcd.sequence(0xE0, {0xD0, 0x04, 0x0D, 0x11, 0x13, 0x2B, 0x3F, 0x54, 0x4C, 0x18, 0x0D, 0x0B, 0x1F, 0x23});
    lcd.sequence(0xE1, {0xD0, 0x04, 0x0C, 0x11, 0x13, 0x2C, 0x3F, 0x44, 0x51, 0x2F, 0x1F, 0x1F, 0x20, 0x23});
  }
  if (preset >= 3) {
    lcd.command(0xC2, 0x01);                          // take C3h from the register
    lcd.command(0xC3, 0x12);
    lcd.command(0xBB, preset == 3 ? 0x28 : preset == 4 ? 0x32 : 0x3C);
  }
}
}  // namespace

namespace hal {
void begin() {
  for (int pin : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }
#if defined(CYD_FORCE_ST7789)
  isSt7789 = true;
#elif defined(CYD_FORCE_ILI9341)
  isSt7789 = false;
#else
  const uint32_t id = readPanelId();
  isSt7789 = (id & 0xFFFF) == 0x81B3 || id == ID_ST7789;
  Serial.printf("CYD panel ID 0x%06X -> %s\n", static_cast<unsigned>(id), isSt7789 ? "ST7789" : "ILI9341");
#endif
#ifdef CYD_ROTATION
  baseRotation = CYD_ROTATION;
#else
  baseRotation = isSt7789 ? 1 : 3;  // verified on hardware
#endif
  cal = isSt7789 ? kCalSt : kCalIli;
  lcd.configure(isSt7789);
  lcd.init();
  lcd.setRotation(baseRotation);
  if (isSt7789) {
    resetSt7789();
    lcd.command(0x26, 0x04);  // gamma 2.5: the factory curve looks washed out
  }
  lcd.setBrightness(255);
}
void update() {}
const char* panelName() { return isSt7789 ? "ST7789" : "ILI9341"; }
lgfx::LovyanGFX& display() { return lcd; }
void present() {}
int width() { return lcd.width(); }
int height() { return lcd.height(); }
fs::FS* storage() {
  // The SD slot sits on VSPI (the display uses HSPI, the touch chip software SPI).
  static bool tried = false, ok = false;
  static SPIClass sdSpi(VSPI);
  if (!tried) {
    tried = true;
    sdSpi.begin(18, 19, 23, 5);  // SCK, MISO, MOSI, CS
    ok = SD.begin(5, sdSpi, 20000000);
  }
  return ok ? &SD : nullptr;
}
int batteryPercent() { return -1; }
bool touchDown() {
  lgfx::touch_point_t raw;
  return lcd.getTouchRaw(&raw, 1) > 0;
}
bool touchPoint(int& x, int& y) {
  lgfx::touch_point_t raw;
  if (lcd.getTouchRaw(&raw, 1) == 0) return false;
  const TouchCal& c = cal;
  // Position in rotation 1, then turned to the current rotation.
  const int lx = constrain(CAL_X0 + (long)(c.rawYatX20 - raw.y) * (CAL_X1 - CAL_X0) / (c.rawYatX20 - c.rawYatX299),
                           0, LAND_W - 1);
  const int ly = constrain(CAL_Y0 + (long)(c.rawXatY20 - raw.x) * (CAL_Y1 - CAL_Y0) / (c.rawXatY20 - c.rawXatY219),
                           0, LAND_H - 1);
  switch ((lcd.getRotation() - 1) & 3) {
    case 0: x = lx; y = ly; break;
    case 1: x = ly; y = LAND_W - 1 - lx; break;
    case 2: x = LAND_W - 1 - lx; y = LAND_H - 1 - ly; break;
    default: x = LAND_H - 1 - ly; y = lx; break;
  }
  return true;
}
void setBrightness(int percent) { lcd.setBrightness(constrain(percent, 0, 100) * 255 / 100); }
int pictureCount() { return isSt7789 ? 6 : 2; }
int defaultPicture() { return isSt7789 ? 1 : 0; }
const char* firmwareTag() {
#ifdef CYD_INVERT
  return "PLANERADAR-FW:cyd_invert";
#else
  return "PLANERADAR-FW:cyd";
#endif
}
const char* pictureName(int preset) {
  if (preset < 0 || preset >= pictureCount()) preset = 0;
  return isSt7789 ? kStPictures[preset] : kIliPictures[preset];
}
void setPicture(int preset) {
  if (preset < 0 || preset >= pictureCount()) preset = 0;
  if (isSt7789) {
    stPicture(preset);
  } else {
    lcd.command(0x26, preset == 1 ? 2 : 1);  // the known gamma fix: select curve 2, then 1
    delay(120);
    lcd.command(0x26, 1);
  }
}
void setLed(bool red, bool green, bool blue) {
  digitalWrite(PIN_LED_R, !red);
  digitalWrite(PIN_LED_G, !green);
  digitalWrite(PIN_LED_B, !blue);
}
void beep(int frequency, int ms) { tone(PIN_SPEAKER, frequency, ms); }
bool canCalibrateTouch() { return true; }
bool touchRaw(int& x, int& y) {
  lgfx::touch_point_t raw;
  if (lcd.getTouchRaw(&raw, 1) == 0) return false;
  x = raw.x;
  y = raw.y;
  return true;
}
bool calibrateTouch(const int* sx, const int* sy, const int* rx, const int* ry, int n, int16_t out[4]) {
  // Line fit of raw y against landscape x, and raw x against landscape y.
  float mx = 0, my = 0, mrx = 0, mry = 0;
  float lx[8], ly[8];
  if (n < 2 || n > 8) return false;
  for (int i = 0; i < n; ++i) {
    switch ((lcd.getRotation() - 1) & 3) {
      case 0: lx[i] = sx[i]; ly[i] = sy[i]; break;
      case 1: lx[i] = LAND_W - 1 - sy[i]; ly[i] = sx[i]; break;
      case 2: lx[i] = LAND_W - 1 - sx[i]; ly[i] = LAND_H - 1 - sy[i]; break;
      default: lx[i] = sy[i]; ly[i] = LAND_H - 1 - sx[i]; break;
    }
    mx += lx[i] / n;
    my += ly[i] / n;
    mrx += static_cast<float>(rx[i]) / n;
    mry += static_cast<float>(ry[i]) / n;
  }
  float xx = 0, xr = 0, yy = 0, yr = 0;
  for (int i = 0; i < n; ++i) {
    xx += (lx[i] - mx) * (lx[i] - mx);
    xr += (lx[i] - mx) * (ry[i] - mry);
    yy += (ly[i] - my) * (ly[i] - my);
    yr += (ly[i] - my) * (rx[i] - mrx);
  }
  if (xx < 1 || yy < 1) return false;
  const float sX = xr / xx, sY = yr / yy;  // raw units per pixel
  if (fabsf(sX) < 5 || fabsf(sX) > 20 || fabsf(sY) < 8 || fabsf(sY) > 25) return false;
  const TouchCal c = {static_cast<int16_t>(lroundf(mry + sX * (CAL_X0 - mx))),
                      static_cast<int16_t>(lroundf(mry + sX * (CAL_X1 - mx))),
                      static_cast<int16_t>(lroundf(mrx + sY * (CAL_Y0 - my))),
                      static_cast<int16_t>(lroundf(mrx + sY * (CAL_Y1 - my)))};
  cal = c;
  getTouchCalibration(out);
  return true;
}
void setTouchCalibration(const int16_t in[4]) {
  if (in[0] == in[1] || in[2] == in[3]) return;
  cal = {in[0], in[1], in[2], in[3]};
}
void getTouchCalibration(int16_t out[4]) {
  out[0] = cal.rawYatX20;
  out[1] = cal.rawYatX299;
  out[2] = cal.rawXatY20;
  out[3] = cal.rawXatY219;
}
void setOrientation(int n) {
  // Keep the mirror bit (4-7) of an overridden CYD_ROTATION; rotate the low two bits.
  lcd.setRotation((baseRotation & 4) | (((baseRotation & 3) + (n & 3)) & 3));
}
int defaultRotation() { return baseRotation; }
}  // namespace hal
#endif
