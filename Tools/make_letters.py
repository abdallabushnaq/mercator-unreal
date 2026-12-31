"""The letters that lie in space (arrows, ways, map): Models/letters.png and Data/letters.json, where each one is in the picture.

python Tools/make_letters.py      then Tools/build.sh yard; AMercatorPath uses them

The letters of the engine are 26 points high and look blurry beside a ship. These are six times finer.
The picture holds distances, not paint: 128 is the edge of a letter, brighter is inside. So the edge stays sharp in every size.
"""
import json
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import distance_transform_edt

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UE = os.environ.get("UE_ROOT", "F:/Epic Games/UE_5.9")
FONT = UE + "/Engine/Content/Slate/Fonts/Roboto-Bold.ttf"
SIZE, HIGH = 2048, 156
FINE = 4      # drawn so many times larger first
REACH = 12    # so many points from the edge the distance ends
GAP = 24      # between two letters, so that they do not mix when the picture gets small

font = ImageFont.truetype(FONT, 1000)
font = ImageFont.truetype(FONT, round(1000 * HIGH * FINE / sum(font.getmetrics())))
sheet, places = np.zeros((SIZE, SIZE), np.uint8), {}
u = v = GAP
for code in [*range(32, 127), *range(160, 256)]:
    wide = max(1, round(font.getlength(chr(code)) / FINE))
    if u + wide + GAP > SIZE:
        u, v = GAP, v + HIGH + GAP
    assert v + HIGH + GAP <= SIZE, "the sheet is full"
    big = Image.new("L", (wide * FINE, HIGH * FINE))
    ImageDraw.Draw(big).text((0, 0), chr(code), 255, font)
    ink = np.pad(np.asarray(big) > 127, 1)  # so that a letter always has an outside
    far = (distance_transform_edt(ink) - distance_transform_edt(~ink))[1:-1, 1:-1] if ink.any() else np.full((HIGH * FINE, wide * FINE), -1e6)
    far = np.clip(far / FINE / REACH, -1, 1).reshape(HIGH, FINE, wide, FINE).mean((1, 3))
    sheet[v:v + HIGH, u:u + wide] = np.round(127.5 + 127.5 * far)
    places[str(code)] = [u, v, wide]
    u += wide + GAP
# the engine takes the numbers of such a picture from alpha
Image.merge("RGBA", [Image.fromarray(sheet)] * 4).save(os.path.join(ROOT, "Models", "letters.png"), optimize=True)
with open(os.path.join(ROOT, "Data", "letters.json"), "w", encoding="utf-8", newline="\n") as f:
    f.write('{"high": %d, "letters": {\n' % HIGH + ",\n".join('"%s": %s' % (k, json.dumps(p)) for k, p in places.items()) + "\n}}\n")
print("LETTERS", len(places), "used", v + HIGH, "of", SIZE)
