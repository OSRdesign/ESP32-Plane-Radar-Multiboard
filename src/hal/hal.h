#pragma once
#include <FS.h>

#if defined(BOARD_CORE2)
#include <M5Unified.h>
#elif defined(BOARD_CYD) || defined(BOARD_JC3248)
#include <LovyanGFX.hpp>
#else
#error "Define BOARD_CORE2, BOARD_CYD or BOARD_JC3248"
#endif

namespace hal {
void begin();
void update();
// Drawing surface. Boards whose panel needs whole-frame writes return an off-screen sprite and
// send it to the panel in present(); the others draw straight to the panel.
lgfx::LovyanGFX& display();
// Call after a complete frame has been drawn through display(). No-op on boards that draw directly.
void present();
int width();
int height();
int batteryPercent();  // -1 when no battery
// The SD card file system, mounted on first use. Null when the board has no slot or no card is inserted.
fs::FS* storage();
bool touchDown();
// True while pressed; x/y in the current (rotated) display space.
bool touchPoint(int& x, int& y);
// User orientation n in 0..3: absolute rotation = (defaultRotation() + n) % 4.
void setOrientation(int n);
int defaultRotation();
const char* panelName();  // display controller, for diagnostics
void setBrightness(int percent);
// Picture presets (gamma, panel voltages). begin() applies the default one.
int pictureCount();
int defaultPicture();
// Text identifying this build's board, looked for in an update file before installing it.
const char* firmwareTag();
const char* pictureName(int preset);
void setPicture(int preset);
void setLed(bool red, bool green, bool blue);  // status light; ignored without one
void beep(int frequency, int ms);              // needs a speaker; returns at once

// Calibration of resistive touch panels; capacitive boards return false.
bool canCalibrateTouch();
bool touchRaw(int& x, int& y);  // raw controller readings while pressed
// Fits n targets (screen position in the current rotation, raw reading), applies the result
// and returns it in out. False when the readings make no sense.
bool calibrateTouch(const int* sx, const int* sy, const int* rx, const int* ry, int n, int16_t out[4]);
void setTouchCalibration(const int16_t cal[4]);
void getTouchCalibration(int16_t out[4]);
}  // namespace hal
