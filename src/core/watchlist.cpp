#include "watchlist.h"

#include <Arduino.h>
#include <string.h>

#include "../config.h"

namespace watchlist {
namespace {

char entries[MAX_ENTRIES][8];
int used = 0;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

int indexOf(const char* hex) {
  for (int i = 0; i < used; ++i) {
    if (strcmp(entries[i], hex) == 0) return i;
  }
  return -1;
}

void save() {
  String joined;
  for (int i = 0; i < used; ++i) {
    if (i) joined += ',';
    joined += entries[i];
  }
  config::saveWatchlist(joined);
}

}  // namespace

void load() {
  const String joined = config::loadWatchlist();
  used = 0;
  int from = 0;
  while (from < static_cast<int>(joined.length()) && used < MAX_ENTRIES) {
    int to = joined.indexOf(',', from);
    if (to < 0) to = joined.length();
    if (to > from) strlcpy(entries[used++], joined.substring(from, to).c_str(), sizeof(entries[0]));
    from = to + 1;
  }
}

bool contains(const char* hex) {
  portENTER_CRITICAL(&mux);
  const bool found = indexOf(hex) >= 0;
  portEXIT_CRITICAL(&mux);
  return found;
}

bool toggle(const char* hex) {
  if (!hex[0]) return false;
  bool changed = true;
  portENTER_CRITICAL(&mux);
  const int i = indexOf(hex);
  if (i >= 0) {
    memmove(entries[i], entries[i + 1], (used - i - 1) * sizeof(entries[0]));
    --used;
  } else if (used < MAX_ENTRIES) {
    strlcpy(entries[used++], hex, sizeof(entries[0]));
  } else {
    changed = false;
  }
  portEXIT_CRITICAL(&mux);
  if (changed) save();
  return changed;
}

int count() { return used; }

void clear() {
  portENTER_CRITICAL(&mux);
  used = 0;
  portEXIT_CRITICAL(&mux);
  save();
}

}  // namespace watchlist
