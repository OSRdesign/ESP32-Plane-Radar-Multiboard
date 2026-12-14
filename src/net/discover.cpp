#include "discover.h"

#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <fcntl.h>
#include <lwip/sockets.h>

#include "http.h"
#include "tar1090_parse.h"

namespace discover {
namespace {

constexpr uint32_t PROBE_TIMEOUT_MS = 1500;
constexpr int BATCH = 6;  // lwIP has few sockets
constexpr uint32_t CONNECT_MS = 350;

struct Endpoint {
  uint16_t port;
  const char* path;
};
constexpr Endpoint ENDPOINTS[] = {
    {80, "/tar1090/data/"}, {8080, "/data/"}, {8080, "/skyaware/data/"}, {80, "/skyaware/data/"}};
constexpr uint16_t PORTS[] = {80, 8080};
const char* const NAMES[] = {"adsb", "adsbpi", "adsb-feeder", "piaware", "raspberrypi", "ultrafeeder"};

SemaphoreHandle_t lock = nullptr;
State state;  // guarded by lock
volatile bool stop = false;
volatile bool busy = false;

void progress(int percent) {
  xSemaphoreTake(lock, portMAX_DELAY);
  state.percent = percent;
  xSemaphoreGive(lock);
}

bool full() { return state.count >= MAX_FOUND; }

// Tries the known data folders of one host and remembers the first that answers.
void probe(const IPAddress& ip, uint16_t port) {
  for (const Endpoint& e : ENDPOINTS) {
    if (e.port != port || stop || full()) continue;
    String host = ip.toString();
    if (port != 80) host += ":" + String(port);
    WiFiClient client;
    if (http::get(client, host, String(e.path) + "aircraft.json", PROBE_TIMEOUT_MS) != 200) continue;
    const int aircraft = tar1090::parse(client, [](const Aircraft&, void*) {}, nullptr);
    if (aircraft < 0) continue;
    xSemaphoreTake(lock, portMAX_DELAY);
    bool known = false;
    for (int i = 0; i < state.count; ++i) known |= host == state.found[i].host;
    if (!known && !full()) {
      Found& f = state.found[state.count++];
      strlcpy(f.host, host.c_str(), sizeof(f.host));
      strlcpy(f.path, e.path, sizeof(f.path));
      f.aircraft = aircraft;
    }
    xSemaphoreGive(lock);
    return;
  }
}

// Connects to several addresses at once; returns a bit per address that accepted.
uint32_t openPorts(const IPAddress* ips, int n, uint16_t port) {
  int sockets[BATCH];
  fd_set waiting;
  FD_ZERO(&waiting);
  int highest = -1;
  for (int i = 0; i < n; ++i) {
    sockets[i] = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sockets[i] < 0) continue;
    lwip_fcntl(sockets[i], F_SETFL, O_NONBLOCK);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(port);
    to.sin_addr.s_addr = static_cast<uint32_t>(ips[i]);
    lwip_connect(sockets[i], reinterpret_cast<sockaddr*>(&to), sizeof(to));
    FD_SET(sockets[i], &waiting);
    highest = max(highest, sockets[i]);
  }
  uint32_t open = 0;
  const uint32_t started = millis();
  while (highest >= 0 && millis() - started < CONNECT_MS) {
    fd_set ready = waiting;
    timeval wait{0, 30000};
    if (lwip_select(highest + 1, nullptr, &ready, nullptr, &wait) <= 0) continue;
    for (int i = 0; i < n; ++i) {
      if (sockets[i] < 0 || !FD_ISSET(sockets[i], &ready)) continue;
      int error = 0;
      socklen_t size = sizeof(error);
      lwip_getsockopt(sockets[i], SOL_SOCKET, SO_ERROR, &error, &size);
      if (error == 0) open |= 1u << i;
      FD_CLR(sockets[i], &waiting);
    }
  }
  for (int i = 0; i < n; ++i) {
    if (sockets[i] >= 0) lwip_close(sockets[i]);
  }
  return open;
}

void task(void*) {
  // Usual host names first: fast when they exist.
  static bool mdns = false;
  if (!mdns) mdns = MDNS.begin("planeradar");
  for (const char* name : NAMES) {
    if (stop || full()) break;
    const IPAddress ip = MDNS.queryHost(name, 500);
    if (static_cast<uint32_t>(ip) == 0) continue;
    for (uint16_t port : PORTS) probe(ip, port);
  }
  // Then every address of the local /24.
  const IPAddress own = WiFi.localIP();
  for (int p = 0; p < 2 && !stop && !full(); ++p) {
    for (int first = 1; first < 255 && !stop && !full(); first += BATCH) {
      IPAddress ips[BATCH];
      int n = 0;
      for (int host = first; host < first + BATCH && host < 255; ++host) {
        if (host != own[3]) ips[n++] = IPAddress(own[0], own[1], own[2], host);
      }
      const uint32_t open = openPorts(ips, n, PORTS[p]);
      for (int i = 0; i < n; ++i) {
        if (open & (1u << i)) probe(ips[i], PORTS[p]);
      }
      progress(p * 50 + first * 50 / 255);
      // A receiver on port 80 is enough: skip the second pass.
      if (p == 0 && first + BATCH >= 255 && state.count > 0) p = 2;
    }
  }
  xSemaphoreTake(lock, portMAX_DELAY);
  state.running = false;
  state.percent = 100;
  xSemaphoreGive(lock);
  busy = false;
  vTaskDelete(nullptr);
}

}  // namespace

void start() {
  if (!lock) lock = xSemaphoreCreateMutex();
  stop = true;
  while (busy) delay(20);  // a cancelled scan finishes within a probe
  stop = false;
  state = State{};
  state.running = true;
  busy = true;
  if (xTaskCreatePinnedToCore(task, "discover", 8192, nullptr, 1, nullptr, 0) != pdPASS) {
    busy = false;
    state.running = false;
  }
}

void cancel() { stop = true; }

void read(State& out) {
  if (!lock) {
    out = State{};
    return;
  }
  xSemaphoreTake(lock, portMAX_DELAY);
  out = state;
  xSemaphoreGive(lock);
}

bool location(const String& hostPort, const String& path, double& lat, double& lon) {
  WiFiClient client;
  if (http::get(client, hostPort, path + "receiver.json", 2500) != 200) return false;
  JsonDocument doc;
  if (deserializeJson(doc, client)) return false;
  if (!doc["lat"].is<double>() || !doc["lon"].is<double>()) return false;
  lat = doc["lat"];
  lon = doc["lon"];
  return lat != 0.0 || lon != 0.0;
}

}  // namespace discover
