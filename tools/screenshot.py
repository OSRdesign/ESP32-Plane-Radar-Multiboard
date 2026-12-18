"""Grab screenshots from a board running the screenshot firmware.

    pio run -e shot_cyd -t upload --upload-port COM5
    python tools/screenshot.py COM5            # needs pyserial and Pillow

JC3248W535C (480x320, pictures named jc3248-*.png, one pixel per pixel, English and French):
    pio run -e shot_jc3248 ; flash it ; python tools/screenshot.py COM36 jc3248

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


# No About page here: it shows the saved Wi-Fi name and receiver address.
JC3248 = [
    ("radar", ["g0", "t0", "o0", "r"]),
    ("details", ["d"]),
    ("list", ["l"]),
    ("settings", ["s"]),
    ("language", ["L"]),
    ("radar-green", ["t1"]),
    ("radar-portrait", ["t0", "o1"]),
    ("radar-fr", ["o0", "g1", "r"]),
    ("details-fr", ["d"]),
    ("list-fr", ["l"]),
    ("settings-fr", ["s"]),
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
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    shots, scale, prefix = SHOTS, SCALE, ""
    if len(sys.argv) == 3:
        if sys.argv[2] != "jc3248":
            sys.exit(__doc__)
        shots, scale, prefix = JC3248, 1, "jc3248-"
    port = serial.Serial()
    port.port, port.baudrate, port.timeout = sys.argv[1], 921600, 5
    port.dtr = port.rts = False
    port.open()
    port.rts = True  # restart the board
    time.sleep(0.15)
    port.rts = False
    try:
        wait_for(port, "READY", 4)
    except RuntimeError:  # boards on native USB do not reset here: it is already running
        port.reset_input_buffer()
    OUT.mkdir(parents=True, exist_ok=True)
    for name, commands in shots:
        for text in commands:
            command(port, text)
        picture = capture(port)
        picture = picture.resize((picture.width * scale, picture.height * scale), Image.NEAREST)
        picture.save(OUT / f"{prefix}{name}.png")
        print("saved", name)


if __name__ == "__main__":
    main()
