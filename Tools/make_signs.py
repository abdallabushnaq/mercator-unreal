"""The painted signs of the tanks: Models/signs.png, four square cells, white is paint. The material M_Component reads it.

python Tools/make_signs.py        make_shapes.py puts a cell on a ball or a bottle, see painted()

The border of every cell stays empty, so that nothing of its neighbour shows when the picture gets small.
"""
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CELL = 512
# letter, the small number, is it above (an isotope) or below (how many atoms); from left to right, first the upper line
SIGNS = [("O", "2", False), ("H", "2", False), ("H", "2", True)]
FONT = "C:/Windows/Fonts/bahnschrift.ttf"


def sign(letter, number, above):
    large, small = ImageFont.truetype(FONT, 300), ImageFont.truetype(FONT, 160)
    for font in (large, small):
        font.set_variation_by_name("Bold")
    picture = Image.new("L", (CELL * 2, CELL * 2))
    d = ImageDraw.Draw(picture)
    box = d.textbbox((600, 300), letter, large)
    d.text((600, 300), letter, 255, large)
    wide = d.textlength(number, small)
    if above:
        n = d.textbbox((0, 0), number, small)
        d.text((box[0] - wide - 14, box[1] - n[1] - 40), number, 255, small)
    else:
        n = d.textbbox((0, 0), number, small)
        d.text((box[2] + 14, box[3] - n[3] + 40), number, 255, small)
    words = picture.crop(picture.getbbox())
    cell = Image.new("L", (CELL, CELL))
    cell.paste(words, ((CELL - words.width) // 2, (CELL - words.height) // 2))
    assert max(words.size) < CELL * .8, "a sign needs an empty border"
    return cell


sheet = Image.new("L", (CELL * 2, CELL * 2))
for i, what in enumerate(SIGNS):
    sheet.paste(sign(*what), (i % 2 * CELL, i // 2 * CELL))
sheet.convert("RGB").save(os.path.join(ROOT, "Models", "signs.png"))
print("SIGNS", len(SIGNS))
