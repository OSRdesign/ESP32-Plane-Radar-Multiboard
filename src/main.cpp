/*
 * Plane Radar
 * Live ADS-B aircraft from a tar1090 receiver on the same Wi-Fi network.
 * Inspired by MatixYo's ESP32-Plane-Radar:
 * https://github.com/MatixYo/ESP32-Plane-Radar
 *
 * First boot: join PlaneRadar-Setup and visit 192.168.4.1 to enter Wi-Fi
 * and radar-centre latitude/longitude. Tap the screen to cycle range.
 * The Menu button (or a five second hold) opens screen orientation and
 * re-run setup.
 */
#include <Arduino.h>

#include "config.h"
#include "hal/hal.h"
#include "net/feed.h"
#include "ui/lv_port.h"
#include "ui/screens.h"

namespace {
Snapshot snapshot;
}

void setup() {
  Serial.begin(115200);
  hal::begin();
  config::Settings s;
  const bool configured = config::load(s);
  ui::begin();
  ui::setOrientation(s.rotation);
  if (!configured) {
    ui::showMessage("PlaneRadar-Setup", "Join this Wi-Fi network,\nthen open 192.168.4.1");
    config::startPortal();
    return;
  }
  ui::showRadar();
  feed::begin(s);
}

void loop() {
  ui::loop();
  if (config::portalActive()) config::handlePortal();
  else if (feed::read(snapshot)) ui::updateRadar(snapshot);
  delay(5);
}
