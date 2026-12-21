# Plane Radar ESP32

ESP32 touchscreen ADS-B radar: polls a local tar1090 `aircraft.json`, plots planes around a configured lat/lon. Multi-board via PlatformIO envs (M5Stack Core2, Cheap Yellow Display ESP32-2432S028 / "2435S028", Guition JC3248W535C).

- Stack: Arduino + PlatformIO, ArduinoJson 7, LovyanGFX (CYD, and as drawing surface on the JC3248W535C with GFX Library for Arduino as its panel driver) / M5Unified+M5GFX (Core2).
- Build: `pio run -e cyd` / `pio run -e core2` / `pio run -e jc3248`. v2 work (LVGL) follows `docs/PLAN_V2.md`. Flash: `pio run -e <env> -t upload`. Lint-ish check: all envs must compile warning-free.
- Docs: `docs/PLAN_V2.md` (design decisions and status), `docs/BOARDS.md` (per board), `filemap.md` (where things live). `docs/SPEC.md` and `docs/PLAN.md` describe version 1 only.

## Conventions
- All app code in `src/` is board-agnostic and draws only through `lgfx::LovyanGFX&` from `hal.h` (`hal::present()` after a frame, for boards that draw into a buffer). Board specifics live ONLY in `src/hal/board_*.cpp` selected by build flag `BOARD_CORE2` / `BOARD_CYD` / `BOARD_JC3248`.
- Screen is 320x240 landscape by default (480x320 on the JC3248W535C) and portrait when the user picks it in the menu (orientation stored in NVS); use `hal::width()/height()`, never hardcode screen sizes in app code. Fonts come from `theme::font(size)` and offsets from `theme::lineHeight()`, so larger screens get larger text; layouts must reproduce the old positions on 320x240.
- Battery: `hal::batteryPercent()` returns -1 when the board has none; UI hides it.
- Never commit Wi-Fi credentials; config is stored in NVS via the captive setup portal.
- `legacy/core2_original.cpp` is the pre-port reference; do not edit or build it.
- Update `filemap.md` when adding/moving files.
- Online lookups (`src/net/lookup.cpp`): route and aircraft from adsbdb.com, photos from Planespotters.net, both without a key, on their own task; the UI only reads `lookup::get()` / `lookup::brief()`. Every request sends the `User-Agent` with the repository URL (never put a personal email in it). Keep to the Planespotters terms: credit the photographer next to the picture, a QR code to the link used unchanged, answers cached at most 24 h, no ML use; photos are decoded in RAM and only cached on the SD card under `PHOTO_SD_CACHE` (a deliberate owner choice, wiped at boot).
- The online lookups are off on the CYD (`LOOKUP_ENABLED`; it hung from lack of RAM for TLS) and photos need PSRAM, so its build leaves that code out. Check the CYD's flash size when adding code. `hal::storage()` is the SD card, null when absent.
- Text from the services can contain accents: use `theme::font()` fonts (they fall back to `src/ui/fonts/`), never the raw `lv_font_montserrat_*`. Regenerate the accent fonts with the command in `src/ui/fonts/README.txt`.
- Every text the user sees is `TR("English")` / `N_("English")` / `{{English}}` (web pages), with the translations in `src/i18n/lang_*.cpp`; run `python tools/check_i18n.py` after changing text. The CYD stays English (`LANGUAGES_ENABLED`). See `docs/LANGUAGES.md`.
- JC3248W535C: flash only the app with `tools/flash_app_jc3248.sh`; the factory image erases Wi-Fi and settings.
- Flashing only the app (to keep settings) on a board that was ever updated over Wi-Fi: it may boot from the second app slot, so a write at 0x10000 changes nothing. Also write `boot_app0.bin` (from `dist/<env>/`) at 0xE000, or read `otadata` at 0xE000 first (sequence number 2 = second slot). Seen on the CYD.
