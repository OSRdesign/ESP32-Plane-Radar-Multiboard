#pragma once
#include <Arduino.h>

#include "../config.h"
#include "../core/snapshot.h"

// Wi-Fi and receiver polling on its own task, so the screen never freezes.
namespace feed {

void begin(const config::Settings& settings);

// Copies the latest data into out. Returns false when nothing changed since the last call.
bool read(Snapshot& out);

}  // namespace feed
