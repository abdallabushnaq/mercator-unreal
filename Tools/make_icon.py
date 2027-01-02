"""Makes the icon of the program from a picture of the bridge of Hauler Heron: python Tools/make_icon.py [PICTURE.png]
Design/icon_bridge.jpg is a frame of a film (look "bridge of Hauler Heron", stage Backing, far 18, yaw 90, pitch 12). PICTURE shows all sizes side by side."""
import os
import sys

from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# the edge of the bridge in the picture, without what is behind it
EDGE = [(175, 40), (728, 40), (806, 82), (822, 165), (846, 403), (883, 440), (877, 598), (874, 655), (822, 678), (790, 698), (718, 708), (183, 708), (118, 698), (60, 680), (33, 650),
        (28, 435), (64, 400), (92, 165), (80, 110)]
SIZES = [256, 128, 64, 48, 40, 32, 24, 20, 16]
TOP, BOTTOM = (255, 178, 58), (236, 112, 20)  # bright, or it disappears in a dark bar of Windows


def icon(size, top=TOP, bottom=BOTTOM):
    """Small ones have a face that fills them, with a dark line around it and brighter windows."""
    big, small = 1024, size <= 48
    back = Image.new("RGB", (1, big))
    for y in range(big):
        back.putpixel((0, y), tuple(a + (b - a) * y // big for a, b in zip(top, bottom)))
    back = back.resize((big, big)).convert("RGBA")
    picture = Image.open(os.path.join(ROOT, "Design", "icon_bridge.jpg")).convert("RGB")
    picture = picture.point([min(255, int(255 * (v / 255) ** (0.62 if small else 0.8) * 1.12)) for v in range(256)] * 3)
    mask = Image.new("L", picture.size, 0)
    ImageDraw.Draw(mask).polygon(EDGE, fill=255)
    box = (28, 40, 884, 709)
    picture, mask = picture.crop(box), mask.crop(box)
    wide = big * (94 if small else 88) // 100
    high = big * 84 // 100 if small else wide * picture.height // picture.width
    at = (big - wide) // 2, (big - high) // 2
    shape = Image.new("L", (big, big), 0)
    shape.paste(mask.resize((wide, high), Image.LANCZOS), at)
    line = shape.filter(ImageFilter.MaxFilter(41 if small else 13))
    back.paste((28, 24, 30), (0, 0), line)
    face = Image.new("RGB", (big, big))
    face.paste(picture.resize((wide, high), Image.LANCZOS), at)
    back.paste(face, (0, 0), shape)
    corners = Image.new("L", (big, big), 0)
    ImageDraw.Draw(corners).rounded_rectangle((0, 0, big - 1, big - 1), big // 7, fill=255)
    back.putalpha(corners)
    done = back.resize((size, size), Image.LANCZOS)
    return done.filter(ImageFilter.UnsharpMask(0.6, 90, 0)) if small else done


if __name__ == "__main__":
    icons = [icon(s) for s in SIZES]
    into = os.path.join(ROOT, "Build", "Windows", "Application.ico")
    os.makedirs(os.path.dirname(into), exist_ok=True)
    icons[0].save(into, sizes=[(s, s) for s in SIZES], append_images=icons[1:])
    print("ICON", sorted(Image.open(into).info["sizes"]))
    if len(sys.argv) > 1:
        sheet = Image.new("RGB", (sum(SIZES) + 10 * len(SIZES), 256), (60, 60, 60))
        x = 0
        for i in icons:
            sheet.paste(i, (x, 0), i)
            x += i.width + 10
        sheet.resize((sheet.width * 2, 512), Image.NEAREST).save(sys.argv[1])
