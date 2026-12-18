// JC3248W535C hardware check: colours, backlight, touch (raw coordinates).
#include <Arduino.h>
#include <Wire.h>
#include <Arduino_GFX_Library.h>

#define GFX_BL 1
#define TOUCH_SDA 4
#define TOUCH_SCL 8
#define TOUCH_ADDR 0x3B

Arduino_DataBus *bus = new Arduino_ESP32QSPI(45 /*CS*/, 47 /*SCK*/, 21, 48, 40, 39);
Arduino_G *panel = new Arduino_AXS15231B(bus, GFX_NOT_DEFINED, 0, false, 320, 480);
// Full-frame buffer in PSRAM: this controller only updates reliably with whole-screen writes.
Arduino_Canvas *gfx = new Arduino_Canvas(320, 480, panel);

struct Step { uint16_t bg, fg; const char *name; };
static const Step steps[] = {
  {0xF800, 0xFFFF, "RED"}, {0x07E0, 0x0000, "GREEN"}, {0x001F, 0xFFFF, "BLUE"},
  {0xFFFF, 0x0000, "WHITE"}, {0x0000, 0xFFFF, "BLACK"},
};
static uint8_t step = 0;
static uint32_t lastStep = 0;

static bool readTouch(uint16_t &x, uint16_t &y) {
  const uint8_t cmd[8] = {0xB5, 0xAB, 0xA5, 0x5A, 0x00, 0x00, 0x00, 0x08};
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(cmd, 8);
  if (Wire.endTransmission() != 0) return false;
  uint8_t d[8] = {0};
  if (Wire.requestFrom((uint8_t)TOUCH_ADDR, (uint8_t)8) != 8) return false;
  for (int i = 0; i < 8; i++) d[i] = Wire.read();
  if (d[1] == 0 || d[1] > 1) return false;           // number of touch points
  x = ((d[2] & 0x0F) << 8) | d[3];
  y = ((d[4] & 0x0F) << 8) | d[5];
  return true;
}

static void drawStep() {
  const Step &s = steps[step];
  gfx->fillScreen(s.bg);
  gfx->setTextColor(s.fg);
  gfx->setTextSize(4);
  gfx->setCursor(20, 60);  gfx->print(s.name);
  gfx->setTextSize(2);
  gfx->setCursor(20, 120); gfx->print("JC3248W535C check");
  gfx->setCursor(20, 150); gfx->print("320x480 touch to draw");
  gfx->flush();
  Serial.printf("colour: %s\n", s.name);
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("JC3248W535C hwcheck start");
  pinMode(GFX_BL, OUTPUT);
  digitalWrite(GFX_BL, HIGH);
  if (!gfx->begin()) Serial.println("gfx->begin() FAILED (PSRAM?)");
  Serial.printf("PSRAM: %u bytes\n", (unsigned)ESP.getPsramSize());
  Wire.begin(TOUCH_SDA, TOUCH_SCL);
  Wire.setClock(400000);
  Wire.beginTransmission(TOUCH_ADDR);
  Serial.printf("touch 0x%02X %s\n", TOUCH_ADDR, Wire.endTransmission() == 0 ? "ACK" : "NO ACK");
  drawStep();
}

void loop() {
  uint16_t x, y;
  if (readTouch(x, y)) {
    Serial.printf("touch raw x=%u y=%u\n", x, y);
    gfx->fillCircle(x, y, 8, steps[step].fg);
    gfx->flush();
  }
  if (millis() - lastStep > 4000) {
    lastStep = millis();
    step = (step + 1) % (sizeof(steps) / sizeof(steps[0]));
    drawStep();
  }
  delay(15);
}
