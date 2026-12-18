#include "portal.h"
#include "../i18n/i18n.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "../config.h"

namespace portal {
namespace {

WebServer server(80);
DNSServer dns;
String password;
bool running = false;

const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>{{Plane Radar setup}}</title><style>body{font-family:sans-serif;max-width:380px;margin:32px auto;padding:0 16px}input,button{box-sizing:border-box;width:100%;padding:10px;margin:5px 0 14px;font-size:16px}button{border:0;background:#078a42;color:white}</style></head><body><h2>{{Plane Radar setup}}</h2><p>{{Enter the same Wi-Fi used by the ADS-B receiver, its local IP address, and the latitude and longitude at the centre of this radar.}}</p><form method="post" action="/save"><label>{{Wi-Fi name}}</label><input name="ssid" autocapitalize="off" required><label>{{Wi-Fi password}}</label><input name="pass" type="password"><label>{{Receiver IP address}}</label><input name="receiver" placeholder="192.168.1.50" inputmode="url" autocapitalize="off" autocorrect="off" spellcheck="false" required><label>{{Latitude}}</label><input name="lat" placeholder="52.3676" required><label>{{Longitude}}</label><input name="lon" placeholder="4.9041" required><button>{{Save and connect}}</button></form></body></html>)HTML";

void sendError(const char* message) {
  server.send(400, "text/html", String("<meta charset=\"utf-8\"><h2>") + TR("Invalid setup") + "</h2><p>" + message + "</p><p><a href=\"/\">" + TR("Back") + "</a></p>");
}

void handleSave() {
  const String ssid = server.arg("ssid");
  String host, path;
  double lat = 0.0, lon = 0.0;
  if (ssid.isEmpty()) return sendError(TR("Wi-Fi name is required."));
  if (!config::parseReceiver(server.arg("receiver"), host, path)) return sendError(TR("Receiver address is required."));
  if (!config::parseCoord(server.arg("lat"), -90.0, 90.0, lat)) {
    return sendError(TR("Latitude must be a number between -90 and 90."));
  }
  if (!config::parseCoord(server.arg("lon"), -180.0, 180.0, lon)) {
    return sendError(TR("Longitude must be a number between -180 and 180."));
  }
  config::saveWifi(ssid, server.arg("pass"));
  config::saveReceiver(host, path);
  config::saveLocation(lat, lon);
  server.send(200, "text/html", String("<meta charset=\"utf-8\"><h2>") + TR("Saved. The radar is restarting.") + "</h2>");
  delay(1000);
  ESP.restart();
}

}  // namespace

const String& start() {
  if (running) return password;
  password = "";
  for (int i = 0; i < 8; ++i) password += static_cast<char>('0' + esp_random() % 10);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, password.c_str());
  dns.start(53, "*", WiFi.softAPIP());  // makes phones open the form by themselves
  server.on("/", HTTP_GET, [] { server.send(200, "text/html", i18n::expand(PAGE).c_str()); });
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound([] {
    server.sendHeader("Location", "http://192.168.4.1/");
    server.send(302, "text/plain", "");
  });
  server.begin();
  running = true;
  return password;
}

bool active() { return running; }

void handle() {
  dns.processNextRequest();
  server.handleClient();
}

}  // namespace portal
