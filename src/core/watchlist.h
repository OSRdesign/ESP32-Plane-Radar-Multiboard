#pragma once

// Aircraft the user wants to be told about, by ICAO hex. Read by the network task
// (to keep them in the data) and changed by the UI.
namespace watchlist {

constexpr int MAX_ENTRIES = 8;

void load();  // from NVS, once at boot
bool contains(const char* hex);
// Adds or removes. Returns false when the list is full.
bool toggle(const char* hex);
int count();
void clear();

}  // namespace watchlist
