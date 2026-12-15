#pragma once
#include <Arduino.h>

// Firmware update from a browser on the same network. Only runs while the Update page is
// open, asks for a one-time password, and refuses firmware built for another board.
namespace ota {

enum class State : uint8_t { Waiting, Receiving, Done, WrongFile, Failed };

// Starts the web server; Wi-Fi must be connected. Returns the password to show.
const String& start();
void stop();
bool active();
void handle();  // call from loop() while active

State state();
size_t received();  // bytes so far
// Called while a file arrives, so the screen can follow (handle() blocks then).
void onProgress(void (*callback)());

}  // namespace ota
