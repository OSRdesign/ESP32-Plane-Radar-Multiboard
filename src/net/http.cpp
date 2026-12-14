#include "http.h"

#include <ESPmDNS.h>

namespace http {
namespace {

bool readLine(WiFiClient& client, String& line) {
  line = client.readStringUntil('\n');
  if (line.isEmpty()) return false;  // timed out: even a blank header line has '\r'
  line.trim();
  return true;
}

}  // namespace

int get(WiFiClient& client, const String& hostPort, const String& path, uint32_t timeoutMs) {
  String host = hostPort;
  int port = 80;
  const int colon = host.indexOf(':');
  if (colon >= 0) {
    port = host.substring(colon + 1).toInt();
    host.remove(colon);
  }
  if (host.isEmpty() || port <= 0 || port > 65535) return 0;

  bool connected = false;
  if (host.endsWith(".local")) {
    static bool mdns = false;
    if (!mdns) mdns = MDNS.begin("planeradar");
    const IPAddress ip = MDNS.queryHost(host.substring(0, host.length() - 6), 1500);
    connected = static_cast<uint32_t>(ip) != 0 && client.connect(ip, port, timeoutMs);
  } else {
    connected = client.connect(host.c_str(), port, timeoutMs);
  }
  if (!connected) return 0;
  client.setTimeout(timeoutMs);
  client.print("GET " + path + " HTTP/1.0\r\nHost: " + hostPort + "\r\nConnection: close\r\n\r\n");

  String line;
  if (!readLine(client, line) || !line.startsWith("HTTP/")) return 0;
  const int status = line.substring(line.indexOf(' ') + 1).toInt();
  while (readLine(client, line)) {
    if (line.isEmpty()) return status;
  }
  return 0;
}

}  // namespace http
