#pragma once
#include <Arduino.h>

#include "../core/aircraft.h"

namespace tar1090 {

using Visitor = void (*)(const Aircraft& aircraft, void* context);

// Reads aircraft.json one aircraft at a time, so memory use does not grow with traffic.
// Calls visit for each aircraft that has a position. Returns the number of aircraft
// listed, or one of the errors below.
constexpr int BAD_DATA = -1;  // not a complete aircraft.json
constexpr int NO_MEMORY = -2;
// now receives the receiver's clock (UTC seconds) when it is given.
int parse(Stream& in, Visitor visit, void* context, uint32_t* now = nullptr);

}  // namespace tar1090
