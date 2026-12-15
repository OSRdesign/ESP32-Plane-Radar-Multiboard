"""Collect release files and web flasher manifests into dist/ after `pio run`.

    pio run -e cyd -e cyd_invert -e core2
    python tools/package.py

For each board: <board>-update.bin (Wi-Fi update), <board>-full.bin (flash at 0x0, erases
settings) and the separate parts the web flasher writes, which leave settings alone.
"""
import json
import os
import pathlib
import re
import shutil

ROOT = pathlib.Path(__file__).resolve().parent.parent
DIST = ROOT / "dist"
BOARDS = {
    "cyd": "Cheap Yellow Display 2.8 inch (one or two USB ports)",
    "cyd_invert": "Cheap Yellow Display, inverted colours",
    "core2": "M5Stack Core2",
}
CORE = pathlib.Path(os.environ.get("PLATFORMIO_CORE_DIR", pathlib.Path.home() / ".platformio"))
BOOT_APP0 = CORE / "packages" / "framework-arduinoespressif32" / "tools" / "partitions" / "boot_app0.bin"


def main():
    version = re.search(r'FIRMWARE_VERSION\[\] = "([^"]+)"', (ROOT / "src" / "version.h").read_text()).group(1)
    shutil.rmtree(DIST, ignore_errors=True)
    for board, title in BOARDS.items():
        build = ROOT / ".pio" / "build" / board
        out = DIST / board
        out.mkdir(parents=True)
        parts = [("bootloader.bin", 0x1000), ("partitions.bin", 0x8000), ("boot_app0.bin", 0xE000),
                 ("firmware.bin", 0x10000)]
        for name, _ in parts:
            shutil.copy(BOOT_APP0 if name == "boot_app0.bin" else build / name, out / name)
        shutil.copy(build / "firmware.bin", DIST / f"planeradar-{version}-{board}-update.bin")
        shutil.copy(build / "firmware.factory.bin", DIST / f"planeradar-{version}-{board}-full.bin")
        manifest = {
            "name": f"Plane Radar - {title}",
            "version": version,
            "new_install_prompt_erase": True,
            "builds": [{"chipFamily": "ESP32",
                        "parts": [{"path": f"{board}/{name}", "offset": offset} for name, offset in parts]}],
        }
        (DIST / f"manifest-{board}.json").write_text(json.dumps(manifest, indent=2))
    shutil.copy(ROOT / "web" / "index.html", DIST / "index.html")
    print(f"dist/ ready, version {version}")


if __name__ == "__main__":
    main()
