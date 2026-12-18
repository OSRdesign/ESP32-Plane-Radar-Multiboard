#include "feed.h"

#include <WiFi.h>
#include <math.h>
#include <string.h>

#include "../core/watchlist.h"
#include "../geo.h"
#include "http.h"
#include "tar1090_parse.h"

namespace feed {
namespace {

constexpr uint32_t FETCH_INTERVAL_MS = 5000;
constexpr uint16_t HTTP_TIMEOUT_MS = 4500;
constexpr uint32_t KEEP_DATA_MS = 30000;  // planes stay (greyed) this long without new data
constexpr int TRAIL_STEP = 8;             // 80 m: shorter moves add no trail point
constexpr uint32_t RETRY_MS[] = {10000, 15000, 30000, 60000};

config::Settings cfg;
SemaphoreHandle_t lock = nullptr;
Snapshot shared;       // guarded by lock
uint32_t version = 0;  // guarded by lock
Snapshot work;         // owned by the task
volatile bool paused = false;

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

// Emergencies and watched aircraft are never crowded out by nearer ones.
bool important(const char* squawk, const char* hex) { return isEmergency(squawk) || watchlist::contains(hex); }

// Keeps the planes sorted by distance and drops the farthest ordinary one when full.
void collect(const Aircraft& a, void* context) {
  Snapshot& s = *static_cast<Snapshot*>(context);
  if (a.seenPosSec > STALE_POSITION_SEC) return;
  // No distance limit here: the list shows every aircraft with a position. The radar itself only draws
  // what is inside the range the user picked (never beyond MAX_RANGE_KM).
  const float d = haversineKm(cfg.lat, cfg.lon, a.lat, a.lon);
  int i = s.count;
  if (i == MAX_PLANES) {
    int drop = i - 1;
    while (drop >= 0 && important(s.planes[drop].squawk, s.planes[drop].hex)) --drop;
    if (drop < 0 || (d >= s.planes[drop].distanceKm && !important(a.squawk, a.hex))) return;
    memmove(&s.planes[drop], &s.planes[drop + 1], (MAX_PLANES - drop - 1) * sizeof(Plane));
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
  p.speedKt = a.speedKt;
  p.seenPosSec = a.seenPosSec;
  p.climbFpm = a.climbFpm;
  strlcpy(p.hex, a.hex, sizeof(p.hex));
  strlcpy(p.squawk, a.squawk, sizeof(p.squawk));
  strlcpy(p.reg, a.reg, sizeof(p.reg));
  strlcpy(p.type, a.type, sizeof(p.type));
  p.trailCount = 0;
}

TrailPoint position(const Plane& p) {
  const float b = p.bearingDeg * DEG_TO_RAD;
  return {static_cast<int16_t>(lroundf(sinf(b) * p.distanceKm * 100)),
          static_cast<int16_t>(lroundf(cosf(b) * p.distanceKm * 100))};
}

// Carries each trail over from the previous data and adds where the aircraft was.
void extendTrails(Snapshot& next, const Snapshot& previous) {
  for (int i = 0; i < next.count; ++i) {
    Plane& p = next.planes[i];
    p.trailCount = 0;
    if (p.distanceKm > MAX_RANGE_KM) continue;  // never drawn, and the trail units only reach about 327 km
    for (int k = 0; k < previous.count; ++k) {
      const Plane& old = previous.planes[k];
      if (strcmp(old.hex, p.hex) != 0) continue;
      if (old.distanceKm > MAX_RANGE_KM) break;
      const TrailPoint was = position(old), now = position(p);
      // The trail starts at the last point left far enough behind.
      const TrailPoint last = old.trailCount ? old.trail[0] : was;
      const bool add = !old.trailCount ? abs(now.east - was.east) + abs(now.north - was.north) >= TRAIL_STEP
                                       : abs(was.east - last.east) + abs(was.north - last.north) >= TRAIL_STEP;
      p.trailCount = 0;
      if (add) p.trail[p.trailCount++] = was;
      for (int t = 0; t < old.trailCount && p.trailCount < TRAIL_POINTS; ++t) p.trail[p.trailCount++] = old.trail[t];
      break;
    }
  }
}

void fail(Link link, int status) {
  work.link = link;
  work.httpStatus = status;
  if (work.dataMs && millis() - work.dataMs > KEEP_DATA_MS) clearPlanes();
}

void fetch() {
  static Snapshot fresh;  // too large for the stack; only replaces work on success
  WiFiClient client;
  const int status = http::get(client, cfg.receiver, cfg.path + "aircraft.json", HTTP_TIMEOUT_MS);
  if (status != 200) {
    fail(Link::NoAnswer, status);
  } else {
    fresh.count = 0;
    fresh.epoch = 0;
    const int total = tar1090::parse(client, collect, &fresh, &fresh.epoch);
    if (total < 0) {
      fail(total == tar1090::NO_MEMORY ? Link::NoMemory : Link::BadData, status);
    } else {
      fresh.link = Link::Online;
      fresh.total = total;
      fresh.attempt = 0;
      fresh.httpStatus = status;
      extendTrails(fresh, work);
      fresh.dataMs = millis() | 1;
      work = fresh;
    }
  }
  client.stop();
  Serial.printf("feed: status %d, %d listed, %d in range, heap %u largest %u\n", status, work.total, work.count,
                ESP.getFreeHeap(), ESP.getMaxAllocHeap());
}

void task(void*) {
  WiFi.mode(WIFI_STA);
  bool wasConnected = false;
  int attempt = 0;
  uint32_t attemptMs = 0, fetchMs = 0;
  for (;;) {
    if (paused) {
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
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
      wasConnected = true;
      if (attempt) {  // just connected
        attempt = 0;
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

void pause(bool value) { paused = value; }

void begin(const config::Settings& settings) {
  if (lock) return;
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
