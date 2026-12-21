# Supported boards

Every board runs the same app code. Board-specific code lives only in `src/hal/board_*.cpp`, chosen
by a build flag set in the board's PlatformIO env. All boards default to a landscape screen (320x240,
or 480x320 on the JC3248W535C); the user can rotate it (also to portrait) from the on-screen menu.

## M5Stack Core2

| Item | Value |
|---|---|
| PlatformIO env | `core2` (board `m5stack-core2`, flag `-DBOARD_CORE2`) |
| MCU | ESP32-D0WDQ6-V3, 16 MB flash, 8 MB PSRAM |
| Display | 2.0" 320x240 IPS (ILI9342C) |
| Touch | FT6336U capacitive |
| Battery | Yes, via the power chip (AXP192 on v1.0, AXP2101 on v1.1; M5Unified handles both); shown as `BAT nn%` |
| Libraries | M5Unified + M5GFX |
| Implementation | `src/hal/board_core2.cpp` |

All pins, power management and touch are handled by M5Unified (`M5.begin()`); the project does not
define any Core2 pins itself.

The secure connections of the online lookups take their large buffers (4 KB and up) from PSRAM, set
up in `src/net/lookup.cpp`: internal RAM has no block large enough for them while the app runs.

## Cheap Yellow Display (ESP32-2432S028 / "2435S028")

| Item | Value |
|---|---|
| PlatformIO env | `cyd` (board `esp32dev`, flag `-DBOARD_CYD`); variant `cyd_invert` |
| MCU | ESP32-WROOM-32 (no PSRAM) |
| Display | 2.8" 320x240 over SPI: ILI9341 (one USB port) or ST7789 (two USB ports), detected at boot |
| Touch | XPT2046 resistive, on its own SPI bus |
| Battery | None; the battery line is hidden |
| SD card | Slot on VSPI: CS 5, SCK 18, MISO 19, MOSI 23 (`hal::storage()`); mounts on the board, but nothing uses it now |
| Flashing app only | `esptool write_flash 0xE000 boot_app0.bin 0x10000 firmware.bin` keeps Wi-Fi and settings. The `boot_app0.bin` part matters: a CYD updated over Wi-Fi boots from its second app slot, and without it the new app is never run |
| Online lookups | Off (`LOOKUP_ENABLED` in `src/net/lookup.cpp`): a secure connection needs about 45 KB in one block, the CYD has 35-55 KB free while running, and the board hung after a few taps with them on. The photo page and decoder are also left out |
| Libraries | LovyanGFX |
| Implementation | `src/hal/board_cyd.cpp` |

### Display (HSPI / `SPI2_HOST`)

| Signal | GPIO |
|---|---|
| SCLK | 14 |
| MOSI | 13 |
| MISO | 12 |
| CS | 15 |
| DC | 2 |
| RST | not connected (-1) |
| Backlight | 21 (PWM) |

### Touch, XPT2046 (VSPI / `SPI3_HOST`, separate from the display bus)

| Signal | GPIO |
|---|---|
| CLK | 25 |
| MOSI | 32 |
| MISO | 39 |
| CS | 33 |
| IRQ | 36 |

The touch chip is driven by software SPI, which leaves VSPI free for the SD slot. `board_cyd.cpp` maps
the raw readings with a separate calibration for each hardware version.

### Hardware versions

The firmware reads the panel ID at boot and prints it on serial, so both versions use the `cyd` env.

| Version | Panel | Status |
|---|---|---|
| Two USB ports | ST7789 (ID `0x8181B3`) | Colours, touch and all four orientations verified |
| One USB port | ILI9341 | Not yet re-tested since auto-detection was added |

The ST7789 version starts with gamma 2.5, as the panel's factory curve looks washed out. Other
presets are under **Settings → Screen → Picture**.

| Problem | What to do |
|---|---|
| Washed-out picture | Try the presets under **Screen → Picture**, or lower the brightness |
| Wrong panel detected | Add `-DCYD_FORCE_ILI9341` or `-DCYD_FORCE_ST7789` to the env's `build_flags` |
| Colours inverted (black shows white) | env `cyd_invert` (flag `-DCYD_INVERT`) |
| Image upside down or mirrored | `-DCYD_ROTATION=n` (0-7) |
| Screen stays dark, serial log OK | Backlight may be on GPIO27: change `cfg.pin_bl` in `src/hal/board_cyd.cpp` |

Run `pio run -e hwcheck_cyd -t upload` to check colours, touch and rotations.

## Guition JC3248W535C (ESP32-S3, 3.5")

