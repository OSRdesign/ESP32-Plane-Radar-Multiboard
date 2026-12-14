#pragma once
#include <Arduino.h>

// Looks for a tar1090 / readsb / dump1090 web server on the local network, on its own task.
// Wi-Fi must already be connected.
namespace discover {

constexpr int MAX_FOUND = 3;

struct Found {
  char host[48];  // host[:port]
  char path[24];  // data folder
  int aircraft;
};

struct State {
  bool running = false;
  int percent = 0;
  int count = 0;
  Found found[MAX_FOUND];
};

void start();
void cancel();
void read(State& out);

// Asks a receiver for its position (receiver.json). False when it does not publish one.
bool location(const String& hostPort, const String& path, double& lat, double& lon);

}  // namespace discover
