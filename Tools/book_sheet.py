"""Joins the things of all pages of the encyclopedia to one sheet, so that one sees at once which one looks wrong. See book in Tools/build.sh."""
import json
import os

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FOLDER = os.path.join(ROOT, "Screenshots", "Yard", "Book")
WINDOW = (799 / 2560, 249 / 1440, 1801 / 2560, 1252 / 1440)  # where the thing is on the page
TILE, ACROSS = 300, 10


def main():
    with open(os.path.join(ROOT, "Data", "components.json"), encoding="utf-8") as f:
        ids = [c["id"] for c in json.load(f)["components"]]
    pages = [(i, os.path.join(FOLDER, "e-%s.png" % i)) for i in ids]
    missing = [i for i, path in pages if not os.path.exists(path)]
    if missing:
        print("BOOK without a picture:", " ".join(missing))
    pages = [(i, path) for i, path in pages if i not in missing]
    sheet = Image.new("RGB", (ACROSS * TILE, -(-len(pages) // ACROSS) * TILE))
    draw = ImageDraw.Draw(sheet)
    for k, (i, path) in enumerate(pages):
        with Image.open(path) as p:
            box = [round(part * p.size[a % 2]) for a, part in enumerate(WINDOW)]
            at = (k % ACROSS * TILE, k // ACROSS * TILE)
            sheet.paste(p.convert("RGB").crop(box).resize((TILE, TILE), Image.LANCZOS), at)
        draw.text((at[0] + 8, at[1] + 6), i, fill=(255, 190, 90))
    sheet.save(os.path.join(FOLDER, "sheet.jpg"), quality=88)
    print("BOOK %d pages on one sheet" % len(pages))


if __name__ == "__main__":
    main()
