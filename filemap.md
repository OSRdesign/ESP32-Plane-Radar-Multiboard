# File map
CLAUDE.md — agent instructions (short)
filemap.md — this index
README.md — user-facing docs (features, supported boards, wiring/flash, setup, credits)
LICENSE — MIT
platformio.ini — envs: core2, cyd, cyd_invert, jc3248, hwcheck_*, lvcheck_*, shot_cyd; lib deps pinned
.github/workflows/release.yml — build, test; release and web flasher on a tag
include/lv_conf.h — LVGL settings
docs/SPEC.md — design/architecture spec
docs/PLAN.md — task list and status
docs/PLAN_V2.md — v2 plan (LVGL redesign, on-device setup, new features)
docs/BOARDS.md — per-board notes and how to add a new board
docs/images/ — README screenshots (captured from the device; jc3248-* are the JC3248W535C renders and photos of it in use)
tools/screenshot/, tools/screenshot.py — screenshot firmware (envs shot_cyd, shot_jc3248) and capture script
tools/gen_airlines.py — builds the airline table from OpenFlights airlines.dat
src/core/glide.h — estimated plane positions between two answers of the receiver
src/core/airlines.h/.cpp, airlines_data.h — airline name from a callsign, offline (generated data, ODbL)
tools/package.py — release files and web flasher manifests into dist/
web/index.html — browser flasher page
tests/test_core.cpp — host tests (geo, emergency codes, airline names)
legacy/core2_original.cpp — original single-file Core2 sketch (reference only)
src/main.cpp — setup/loop: portal or radar
src/hal/hal.h — board-abstraction interface
src/hal/board_core2.cpp — Core2 impl (M5Unified)
src/hal/board_cyd.cpp — CYD impl (LovyanGFX ILI9341 + XPT2046)
src/hal/board_jc3248.cpp — JC3248W535C impl (PSRAM sprite via LovyanGFX, AXS15231B QSPI panel via GFX Library for Arduino, I2C touch)
src/ui/screens.h — screen entry points
src/ui/radar_screen.cpp — radar, trails, selection, status panel, range and hold gestures
src/ui/aircraft_pages.cpp — aircraft details and nearest-aircraft list
src/ui/format.h — unit formatting and altitude colours
src/ui/alerts.cpp — emergency/watched pop-up, status light, sound
src/ui/options_pages.cpp — units and alert settings
src/ui/display_options.cpp — theme, night/sleep/clock and time zone settings
src/ui/power.cpp — backlight: night dimming and sleep; local time
src/ui/clock_page.cpp — empty-sky clock and day figures
src/ui/picture_page.cpp — panel picture presets, tried live
src/ui/timezones.h — POSIX time zone presets
src/core/units.h — unit system and alert option bits
src/core/watchlist.h/.cpp — watched aircraft (NVS)
src/ui/nav.cpp — page navigation and shared page helpers
src/ui/wifi_pages.cpp — network list, keyboard entry, joining, phone setup with QR code
src/ui/receiver_pages.cpp — receiver search/entry and radar centre
src/ui/settings_pages.cpp — settings grid, screen options, about/erase
src/ui/calibrate_page.cpp — resistive touch calibration
src/net/discover.h/.cpp — find a receiver on the LAN, read its position
src/net/portal.h/.cpp — phone setup: access point, captive DNS, form
src/net/http.h/.cpp — small plain-HTTP GET (no TLS)
src/i18n/ — translations: `i18n.h/.cpp` (TR(), N_(), language list), `lang_en.cpp`, `lang_fr.cpp` (English -> French table); `ui/language_page.cpp` is the chooser; `tools/check_i18n.py` finds missing entries; `docs/LANGUAGES.md`
src/net/lookup.h/.cpp — online route/aircraft (adsbdb.com) and photo (Planespotters.net) lookups on a background task; prefetch for planes in sight; SD cache (100 planes, 24 h)
src/net/third_party/ — stb_image.h (pinned commit, see README.txt there), used to decode photos
src/ui/photo_page.cpp — photo page: picture, credit, QR code to the full-size photo
src/ui/fonts/ — accent fonts (Latin-1 and Latin Extended-A) generated with lv_font_conv; README.txt has the command
tools/flash_app_jc3248.sh — flash only the app partition of the JC3248W535C, keeping Wi-Fi and settings
src/net/feed.h/.cpp — Wi-Fi retries and receiver polling task
src/core/snapshot.h — data handed from the network task to the UI
src/ui/lv_port.h/.cpp — LVGL display, tick, touch, rotation (v2); calls hal::present() after each frame
src/ui/theme.h/.cpp — v2 colours and widget styles; font() picks text sizes for the screen size
src/core/aircraft.h — fixed-size aircraft record
src/net/tar1090_parse.h/.cpp — one-aircraft-at-a-time aircraft.json parser
tools/hwcheck/ — on-device colour, touch and rotation test
tools/hwcheck_jc3248/ — standalone raw display and touch test for the JC3248W535C (own platformio.ini)
tools/lvcheck/ — on-device LVGL and memory test
src/geo.h/.cpp — haversine, bearing
src/config.h/.cpp — NVS settings and input parsing
src/version.h — firmware version
src/net/ota.h/.cpp — firmware update from a browser
src/ui/update_page.cpp — update screen (address, password, progress)
