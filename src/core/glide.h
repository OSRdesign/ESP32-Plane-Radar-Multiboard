#pragma once
#include <math.h>

// Where an aircraft is between two answers of the receiver. Positions in km east/north of the radar centre.
namespace glide {

constexpr float MAX_AGE_SEC = 15.0f;  // never estimated further past the last position fix
constexpr float EASE_SEC = 1.0f;      // time to move onto a new position
constexpr float MAX_EASE_KM = 2.0f;   // a bigger correction is a jump

struct Point {
  float east, north;
};

// Straight along the track from the fix, which was ageSec old.
inline Point estimate(Point fix, float speedKt, float trackDeg, float ageSec) {
  const float age = ageSec < 0 ? 0 : ageSec > MAX_AGE_SEC ? MAX_AGE_SEC : ageSec;
  const float km = speedKt * 1.852f / 3600.0f * age;
  const float track = trackDeg * 0.01745329f;
  return {fix.east + sinf(track) * km, fix.north + cosf(track) * km};
}

// What is left of the difference between the drawn and the new position, sinceSec after the data arrived.
inline Point ease(Point error, float sinceSec) {
  const float left = sinceSec >= EASE_SEC || error.east * error.east + error.north * error.north > MAX_EASE_KM * MAX_EASE_KM
                         ? 0
                         : 1 - sinceSec / EASE_SEC;
  return {error.east * left, error.north * left};
}

}  // namespace glide
