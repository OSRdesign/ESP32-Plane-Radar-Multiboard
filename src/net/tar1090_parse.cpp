#include "tar1090_parse.h"

#include <ArduinoJson.h>
#include <string.h>

namespace tar1090 {
namespace {

void copyTrimmed(char* dst, size_t size, const char* src) {
  strlcpy(dst, src, size);
  for (size_t n = strlen(dst); n > 0 && dst[n - 1] == ' '; --n) dst[n - 1] = '\0';
}

// Next character that is not white space, left in the stream; -1 after a timeout.
int nextChar(Stream& in) {
  const uint32_t started = millis();
  while (millis() - started < 2000) {
    const int c = in.peek();
    if (c < 0) delay(1);
    else if (isspace(c)) in.read();
    else return c;
  }
  return -1;
}

}  // namespace

int parse(Stream& in, Visitor visit, void* context, uint32_t* now) {
  JsonDocument filter;
  for (const char* key : {"hex", "flight", "lat", "lon", "alt_baro", "gs", "track", "seen_pos",
                          "baro_rate", "squawk", "r", "t"}) filter[key] = true;

  // "now" comes before the list; if it is missing, the search stops at the list's name.
  if (in.findUntil("\"now\"", "\"aircraft\"")) {
    const long seconds = in.parseInt();
    if (now && seconds > 0) *now = static_cast<uint32_t>(seconds);
    if (!in.find("\"aircraft\"")) return BAD_DATA;
  }
  if (!in.find("[")) return BAD_DATA;
  int c = nextChar(in);
  if (c == ']') return 0;  // empty list

  int count = 0;
  JsonDocument doc;
  for (;;) {
    const DeserializationError error = deserializeJson(doc, in, DeserializationOption::Filter(filter));
    if (error) return error == DeserializationError::NoMemory ? NO_MEMORY : BAD_DATA;
    ++count;
    if (doc["lat"].is<double>() && doc["lon"].is<double>()) {
      Aircraft a{};
      copyTrimmed(a.hex, sizeof(a.hex), doc["hex"] | "");
      copyTrimmed(a.flight, sizeof(a.flight), doc["flight"] | "");
      a.lat = doc["lat"];
      a.lon = doc["lon"];
      a.altitudeFt = doc["alt_baro"] | 0;  // the string "ground" becomes 0
      a.speedKt = doc["gs"] | 0.0f;
      a.trackDeg = doc["track"] | 0.0f;
      a.seenPosSec = doc["seen_pos"] | 0.0f;
      a.climbFpm = doc["baro_rate"] | 0;
      copyTrimmed(a.squawk, sizeof(a.squawk), doc["squawk"] | "");
      copyTrimmed(a.reg, sizeof(a.reg), doc["r"] | "");
      copyTrimmed(a.type, sizeof(a.type), doc["t"] | "");
      visit(a, context);
    }
    // A cut-off answer must not pass for a short list.
    c = nextChar(in);
    if (c == ']') return count;
    if (c != ',') return BAD_DATA;
    in.read();
  }
}

}  // namespace tar1090