| Item | Value |
|---|---|
| PlatformIO env | `jc3248` (board `esp32-s3-devkitc-1`, flag `-DBOARD_JC3248`) |
| Case | A 3D-printed desk case that fits this board: [Thingiverse 7182655](https://www.thingiverse.com/thing:7182655) (photos in the README) |
| MCU | ESP32-S3-WROOM-1, 16 MB flash, 8 MB octal PSRAM (`qio_opi`) |
| Display | 3.5" 320x480 IPS (AXS15231B) over QSPI; the app runs in landscape 480x320 by default |
| Touch | AXS15231B capacitive, I2C address 0x3B (no calibration needed). The chip sometimes answers a read with junk (all `01`, or `FF FF FF FF FF ..`); a real reply starts with `00`. The board code ignores junk, otherwise it looks like a finger held at one spot and typing fails |
| Battery | Single-cell LiPo on the JST connector, read on GPIO5 through a divider (`BAT_DIVIDER` in the board file, 1.67, measured against a multimeter). Percent comes from a LiPo curve; shown like the Core2. Hidden when the pin reads under 2.5 V (no battery). No charge-state signal |
| SD card | TF slot on its own SPI bus: CS 10, MOSI 11, SCK 12, MISO 13 (`hal::storage()`). Mounts on the board; used as the lookup cache |
| Libraries | LovyanGFX (drawing into a PSRAM sprite) + GFX Library for Arduino 1.7.0 (panel driver) |
| Implementation | `src/hal/board_jc3248.cpp` |

### Display (QSPI)

| Signal | GPIO |
|---|---|
| CS | 45 |
| SCK | 47 |
| D0 / D1 / D2 / D3 | 21 / 48 / 40 / 39 |
| RST | not connected |
| Backlight | 1 (PWM) |

### Touch (I2C)

| Signal | GPIO |
|---|---|
| SDA | 4 |
| SCL | 8 |

The controller is read by writing `B5 AB A5 5A 00 00 00 08` and reading 8 bytes: byte 1 is the number
of touches, bytes 2-3 the x and bytes 4-5 the y position (12 bits each) in the panel's portrait
orientation. `board_jc3248.cpp` turns that into the current rotation.

### How drawing works

LovyanGFX has no driver for this controller, and the controller only updates reliably with
whole-frame writes (small updates do not show). So the app draws into a 320x480 sprite in PSRAM
through LovyanGFX, like on the other boards, and `hal::present()` sends the finished frame to the
panel through the GFX Library for Arduino driver. `src/ui/lv_port.cpp` calls it after the last piece
of each LVGL frame. Use library version 1.7.0: 1.6.0 does not compile on Arduino core 3.3.

### Larger screens

Boards with 320 px or more on the short side (this one) use one font size up (`theme::font()`), and
the radar scope grows to fit. Layout code works from `hal::width()` / `hal::height()` and font heights,
never from fixed pixel positions.

### Checks and flashing

- `tools/hwcheck_jc3248` is a standalone test of the raw display and touch driver:
  `pio run -d tools/hwcheck_jc3248 -t upload`.
- `pio run -e hwcheck_jc3248 -t upload` runs the common check through the board code.
- Flashing: the board shows up as a USB serial device (VID 303A, PID 1001). If it is not found, hold
  BOOT while plugging it in. The release `-full.bin` is flashed at `0x0`, as for the other boards.
  A full image (`firmware.factory.bin`, `-full.bin`) erases Wi-Fi and settings. During development flash only
  the app with `tools/flash_app_jc3248.sh <firmware.bin> [port]` (writes `0x10000`) to keep them.
- Status: the raw display and touch were checked on a real board with `tools/hwcheck_jc3248`, and the app
  runs in landscape and portrait. Touch accuracy in the rotated orientations and `hwcheck_jc3248` (the
  common check) have not been verified on the board yet.

## Adding a new board

0. Give it a release name: add it to `BOARDS` in `tools/package.py`, `web/index.html` and the build
   step in `.github/workflows/release.yml`.
1. **Create `src/hal/board_x.cpp`** wrapped in `#ifdef BOARD_X ... #endif`, implementing every
   function declared in `src/hal/hal.h`:
   - `void begin()`: initialise display (default landscape, 320x240), touch, backlight.
   - `void update()`: per-loop housekeeping (may be empty).
   - `lgfx::LovyanGFX& display()`: the drawing surface. LovyanGFX and M5GFX devices derive from
     it, so the shared drawing code works unchanged. A panel LovyanGFX cannot drive may return an
     off-screen sprite instead (see the JC3248W535C).
   - `void present()`: called after a complete frame. Boards that draw straight to the panel leave it
     empty; boards that draw into a buffer send the buffer to the panel here.
   - `int width()` / `int height()`: screen size in the current rotation.
   - `fs::FS* storage()`: the SD card, mounted on first use, or `nullptr` when the board has no slot or no card
     (used for the lookup cache; the app works without it).
   - `int batteryPercent()`: 0-100, or `-1` if the board has no battery gauge (the UI then hides it).
   - `bool touchDown()`: `true` while the screen is touched (no debouncing needed; the caller handles
     gestures).
   - `bool touchPoint(int& x, int& y)`: like `touchDown()` plus coordinates in the current, rotated
     display space.
   - `void setOrientation(int n)` / `int defaultRotation()`: absolute rotation is
     `(defaultRotation() + n) % 4` for user orientation `n` 0..3.
   - `panelName`, `setBrightness` (0 = off), the picture presets, `firmwareTag` (unique per build;
     Wi-Fi updates check it), `setLed`, `beep` and the touch calibration functions.
2. **Include the board's graphics library in `src/hal/hal.h`**: add an
   `#elif defined(BOARD_X)` branch next to the existing `BOARD_CORE2` / `BOARD_CYD` /
   `BOARD_JC3248` ones.
3. **Add an env to `platformio.ini`**:

   ```ini
   [env:x]
   board = <platformio-board-id>
   build_flags = -DBOARD_X
   lib_deps =
       lovyan03/LovyanGFX@1.2.32
       bblanchon/ArduinoJson@7.4.3
   ```

4. **Build** with `pio run -e x` and make sure it compiles without warnings; also rebuild the existing
   envs to check nothing else broke.
5. **Document it**: add a row to the "Supported boards" table in `README.md`, a section in this file
   with its pins and quirks, and the new file in `filemap.md`.

Keep all board specifics inside `board_x.cpp`; the app code in `src/` must stay board-agnostic and
should not hardcode the screen size. Screens with 320 px or more on the short side get larger text
through `theme::font()`; for any other new size check the radar, list and settings pages on the board.
