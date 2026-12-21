// Host tests for the code without Arduino dependencies.
//   g++ -std=gnu++17 -Isrc tests/test_core.cpp src/geo.cpp src/core/airlines.cpp -o test_core && ./test_core
#include <cmath>
#include <cstdio>
#include <cstring>

#include "core/airlines.h"
#include "core/airlines_data.h"
#include "core/glide.h"
#include "core/snapshot.h"
#include "geo.h"

namespace {
int failures = 0;

void check(bool ok, const char* what) {
  if (ok) return;
  std::printf("FAILED: %s\n", what);
  ++failures;
}

bool near(double value, double expected, double tolerance) { return std::fabs(value - expected) <= tolerance; }
}  // namespace

int main() {
  // Planes between two positions: 360 kt east is 0.1852 km each second.
  const glide::Point start = {1, 2};
  const glide::Point moved = glide::estimate(start, 360, 90, 10);
  check(near(moved.east, 2.852, 0.001) && near(moved.north, 2, 0.001), "glide east");
  check(near(glide::estimate(start, 360, 0, 100).north, 2 + 15 * 0.1852, 0.001), "glide stops after 15 s");
  check(near(glide::estimate(start, 360, 90, -3).east, 1, 0.001), "no glide backwards");
  check(near(glide::ease({0.4f, 0}, 0.5f).east, 0.2, 0.001), "half eased");
  check(glide::ease({0.4f, 0}, 2).east == 0, "eased away");
  check(glide::ease({5, 0}, 0).east == 0, "big corrections jump");

  // Airline names from callsigns.
  const auto is = [](const char* callsign, const char* expected) {
    const char* got = airlines::name(callsign);
    return expected ? got && std::strcmp(got, expected) == 0 : !got;
  };
  check(is("DLH4AB", "Lufthansa"), "Lufthansa");
  check(is("AFR1234", "Air France"), "Air France");
  check(is("EJU81QD", "easyJet Europe"), "hand-added code");
  check(is("FGABC", nullptr), "registration as callsign");
  check(is("DLH", nullptr) && is("", nullptr) && is("4CA7B4", nullptr), "not a flight");
  check(is("ZZX1", nullptr), "unknown code");
  for (int i = 1; i < AIRLINES; ++i) {
    if (std::memcmp(AIRLINE_CODES + 3 * (i - 1), AIRLINE_CODES + 3 * i, 3) >= 0) {
      check(false, "airline codes sorted");
      break;
    }
  }

  // One degree of latitude, and Amsterdam to Paris.
  check(near(haversineKm(0, 0, 1, 0), 111.19, 0.05), "one degree north");
  check(near(haversineKm(52.3676, 4.9041, 48.8566, 2.3522), 430, 3), "Amsterdam to Paris");
  check(haversineKm(10, 20, 10, 20) == 0, "same point");

  check(near(bearingDeg(0, 0, 1, 0), 0, 0.01), "north");
  check(near(bearingDeg(0, 0, 0, 1), 90, 0.01), "east");
  check(near(bearingDeg(1, 0, 0, 0), 180, 0.01), "south");
  check(near(bearingDeg(0, 1, 0, 0), 270, 0.01), "west");

  check(isEmergency("7500") && isEmergency("7600") && isEmergency("7700"), "emergency codes");
  check(!isEmergency("1000") && !isEmergency("") && !isEmergency("770"), "ordinary codes");

  std::printf(failures ? "%d test(s) failed\n" : "all tests passed\n", failures);
  return failures ? 1 : 0;
}
