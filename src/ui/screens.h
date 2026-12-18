#pragma once
#include <lvgl.h>
#include <time.h>

#include "../core/snapshot.h"

// Screens and navigation between them.
namespace ui {

enum class Page : uint8_t {
  Radar,
  Settings,
  About,
  Display,
  Calibrate,
  WifiList,
  WifiName,
  WifiPassword,
  WifiJoin,
  Phone,
  ReceiverFind,
  ReceiverType,
  Location,
  LocationType,
  Detail,
  List,
  Units,
  Alerts,
  Themes,
  Night,
  TimeZones,
  Picture,
  Update,
  Clock,
  Photo,
  Language,
};

// Opens a page after the current event has been handled.
void go(Page page);

// True during first-time setup: pages lead to the next step instead of back to settings.
bool wizard();
void setWizard(bool on);

// The latest aircraft data, shared by the radar, list and detail pages. UI thread only.
Snapshot& data();
const Plane* findPlane(const char* hex);  // null when not in the data
void dataChanged();                        // call after data() was updated

// Opens the details of one aircraft; Back returns to from.
void showDetails(const char* hex, Page from);

// Alerts: pop-up over any page, status light and sound.
void setAlertOptions(uint8_t bits);
void checkAlerts();  // after new data
void dismissAlert();
void testAlert();

Page currentPage();

// Backlight and clock.
void powerSettingsChanged();  // call at boot and after changing them
void powerTick();             // from loop()
void wake();
void setEpoch(uint32_t utc);
uint32_t utcNow();            // 0 until the receiver gave the time
bool localTime(tm& out);      // false until the receiver gave the time

int planesInRange();          // within the radar's current range
void trackSky();              // after new data: day figures, empty-sky clock

// Page builders, used by go().
void showThemes();
void showNight();
void showTimeZones();
void showClock();
void showUpdate();
void showPicture(bool entering);  // false when only redrawn
void showUnits();
void showAlerts();
void showRadar();
void showSettings();
void showAbout();
void showDisplay();
void showCalibrate();
void showAircraft(Page page);  // Detail, List
void showPhoto();
void showLanguage();  // choose the language, from About
void showWifi(Page page);      // WifiList, WifiName, WifiPassword, WifiJoin, Phone
void showReceiver(Page page);  // ReceiverFind, ReceiverType, Location, LocationType

// ---- helpers shared by the pages ----
lv_obj_t* newScreen();
void showScreen(lv_obj_t* screen);  // loads it and deletes the previous one
// Title with a Back button when back is not null. step (1-4) is shown during setup.
void header(lv_obj_t* screen, const char* title, lv_event_cb_t back, int step = 0);
// Button that opens a page.
lv_obj_t* link(lv_obj_t* parent, int x, int y, int w, int h, const char* text, Page page);
lv_obj_t* primary(lv_obj_t* button);  // accent fill for the main action
// Centred, wrapped text across the screen.
lv_obj_t* paragraph(lv_obj_t* screen, int y, const char* text, const lv_font_t* font, uint32_t color);
// Timer that stops when the screen goes away.
void every(lv_obj_t* screen, uint32_t ms, lv_timer_cb_t callback);
// Message, then restart: used when saved settings must be applied from scratch.
void restartWith(const char* title);

}  // namespace ui
