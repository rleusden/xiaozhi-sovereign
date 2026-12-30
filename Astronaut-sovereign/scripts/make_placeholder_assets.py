#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Recreate the neutral placeholder portrait and sounds (needs ffmpeg and
espeak-ng)."""
import math
import struct
import subprocess
from pathlib import Path

from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parent.parent / "assets/characters/placeholder"
RATE = 16000
SOUNDS = {
    "startup": [(523, .14), (659, .14), (784, .14), (1047, .28)],
    "shutdown": [(784, .16), (659, .16), (523, .16), (392, .30)],
    "pairing": [(659, .12), (0, .08), (659, .12), (0, .08), (880, .22)],
    "online": [(784, .12), (1047, .24)],
    "low_battery": [(440, .20), (0, .10), (330, .34)],
}

SPEECH = {"auto_off": "Ik ga zo uit. Druk op de knop als ik aan moet blijven."}


def portrait():
    s = 4
    im = Image.new("RGB", (240 * s, 240 * s), "#0B1026")
    d = ImageDraw.Draw(im)

    def box(x0, y0, x1, y1):
        return [v * s for v in (x0, y0, x1, y1)]

    for i in range(60):
        x, y = (i * 73 + 19) % 240, (i * 131 + 7) % 240
        d.ellipse(box(x, y, x + 1 + i % 2, y + 1 + i % 2), fill="#AEB9E1")
    d.rounded_rectangle(box(70, 160, 170, 250), 26 * s, fill="#D7DCE8")
    d.ellipse(box(54, 44, 186, 176), fill="#EEF1F7")
    d.ellipse(box(68, 62, 172, 158), fill="#27345E")
    d.arc(box(78, 72, 162, 148), 200, 250, fill="#8FA3DE", width=5 * s)
    im.resize((240, 240), Image.LANCZOS).save(OUT / "portrait.png", optimize=True)


def sound(name, notes):
    pcm = bytearray()
    for freq, seconds in notes:
        count = int(RATE * seconds)
        for i in range(count):
            fade = min(1, i / 160, (count - i) / 480)
            pcm += struct.pack("<h", int(9000 * fade * math.sin(2 * math.pi * freq * i / RATE)))
    pcm += bytes(RATE // 10 * 2)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "s16le", "-ar", str(RATE), "-ac", "1", "-i", "-",
                    "-b:a", "48k", "-map_metadata", "-1", "-id3v2_version", "0", "-write_xing", "0",
                    str(OUT / f"{name}.mp3")], input=bytes(pcm), check=True)


def speech(name, text):
    wav = subprocess.run(["espeak-ng", "-v", "nl", "-s", "145", "--stdout", text], capture_output=True, check=True).stdout
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", "-", "-ar", str(RATE), "-ac", "1", "-b:a", "48k",
                    "-map_metadata", "-1", "-id3v2_version", "0", "-write_xing", "0", str(OUT / f"{name}.mp3")],
                   input=wav, check=True)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    portrait()
    for key, value in SOUNDS.items():
        sound(key, value)
    for key, value in SPEECH.items():
        speech(key, value)
    print(f"Placeholder assets written to {OUT}")
