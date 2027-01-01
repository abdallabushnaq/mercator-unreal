"""The most beautiful pictures, for the README and other documents. Tools/build.sh best takes them in 4K into Saved/Best;
`save` makes Screenshots/Best (4K) and docs (small, so that the README opens fast) out of them. `levels` and `names LEVEL` are for build.sh.
"""
import glob
import os
import sys

from PIL import Image

# level, the picture in the game, its name here
BEST = [
    ("Station", "1-station", "station"),
    ("Station", "5-ship", "ship"),
    ("Station", "2-dock", "dock"),
    ("Yard", "r2-flat", "yard-town"),
    ("Yard", "r6-ground", "yard-docks"),
    ("Yard", "r3-city", "yard-city"),
    ("Yard", "r5-outpost", "yard-outpost"),
    ("Yard", "y4b-town-stores", "yard-stores"),
    ("Yard", "y10-power", "yard-power"),
    ("Yard", "g5-braking", "yard-rim"),
    ("Yard", "g3-city", "yard-rings"),
    ("Yard", "t2-map", "yard-map"),
    ("Yard", "v2a-grapple", "yard-arm"),
    ("Yard", "v1-unloading", "yard-unloading"),
    ("Yard", "v1b-tug", "yard-tug"),
    ("Yard", "u2-port", "yard-searchlights"),
    ("Yard", "v4-reactors", "yard-reactors"),
    ("Yard", "v5-drive", "yard-drive"),
    ("Yard", "v7-braking", "yard-braking"),
    ("Yard", "v9-heavy", "yard-heavy"),
    ("Yard", "v2b-undocked","yard-undocking"),
    ("Yard", "s2-towards-sun", "yard-light-and-shadows"),
    ("Yard", "p6-glint", "yard-sun-glints"),
    ("Yard", "p8-glint-far", "yard-solar-wings"),
]
FULL, SMALL, RAW = "Screenshots/Best", "docs", "Saved/Best"


def save():
    os.makedirs(FULL, exist_ok=True)
    os.makedirs(SMALL, exist_ok=True)
    missing = []
    for level, name, title in BEST:
        found = glob.glob("%s/%s/*/%s.png" % (RAW, level, name))
        if len(found) != 1:
            missing.append(name)
            continue
        picture = Image.open(found[0]).convert("RGB")
        picture.save("%s/%s.jpg" % (FULL, title), quality=93, subsampling=0)
        picture.resize((1600, 900), Image.LANCZOS).save("%s/%s.jpg" % (SMALL, title), quality=88)
        print("%s.jpg %d x %d" % (title, *picture.size))
    if missing:
        sys.exit("not taken: " + ", ".join(missing))


if sys.argv[1] == "levels":
    print(" ".join(sorted({b[0] for b in BEST})))
elif sys.argv[1] == "names":
    # the game compares with the beginning of a name, up to its first line
    print("+".join(b[1].split("-")[0] for b in BEST if b[0] == sys.argv[2]))
else:
    save()
