#pragma once
#include <Arduino.h>

// Phone setup: a password-protected access point, captive DNS and a form on 192.168.4.1.
// Saving restarts the board.
namespace portal {

constexpr char AP_SSID[] = "PlaneRadar-Setup";

// Starts the portal with a new random password, returned for display.
const String& start();
bool active();
void handle();  // call from loop() while active

}  // namespace portal
