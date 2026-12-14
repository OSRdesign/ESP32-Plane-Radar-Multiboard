#pragma once
#include <stdint.h>

constexpr int MAX_PLANES = 48;          // nearest ones are kept
constexpr float MAX_RANGE_KM = 100.0f;  // largest radar range
constexpr float OVERHEAD_KM = 2.0f;
constexpr float STALE_POSITION_SEC = 30.0f;

struct Plane {
  char label[9];  // callsign, or ICAO hex without one
  bool hasCallsign;
  float distanceKm, bearingDeg, trackDeg;
  int altitudeFt;
};

enum class Link : uint8_t {
  Connecting,  // joining Wi-Fi for the first time
  WifiLost,    // was connected, retrying
  Starting,    // Wi-Fi up, no answer from the receiver yet
  Online,
  NoAnswer,    // request failed, see httpStatus
  BadData,     // answer was not a complete aircraft.json
  NoMemory,
};

// Everything the radar screen shows, copied between the network task and the UI.
struct Snapshot {
  Link link = Link::Connecting;
  int httpStatus = 0;
  int attempt = 0;      // Wi-Fi connection attempt
  int total = 0;        // aircraft listed by the receiver
  int count = 0;        // entries in planes, nearest first
  uint32_t dataMs = 0;  // millis() of the planes, 0 when there are none
  Plane planes[MAX_PLANES];
};
