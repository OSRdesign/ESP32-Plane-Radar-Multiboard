// Host tests for the code without Arduino dependencies.
//   g++ -std=gnu++17 -Isrc tests/test_core.cpp src/geo.cpp -o test_core && ./test_core
#include <cmath>
#include <cstdio>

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
