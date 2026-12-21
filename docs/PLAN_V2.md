# Plane Radar v2 — development plan

Goal: LVGL interface, feature parity, fixes, new features and full on-device setup, on Core2 and both
CYD 2.8" boards (one USB / ILI9341, two USB / ST7789).

UI mockups (canvas): https://claude.ai/artifact/UFTi6P5Tom2WWoJAWPQer8

Status: [ ] todo, [x] done

## Decisions

| Topic | Decision | Reason |
|---|---|---|
| UI library | LVGL 9.x, exact version pinned in Phase 1 | New code base, current API. Plant a Seed uses 8.3; 8.3 is the fallback if the Phase 1 RAM gate fails. |
| Display driver | Keep LovyanGFX (CYD) and M5GFX (Core2); LVGL flushes through `lgfx::LGFX_Device` | HAL stays; board files barely change. |
| CYD envs | One `cyd` env that detects the panel at boot; `-DCYD_FORCE_*` overrides | Method proven in plant-a-seed `firmware-cyd/src/board.h`. |
| Threads | Network on a FreeRTOS task, LVGL on the main loop, data passed as a fixed-size snapshot | Fetch no longer freezes touch or animation. |
| Data model | Fixed array of N aircraft (start N=48, nearest kept), no `String` in the loop | Predictable RAM, no fragmentation. |
| Core2 | Same UI; extras that need PSRAM (HTTPS lookups, map) are Core2-only | CYD has no PSRAM. |

## Layout of the code
```
src/hal/          hal.h + board files (+ backlight, LED, light sensor, beeper; optional per board)
src/app/          state machine, settings (NVS), alerts
src/net/          wifi manager, tar1090 client, receiver discovery, web portal, OTA
src/ui/           theme, lv port, screens/ (radar, detail, list, settings, setup/*)
src/core/         geo, aircraft model, units (no Arduino dependency, unit-testable)
```
Screens size themselves from `hal::width()/height()`; all four orientations stay supported.

## Phases
Each phase ends with every env building warning-free and a check on real hardware.

### 0. Hardware check
- [x] Port panel detection (read ID 0x04), ST7789 start-up sequence and per-panel touch calibration.
- [x] Test sketch (`tools/hwcheck`): passed on the two-USB CYD (ID 0x8181B3), all 4 rotations.
- [ ] Same test on the one-USB CYD. (The Core2 was checked with the full app instead.)
- [x] Pin the `espressif32` platform version (pioarduino 55.03.39).

### 1. LVGL base
- [x] LVGL 9.5.0 port (`src/ui`): one 24-line partial buffer, tick, touch input, rotation.
- [x] Theme: colours, Montserrat sizes, button and card styles.
- [x] Partition table with two OTA slots (CYD `min_spiffs.csv`, Core2 `default_16MB.csv`).
- [x] **Gate passed** (`tools/lvcheck`, two-USB CYD): 156 KB free, largest block 110 KB, 200 aircraft
      parsed one at a time in ~315 ms. Measured with the radio up but not joined to a network and no
      HTTP connection; re-measure with live data in Phase 2.

### 2. Parity and fixes
Code complete and building; **awaiting the check on hardware with live data**.
- [x] Radar screen (landscape and portrait), 4 ranges, tap to cycle, online state, total count,
      overhead callsign (<2 km), battery, orientation, re-run setup with confirmation, web portal.
      Planes point along their track; a Menu button joins the 5 s hold.
- [x] Fix: Wi-Fi retries with back-off; a saved network never drops into the portal.
- [x] Fix: filtered one-aircraft-at-a-time parse; HTTP, memory and data errors reported separately.
- [x] Fix: only changed areas are redrawn.
- [x] Fix: fetch on its own task; positions older than 30 s ignored (`seen_pos`).
- [x] Update `filemap.md`; `menu.*` and `radar.*` removed.
- [x] Heap with live data (two-USB CYD, 94-96 aircraft listed, 25-26 within 100 km): ~168 KB free,
      largest block 110 KB after each fetch.
- [x] Visual and behaviour check on device (two-USB CYD).
- [ ] Watch flash size: the CYD app uses 81% of a 1.9 MB OTA slot. Disable unused LVGL widgets and
      the default theme's extras before Phase 4.

### 3. On-device setup
Done; all envs build, checked on the two-USB CYD.
- [x] First-boot wizard: Wi-Fi scan, keyboard, receiver, location, screen. Resumes at the first
      missing item after a restart.
