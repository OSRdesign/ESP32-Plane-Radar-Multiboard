#pragma once
#include <Arduino.h>

#include "../config.h"
#include "../core/snapshot.h"

// Wi-Fi and receiver polling on its own task, so the screen never freezes.
namespace feed {

// Starts the task; later calls do nothing.
void begin(const config::Settings& settings);

// Stops polling and Wi-Fi retries while the settings screens use the radio.
void pause(bool paused);

// Copies the latest data into out. Returns false when nothing changed since the last call.
bool read(Snapshot& out);

}  // namespace feed
