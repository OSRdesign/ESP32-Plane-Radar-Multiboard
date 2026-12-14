#pragma once
#include <Arduino.h>

#include "theme.h"

// Metric text and colours shared by the radar, list and detail pages.
namespace ui {

inline uint32_t altitudeColor(int altitudeFt) {
  if (altitudeFt < 10000) return theme::LOW_ALT;
  if (altitudeFt < 25000) return theme::ACCENT;
  return theme::BLUE;
}

// Altitude 0 means on the ground or not reported.
inline void formatAltitude(char* out, size_t size, int altitudeFt) {
  if (altitudeFt > 0) snprintf(out, size, "%d m", static_cast<int>(lroundf(altitudeFt * 0.3048f)));
  else snprintf(out, size, "- m");
}

inline void formatKm(char* out, size_t size, float km) {
  if (km < 10) snprintf(out, size, "%d.%d km", static_cast<int>(km), static_cast<int>(km * 10) % 10);
  else snprintf(out, size, "%d km", static_cast<int>(lroundf(km)));
}

inline const char* compassPoint(float degrees) {
  static const char* const POINTS[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return POINTS[static_cast<int>(lroundf(degrees / 45.0f)) & 7];
}

}  // namespace ui
