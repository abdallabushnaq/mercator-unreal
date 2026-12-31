"""Builds the labels and small things on beams and writes them to Models/: beam_detail_water beam_detail_gas beam_detail_power. They wait, see bLabels in MercatorYard.cpp.

blender --background --factory-startup --python-exit-code 1 --python Tools/make_components.py -- PART [--preview FOLDER]

1 unit = 1 m, the middle of the component is at zero, X is along the ship or the spine. A component never leaves the box that Data/components.json
gives it, and what looks open is open. The rules are in DESIGN.md. Boxes, pipes and the baked corners come from Tools/make_station.py.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_station as s
from make_station import X, Y, Z, Flat, Vector, box, pos, text, tube

HALF = 2.75  # of a container
FRAME = 1.7  # half of the field in the middle of a side, where labels and small things are


def detail(kind):
    """Small things on one side of a beam, here the upper one. X is the direction of the beam. The factory puts them only where nothing is attached."""
    w = Flat(Vector((0, 0, HALF)), X, Y)
    put = lambda u, v, a, b, h, m, c=.015: box(w.at(u, v, h / 2), (a, b, h), m, c)
    words = lambda t, u, v, size: text(w, t, u, v, size, -.045, "slate")

    def hatch(u, v, a, b):
        put(u, v, a + .08, b + .08, .012, "slate", .002)
        put(u, v, a, b, .05, "shell")
        for e in (-1, 1):
            put(u + e * (a / 2 - .12), v, .05, .22, .09, "steel", .01)

    def valve(u, v, t):
        tube(pos(w, u, v, 0), pos(w, u, v, .10), .19, "slate", 20)
        tube(pos(w, u, v, .10), pos(w, u, v, .17), .12, "steel", 20)
        words(t, u, v - .36, .17)

    if kind == "water":
        words("WATER", -.72, 1.12, .42)
        for i in range(3):
            valve(-1.2 + i * .55, .35, "W%d" % (i + 1))
        hatch(.85, .75, 1.1, 1.0)
        tube(pos(w, -1.55, -1.25, .1), pos(w, 1.55, -1.25, .1), .05, "steel", 10)
        for u in (-1.4, -.5, .4, 1.3):
            put(u, -1.25, .07, .2, .12, "slate", .01)
        words("MAX 12 BAR", -.85, -.75, .2)
    elif kind == "gas":
        words("GAS", -1.0, 1.12, .42)
        hatch(-.8, .1, 1.3, 1.1)
        for i in range(2):
            valve(.55 + i * .6, .75, "O2" if i == 0 else "N2")
        words("WARNING", .75, -.35, .26)
        words("VENT BEFORE OPENING", .75, -.62, .105)
        for i in range(9):  # a warning band
            put(-1.4 + i * .35, -1.3, .16, .2, .012, "slate", .002)
    else:
        words("POWER", -.75, 1.12, .42)
        put(-.65, -.1, 1.6, 1.2, .03, "slate", .005)
        for i in range(11):
            put(-1.32 + i * .134, -.1, .035, 1.08, .06, "steel", .005)
        put(.95, .55, .75, .6, .18, "slate", .03)
        put(.95, -.25, .75, .6, .12, "shell", .03)
        for i in range(3):
            put(.72 + i * .22, -.9, .1, .1, .05, "glow", .005)
        words("HIGH VOLTAGE", -.75, -1.15, .2)


s.PARTS.update({"beam_detail_" + k: (lambda k=k: detail(k)) for k in ("water", "gas", "power")})
part = sys.argv[sys.argv.index("--") + 1]
s.main()
assert all(abs(v[0]) < FRAME and abs(v[1]) < FRAME and HALF - .12 < v[2] < HALF + .3 for v in s.verts), "leaves its field"
