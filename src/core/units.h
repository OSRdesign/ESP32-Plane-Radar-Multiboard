#pragma once
#include <stdint.h>

enum class Units : uint8_t { Metric, Aviation, Imperial };

// Alert options, stored as bits.
enum AlertOption : uint8_t {
  ALERT_EMERGENCY = 1,  // pop-up for squawk 7500, 7600, 7700
  ALERT_WATCHED = 2,    // pop-up for watched aircraft
  ALERT_OVERHEAD = 4,   // light when one passes within 2 km
  ALERT_SOUND = 8,
};
constexpr uint8_t ALERT_DEFAULTS = ALERT_EMERGENCY | ALERT_WATCHED | ALERT_OVERHEAD;
