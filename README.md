# ESP32 Plane Radar (multi-board)

A live ADS-B radar for ESP32 touchscreen boards. The device joins your Wi-Fi, polls a local
[tar1090](https://github.com/wiedehopf/tar1090)/readsb receiver every 5 seconds, and plots every
aircraft with a position on a round radar display centred on a latitude/longitude you choose. It
runs on the M5Stack Core2, the cheap "Cheap Yellow Display" (CYD) ESP32-2432S028 boards and the
Guition JC3248W535C (3.5") from one PlatformIO project.

## Screenshots

### In use

A Guition JC3248W535C in a 3D-printed case (model: [Thingiverse 7182655](https://www.thingiverse.com/thing:7182655)),
showing real flights over a local receiver, with the Green scope theme.

| Radar with the selected aircraft | Aircraft details | Nearest aircraft |
|---|---|---|
| <img src="docs/images/jc3248-in-use-radar.jpg" width="300" alt="JC3248W535C showing the radar and a selected aircraft with its route and model"> | <img src="docs/images/jc3248-in-use-details.jpg" width="300" alt="JC3248W535C showing the aircraft details with route, model and operator"> | <img src="docs/images/jc3248-in-use-list.jpg" width="300" alt="JC3248W535C showing the list of nearest aircraft with their routes"> |

The card on the radar and the details page show the route (airports), the aircraft model and the operator; the
list shows each aircraft's route. The details page also has a **Photo** button (photographer credit and a QR code
to the full-size picture, from Planespotters.net).

<img src="docs/images/jc3248-case-back.jpg" width="420" alt="Back of the 3D-printed case with the SD card slot">

### Screens (JC3248W535C, 480x320)

| Radar | Aircraft details | List |
|---|---|---|
| <img src="docs/images/jc3248-radar.png" width="300" alt="Radar screen"> | <img src="docs/images/jc3248-details.png" width="300" alt="Aircraft details"> | <img src="docs/images/jc3248-list.png" width="300" alt="Nearest aircraft list"> |

| Settings | Green scope theme | Portrait |
|---|---|---|
| <img src="docs/images/jc3248-settings.png" width="300" alt="Settings"> | <img src="docs/images/jc3248-radar-green.png" width="300" alt="Green scope theme"> | <img src="docs/images/jc3248-radar-portrait.png" width="200" alt="Radar in portrait"> |

Languages: English and French (Settings > About > Language), here in French.

| Radar | Aircraft details | Settings |
|---|---|---|
| <img src="docs/images/jc3248-radar-fr.png" width="300" alt="Radar screen in French"> | <img src="docs/images/jc3248-details-fr.png" width="300" alt="Aircraft details in French"> | <img src="docs/images/jc3248-settings-fr.png" width="300" alt="Settings in French"> |

These screens are drawn by the real firmware with made-up aircraft, so the route, model and photo lookups
(which need the network) are not in them; the photos above show those.

### Screens (CYD, 320x240)

| Radar | Aircraft details | List |
|---|---|---|
| <img src="docs/images/radar.png" width="260" alt="Radar screen"> | <img src="docs/images/details.png" width="260" alt="Aircraft details"> | <img src="docs/images/list.png" width="260" alt="Nearest aircraft list"> |

| Settings | Green scope theme | Portrait |
|---|---|---|
| <img src="docs/images/settings.png" width="260" alt="Settings"> | <img src="docs/images/radar-green.png" width="260" alt="Green scope theme"> | <img src="docs/images/radar-portrait.png" width="195" alt="Radar in portrait"> |

Captured from a two-USB CYD with made-up aircraft (the CYD has no online lookups and stays in English).

## Features

- Radar with aircraft icons pointing along their track, short trails and colour by altitude; four
  ranges; portrait or landscape. Planes glide between two updates of the receiver (JC3248W535C only: on the CYD and the Core2 it made touch sluggish).
- Altitude, with climb or descent, under each callsign (can be switched off); arrows on the rim for
  planes just outside the range; the airline named from the callsign, without any online service.
- Tap an aircraft for its details, or open the list of the nearest aircraft that have a position
  (48, or 20 on the CYD), including those beyond the radar's largest range. The count on the radar is
  every aircraft your receiver lists, with or without a position.
- Full setup on the screen: Wi-Fi, receiver search on your network, radar centre. A phone page is
  there if you prefer typing on a phone.
- Alerts for emergency squawks, watched aircraft and passes overhead.
- Metric, aviation or imperial units; three themes; night dimming, screen sleep and a clock when
  the sky is empty.
- The data refreshes every 5 seconds. If the receiver stops answering, the last planes turn grey and
  disappear after 30 seconds. If Wi-Fi drops, the board keeps retrying.
- Updates over Wi-Fi from a browser.
- English or French (Settings > About > Language); the setup and update web pages follow. More languages
  can be added, see [docs/LANGUAGES.md](docs/LANGUAGES.md). The CYD stays in English (no room).
- Route and aircraft details: origin and destination airports, manufacturer, model and operator
  (from [adsbdb.com](https://www.adsbdb.com)), and a photo with its photographer credit and a QR
  code to the full-size picture (from [Planespotters.net](https://www.planespotters.net); boards with
  PSRAM). They are looked up in the background for every plane in sight, and the last 100 are kept on
  the SD card for 24 hours where the board has a card. Not on the CYD: it has too little memory.
- The radar itself works fully on your local network with no cloud service or API key. The online
  lookups above are extra, need no key, and the app works without them.

## Supported boards

| Board | Display / touch | PlatformIO env | Notes |
|---|---|---|---|
| M5Stack Core2 | 2.0" 320x240 IPS, capacitive touch | `core2` | Battery level shown. |
| Cheap Yellow Display ESP32-2432S028 / "2435S028", one or two USB ports | 2.8" 320x240 ILI9341 or ST7789 (detected at boot), XPT2046 resistive touch | `cyd` | One firmware for both versions. No online lookups (not enough RAM for the secure connections). |
| CYD with inverted colours | as above | `cyd_invert` | Use if colours look wrong (e.g. black background shows white). |
| Guition JC3248W535C (ESP32-S3) | 3.5" 480x320 IPS (AXS15231B, QSPI), capacitive touch | `jc3248` | Larger text; needs the PSRAM it has. Battery level, SD card cache and photos. |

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
pio run -e cyd -t upload     # or core2, cyd_invert, or jc3248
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

- **Range button** (the pill showing the range): cycle 10 → 25 → 50 → 100 → 10 km. Tapping the radar itself selects an aircraft, or clears the selection; it does not change the range.
- **Menu** button (or hold the screen for 5 seconds, then release): settings for Wi-Fi, receiver,
  location, screen orientation and brightness, touch calibration (CYD), and **About** with
  **Erase all settings** (two taps). Changing Wi-Fi, receiver or location restarts the board.
- Each aircraft points along its track and leaves a short trail. Colour shows altitude: orange below
  10,000 ft, teal below 25,000 ft, blue above. A white ring marks one within 3 km. A small arrow on
  the rim is a plane up to 1.6 times the range away; tap it to select it.
- **Tap an aircraft** to select it, then tap its card for details. Tap empty space to clear it.
- The **list** button shows the nearest aircraft, sorted by distance or altitude.
- **Settings → Units**: metric, aviation (ft, kt, NM) or imperial.
- **Settings → About → Language**: English or Français (Core2 and JC3248W535C).
- **Alerts**: a pop-up for emergency squawks (7500, 7600, 7700) and for aircraft you **Watch** from
  their details (up to 8); the CYD's light flashes when one passes overhead. Sound is off by default
  and needs a speaker on the CYD. Alerts only fire while the radar, list or details are showing.
- **Screen → Theme**: modern dark, green scope or high contrast, and altitude labels on or off.
- **Screen → Picture** (CYD): panel presets if the screen looks washed out.
- **Screen → Night and idle**: dim between chosen hours, sleep after 10, 30 or 60 minutes without a
  touch, and show a clock when nothing is in range. Pick your time zone; the time itself comes from
  the receiver.
- **Over head** shows the nearest aircraft with a callsign within 3 km of the radar centre.
- **Route and aircraft**: the card for a selected (or overhead) aircraft shows its route and model on
  larger screens, the details page shows route, aircraft, operator and a **Photo** button, and the list
  shows the route of each aircraft. **Photo** opens the picture with the photographer's name;
  **Full size (QR code)** shows a code to scan with a phone. Aircraft the services do not know simply
  show nothing extra.

## Online lookups

The radar needs only your receiver. When the board also has internet access it asks two free
services, without a key, about the aircraft it shows:

- [adsbdb.com](https://www.adsbdb.com): route (from the callsign) and aircraft (from the ICAO hex).
- [Planespotters.net](https://www.planespotters.net/photo/api): a photo by ICAO hex or registration.

What is sent is the aircraft's hex code, callsign or registration, and a `User-Agent` that names this
project's repository. Nothing about you or your location is sent, but the services see your internet address like any website would. There is no switch to turn the
lookups off yet; unplugging the internet or blocking the two hosts at your router does it.

Planespotters' rules are followed: the photographer is credited next to the photo, the picture links
back through a QR code (the link is used unchanged), requests carry an identifying `User-Agent`,
answers are kept for at most 24 hours, and the data is not used for machine learning. Their terms say
pictures must not be written to storage; this project keeps downloaded thumbnails on the SD card
until the next boot as a cache, which is the project owner's choice. Set `PHOTO_SD_CACHE` to `0` in
`src/net/lookup.cpp` to keep photos in RAM only.

The cache is on the SD card (JC3248W535C): one small file per aircraft under `/planeradar`,
the newest 100 kept. A card is optional; without one the lookups are repeated after a restart.

## Troubleshooting

| Symptom | Fix |
|---|---|
| Colours are wrong (inverted, e.g. white background) on a CYD | Flash the `cyd_invert` env. |
| Screen is mirrored, rotated, blank or shows noise on a CYD | The serial log shows the detected panel; see [docs/BOARDS.md](docs/BOARDS.md) to force the other one. A dark screen can also mean the backlight is on GPIO27. |
| Taps land in the wrong place on a CYD | **Menu → Touch** to calibrate. Press firmly (resistive touch). |
| Menu buttons react at the wrong spot (mirrored or rotated) on a CYD | The touch axes differ on your board variant; see the touch note in [docs/BOARDS.md](docs/BOARDS.md). |
| Status shows **Offline** | The receiver did not answer with valid JSON. Check the IP, that `http://<ip>/tar1090/data/aircraft.json` opens in a browser from the same network, and that the receiver does not require HTTPS. Set it again under **Menu → Receiver**. |
| Stays on "Connecting to Wi-Fi" | Check the name/password and that the network is 2.4 GHz; **Menu → Wi-Fi** to re-enter them. |
| No aircraft shown but receiver online | No aircraft within the current range: tap the range button to increase it, and check the latitude/longitude. |
| No route, model or photo | The board needs internet access (not only the receiver), and the services do not know every aircraft or callsign. Photos need a board with PSRAM. |
| Build fails on Windows fetching libraries | Install Git and make sure it is on `PATH`. |
| Washed-out picture on a CYD | **Settings → Screen → Picture**, or lower the brightness. |

## Development

[filemap.md](filemap.md) says where things are and [docs/PLAN_V2.md](docs/PLAN_V2.md) what is done.

```sh
# tests for the code without Arduino dependencies
g++ -std=gnu++17 -Isrc tests/test_core.cpp src/geo.cpp src/core/airlines.cpp -o test_core && ./test_core
# release files and web flasher in dist/
pio run -e cyd -e cyd_invert -e core2 -e jc3248 && python tools/package.py
# new screenshots (then flash the normal firmware again)
pio run -e shot_cyd -t upload && python tools/screenshot.py <port>
pio run -e shot_jc3248   # flash it with tools/flash_app_jc3248.sh, then:
python tools/screenshot.py <port> jc3248
# translations: list what is missing in each language
python tools/check_i18n.py
```

Pushing a tag such as `v2.1.0` builds, tests, creates the release and publishes the web flasher.
Set `FIRMWARE_VERSION` in `src/version.h` to match.

## Credits

Inspired by [MatixYo's ESP32-Plane-Radar](https://github.com/MatixYo/ESP32-Plane-Radar).
Built with [LovyanGFX](https://github.com/lovyan03/LovyanGFX),
[M5Unified](https://github.com/m5stack/M5Unified),
[LVGL](https://lvgl.io/),
[ArduinoJson](https://arduinojson.org/) and
[stb_image](https://github.com/nothings/stb) (public domain, decodes the photos).
The case in the photos is the 3D-printed model [Thingiverse 7182655](https://www.thingiverse.com/thing:7182655)
(see that page for its designer and licence).
Routes and aircraft data: [adsbdb.com](https://www.adsbdb.com). Photos:
[Planespotters.net](https://www.planespotters.net), each by its photographer. The text font is
Montserrat (SIL Open Font License); its accented letters were generated with
[lv_font_conv](https://github.com/lvgl/lv_font_conv).
Airline names shown from the callsign: [OpenFlights](https://openflights.org/data.php) airline
database, [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/); the generated
table `src/core/airlines_data.h` is under that licence, not MIT.

## License

MIT; see [LICENSE](LICENSE).
