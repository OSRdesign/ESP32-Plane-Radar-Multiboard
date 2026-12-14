#include "feed.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <string.h>

#include "../geo.h"
#include "tar1090_parse.h"

namespace feed {
namespace {

constexpr char TAR1090_PATH[] = "/tar1090/data/aircraft.json";
constexpr uint32_t FETCH_INTERVAL_MS = 5000;
constexpr uint16_t HTTP_TIMEOUT_MS = 4500;
constexpr uint32_t KEEP_DATA_MS = 30000;  // planes stay (greyed) this long without new data
constexpr uint32_t RETRY_MS[] = {10000, 15000, 30000, 60000};

config::Settings cfg;
SemaphoreHandle_t lock = nullptr;
Snapshot shared;       // guarded by lock
uint32_t version = 0;  // guarded by lock
Snapshot work;         // owned by the task

void publish() {
  xSemaphoreTake(lock, portMAX_DELAY);
  shared = work;
  ++version;
  xSemaphoreGive(lock);
}

void clearPlanes() {
  work.count = work.total = 0;
  work.dataMs = 0;
}

// Keeps work.planes sorted by distance and drops the farthest when full.
void collect(const Aircraft& a, void* context) {
  Snapshot& s = *static_cast<Snapshot*>(context);
  if (a.seenPosSec > STALE_POSITION_SEC) return;
  const float d = haversineKm(cfg.lat, cfg.lon, a.lat, a.lon);
  if (d > MAX_RANGE_KM) return;
  int i = s.count;
  if (i == MAX_PLANES) {
    if (d >= s.planes[i - 1].distanceKm) return;
    --i;
  } else {
    ++s.count;
  }
  for (; i > 0 && s.planes[i - 1].distanceKm > d; --i) s.planes[i] = s.planes[i - 1];
  Plane& p = s.planes[i];
  p.hasCallsign = a.flight[0] != '\0';
  strlcpy(p.label, p.hasCallsign ? a.flight : a.hex, sizeof(p.label));
  p.distanceKm = d;
  p.bearingDeg = bearingDeg(cfg.lat, cfg.lon, a.lat, a.lon);
  p.trackDeg = a.trackDeg;
  p.altitudeFt = a.altitudeFt;
}

void fail(Link link, int status) {
  work.link = link;
  work.httpStatus = status;
  if (work.dataMs && millis() - work.dataMs > KEEP_DATA_MS) clearPlanes();
}

void fetch() {
  static Snapshot fresh;  // too large for the stack; only replaces work on success
  HTTPClient http;
  http.useHTTP10(true);  // no chunked encoding: the parser reads the raw stream
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  if (!http.begin("http://" + cfg.receiver + TAR1090_PATH)) {
    fail(Link::NoAnswer, 0);
    return;
  }
  const int status = http.GET();
  if (status != HTTP_CODE_OK) {
    fail(Link::NoAnswer, status);
  } else {
    fresh = Snapshot{};
    const int total = tar1090::parse(http.getStream(), collect, &fresh);
    if (total < 0) {
      fail(total == tar1090::NO_MEMORY ? Link::NoMemory : Link::BadData, status);
    } else {
      fresh.link = Link::Online;
      fresh.total = total;
      fresh.dataMs = millis() | 1;
      work = fresh;
    }
  }
  http.end();
  Serial.printf("feed: status %d, %d listed, %d in range, heap %u largest %u\n", status, work.total, work.count,
                ESP.getFreeHeap(), ESP.getMaxAllocHeap());
}

void task(void*) {
  WiFi.mode(WIFI_STA);
  bool wasConnected = false;
  int attempt = 0;
  uint32_t attemptMs = 0, fetchMs = 0;
  for (;;) {
    const uint32_t now = millis();
    if (WiFi.status() != WL_CONNECTED) {
      const uint32_t wait = RETRY_MS[min(attempt, 4) - (attempt > 0)];
      if (attempt == 0 || now - attemptMs >= wait) {
        ++attempt;
        attemptMs = now;
        Serial.printf("feed: Wi-Fi attempt %d\n", attempt);
        WiFi.disconnect();
        WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
        work.attempt = attempt;
        fail(wasConnected ? Link::WifiLost : Link::Connecting, 0);
        publish();
      } else if (work.dataMs && now - work.dataMs > KEEP_DATA_MS) {
        clearPlanes();
        publish();
      }
    } else {
      if (attempt) {  // just connected
        attempt = 0;
        wasConnected = true;
        work.link = Link::Starting;
        publish();
        fetchMs = now - FETCH_INTERVAL_MS;
      }
      if (now - fetchMs >= FETCH_INTERVAL_MS) {
        fetchMs = now;
        fetch();
        publish();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

}  // namespace

void begin(const config::Settings& settings) {
  cfg = settings;
  lock = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(task, "feed", 8192, nullptr, 1, nullptr, 0);
}

bool read(Snapshot& out) {
  static uint32_t seen = 0;
  if (!lock) return false;
  bool changed = false;
  xSemaphoreTake(lock, portMAX_DELAY);
  if (version != seen) {
    seen = version;
    out = shared;
    changed = true;
  }
  xSemaphoreGive(lock);
  return changed;
}

}  // namespace feed
