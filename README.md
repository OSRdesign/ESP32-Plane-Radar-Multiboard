# ESP32 Plane Radar (multi-board)

A live ADS-B radar for ESP32 touchscreen boards. The device joins your Wi-Fi, polls a local
[tar1090](https://github.com/wiedehopf/tar1090)/readsb receiver every 5 seconds, and plots every
aircraft with a position on a round radar display centred on a latitude/longitude you choose. It
runs on the M5Stack Core2 and on the cheap "Cheap Yellow Display" (CYD) ESP32-2432S028 boards from
one PlatformIO project.

## Screenshots

| Radar | Aircraft details | List |
|---|---|---|
| <img src="docs/images/radar.png" width="260" alt="Radar screen"> | <img src="docs/images/details.png" width="260" alt="Aircraft details"> | <img src="docs/images/list.png" width="260" alt="Nearest aircraft list"> |

| Settings | Green scope theme | Portrait |
|---|---|---|
| <img src="docs/images/settings.png" width="260" alt="Settings"> | <img src="docs/images/radar-green.png" width="260" alt="Green scope theme"> | <img src="docs/images/radar-portrait.png" width="195" alt="Radar in portrait"> |

Screens captured from a two-USB CYD with made-up aircraft.

## Features

- Radar with aircraft icons pointing along their track, short trails and colour by altitude; four
  ranges; portrait or landscape.
- Tap an aircraft for its details, or open the list of the nearest ones.
- Full setup on the screen: Wi-Fi, receiver search on your network, radar centre. A phone page is
  there if you prefer typing on a phone.
- Alerts for emergency squawks, watched aircraft and passes overhead.
- Metric, aviation or imperial units; three themes; night dimming, screen sleep and a clock when
  the sky is empty.
- Updates over Wi-Fi from a browser.
- Works fully on your local network: no cloud service or API key.

## Supported boards

| Board | Display / touch | PlatformIO env | Notes |
|---|---|---|---|
| M5Stack Core2 | 2.0" 320x240 IPS, capacitive touch | `core2` | Battery level shown. |
| Cheap Yellow Display ESP32-2432S028 / "2435S028", one or two USB ports | 2.8" 320x240 ILI9341 or ST7789 (detected at boot), XPT2046 resistive touch | `cyd` | One firmware for both versions. |
| CYD with inverted colours | as above | `cyd_invert` | Use if colours look wrong (e.g. black background shows white). |

Pin details and known hardware variants are in [docs/BOARDS.md](docs/BOARDS.md).

## Requirements

- One of the boards above and a USB data cable.
- An ADS-B receiver on the same local network running tar1090 (for example a Raspberry Pi with
  readsb + tar1090, or an ADS-B feeder image that includes it), serving plain HTTP.
- A 2.4 GHz Wi-Fi network (the ESP32 does not support 5 GHz).

## Install

**From the browser** (Chrome or Edge on a computer): open the
[web flasher](https://osrdesign.github.io/ESP32-Plane-Radar-Multiboard/), plug in the board and pick
it. Say no to erasing the device to keep your settings.

**From a download:** each [release](https://github.com/OSRdesign/ESP32-Plane-Radar-Multiboard/releases)
has a `-full.bin` per board, flashed at address `0x0` with esptool. This erases the settings.

**From source** with [PlatformIO](https://platformio.org/):

```sh
git clone https://github.com/OSRdesign/ESP32-Plane-Radar-Multiboard.git
cd ESP32-Plane-Radar-Multiboard
pio run -e cyd -t upload     # or core2, or cyd_invert
```

On Windows, Git must be on your `PATH` or PlatformIO cannot fetch the libraries.

## Update over Wi-Fi

On the radar, open **Settings → About → Update firmware**. The screen shows an address and a one-time
password (user `admin`). Open the address in a browser on the same network and choose the
`-update.bin` file for your board from the latest release. Settings are kept, and a file for another
board is refused. The update page only exists while that screen is open. It uses plain HTTP, so use
it on a network you trust.

## First-boot setup

A new board walks you through setup on its own screen:

1. **Wi-Fi:** pick your network (2.4 GHz) and type the password.
2. **Receiver:** the board searches your network for tar1090 / readsb / dump1090 and lists what it
   finds. You can also type an address such as `192.168.1.50` or `192.168.1.50:8080/data/`.
3. **Radar centre:** taken from your receiver if it publishes it, otherwise type latitude and longitude.
4. **Screen:** choose the orientation and brightness, then **Start radar**.

Prefer a phone? Tap **Phone** on the first screen, scan the QR code to join `PlaneRadar-Setup`
(the password is shown on screen and changes each time) and fill in the form.

## Usage

- **Tap** the screen or the range button: cycle 10 → 25 → 50 → 100 → 10 km.
- **Menu** button (or hold the screen for 5 seconds, then release): settings for Wi-Fi, receiver,
  location, screen orientation and brightness, touch calibration (CYD), and **About** with
  **Erase all settings** (two taps). Changing Wi-Fi, receiver or location restarts the board.
- Each aircraft points along its track and leaves a short trail. Colour shows altitude: orange below
  10,000 ft, teal below 25,000 ft, blue above. A white ring marks one within 2 km.
- **Tap an aircraft** to select it, then tap its card for details. Tap empty space to clear it.
- The **list** button shows the nearest aircraft, sorted by distance or altitude.
- **Settings → Units**: metric, aviation (ft, kt, NM) or imperial.
- **Alerts**: a pop-up for emergency squawks (7500, 7600, 7700) and for aircraft you **Watch** from
  their details (up to 8); the CYD's light flashes when one passes overhead. Sound is off by default
  and needs a speaker on the CYD. Alerts only fire while the radar, list or details are showing.
- **Screen → Theme**: modern dark, green scope or high contrast.
- **Screen → Picture** (CYD): panel presets if the screen looks washed out.
- **Screen → Night and idle**: dim between chosen hours, sleep after 10, 30 or 60 minutes without a
  touch, and show a clock when nothing is in range. Pick your time zone; the time itself comes from
  the receiver.
- **Over head** shows the nearest aircraft with a callsign within 2 km of the radar centre.
- The data refreshes every 5 seconds. If the receiver stops answering, the last planes turn grey and
  disappear after 30 seconds. If Wi-Fi drops, the board keeps retrying.

## Troubleshooting

| Symptom | Fix |
|---|---|
| Colours are wrong (inverted, e.g. white background) on a CYD | Flash the `cyd_invert` env. |
| Screen is mirrored, rotated, blank or shows noise on a CYD | The serial log shows the detected panel; see [docs/BOARDS.md](docs/BOARDS.md) to force the other one. A dark screen can also mean the backlight is on GPIO27. |
| Taps land in the wrong place on a CYD | **Menu → Touch** to calibrate. Press firmly (resistive touch). |
| Menu buttons react at the wrong spot (mirrored or rotated) on a CYD | The touch axes differ on your board variant; see the touch note in [docs/BOARDS.md](docs/BOARDS.md). |
| Status shows **Offline** | The receiver did not answer with valid JSON. Check the IP, that `http://<ip>/tar1090/data/aircraft.json` opens in a browser from the same network, and that the receiver does not require HTTPS. Set it again under **Menu → Receiver**. |
| Stays on "Connecting to Wi-Fi" | Check the name/password and that the network is 2.4 GHz; **Menu → Wi-Fi** to re-enter them. |
| No aircraft shown but receiver online | No aircraft within the current range: tap to increase it, and check the latitude/longitude. |
| Build fails on Windows fetching libraries | Install Git and make sure it is on `PATH`. |
| Washed-out picture on a CYD | **Settings → Screen → Picture**, or lower the brightness. |

## Development

[filemap.md](filemap.md) says where things are and [docs/PLAN_V2.md](docs/PLAN_V2.md) what is done.

```sh
# tests for the code without Arduino dependencies
g++ -std=gnu++17 -Isrc tests/test_core.cpp src/geo.cpp -o test_core && ./test_core
# release files and web flasher in dist/
pio run -e cyd -e cyd_invert -e core2 && python tools/package.py
# new screenshots (then flash the normal firmware again)
pio run -e shot_cyd -t upload && python tools/screenshot.py <port>
```

Pushing a tag such as `v2.0.0` builds, tests, creates the release and publishes the web flasher.
Set `FIRMWARE_VERSION` in `src/version.h` to match.

## Credits

Inspired by [MatixYo's ESP32-Plane-Radar](https://github.com/MatixYo/ESP32-Plane-Radar).
Built with [LovyanGFX](https://github.com/lovyan03/LovyanGFX),
[M5Unified](https://github.com/m5stack/M5Unified),
[LVGL](https://lvgl.io/) and
[ArduinoJson](https://arduinojson.org/).

## License

MIT; see [LICENSE](LICENSE).
