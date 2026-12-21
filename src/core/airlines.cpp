#include "airlines.h"

#include <string.h>

#include "airlines_data.h"

namespace airlines {

const char* name(const char* callsign) {
  // The digit keeps registrations used as callsigns ("FGABC") from matching an airline.
  for (int i = 0; i < 3; ++i) {
    if (callsign[i] < 'A' || callsign[i] > 'Z') return nullptr;
  }
  if (callsign[3] < '0' || callsign[3] > '9') return nullptr;
  int low = 0, high = AIRLINES - 1;
  while (low <= high) {
    const int mid = (low + high) / 2;
    const int order = memcmp(callsign, AIRLINE_CODES + 3 * mid, 3);
    if (order == 0) return AIRLINE_NAMES + AIRLINE_AT[mid];
    if (order < 0) high = mid - 1;
    else low = mid + 1;
  }
  return nullptr;
}

}  // namespace airlines
