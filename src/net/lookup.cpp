#include "lookup.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <SD.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#ifdef BOARD_CORE2
#include <mbedtls/platform.h>
#endif

#include "../hal/hal.h"
#include "../version.h"

// The CYD has no PSRAM: a secure connection needs about 45 KB in one block and it only has 35-55 KB free while the
// feed runs, so with the lookups on it hung after a few taps. They are off there (no task, no memory used, and the
// lookup code is dropped from its small firmware). Set to 1 to try again.
#ifdef BOARD_CYD
#define LOOKUP_ENABLED 0
#else
#define LOOKUP_ENABLED 1
#endif

// Photos need PSRAM, which the CYD lacks: leave the decoder out of its (small) firmware.
#ifdef BOARD_CYD
#define LOOKUP_PHOTOS 0
#else
#define LOOKUP_PHOTOS 1
#endif

#if LOOKUP_PHOTOS
// stb_image decodes the progressive JPEGs Planespotters serves (the LovyanGFX decoder only reads baseline ones).
// Its buffers go to PSRAM.
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_MALLOC(sz) heap_caps_malloc(sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define STBI_REALLOC(p, sz) heap_caps_realloc(p, sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define STBI_FREE(p) heap_caps_free(p)
#define STB_IMAGE_IMPLEMENTATION
#include "third_party/stb_image.h"
#endif
namespace lookup {
namespace {

constexpr char AGENT[] = "PlaneRadar/2.0 (+https://github.com/OSRdesign/ESP32-Plane-Radar-Multiboard)";
constexpr char DIR[] = "/planeradar";
constexpr char INDEX[] = "/planeradar/index.txt";
constexpr int KEEP = 100;                   // planes kept on the SD card
constexpr uint32_t MAX_AGE_S = 24 * 3600;   // Planespotters allows caching their answers for 24 h
constexpr size_t MAX_IMAGE_BYTES = 250000;
constexpr int CACHE_VERSION = 3;  // 3: aircraft fields added

// Pictures downloaded for the photo page are also written to the SD card, so opening a plane again does not
// download it again. The folder is emptied at every boot. NOTE: the Planespotters terms say images must not be
// written to storage; this is a deliberate choice of the project owner. Set to 0 to keep pictures in RAM only.
#ifndef PHOTO_SD_CACHE
#define PHOTO_SD_CACHE 1
#endif
constexpr char IMG_DIR[] = "/planeradar/img";

extern "C" const uint8_t rootca_crt_bundle_start[] asm("_binary_x509_crt_bundle_start");
extern "C" const uint8_t rootca_crt_bundle_end[] asm("_binary_x509_crt_bundle_end");

SemaphoreHandle_t lock = nullptr, wake = nullptr;
Result result = {};
char thumbUrl[128] = "";
uint32_t generation = 0;
int boxW = 200, boxH = 133;  // the picture is shrunk to fit this, set by loadImage()
uint32_t imageGeneration = 0;  // bumped when the picture is released, so a late download is dropped

struct Pending {
  bool lookup = false, image = false;
  char hex[8] = "", callsign[9] = "", reg[10] = "";
  uint32_t utc = 0;
  Target prefetch = {};
  bool isPrefetch = false;
} pending;

lgfx::LGFX_Sprite* sprite = nullptr;
lv_image_dsc_t dsc = {};

struct Guard {
  Guard() { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(lock); }
};

// ---- SD cache: one small text file per plane, and an index that keeps the newest KEEP ----

void path(char* out, size_t size, const char* hex) { snprintf(out, size, "%s/%s.txt", DIR, hex); }

// Fills the result from the file. False when there is none or it is older than 24 hours.
bool loadCache(fs::FS* fs, const char* hex, uint32_t utc, Result& r, char* thumb, size_t thumbSize) {
  if (!utc) return false;  // without the time the age is unknown
  char file[40];
  path(file, sizeof(file), hex);
  File f = fs->open(file, FILE_READ);
  if (!f) return false;
  uint32_t saved = 0;
  int version = 0;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    const int eq = line.indexOf('=');
    if (eq < 1) continue;
    const String k = line.substring(0, eq), v = line.substring(eq + 1);
    if (k == "v") version = v.toInt();
    else if (k == "t") saved = v.toInt();
    else if (k == "rs") r.route = static_cast<Part>(v.toInt());
    else if (k == "oc") strlcpy(r.originCode, v.c_str(), sizeof(r.originCode));
    else if (k == "on") strlcpy(r.originCity, v.c_str(), sizeof(r.originCity));
    else if (k == "dc") strlcpy(r.destCode, v.c_str(), sizeof(r.destCode));
    else if (k == "dn") strlcpy(r.destCity, v.c_str(), sizeof(r.destCity));
    else if (k == "mf") strlcpy(r.manufacturer, v.c_str(), sizeof(r.manufacturer));
    else if (k == "md") strlcpy(r.model, v.c_str(), sizeof(r.model));
    else if (k == "ow") strlcpy(r.owner, v.c_str(), sizeof(r.owner));
    else if (k == "rg") strlcpy(r.registration, v.c_str(), sizeof(r.registration));
    else if (k == "ps") r.photoInfo = static_cast<Part>(v.toInt());
    else if (k == "pg") strlcpy(r.photographer, v.c_str(), sizeof(r.photographer));
    else if (k == "pl") strlcpy(r.link, v.c_str(), sizeof(r.link));
    else if (k == "pu") strlcpy(thumb, v.c_str(), thumbSize);
    else if (k == "pw") r.imageW = v.toInt();
    else if (k == "ph") r.imageH = v.toInt();
  }
  f.close();
  return version == CACHE_VERSION && saved && utc >= saved && utc - saved <= MAX_AGE_S;
}

void saveCache(fs::FS* fs, const Result& r, const char* thumb, uint32_t utc) {
  if (!utc) return;
  if (!fs->exists(DIR)) fs->mkdir(DIR);
  char file[40];
  path(file, sizeof(file), r.hex);
  File f = fs->open(file, FILE_WRITE);
  if (!f) return;
  f.printf("v=%d\nt=%u\nrs=%d\noc=%s\non=%s\ndc=%s\ndn=%s\nmf=%s\nmd=%s\now=%s\nrg=%s\nps=%d\npg=%s\npl=%s\npu=%s\npw=%d\nph=%d\n", CACHE_VERSION, (unsigned)utc,
           (int)r.route, r.originCode, r.originCity, r.destCode, r.destCity, r.manufacturer, r.model, r.owner,
           r.registration, (int)r.photoInfo, r.photographer, r.link,
           thumb, r.imageW, r.imageH);
  f.close();

  // Newest last; drop the oldest entries beyond KEEP.
  String list[KEEP + 2];
  int n = 0;
  File in = fs->open(INDEX, FILE_READ);
  if (in) {
    while (in.available() && n < KEEP + 1) {
      String line = in.readStringUntil('\n');
      line.trim();
      if (line.length() && line != r.hex) list[n++] = line;
    }
    in.close();
  }
  list[n++] = r.hex;
  int first = 0;
  while (n - first > KEEP) {
    char old[40];
    const String evicted = list[first++];
    path(old, sizeof(old), evicted.c_str());
    fs->remove(old);
    char pic[48];
    snprintf(pic, sizeof(pic), "%s/%s.jpg", IMG_DIR, evicted.c_str());
    fs->remove(pic);
  }
  File out = fs->open(INDEX, FILE_WRITE);
  if (out) {
    for (int i = first; i < n; ++i) out.println(list[i]);
    out.close();
  }
}

// ---- network ----

#ifdef BOARD_CORE2
// The Core2 has no free internal block large enough for the buffers of a secure connection: the large
// ones go to PSRAM. Small ones stay in internal RAM, which is faster.
void* tlsCalloc(size_t count, size_t size) {
  if (count * size >= 4096) {
    void* p = heap_caps_calloc(count, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p) return p;
  }
  return heap_caps_calloc(count, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
#endif

void secure(NetworkClientSecure& client) {
  client.setCACertBundle(rootca_crt_bundle_start, rootca_crt_bundle_end - rootca_crt_bundle_start);
  client.setTimeout(8);
}

// GET a JSON answer. status is the HTTP code, 0 when there was no answer.
bool getJson(const char* url, JsonDocument& doc, const JsonDocument& filter, int& status) {
  NetworkClientSecure client;
  secure(client);
  HTTPClient http;
  http.setUserAgent(AGENT);
  http.setTimeout(8000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, url)) return false;
  status = http.GET();
  bool ok = false;
  if (status == 200) {
    const String body = http.getString();
    ok = !deserializeJson(doc, body, DeserializationOption::Filter(filter));
  }
  http.end();
  return ok;
}

bool validCallsign(const char* cs) {
  size_t n = strlen(cs);
  if (n < 3) return false;
  for (size_t i = 0; i < n; ++i)
    if (!isalnum(static_cast<unsigned char>(cs[i]))) return false;
  return true;
}

// "BOEING" becomes "Boeing"; mixed-case text is left alone.
void tidy(char* text) {
  bool lower = false;
  for (const char* c = text; *c; ++c)
    if (islower(static_cast<unsigned char>(*c))) lower = true;
  if (lower) return;
  bool start = true;
  for (char* c = text; *c; ++c) {
    const unsigned char u = *c;
    if (isalpha(u)) {
      *c = start ? toupper(u) : tolower(u);
      start = false;
    } else {
      start = (*c == ' ' || *c == '-');
    }
  }
}

void fillRoute(JsonObject fr, Result& r) {
  if (fr.isNull() || !fr["origin"]["iata_code"].is<const char*>()) {
    r.route = Part::None;  // unknown callsign
    return;
  }
  strlcpy(r.originCode, fr["origin"]["iata_code"] | "", sizeof(r.originCode));
  strlcpy(r.originCity, fr["origin"]["municipality"] | "", sizeof(r.originCity));
  strlcpy(r.destCode, fr["destination"]["iata_code"] | "", sizeof(r.destCode));
  strlcpy(r.destCity, fr["destination"]["municipality"] | "", sizeof(r.destCity));
  r.route = Part::Found;
}

void routeFilter(JsonDocument& filter, const char* parent) {
  filter["response"][parent]["origin"]["iata_code"] = true;
  filter["response"][parent]["origin"]["municipality"] = true;
  filter["response"][parent]["destination"]["iata_code"] = true;
  filter["response"][parent]["destination"]["municipality"] = true;
}

// Route from the callsign alone (used when the aircraft itself is unknown).
void fetchRoute(const char* callsign, Result& r) {
  char url[96];
  snprintf(url, sizeof(url), "https://api.adsbdb.com/v0/callsign/%s", callsign);
  JsonDocument filter;
  routeFilter(filter, "flightroute");
  JsonDocument doc;
  int status = 0;
  const bool ok = getJson(url, doc, filter, status);
  if (status == 404) r.route = Part::None;
  else if (!ok) r.route = Part::Failed;
  else fillRoute(doc["response"]["flightroute"], r);
}

// The aircraft (maker, model, owner, registration) and, with a callsign, its route in one request.
void fetchAircraft(const char* hex, const char* callsign, Result& r) {
  char key[10];
  strlcpy(key, hex, sizeof(key));
  for (char* c = key; *c; ++c) *c = toupper(*c);
  char url[112];
  if (callsign[0]) snprintf(url, sizeof(url), "https://api.adsbdb.com/v0/aircraft/%s?callsign=%s", key, callsign);
  else snprintf(url, sizeof(url), "https://api.adsbdb.com/v0/aircraft/%s", key);
  JsonDocument filter;
  filter["response"]["aircraft"]["type"] = true;
  filter["response"]["aircraft"]["manufacturer"] = true;
  filter["response"]["aircraft"]["registered_owner"] = true;
  filter["response"]["aircraft"]["registration"] = true;
  routeFilter(filter, "flightroute");
  JsonDocument doc;
  int status = 0;
  const bool ok = getJson(url, doc, filter, status);
  if (status == 404) {  // aircraft not in their database; the route may still be
    if (callsign[0]) fetchRoute(callsign, r);
    else r.route = Part::None;
    return;
  }
  if (!ok) {
    r.route = Part::Failed;
    return;
  }
  JsonObject ac = doc["response"]["aircraft"];
  strlcpy(r.manufacturer, ac["manufacturer"] | "", sizeof(r.manufacturer));
  strlcpy(r.model, ac["type"] | "", sizeof(r.model));
  strlcpy(r.owner, ac["registered_owner"] | "", sizeof(r.owner));
  strlcpy(r.registration, ac["registration"] | "", sizeof(r.registration));
  tidy(r.manufacturer);
  fillRoute(doc["response"]["flightroute"], r);
}

bool fetchPhotoInfo(const char* kind, const char* key, Result& r, char* thumb, size_t thumbSize) {
  char url[96];
  snprintf(url, sizeof(url), "https://api.planespotters.net/pub/photos/%s/%s", kind, key);
  JsonDocument filter;
  JsonObject f = filter["photos"][0].to<JsonObject>();
  f["thumbnail"]["src"] = true;
  f["thumbnail"]["size"] = true;
  f["thumbnail_large"]["src"] = true;
  f["thumbnail_large"]["size"] = true;
  f["link"] = true;
  f["photographer"] = true;
  JsonDocument doc;
  int status = 0;
  if (!getJson(url, doc, filter, status)) {
    r.photoInfo = Part::Failed;
    return false;
  }
  JsonObject p = doc["photos"][0];
  if (p.isNull() || !p["thumbnail"]["src"].is<const char*>()) {
    r.photoInfo = Part::None;
    return true;
  }
  // The large one (420x280) is shrunk to the screen later; the small one is the fallback.
  JsonObject t = p["thumbnail_large"]["src"].is<const char*>() ? p["thumbnail_large"] : p["thumbnail"];
  strlcpy(thumb, t["src"] | "", thumbSize);
  strlcpy(r.link, p["link"] | "", sizeof(r.link));
  strlcpy(r.photographer, p["photographer"] | "", sizeof(r.photographer));
  r.imageW = t["size"]["width"] | 200;
  r.imageH = t["size"]["height"] | 133;
  r.photoInfo = (r.link[0] && r.photographer[0]) ? Part::Found : Part::None;  // credit and link are required
  return true;
}

void freeImage() {
  if (sprite) {
    sprite->deleteSprite();
    delete sprite;
    sprite = nullptr;
  }
  dsc = {};
}

// ---- short forms and the prefetch queue ----

constexpr int BRIEFS = 64, QUEUE = 48;
constexpr uint32_t RETRY_FAILED_MS = 120000;
#ifdef BOARD_CORE2
constexpr int MIN_HEAP_FOR_TLS = 16000;  // the large buffers are in PSRAM (see tlsCalloc)
#else
constexpr int MIN_HEAP_FOR_TLS = 45000;  // largest free block needed to open an HTTPS connection
#endif
Brief briefs[BRIEFS] = {};
Target queued[QUEUE];
int queuedCount = 0;
uint32_t queuedUtc = 0;

void remember(const Result& x) {
  Guard g;
  int slot = -1;
  for (int i = 0; i < BRIEFS; ++i)
    if (!strcmp(briefs[i].hex, x.hex)) slot = i;
  if (slot < 0) {
    for (int i = 0; i < BRIEFS && slot < 0; ++i)
      if (!briefs[i].hex[0]) slot = i;
  }
  if (slot < 0) {  // table full: replace the oldest
    slot = 0;
    for (int i = 1; i < BRIEFS; ++i)
      if (briefs[i].stamp < briefs[slot].stamp) slot = i;
  }
  Brief& b = briefs[slot];
  strlcpy(b.hex, x.hex, sizeof(b.hex));
  b.route = x.route;
  strlcpy(b.originCode, x.originCode, sizeof(b.originCode));
  strlcpy(b.destCode, x.destCode, sizeof(b.destCode));
  strlcpy(b.manufacturer, x.manufacturer, sizeof(b.manufacturer));
  strlcpy(b.model, x.model, sizeof(b.model));
  b.stamp = millis();
}

// Route and aircraft of one plane in sight, from the SD card or the network. True when it used the network.
bool doPrefetch(const Target& t, uint32_t utc) {
  if (ESP.getMaxAllocHeap() < MIN_HEAP_FOR_TLS) return false;  // retried with the next batch
  fs::FS* sd = hal::storage();
  Result x = {};
  strlcpy(x.hex, t.hex, sizeof(x.hex));
  char thumb[sizeof(thumbUrl)] = "";
  if (sd && loadCache(sd, t.hex, utc, x, thumb, sizeof(thumb)) && x.route != Part::Idle && x.route != Part::Loading) {
    remember(x);
    return false;
  }
  x = {};
  strlcpy(x.hex, t.hex, sizeof(x.hex));
  x.route = Part::Loading;
  remember(x);  // known from here on: the next batch must not queue it again
  fetchAircraft(t.hex, validCallsign(t.callsign) ? t.callsign : "", x);
  remember(x);
  if (sd && x.route != Part::Failed) saveCache(sd, x, "", utc);  // photo info stays unfetched (Idle)
  return true;
}

void doLookup(const Pending& req) {
  fs::FS* sd = hal::storage();
  Result r = {};
  strlcpy(r.hex, req.hex, sizeof(r.hex));
  r.route = r.photoInfo = Part::Loading;
  r.image = Part::Idle;
  char thumb[sizeof(thumbUrl)] = "";
  uint32_t gen;
  {
    Guard g;
    gen = generation;
    freeImage();
    result = r;
    thumbUrl[0] = 0;
  }
  auto current = [&] {
    Guard g;
    return gen == generation;
  };
  auto publish = [&](const Result& x) {
    Guard g;
    if (gen != generation) return;
    const Part keepImage = result.image;
    result = x;
    result.image = keepImage;
    strlcpy(thumbUrl, thumb, sizeof(thumbUrl));
  };

  bool haveAircraft = false;
  if (sd && loadCache(sd, req.hex, req.utc, r, thumb, sizeof(thumb)) && r.route != Part::Idle &&
      r.route != Part::Loading) {
    r.image = Part::Idle;
    remember(r);
    if (r.photoInfo != Part::Idle && r.photoInfo != Part::Loading) {  // everything is on the card
      publish(r);
      return;
    }
    // A prefetched plane: route and aircraft are known, the photo info is not.
    r.photoInfo = Part::Loading;
    publish(r);
    haveAircraft = true;
  }
  if (!haveAircraft) {
    // Not cached: start again from a clean result (a stale file may have filled some fields).
    r = {};
    strlcpy(r.hex, req.hex, sizeof(r.hex));
    thumb[0] = 0;
    r.route = r.photoInfo = Part::Loading;
    r.image = Part::Idle;
    fetchAircraft(req.hex, validCallsign(req.callsign) ? req.callsign : "", r);
    remember(r);
    publish(r);
    if (!current()) return;
  }

  char key[10];
  strlcpy(key, req.hex, sizeof(key));
  for (char* c = key; *c; ++c) *c = toupper(*c);
  fetchPhotoInfo("hex", key, r, thumb, sizeof(thumb));
  if (r.photoInfo == Part::None && req.reg[0]) fetchPhotoInfo("reg", req.reg, r, thumb, sizeof(thumb));
  publish(r);
  if (!current()) return;

  // Failures are not cached, so the next visit tries again.
  if (sd && r.route != Part::Failed && r.photoInfo != Part::Failed) saveCache(sd, r, thumb, req.utc);
}

#if LOOKUP_PHOTOS
void doImage() {
  char url[sizeof(thumbUrl)], hex[8];
  int w, h, bw, bh;
  uint32_t gen;
  {
    Guard g;
    if (result.photoInfo != Part::Found || !thumbUrl[0] || sprite) return;
    strlcpy(url, thumbUrl, sizeof(url));
    strlcpy(hex, result.hex, sizeof(hex));
    bw = boxW;
    bh = boxH;
    w = result.imageW;
    h = result.imageH;
    gen = imageGeneration;
    result.image = Part::Loading;
  }
  Part outcome = Part::Failed;
  uint8_t* buffer = nullptr;
  lgfx::LGFX_Sprite* made = nullptr;
  int length = 0;
  fs::FS* sd = PHOTO_SD_CACHE ? hal::storage() : nullptr;
  char cached[48] = "";
  if (sd) snprintf(cached, sizeof(cached), "%s/%s.jpg", IMG_DIR, hex);
  do {
    if (sd) {  // seen before since the last boot
      File f = sd->open(cached, FILE_READ);
      if (f && f.size() > 0 && f.size() <= MAX_IMAGE_BYTES) {
        length = f.size();
        buffer = static_cast<uint8_t*>(heap_caps_malloc(length, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (buffer && f.read(buffer, length) != length) {
          heap_caps_free(buffer);
          buffer = nullptr;
        }
      }
      if (f) f.close();
    }
    if (!buffer) {
      length = 0;
      NetworkClientSecure client;
      secure(client);
      HTTPClient http;
      http.setUserAgent(AGENT);
      http.setTimeout(8000);
      http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
      if (!http.begin(client, url)) break;
      const int status = http.GET();
      length = http.getSize();
      if (status != 200 || length <= 0 || length > static_cast<int>(MAX_IMAGE_BYTES)) {
        http.end();
        break;
      }
      buffer = static_cast<uint8_t*>(heap_caps_malloc(length, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
      if (!buffer) {
        http.end();
        break;
      }
      WiFiClient* stream = http.getStreamPtr();
      int got = 0;
      uint32_t last = millis();
      while (got < length && millis() - last < 8000 && (http.connected() || stream->available())) {
        const int n = stream->readBytes(buffer + got, length - got);
        if (n > 0) {
          got += n;
          last = millis();
        } else {
          delay(5);
        }
      }
      http.end();
      if (got != length) break;
      if (sd) {
        if (!sd->exists(DIR)) sd->mkdir(DIR);
        if (!sd->exists(IMG_DIR)) sd->mkdir(IMG_DIR);
        File f = sd->open(cached, FILE_WRITE);
        if (f) {
          f.write(buffer, length);
          f.close();
        }
      }
    }
    made = new lgfx::LGFX_Sprite();
    {
      int dw = 0, dh = 0, comps = 0;
      uint8_t* rgb = stbi_load_from_memory(buffer, length, &dw, &dh, &comps, 3);
      if (!rgb) break;
      made->setColorDepth(16);
      made->setPsram(true);
      // Shrink to fit the box (never enlarge), averaging the source pixels under each new one.
      float f = 1.0f;
      if (dw * bh < bw * dh) f = static_cast<float>(bh) / dh;
      else f = static_cast<float>(bw) / dw;
      if (f > 1.0f) f = 1.0f;
      const int ow = dw * f > 1 ? static_cast<int>(dw * f) : 1, oh = dh * f > 1 ? static_cast<int>(dh * f) : 1;
      const bool made_ok = made->createSprite(ow, oh);
      if (made_ok) {
        // LovyanGFX keeps 16-bit pixels big-endian.
        uint8_t* out = static_cast<uint8_t*>(made->getBuffer());
        for (int y = 0; y < oh; ++y) {
          const int y0 = y * dh / oh, y1 = ((y + 1) * dh / oh > y0 ? (y + 1) * dh / oh : y0 + 1);
          for (int x = 0; x < ow; ++x) {
            const int x0 = x * dw / ow, x1 = ((x + 1) * dw / ow > x0 ? (x + 1) * dw / ow : x0 + 1);
            uint32_t sr = 0, sg = 0, sb = 0;
            for (int yy = y0; yy < y1; ++yy)
              for (int xx = x0; xx < x1; ++xx) {
                const uint8_t* px = rgb + (yy * dw + xx) * 3;
                sr += px[0];
                sg += px[1];
                sb += px[2];
              }
            const uint32_t n = (y1 - y0) * (x1 - x0);
            const uint16_t v = (((sr / n) & 0xF8) << 8) | (((sg / n) & 0xFC) << 3) | ((sb / n) >> 3);
            out[(y * ow + x) * 2] = v >> 8;
            out[(y * ow + x) * 2 + 1] = v & 0xFF;
          }
        }
        w = ow;
        h = oh;
      }
      stbi_image_free(rgb);
      if (!made_ok) break;
    }
    outcome = Part::Found;
  } while (false);
  if (buffer) heap_caps_free(buffer);

  Guard g;
  if (outcome == Part::Found && gen == imageGeneration && !sprite) {
    sprite = made;
    made = nullptr;
    dsc = {};
    dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc.header.cf = LV_COLOR_FORMAT_RGB565_SWAPPED;  // LovyanGFX keeps 16-bit pixels big-endian
    dsc.header.w = w;
    dsc.header.h = h;
    dsc.header.stride = w * 2;
    dsc.data = static_cast<const uint8_t*>(sprite->getBuffer());
    dsc.data_size = w * h * 2;
    result.imageW = w;
    result.imageH = h;
    result.image = Part::Found;
  } else if (gen == imageGeneration) {
    result.image = Part::Failed;
  }
  if (made) {
    made->deleteSprite();
    delete made;
  }
}

#else
void doImage() {}
#endif

// Mounts the SD card and empties the picture cache (pictures only live until the next boot). Done on the lookup
// task, so a slow or stuck card can never hold up the screen.
void prepareStorage() {
  fs::FS* card = hal::storage();
  Serial.printf("[lookup] SD card: %s\n", card ? "mounted" : "none");
  if (!PHOTO_SD_CACHE || !card) return;
  File dir = card->open(IMG_DIR);
  if (dir && dir.isDirectory()) {
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
      char file[64];
      snprintf(file, sizeof(file), "%s/%s", IMG_DIR, f.name());
      f.close();
      card->remove(file);
    }
  }
  if (dir) dir.close();
}

void task(void*) {
  prepareStorage();
  for (;;) {
    xSemaphoreTake(wake, portMAX_DELAY);
    for (;;) {
      Pending req;
      {
        Guard g;
        if (pending.lookup) {
          req = pending;
          pending.lookup = false;
        } else if (pending.image) {
          pending.image = false;
          req.image = true;
        } else if (queuedCount > 0) {
          req.prefetch = queued[0];
          req.isPrefetch = true;
          req.utc = queuedUtc;
          memmove(&queued[0], &queued[1], (queuedCount - 1) * sizeof(Target));
          --queuedCount;
        } else {
          break;
        }
      }
      if (req.isPrefetch) {
        const bool network = WiFi.status() == WL_CONNECTED && doPrefetch(req.prefetch, req.utc);
        vTaskDelay(pdMS_TO_TICKS(network ? 1500 : 20));  // go easy on the service, and let the UI and feed run
        continue;
      }
      if (WiFi.status() != WL_CONNECTED) {
        Guard g;
        if (req.lookup) result.route = result.photoInfo = Part::Failed;
        if (req.image) result.image = Part::Failed;
        continue;
      }
      if (req.lookup) doLookup(req);
      else doImage();
    }
  }
}

}  // namespace

bool photosSupported() { return LOOKUP_PHOTOS && psramFound(); }

void begin() {
  if (!LOOKUP_ENABLED || lock) return;  // without the lock every other call does nothing
#ifdef BOARD_CORE2
  if (psramFound()) mbedtls_platform_set_calloc_free(tlsCalloc, heap_caps_free);
#endif
  lock = xSemaphoreCreateMutex();
  wake = xSemaphoreCreateBinary();
  xTaskCreatePinnedToCore(task, "lookup", 16384, nullptr, 1, nullptr, 0);
}

void request(const char* hex, const char* callsign, const char* reg, uint32_t utcNow) {
  if (!lock) return;
  {
    Guard g;
    static uint32_t lastTry = 0;
    // Same aircraft: nothing to do, except to retry a failure after a pause.
    if (!strcmp(result.hex, hex) && result.route != Part::Idle) {
      const bool failed = result.route == Part::Failed || result.photoInfo == Part::Failed;
      if (!failed || millis() - lastTry < 30000) return;
    }
    if (pending.lookup && !strcmp(pending.hex, hex)) return;
    lastTry = millis();
    ++generation;
    freeImage();
    result = {};
    strlcpy(result.hex, hex, sizeof(result.hex));
    result.route = result.photoInfo = Part::Loading;
    pending.lookup = true;
    pending.image = false;
    strlcpy(pending.hex, hex, sizeof(pending.hex));
    strlcpy(pending.callsign, strcmp(callsign, hex) ? callsign : "", sizeof(pending.callsign));
    strlcpy(pending.reg, reg, sizeof(pending.reg));
    pending.utc = utcNow;
  }
  xSemaphoreGive(wake);
}

void prefetch(const Target* list, int count, uint32_t utcNow) {
  if (!lock) return;
  {
    Guard g;
    queuedCount = 0;
    queuedUtc = utcNow;
    const uint32_t now = millis();
    for (int i = 0; i < count && queuedCount < QUEUE; ++i) {
      bool known = !strcmp(result.hex, list[i].hex) || !strcmp(pending.hex, list[i].hex);
      for (int k = 0; k < BRIEFS && !known; ++k)
        if (!strcmp(briefs[k].hex, list[i].hex))
          known = briefs[k].route != Part::Failed || now - briefs[k].stamp < RETRY_FAILED_MS;
      if (!known) queued[queuedCount++] = list[i];
    }
  }
  if (queuedCount > 0) xSemaphoreGive(wake);
}

bool brief(const char* hex, Brief& out) {
  if (!lock) return false;
  Guard g;
  for (int i = 0; i < BRIEFS; ++i)
    if (!strcmp(briefs[i].hex, hex) && briefs[i].route != Part::Idle && briefs[i].route != Part::Loading) {
      out = briefs[i];
      return true;
    }
  return false;
}

void loadImage(int maxW, int maxH) {
  if (!lock || !photosSupported()) return;
  {
    Guard g;
    if (sprite || result.image == Part::Loading) return;
    pending.image = true;
    boxW = maxW;
    boxH = maxH;
  }
  xSemaphoreGive(wake);
}

void release() {
  if (!lock) return;
  Guard g;
  ++imageGeneration;
  freeImage();
  if (result.image == Part::Found || result.image == Part::Loading) result.image = Part::Idle;
}

Result get() {
  if (!lock) return {};
  Guard g;
  return result;
}

const lv_image_dsc_t* image() {
  if (!lock) return nullptr;
  Guard g;
  return sprite ? &dsc : nullptr;
}

}  // namespace lookup
