#pragma once
#include <Arduino.h>

#include "core/units.h"

// Settings in NVS (namespace "planeradar"). The v1 keys are unchanged, so an upgraded
// board keeps its configuration; newer keys fall back to defaults.
namespace config {

constexpr char DEFAULT_PATH[] = "/tar1090/data/";

constexpr uint8_t PICTURE_DEFAULT = 255;  // not chosen: the board's own default

struct Settings {
  String ssid;
  String pass;
  String receiver;  // host[:port], no scheme, no path
  String path;      // folder holding aircraft.json, with slashes at both ends
  double lat = 0.0;
  double lon = 0.0;
  bool hasLocation = false;
  uint8_t rotation = 0;      // user orientation 0..3 (see hal::setOrientation)
  uint8_t brightness = 100;  // percent, 10..100
  Units units = Units::Metric;
  uint8_t alerts = ALERT_DEFAULTS;
  uint8_t theme = 0;
  uint8_t picture = PICTURE_DEFAULT;  // hal picture preset
  bool nightDim = false;
  uint8_t nightFrom = 22, nightTo = 7;  // hours, local time
  uint8_t sleepMinutes = 0;             // 0: never
  bool idleClock = false;
  bool altitudeLabels = true;           // altitude under each callsign on the radar
  uint8_t timezone = 2;                 // index in ui/timezones.h
  uint8_t language = 0;                 // index in the list of languages (src/i18n), 0: English
};

// Returns true when Wi-Fi, receiver and location are all present.
bool load(Settings& out);

void saveWifi(const String& ssid, const String& pass);
void saveReceiver(const String& hostPort, const String& path);
void saveLocation(double lat, double lon);
void saveRotation(int n);
void saveBrightness(int percent);
void saveUnits(Units units);
void saveAlerts(uint8_t bits);
void saveTheme(uint8_t theme);
void savePicture(int preset);
void saveLanguage(uint8_t index);
// Night hours, sleep, clock and time zone.
void saveScreenOptions(const Settings& s);
void saveAltitudeLabels(bool on);

// Watched ICAO addresses, comma separated.
String loadWatchlist();
void saveWatchlist(const String& joined);

// Touch calibration for resistive panels (four values, board specific).
bool loadCalibration(int16_t out[4]);
void saveCalibration(const int16_t in[4]);

// Erases all stored settings.
void clear();

// Splits what a user typed ("http://host:8080/skyaware/data/aircraft.json") into
// host[:port] and data folder. Returns false when there is no host.
bool parseReceiver(String typed, String& hostPort, String& path);

// Parses a whole-string decimal number (point or comma) within [lo, hi].
bool parseCoord(String typed, double lo, double hi, double& out);

}  // namespace config