- [x] Receiver search: usual mDNS names, then the local /24 on ports 80 and 8080
      (`/tar1090/data/`, `/data/`, `/skyaware/data/`); manual `host[:port][/.../data/]` otherwise.
- [x] Location read from `receiver.json` when published (shown for confirmation); typed or by phone
      otherwise.
- [x] Touch calibration for resistive panels, undone after 15 s unless saved.
- [x] Settings screen (Wi-Fi, receiver, location, screen with brightness, touch, about/erase).
      Existing NVS keys are reused; no migration needed.
- [x] Phone portal: captive DNS, random access-point password, join QR code.
- [x] Flash: unused LVGL widgets disabled, HTTPClient replaced by `src/net/http`; CYD app at 75%.
- [x] Check on the two-USB CYD (reported working).
- [x] Build `core2`, `lvcheck_cyd`, `hwcheck_cyd`.
- [x] Check on the Core2 (v1 settings carried over).
- [ ] Check on the one-USB CYD.

### 4. New features (in priority order)
1. [x] Aircraft icons along their track, trails (last 8 moved positions), colour by altitude.
       Checked on the two-USB CYD.
2. [x] Tap an aircraft: card on the radar, then details (altitude, speed, heading, climb, distance,
       bearing, squawk, position age; type and registration when the receiver supplies them).
       Checked on the two-USB CYD.
3. [x] Nearest-aircraft list (20 entries at first; 48 since 2.1.0 on boards with PSRAM), sorted by distance or altitude. Checked on the two-USB CYD.
4. [x] Units: metric, aviation (ft, kt, NM), imperial; range steps follow the unit.
       Checked on the two-USB CYD.
5. [x] Alerts: pop-up for squawk 7500/7600/7700 and watched aircraft (up to 8), light on the CYD
       when one passes overhead, optional sound. Checked on the two-USB CYD (speaker not confirmed).
6. [x] Night dimming between set hours and screen sleep; a touch or an alert wakes it. Time comes
       from the receiver's data. The CYD light sensor is not used. Checked on the two-USB CYD.
7. [x] Themes: modern dark, green scope, high contrast. Sweep animation not done. Checked.
8. [x] Empty-sky clock (nothing within the current range for 1 minute) with today's aircraft count
       and closest pass, kept until restart or midnight. Checked.

CYD flash after Phase 4: 84% of an OTA slot (about 320 KB free).

### 5. Release
- [x] Wi-Fi update from **About → Update firmware**: one-time password, only while the page is open,
      refuses another board's file. Checked on the two-USB CYD.
- [x] Web flasher (`web/`), packaging (`tools/package.py`) and GitHub workflow that builds, tests,
      releases and publishes on a `v*` tag. Not run yet: nothing is pushed.
- [x] README, BOARDS.md, screenshots from the device; unit tests in `tests/`.
- [x] GitHub Pages enabled ("GitHub Actions" source; the `github-pages` environment allows `v*`
      tags), `v2` merged, `v2.0.0` tagged.

CYD flash: 85% of an OTA slot.

### 6. v2.1.0
- [x] Guition JC3248W535C (ESP32-S3, 480x320) board.
- [x] Online route and aircraft lookups (adsbdb.com) and photos (Planespotters.net), off on the CYD.
- [x] French, with a language setting (see [LANGUAGES.md](LANGUAGES.md)). The CYD stays English.

### 7. v2.2.0
- [x] Arrows on the rim for planes up to 1.6 times the range away.
- [x] Altitude and climb or descent under each callsign, with a switch on the theme page.
- [x] Airline name from the callsign, offline (OpenFlights data).
- [x] Gliding planes between two updates, JC3248W535C only: the redraws made touch sluggish on the
      CYD and the Core2.
- [x] The aircraft counter shows every aircraft the receiver lists; 48 are still kept.
- [x] Core2: large TLS buffers in PSRAM, so routes and photos no longer fail for lack of memory.
- [x] Checked on the two-USB CYD, Core2 and JC3248W535C. `cyd_invert` not tested on hardware.

## Later, not scheduled
Map or runway overlay (Core2 first), OpenSky fallback, MQTT / Home Assistant events.

## Risks
| Risk | Mitigation |
|---|---|
| CYD RAM | Phase 1 gate; smaller buffers, lower N, or LVGL 8.3. |
| More than two CYD panel variants | Force-panel build flags; the ID is shown in About and on serial. |
| Subnet scan slow or blocked by the router | mDNS first, progress and cancel, manual entry. |
| SD card later needs VSPI | Move touch to software SPI as plant-a-seed does. |
