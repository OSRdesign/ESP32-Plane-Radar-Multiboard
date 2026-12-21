#pragma once

// Airline name from a callsign, offline (table: airlines_data.h).
namespace airlines {

// Null unless the callsign is an airline one (three letters, then a digit) with a known code.
const char* name(const char* callsign);

}  // namespace airlines
