// Hardware check: colour bars, touch accuracy and the four orientations.
// Uses only hal.h, so it exercises the same board code as the app.
#include <Arduino.h>

#include "hal/hal.h"

namespace {
int orientation = 0;
bool wasDown = false;

struct Point {
  int x, y;
};

void crosshair(Point p) {
  auto& d = hal::display();
  d.drawFastHLine(p.x - 8, p.y, 17, TFT_WHITE);
  d.drawFastVLine(p.x, p.y - 8, 17, TFT_WHITE);
  d.drawCircle(p.x, p.y, 5, TFT_WHITE);
}

void draw() {
  auto& d = hal::display();
  const int w = hal::width(), h = hal::height();
  d.fillScreen(TFT_BLACK);
  const uint16_t colours[] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_YELLOW};
  const char* names[] = {"RED", "GREEN", "BLUE", "YELLOW"};
  d.setTextDatum(lgfx::middle_center);
  d.setTextSize(1);
  for (int i = 0; i < 4; ++i) {
    d.fillRect(i * w / 4, 0, w / 4, 36, colours[i]);
    d.setTextColor(TFT_BLACK, colours[i]);
    d.drawString(names[i], i * w / 4 + w / 8, 18);
  }
  crosshair({20, 56});
  crosshair({w - 21, 56});
  crosshair({20, h - 21});
  crosshair({w - 21, h - 21});
  d.setTextColor(TFT_WHITE, TFT_BLACK);
  d.drawString(String(hal::panelName()) + "  orientation " + orientation, w / 2, h / 2 - 48);
  d.drawString("background must be black", w / 2, h / 2 - 34);
  d.drawRoundRect(w / 2 - 60, h / 2 - 22, 120, 44, 6, TFT_WHITE);
  d.drawString("ROTATE", w / 2, h / 2);
  d.drawString("touch each cross", w / 2, h / 2 + 34);
  hal::present();  // boards that draw into a buffer send the frame now; a no-op elsewhere
}
}  // namespace

void setup() {
  Serial.begin(115200);
  hal::begin();
  hal::setOrientation(orientation);
  draw();
  Serial.printf("hwcheck ready: panel %s, %dx%d\n", hal::panelName(), hal::width(), hal::height());
}

void loop() {
  hal::update();
  int x = 0, y = 0;
  const bool down = hal::touchPoint(x, y);
  if (down) {
    auto& d = hal::display();
    d.fillCircle(x, y, 2, TFT_CYAN);
    hal::present();
    if (!wasDown) {
      Serial.printf("touch orientation=%d x=%d y=%d\n", orientation, x, y);
      if (abs(x - hal::width() / 2) < 60 && abs(y - hal::height() / 2) < 22) {
        orientation = (orientation + 1) % 4;
        hal::setOrientation(orientation);
        draw();
        delay(300);
      }
    }
  }
  wasDown = down;
  delay(20);
}
