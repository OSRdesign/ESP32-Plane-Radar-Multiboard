"""Grab screenshots from a board running the screenshot firmware.

    pio run -e shot_cyd -t upload --upload-port COM5
    python tools/screenshot.py COM5            # needs pyserial and Pillow

Pictures go to docs/images/. Flash the normal firmware again afterwards.
"""
import pathlib
import sys
import time

import serial
from PIL import Image

OUT = pathlib.Path(__file__).resolve().parent.parent / "docs" / "images"
SCALE = 2

# file name, commands to reach the screen
SHOTS = [
    ("radar", ["t0", "o0", "r"]),
    ("details", ["d"]),
    ("list", ["l"]),
    ("settings", ["s"]),
    ("radar-green", ["t1"]),
    ("radar-contrast", ["t2"]),
    ("radar-portrait", ["t0", "o1"]),
]


def line(port):
    return port.readline().decode("ascii", "replace").strip()


def wait_for(port, text, timeout=10):
    end = time.time() + timeout
    while time.time() < end:
        if line(port) == text:
            return
    raise RuntimeError(f"no {text} from the board")


def command(port, text):
    port.write((text + "\n").encode())
    wait_for(port, "OK")


def rgb(value):
    r, g, b = value >> 11 & 31, value >> 5 & 63, value & 31
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)


def capture(port):
    port.write(b"c\n")
    image = None
    while True:
        words = line(port).split()
        if not words:
            raise RuntimeError("capture timed out")
        if words[0] == "BEGIN":
            image = Image.new("RGB", (int(words[1]), int(words[2])))
        elif words[0] == "AREA":
            x, y, w, h = map(int, words[1:])
            data = port.read(w * h * 2)
            if len(data) != w * h * 2:
                raise RuntimeError("pixels lost")
            part = Image.new("RGB", (w, h))
            part.putdata([rgb(data[i] | data[i + 1] << 8) for i in range(0, len(data), 2)])
            image.paste(part, (x, y))
        elif words[0] == "END":
            wait_for(port, "OK")
            return image


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    port = serial.Serial()
    port.port, port.baudrate, port.timeout = sys.argv[1], 921600, 5
    port.dtr = port.rts = False
    port.open()
    port.rts = True  # restart the board
    time.sleep(0.15)
    port.rts = False
    wait_for(port, "READY")
    OUT.mkdir(parents=True, exist_ok=True)
    for name, commands in SHOTS:
        for text in commands:
            command(port, text)
        picture = capture(port)
        picture = picture.resize((picture.width * SCALE, picture.height * SCALE), Image.NEAREST)
        picture.save(OUT / f"{name}.png")
        print("saved", name)


if __name__ == "__main__":
    main()
