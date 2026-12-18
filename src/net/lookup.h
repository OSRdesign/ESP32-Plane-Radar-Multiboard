#pragma once
#include <lvgl.h>
#include <stdint.h>

// Online details of one aircraft: route (adsbdb.com) and a photo (Planespotters.net).
// Runs on its own task so the screen never waits for the network. Results for the last 100 planes are
// kept on the SD card for 24 hours when the board has one. The photo itself is never written to storage
// (Planespotters terms): it is fetched when the photo page opens and freed when it closes.
namespace lookup {

enum class Part : uint8_t { Idle, Loading, Found, None, Failed };

struct Result {
  char hex[8];
  Part route;
  char originCode[5], originCity[20], destCode[5], destCity[20];
  char manufacturer[20], model[28], owner[34], registration[10];  // the aircraft itself, from the same lookup
  Part photoInfo;       // is there a photo for this aircraft
  char photographer[40];
  char link[200];       // photo page, used unchanged
  Part image;           // the picture itself, loaded on demand
  int imageW, imageH;
};

// Short form kept in RAM for every plane looked up, so lists can show it at once.
struct Brief {
  char hex[8];
  Part route;
  char originCode[5], destCode[5];
  char manufacturer[20], model[28];
  uint32_t stamp;
};

// One aircraft in sight, for prefetching.
struct Target {
  char hex[8], callsign[9], reg[10];
};

bool photosSupported();  // needs PSRAM
void begin();
// Looks up route and aircraft for all planes in sight (nearest first) in the background, one request every
// couple of seconds, behind any lookup the user asked for. Photos are never prefetched.
void prefetch(const Target* list, int count, uint32_t utcNow);
// Route and aircraft of a plane that was already looked up. False when not known yet.
bool brief(const char* hex, Brief& out);
// Starts looking up one aircraft; does nothing when it is already loaded or loading.
void request(const char* hex, const char* callsign, const char* reg, uint32_t utcNow);
// Fetches and decodes the photo of the current aircraft, shrunk to fit maxW x maxH.
void loadImage(int maxW, int maxH);
// Frees the picture. Call when it leaves the screen.
void release();
Result get();
// The decoded picture, valid while get().image is Found and until release().
const lv_image_dsc_t* image();

}  // namespace lookup
