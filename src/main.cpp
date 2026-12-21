/*
 * Plane Radar
 * Live ADS-B aircraft from a tar1090 receiver on the same Wi-Fi network.
 * Inspired by MatixYo's ESP32-Plane-Radar:
 * https://github.com/MatixYo/ESP32-Plane-Radar
 *
 * First boot: the screen walks through Wi-Fi, receiver, location and orientation
 * (or does it from a phone). Tap the range button to cycle range; the Menu button or a
 * five second hold opens settings.
 */
#include <Arduino.h>

#include "config.h"
#include "i18n/i18n.h"
#include "core/watchlist.h"
#include "hal/hal.h"
#include "net/feed.h"
#include "net/ota.h"
#include "net/portal.h"
#include "ui/format.h"
#include "ui/lv_port.h"
#include "ui/screens.h"
#include "ui/theme.h"

void setup() {
  Serial.begin(115200);
  hal::begin();
  config::Settings s;
  const bool configured = config::load(s);
  int16_t calibration[4];
  if (config::loadCalibration(calibration)) hal::setTouchCalibration(calibration);
  if (s.picture != config::PICTURE_DEFAULT && s.picture != hal::defaultPicture()) hal::setPicture(s.picture);
  hal::setBrightness(s.brightness);
  ui::currentUnits = s.units;
  ui::altitudeLabels = s.altitudeLabels;
  ui::setAlertOptions(s.alerts);
  watchlist::load();
  theme::use(static_cast<theme::Id>(s.theme));
  i18n::set(s.language);
  ui::begin();
  ui::powerSettingsChanged();
  ui::setOrientation(s.rotation);
  if (configured) {
    ui::go(ui::Page::Radar);
    return;
  }
  // Resume first-time setup at the first thing still missing.
  ui::setWizard(true);
  if (s.ssid.isEmpty()) ui::go(ui::Page::WifiList);
  else if (s.receiver.isEmpty()) ui::go(ui::Page::ReceiverFind);
  else ui::go(ui::Page::Location);
}

void loop() {
  ui::loop();
  ui::powerTick();
  if (portal::active()) portal::handle();
  else if (ota::active()) ota::handle();
  else if (feed::read(ui::data())) ui::dataChanged();
  delay(5);
}
