#pragma once
#include <stdint.h>
#include <string.h>

constexpr int MAX_PLANES = 48;          // nearest ones are kept
constexpr float MAX_RANGE_KM = 100.0f;  // largest radar range
constexpr float OVERHEAD_KM = 3.0f;
constexpr float STALE_POSITION_SEC = 30.0f;
constexpr int TRAIL_POINTS = 8;  // earlier positions kept per aircraft

// Position relative to the radar centre in units of 10 m.
struct TrailPoint {
  int16_t east, north;
};

struct Plane {
  char label[9];  // callsign, or ICAO hex without one
  bool hasCallsign;
  float distanceKm, bearingDeg, trackDeg;
  int altitudeFt;
  float speedKt, seenPosSec;
  int climbFpm;
  char hex[8];
  char squawk[5];
  char reg[10];
  char type[5];
  uint8_t trailCount;
  TrailPoint trail[TRAIL_POINTS];  // newest first
};

inline bool isEmergency(const char* squawk) {
  return !strcmp(squawk, "7500") || !strcmp(squawk, "7600") || !strcmp(squawk, "7700");
}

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
  uint32_t epoch = 0;   // receiver clock, UTC seconds
  Plane planes[MAX_PLANES];
};
