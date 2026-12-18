#!/bin/sh
# Flash only the app partition of the JC3248W535C, keeping Wi-Fi and settings (NVS).
# firmware.factory.bin would erase them. Use the factory image only for a first install or a full reset.
# Usage: tools/flash_app_jc3248.sh <path/to/firmware.bin> [COMport]
BIN="${1:?path to firmware.bin}"; PORT="${2:-COM36}"
PYTHONUTF8=1 PYTHONIOENCODING=utf-8 "C:/Users/osrde/.platformio/penv/Scripts/python.exe" \
  "C:/Users/osrde/.platformio/packages/tool-esptoolpy/esptool.py" \
  --chip esp32s3 -p "$PORT" -b 460800 write-flash 0x10000 "$BIN"
