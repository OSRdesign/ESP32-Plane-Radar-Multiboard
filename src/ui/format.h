#pragma once
#include <Arduino.h>

#include "../core/units.h"
#include "theme.h"

// Text and colours shared by the radar, list and detail pages.
namespace ui {

inline Units currentUnits = Units::Metric;  // set at boot and from the Units page
inline bool altitudeLabels = true;           // set at boot and from the Theme page

inline uint32_t altitudeColor(int altitudeFt) {
  if (altitudeFt < 10000) return theme::LOW_ALT;
  if (altitudeFt < 25000) return theme::ACCENT;
  return theme::BLUE;
}

inline float kmPerDistanceUnit() {
  switch (currentUnits) {
    case Units::Aviation: return 1.852f;
    case Units::Imperial: return 1.609344f;
    default: return 1.0f;
  }
}

inline const char* distanceUnit() {
  switch (currentUnits) {
    case Units::Aviation: return "NM";
    case Units::Imperial: return "mi";
    default: return "km";
  }
}

// Altitude 0 means on the ground or not reported.
inline void formatAltitude(char* out, size_t size, int altitudeFt) {
  const char* unit = currentUnits == Units::Metric ? "m" : "ft";
  if (altitudeFt <= 0) snprintf(out, size, "- %s", unit);
  else if (currentUnits == Units::Metric) snprintf(out, size, "%d m", static_cast<int>(lroundf(altitudeFt * 0.3048f)));
  else snprintf(out, size, "%d ft", altitudeFt);
}

inline void formatDistance(char* out, size_t size, float km) {
  const float v = km / kmPerDistanceUnit();
  if (v < 10) {
    snprintf(out, size, "%d.%d %s", static_cast<int>(v), static_cast<int>(v * 10) % 10, distanceUnit());
  } else {
    snprintf(out, size, "%d %s", static_cast<int>(lroundf(v)), distanceUnit());
  }
}

inline void formatSpeed(char* out, size_t size, float knots) {
  switch (currentUnits) {
    case Units::Aviation: snprintf(out, size, "%d kt", static_cast<int>(lroundf(knots))); break;
    case Units::Imperial: snprintf(out, size, "%d mph", static_cast<int>(lroundf(knots * 1.15078f))); break;
    default: snprintf(out, size, "%d km/h", static_cast<int>(lroundf(knots * 1.852f))); break;
  }
}

inline void formatClimb(char* out, size_t size, int feetPerMinute) {
  if (currentUnits != Units::Metric) {
    snprintf(out, size, "%+d fpm", feetPerMinute);
    return;
  }
  const int tenths = static_cast<int>(lroundf(feetPerMinute * 0.0508f));  // to 0.1 m/s
  snprintf(out, size, "%s%d.%d m/s", tenths < 0 ? "-" : tenths > 0 ? "+" : "", abs(tenths) / 10, abs(tenths) % 10);
}

inline const char* compassPoint(float degrees) {
  static const char* const POINTS[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return POINTS[static_cast<int>(lroundf(degrees / 45.0f)) & 7];
}

}  // namespace ui
