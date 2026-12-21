#include "config.h"

#include <Preferences.h>
#include <math.h>
#include <stdlib.h>

namespace config {
namespace {

constexpr char NVS_NAMESPACE[] = "planeradar";

Preferences prefs;

String text(const char* key, const char* fallback = "") {
  return prefs.isKey(key) ? prefs.getString(key) : String(fallback);
}

}  // namespace

bool load(Settings& out) {
  prefs.begin(NVS_NAMESPACE, false);  // read-write so a blank board creates the namespace
  out.ssid = text("ssid");
  out.pass = text("pass");
  out.receiver = text("receiver");
  out.path = text("path", DEFAULT_PATH);
  out.hasLocation = prefs.isKey("lat") && prefs.isKey("lon");
  out.lat = out.hasLocation ? prefs.getDouble("lat") : 0.0;
  out.lon = out.hasLocation ? prefs.getDouble("lon") : 0.0;
  out.rotation = prefs.isKey("rot") ? prefs.getUChar("rot") & 3 : 0;
  out.brightness = prefs.isKey("bright") ? constrain(prefs.getUChar("bright"), 10, 100) : 100;
  out.units = static_cast<Units>(prefs.isKey("units") ? prefs.getUChar("units") % 3 : 0);
  out.alerts = prefs.isKey("alerts") ? prefs.getUChar("alerts") : ALERT_DEFAULTS;
  auto byte = [](const char* key, uint8_t fallback) { return prefs.isKey(key) ? prefs.getUChar(key) : fallback; };
  out.theme = byte("theme", 0);
  out.picture = byte("picture", PICTURE_DEFAULT);
  out.nightDim = byte("night", 0);
  out.nightFrom = byte("nfrom", 22) % 24;
  out.nightTo = byte("nto", 7) % 24;
  out.sleepMinutes = byte("sleep", 0);
  out.idleClock = byte("clock", 0);
  out.altitudeLabels = byte("altlab", 1);
  out.timezone = byte("tz", 2);
  out.language = byte("lang", 0);
  prefs.end();
  return !out.ssid.isEmpty() && !out.receiver.isEmpty() && out.hasLocation;
}

void saveWifi(const String& ssid, const String& pass) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
}

void saveReceiver(const String& hostPort, const String& path) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putString("receiver", hostPort);
  prefs.putString("path", path);
  prefs.end();
}

void saveLocation(double lat, double lon) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putDouble("lat", lat);
  prefs.putDouble("lon", lon);
  prefs.end();
}

void saveRotation(int n) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putUChar("rot", static_cast<uint8_t>(n & 3));
  prefs.end();
}

void saveBrightness(int percent) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putUChar("bright", static_cast<uint8_t>(constrain(percent, 10, 100)));
  prefs.end();
}

void saveUnits(Units units) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putUChar("units", static_cast<uint8_t>(units));
  prefs.end();
}

void saveAlerts(uint8_t bits) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putUChar("alerts", bits);
  prefs.end();
}

void saveLanguage(uint8_t index) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putUChar("lang", index);
  prefs.end();
}

void saveTheme(uint8_t theme) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putUChar("theme", theme);
  prefs.end();
}

void savePicture(int preset) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putUChar("picture", static_cast<uint8_t>(preset));
  prefs.end();
}

void saveAltitudeLabels(bool on) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putUChar("altlab", on);
  prefs.end();
}

void saveScreenOptions(const Settings& s) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putUChar("night", s.nightDim);
  prefs.putUChar("nfrom", s.nightFrom);
  prefs.putUChar("nto", s.nightTo);
  prefs.putUChar("sleep", s.sleepMinutes);
  prefs.putUChar("clock", s.idleClock);
  prefs.putUChar("tz", s.timezone);
  prefs.end();
}

String loadWatchlist() {
  prefs.begin(NVS_NAMESPACE, false);
  const String joined = text("watch");
  prefs.end();
  return joined;
}

void saveWatchlist(const String& joined) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putString("watch", joined);
  prefs.end();
}

bool loadCalibration(int16_t out[4]) {
  prefs.begin(NVS_NAMESPACE, false);
  const bool ok = prefs.isKey("cal") && prefs.getBytes("cal", out, 4 * sizeof(int16_t)) == 4 * sizeof(int16_t);
  prefs.end();
  return ok;
}

void saveCalibration(const int16_t in[4]) {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putBytes("cal", in, 4 * sizeof(int16_t));
  prefs.end();
}

void clear() {
  prefs.begin(NVS_NAMESPACE, false);
  prefs.clear();
  prefs.end();
}

bool parseReceiver(String typed, String& hostPort, String& path) {
  typed.trim();
  if (typed.startsWith("http://")) typed.remove(0, 7);
  if (typed.startsWith("https://")) typed.remove(0, 8);
  const int slash = typed.indexOf('/');
  path = DEFAULT_PATH;
  if (slash >= 0) {
    String folder = typed.substring(slash);
    typed.remove(slash);
    if (folder.endsWith("aircraft.json")) folder.remove(folder.length() - 13);
    if (folder.endsWith("/data") || folder.endsWith("/data/")) {
      if (!folder.endsWith("/")) folder += '/';
      path = folder;
    }
  }
  hostPort = typed;
  return !hostPort.isEmpty() && hostPort.indexOf(' ') < 0;
}

bool parseCoord(String typed, double lo, double hi, double& out) {
  typed.trim();
  typed.replace(',', '.');  // many keyboards type a decimal comma
  if (typed.isEmpty()) return false;
  const char* begin = typed.c_str();
  char* end = nullptr;
  const double v = strtod(begin, &end);
  if (end == begin || *end != '\0' || isnan(v) || v < lo || v > hi) return false;
  out = v;
  return true;
}

}  // namespace config
