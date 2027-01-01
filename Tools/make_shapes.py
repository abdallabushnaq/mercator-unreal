"""Makes the base shape of every component: Models/base_<id>.glb. Only the form, no details and no colours yet. See DESIGN.md.

blender --background --factory-startup --python Tools/make_shapes.py -- [ids]        without ids all of them

Every shape stands on its foot: what holds it is below, X runs along the beam. The game turns it, see FAssembly::Stands.
Beams, passages and rooms have no shape of their own. They are put together from the pieces at the end, and their neighbours decide which: FAssembly::Pieces.
"""
import json
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_station as s
from make_station import X, Y, Z, Flat, Vector, frame, strut

UNIT = 1.375
CELL = 4 * UNIT
SHELL, DEEP = "shell", "slate"
SHAPES = {}
PIECES = {}
HALF = CELL / 2


def shape(*ids):
    def keep(f):
        for i in ids:
            SHAPES[i] = f
        return f
    return keep


def piece(name):
    """Models/piece_<name>.glb, seen from the middle of its block. On a side Z looks out; in a line X runs along it."""
    def keep(f):
        PIECES[name] = f
        return f
    return keep


def stands(size, rests=""):
    """Size of a component as it stands: along the beam, across, and away from it. The same rule as in FAssembly::Stands."""
    a = sorted(size)
    if rests == "edge":
        return a[1], a[0], a[2]
    if rests == "long":
        return a[2], a[1], a[0]
    return (a[1], a[2], a[0]) if a[0] < a[1] else (a[0], a[1], a[2])


# ---------------------------------------------------------------- simple bodies; z counts from the foot
def slab(x, y, a, b, z0, z1, m=SHELL, c=.06):
    s.box(frame(Vector((x, y, (z0 + z1) / 2)), X, Y, Z), (a, b, z1 - z0), m, c, .5)


def taper(low, high, z0, z1, m=SHELL, x=0, y=0, shift=0):
    """A body with straight walls that gets narrower or wider. low and high: size along X and Y; shift moves the upper side along X."""
    p = [Vector((x + i * a / 2 + d, y + j * b / 2, z)) for (a, b), z, d in ((low, z0, 0), (high, z1, shift)) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    s.add(p, [(3, 2, 1, 0), (4, 5, 6, 7)] + [(k, (k + 1) % 4, (k + 1) % 4 + 4, k + 4) for k in range(4)], m, tone=.5)


def drum(x, y, r, z0, z1, m=SHELL, n=32, c=.08):
    s.lathe(frame(Vector((x, y, 0)), X, Y, Z), [(r - c, z0), (r, z0 + c), (r, z1 - c), (r - c, z1)], m, n, .5)


def lying(x0, x1, y, z, r, m=SHELL, n=32, c=.08):
    """A drum along the beam."""
    s.lathe(frame(Vector((x0, y, z)), Y, Z, X), [(r - c, 0), (r, c), (r, x1 - x0 - c), (r - c, x1 - x0)], m, n, .5)


def skin(m, profile, material, n=32):
    """Like a drum, but open at both ends."""
    points = [m @ Vector((r * math.cos(k * math.tau / n), r * math.sin(k * math.tau / n), h)) for r, h in profile for k in range(n)]
    s.add(points, [(i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k) for i in range(len(profile) - 1) for k in range(n)], material, tone=.5)


def engine_bell(at, n, r=.8, length=1.2):
    """A small bell of bare metal, darker at its hot end."""
    u = Y if abs(n.x) > .5 else X
    m = frame(Vector(at), u, n.cross(u), n)
    skin(m, [(r * .32, 0), (r * .36, length * .1), (r * .62, length * .32), (r * .84, length * .62)], "nozzle")
    skin(m, [(r * .84, length * .62), (r, length), (r * .94, length)], "nozzle_hot")
    skin(m, [(r * .94, length), (r * .78, length * .62), (r * .5, length * .32), (r * .2, length * .14), (.01, length * .1)], DEEP)


def letters(text, m, size, material="paint_yellow", deep=.02):
    """Raised letters. m: the middle of the text, X to the right, Y up, Z out of the wall."""
    import bpy
    curve = bpy.data.curves.new("letters", "FONT")
    curve.body, curve.size, curve.extrude, curve.align_x, curve.align_y, curve.resolution_u = text, size, deep, "CENTER", "CENTER", 2
    thing = bpy.data.objects.new("letters", curve)
    bpy.context.scene.collection.objects.link(thing)
    mesh = thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    s.add([m @ v.co for v in mesh.vertices], [tuple(f.vertices) for f in mesh.polygons], material, tone=.5)
    bpy.data.objects.remove(thing)
    bpy.data.curves.remove(curve)


# the lower left corner of each in Models/signs.png, see make_signs.py. 2 to the right: Blender gives every face without a sign the whole picture
SIGNS = {"O2": (2, .5), "H2": (2.5, .5), "2H": (2, 0)}


def painted(sign, x, y, reach, since):
    """Paints a sign on the top of what was added since: seen from above it has no distortion. reach: half the side of its square."""
    u, v = SIGNS[sign]
    for i in range(since, len(s.faces)):
        points = [s.verts[k] for k in s.faces[i]]
        low = (points[1] - points[0]).cross(points[2] - points[1]).z <= 0
        if not low and all(max(abs(p.x - x), abs(p.y - y)) <= reach + .001 for p in points):
            s.uvs[i] = [(u + .25 - (p.x - x) / reach * .25, v + .25 - (p.y - y) / reach * .25) for p in points]


def tank(x, y, r, middle, foot, holds, band=DEEP, sign=None):
    """A ball in its holder: a foot plate, four legs, and a ring around the ball where they take it."""
    k, since = 12, len(s.faces)
    s.lathe(frame(Vector((x, y, middle)), X, Y, Z), [(max(.01, r * math.cos(a)), r * math.sin(a)) for a in (math.pi * (i / (2 * k)) - math.pi / 2 for i in range(2 * k + 1))], holds, 40, .5)
    if sign:
        painted(sign, x, y, r * math.cos(math.radians(37.5)), since)
    w = r * .09
    s.lathe(frame(Vector((x, y, middle)), X, Y, Z), [(r + w * .2, -w), (r + w, -w * .7), (r + w, w * .7), (r + w * .2, w)], band, 40, .5)
    for i in (-1, 1):
        for j in (-1, 1):
            strut((x + i * foot, y + j * foot, .15), (x + i * (r + w * .5) * .707, y + j * (r + w * .5) * .707, middle), r * .13, r * .13, DEEP)


# ---------------------------------------------------------------- what carries: square, runs through everything
# beam, passage, spoke, quarters, galley, greenhouse and free room are made of pieces, see the end


@shape("docking_port")
def docking_port(h):
    """A collar with twelve latches around a dark door, three petals that guide the other ship, and four lamps."""
    slab(0, 0, 4.7, 4.7, 0, .5)
    for k in range(4):
        a = k * math.tau / 4 + math.tau / 8
        slab(2.72 * math.cos(a), 2.72 * math.sin(a), .7, .7, .45, .75, "steel")
    drum(0, 0, 2.15, .5, .95, DEEP)
    drum(0, 0, 2.0, .95, 1.75)
    drum(0, 0, 2.06, 1.2, 1.36, "steel", c=.03)
    for n in (X, -X, Y, -Y):  # two ships come together here
        u = Z.cross(n)
        hazard(frame(n * 2.2 + Z * .5, n.cross(Z), n, Z), 3.0, .28, .3)
        hazard(frame(n * 2.35 + Z * .25, u, Z, n), 4.4, .36, .4)
    drum(0, 0, 1.75, 1.75, 2.2, "steel")
    for k in range(12):
        a = k * math.tau / 12
        u = Vector((math.cos(a), math.sin(a), 0))
        s.box(frame(u * 1.9 + Z * 1.95, u, Z.cross(u), Z), (.3, .28, .42), DEEP, .03, .5)
    for k in range(3):
        a = k * math.tau / 3 + math.pi / 2
        u, v = Vector((math.cos(a), math.sin(a), 0)), Vector((-math.sin(a), math.cos(a), 0))
        p = [u * r + v * w + Z * z for r, w, z in ((1.32, .55, 2.15), (1.32, -.55, 2.15), (1.02, -.28, h), (1.02, .28, h), (1.5, .55, 2.15), (1.5, -.55, 2.15), (1.14, -.28, h), (1.14, .28, h))]
        s.add(p, [(0, 1, 2, 3), (5, 4, 7, 6), (1, 5, 6, 2), (4, 0, 3, 7), (3, 2, 6, 7)], "paint_yellow", tone=.5)
    drum(0, 0, 1.3, 2.0, 2.26, DEEP)
    slab(0, 0, .05, 2.3, 2.2, 2.3, "steel", .01)
    for k in range(4):
        a = k * math.tau / 4
        drum(2.25 * math.cos(a), 2.25 * math.sin(a), .16, .45, .62, "glow", 12, .03)


@shape("container_clamp")
def container_clamp(h):
    """Thin like the lattice of a beam: a rim, a cross, and a lock at every corner."""
    for a in (-1, 1):
        strut((-2.4, -2.4 * a, .2), (2.4, 2.4 * a, .2), .14, .14, SHELL)
        slab(0, a * 2.45, 4.6, .16, .05, .25)
        slab(a * 2.45, 0, .16, 4.6, .05, .25)
        for b in (-1, 1):
            taper((.6, .6), (.34, .34), 0, h - .12, DEEP, a * 2.4, b * 2.4)
            slab(a * 2.4, b * 2.4, .22, .4, h - .14, h, "steel", .03)


@shape("ring_bearing")
def ring_bearing(h):
    slab(0, 0, 13.75, CELL, 0, h, c=.1)
    for x in (-1, 1):  # beside it the ring moves past everything that stands still
        hazard(frame(Vector((x * 6.45, 0, h)), Y, -X, Z), CELL - .3, .7, .7)


@shape("shield_rods")
def shield_rods(h):
    """Two rods from the beam up to the shield, which is at +X: a hinge at the foot, a damper in the middle, and a plate where they hold the shield."""
    for y in (-1.8, 1.8):
        for a, b, w in (((-1.9, y, .35), (2.6, y, 4.6), .26), ((.3, y, .25), (2.6, y, 2.0), .2)):
            a, b = Vector(a), Vector(b)
            n = (b - a).normalized()
            m = frame(a, Y, n.cross(Y), n)
            l = (b - a).length
            strut(tuple(a), tuple(b), w * .62, w * .62, "steel")
            s.lathe(m, [(w * .5, l * .1), (w * .72, l * .13), (w * .72, l * .52), (w * .5, l * .55)], SHELL, 14, .5)  # the sleeve, the rod slides out of it
            s.lathe(m, [(w * .74, l * .46), (w * .86, l * .47), (w * .86, l * .5), (w * .74, l * .51)], "paint_yellow", 14, .5)
            s.lathe(frame(a - Y * w, X, -Z, Y), [(w * .5, 0), (w * .8, .04), (w * .8, 2 * w - .04), (w * .5, 2 * w)], "steel", 14, .5)
            slab(b.x + .02, y, .12, .7, b.z - .35, b.z + .35, DEEP, .03)
        slab(-1.9, y, 1.2, .9, 0, .16, DEEP)
        slab(.3, y, .8, .7, 0, .14, DEEP)
        for x in (-2.35, -1.45):
            for k in (-.3, .3):
                drum(x, y + k, .07, .14, .24, "steel", 8, .01)


# ---------------------------------------------------------------- what holds liquid or gas: balls
@shape("water_tank")
def water_tank(h):
    slab(0, 0, 4.9, 4.9, 0, .22, DEEP)
    tank(0, 0, 2.45, 2.92, 2.25, "water")


@shape("balance_tank")
def balance_tank(h):
    slab(0, 0, 4.9, 4.9, 0, .22, DEEP)
    tank(0, 0, 2.45, 2.92, 2.25, "water", SHELL)


@shape("air_tank")
def air_tank(h):
    """Oxygen and nitrogen under high pressure: a ball with one more band than a water tank, and its sign on top."""
    slab(0, 0, 4.9, 4.9, 0, .22, DEEP)
    tank(0, 0, 2.45, 2.92, 2.25, "air", SHELL, "O2")
    r = math.sqrt(2.45 ** 2 - 1.1 ** 2)
    s.lathe(frame(Vector((0, 0, 1.82)), X, Y, Z), [(r - .05, -.14), (r + .09, -.1), (r + .09, .1), (r - .05, .14)], SHELL, 40, .5)


@shape("fuel_tank")
def fuel_tank(h):
    slab(0, 0, 4.9, 4.9, 0, .22, DEEP)
    tank(0, 0, 2.45, 2.92, 2.25, "fuel", sign="2H")


@shape("gas_bottles")
def gas_bottles(h):
    """Four bottles that stand side by side, each on the foot plate where its line is: three of hydrogen and one of oxygen, as the jets burn them."""
    slab(0, 0, 5.2, 5.2, 0, .3, DEEP)
    for x in (-1.3, 1.3):
        for y in (-1.3, 1.3):
            r, top = 1.2, h - .35
            low = [(r * math.sin(a), .95 - .65 * math.cos(a)) for a in (.01, .4, .8, 1.2, math.pi / 2)]
            high = [(r * math.cos(a), top - .75 + .75 * math.sin(a)) for a in (0, .4, .8, 1.2, 1.4, 1.56)]
            since = len(s.faces)
            s.lathe(frame(Vector((x, y, 0)), X, Y, Z), low + high, "gas", 32, .5)
            painted("O2" if x > 0 and y > 0 else "H2", x, y, r * math.cos(.4), since)
    for z in (1.5, 3.7):  # two frames hold them together
        for a in (-1, 1):
            slab(a * 2.55, 0, .12, 5.2, z, z + .3, DEEP, .02)
            slab(0, a * 2.55, 5.2, .12, z, z + .3, DEEP, .02)
        slab(0, 0, .2, 5.1, z, z + .3, DEEP, .02)
        slab(0, 0, 5.1, .2, z, z + .3, DEEP, .02)


# ---------------------------------------------------------------- drive and energy: bells, thin plates, ribs
@shape("drive_engine")
def drive_engine(h):
    """A frame that takes the push, the chamber with its pumps, and a bell with cooling pipes. The hot end is bare metal."""
    slab(0, 0, 5.0, 5.0, 0, .3)
    slab(0, 0, 3.5, 3.5, .3, .55, DEEP)
    for i in (-1, 1):
        for j in (-1, 1):
            strut((i * 2.2, j * 2.2, .3), (i * .85, j * .85, 2.55), .24, .24, SHELL)
            slab(i * 2.2, j * 2.2, .55, .55, .25, .5, "steel")
    drum(0, 0, .95, .5, 2.3)
    drum(0, 0, 1.02, 1.15, 1.35, "steel", c=.03)
    for n in (X, -X, Y, -Y):  # the frame at the hot end of the ship
        hazard(frame(n * 2.5 + Z * .15, Z.cross(n), Z, n), 4.7, .24, .4)
    hazard_ring(frame(Vector((0, 0, 2.475)), X, Y, Z), 1.215, .3, 12)
    drum(0, 0, 1.2, 2.3, 2.65, DEEP)
    drum(0, 0, .9, 2.6, 3.15, "copper")
    for i in (-1, 1):  # two pumps with their pipes
        drum(i * 1.45, 0, .42, .55, 1.75, "steel", 20)
        drum(i * 1.45, 0, .3, 1.75, 1.95, DEEP, 20, .03)
        strut((i * 1.45, 0, 1.85), (i * .8, 0, 2.5), .2, .2, "copper")
    length, r = h - 3.15, 2.45
    m = frame(Vector((0, 0, 3.1)), X, Y, Z)
    out = [(.32, 0), (.36, .1), (.62, .32), (.84, .62), (1, 1)]
    skin(m, [(r * a, length * b) for a, b in out[:4]], "nozzle", 48)
    skin(m, [(r * a, length * b) for a, b in out[3:]] + [(r * .95, length)], "nozzle_hot", 48)
    skin(m, [(r * .95, length), (r * .79, length * .62), (r * .5, length * .32), (r * .2, length * .14), (.01, length * .1)], DEEP, 48)
    for a, b in ((.625, .32), (.845, .62), (.985, .96)):  # bands that hold the bell
        s.lathe(m, [(r * a, length * b - .06), (r * a + .07, length * b - .04), (r * a + .07, length * b + .04), (r * a, length * b + .06)], "steel", 48, .5) if a < .98 else skin(m, [(r * .985, length - .1), (r * 1.02, length - .08), (r * 1.02, length), (r * .96, length)], "steel", 48)
    for k in range(16):  # cooling pipes along the bell
        t = k * math.tau / 16
        u = Vector((math.cos(t), math.sin(t), 0))
        for (a, b), (c, d) in zip(out[1:3], out[2:4]):
            strut(tuple(u * (r * a + .03) + Z * (3.1 + length * b)), tuple(u * (r * c + .03) + Z * (3.1 + length * d)), .07, .07, "copper")


@shape("thruster_block")
def thruster_block(h):
    """Five equal bells, one to every free side, in a body with a cover on every edge."""
    slab(0, 0, 3.4, 3.4, 0, .4, DEEP)
    slab(0, 0, 2.7, 2.7, .3, 3.9, DEEP, c=.2)
    for i in (-1, 1):  # light covers over the corners, dark between them where the bells are
        for j in (-1, 1):
            slab(i * .98, j * .98, .98, .98, .45, 4.0, c=.16)
    for n in (X, -X, Y, -Y):
        u = Z.cross(n)
        s.lathe(frame(n * 1.3 + Z * 2.4, u, n.cross(u), n), [(.74, 0), (.74, .2), (.6, .26)], "steel", 24, .5)
        engine_bell(n * 1.4 + Z * 2.4, n)
        hazard(frame(n * 1.475 + Z * .78, u, Z, n), 2.6, .4, .36)  # its flame burns whoever works here
    s.lathe(frame(Vector((0, 0, 3.85)), X, Y, Z), [(.74, 0), (.74, .2), (.6, .26)], "steel", 24, .5)
    engine_bell(Vector((0, 0, 3.95)), Z)


@shape("thruster_mast")
def thruster_mast(h):
    """Holds a thruster so far below the rim of a ring that its jets pass all stores: four legs, a ring in the middle, and the pipes for its gas."""
    slab(0, 0, 5.1, 5.1, 0, .25, DEEP)
    slab(0, 0, 3.5, 3.5, h - .3, h, SHELL)
    for i in (-1, 1):
        for j in (-1, 1):
            slab(i * 2.1, j * 2.1, .8, .8, .2, .5, "steel")
            strut((i * 2.1, j * 2.1, .3), (i * 1.35, j * 1.35, h - .25), .34, .34, SHELL)
            drum(i * .55, j * .55, .16, .2, h - .3, "gas" if i > 0 else "steel", 14, .02)
        strut((i * 2.0, -2.0, .5), (i * 1.45, 1.45, h - .6), .14, .14, "steel")
        strut((-2.0, i * 2.0, .5), (1.45, i * 1.45, h - .6), .14, .14, "steel")
    for a in (-1, 1):
        slab(a * 1.72, 0, .2, 3.6, 2.6, 2.9, DEEP)
        slab(0, a * 1.72, 3.6, .2, 2.6, 2.9, DEEP)
        slab(a * 1.78, 0, .06, 1.2, h - .22, h - .08, "paint_yellow", .01)


@shape("pump")
def pump(h):
    slab(0, 0, 2.3, 1.6, 0, .4, DEEP)
    lying(-1.05, .55, 0, 1.35, .85)
    lying(.55, .8, 0, 1.35, 1.05)
    lying(.8, 1.3, 0, 1.35, .45, DEEP)


@shape("reactor")
def reactor(h):
    """A pressure vessel: golden cooling fins around it, copper pipes between them, and on top the drives of the control rods."""
    slab(0, 0, 5.0, 5.0, 0, .25)
    slab(0, 0, 4.4, 4.4, .25, .45, DEEP)
    for i in (-1, 1):
        for j in (-1, 1):
            taper((.9, .9), (.5, .5), .2, .85, SHELL, i * 1.95, j * 1.95)
            drum(i * 1.95, j * 1.95, .13, .85, .97, "steel", 10, .02)
    drum(0, 0, 1.75, .4, 4.2, DEEP)
    for k in range(24):
        a = k * math.tau / 24
        u = Vector((math.cos(a), math.sin(a), 0))
        s.box(frame(u * 1.98 + Z * 2.35, u, Z.cross(u), Z), (.66, .07, 3.1), "gold", .02, .3 + .4 * (k % 2))
        if k % 4 == 2:
            v = Vector((math.cos(a + math.tau / 48), math.sin(a + math.tau / 48), 0)) * 2.12
            s.tube(tuple(v + Z * .45), tuple(v + Z * 4.3), .1, "copper", 10)
    for z in (1.35, 3.1):  # two bands hold the fins
        skin(frame(Vector((0, 0, z)), X, Y, Z), [(2.28, -.14), (2.36, -.1), (2.36, .1), (2.28, .14)], SHELL, 48)
    drum(0, 0, 2.3, 4.0, 4.5, c=.12)
    skin(frame(Vector((0, 0, 4.25)), X, Y, Z), [(2.3, -.07), (2.325, -.06), (2.325, .06), (2.3, .07)], "paint_yellow", 48)
    drum(0, 0, 1.6, 4.45, 4.75, "steel")
    for k in range(6):
        a = k * math.tau / 6
        drum(math.cos(a), math.sin(a), .2, 4.7, h - .06, SHELL, 14, .03)
        drum(math.cos(a), math.sin(a), .13, h - .1, h - .01, DEEP, 14, .02)
    drum(0, 0, .42, 4.7, h - .16, DEEP, 20)


def prism(points, m, z, material):
    """A thin flat plate with this outline, convex and against the clock, on the plane of m."""
    k = len(points)
    v = [m @ Vector((x, y, 0)) for x, y in points] + [m @ Vector((x, y, z)) for x, y in points]
    s.add(v, [tuple(range(k, 2 * k))] + [(q, (q + 1) % k, k + (q + 1) % k, k + q) for q in range(k)], material, tone=.5)


def hazard(m, wide, high, step=.5, base=True):
    """Yellow and black stripes on the plane of m: somebody who stands here can be crushed or burned. Only where that is true, see DESIGN.md."""
    x, y = wide / 2, high / 2
    if base:
        prism([(-x, -y), (x, -y), (x, y), (-x, y)], m, .015, DEEP)
    line = [(-x, -y), (x, -y), (x, y), (-x, y)]
    for k in range(-math.ceil((wide / 2 + high) / step), math.ceil(wide / 2 / step) + 1):
        a = (k + .25) * step
        stripe = inside([(a, -y), (a + step / 2, -y), (a + step / 2 + high, y), (a + high, y)], line)
        if len(stripe) > 2:
            prism(stripe, m, .025, "paint_yellow")


def hazard_ring(m, r, high, stripes, turn=0.0):
    """The same around something round: Z of m is its axis, r its radius, the band is so high."""
    for k in range(stripes * 2):
        for part in range(2):  # two flat pieces for every stripe, so that it follows the curve
            a, d, lean = math.tau * (k + part / 2) / (stripes * 2), math.tau / (stripes * 4), math.tau / (stripes * 2)
            points = [m @ Vector((r * math.cos(t + turn), r * math.sin(t + turn), z)) for t, z in ((a, -high / 2), (a + d, -high / 2), (a + d + lean, high / 2), (a + lean, high / 2))]
            s.add(points, [(0, 1, 2, 3)], "paint_yellow" if k % 2 else DEEP, tone=.5)


def high_voltage(m, width):
    """The warning sign that everybody knows, on the plane of m: a yellow triangle with a black border, and a flash with an arrow in it."""
    def plate(points, z, material):  # points in any order, on a square of 612, Y goes down
        x0, y0 = sum(p[0] for p in points) / len(points), sum(p[1] for p in points) / len(points)
        points = sorted(points, key=lambda p: math.atan2(y0 - p[1], p[0] - x0))
        prism([((x - 306) * width / 489, (306 - y) * width / 489) for x, y in points], m, z, material)
    for z, r, material in ((.012, 36, "paint_yellow"), (.022, 21, DEEP), (.032, 7, "paint_yellow")):
        plate([(x + r * math.cos(a), y + r * math.sin(a)) for x, y, turn in ((306, 132, 270), (97, 479, 150), (515, 479, 30))
               for a in (math.radians(turn + d) for d in range(-60, 61, 20))], z, material)
    for points in (((289, 202), (338, 217), (291, 321), (239, 373)), ((239, 373), (291, 321), (364, 291), (311, 346)), ((364, 291), (313, 420), (298, 414), (311, 346)),
                   ((275, 399), (298, 414), (289, 467)), ((298, 414), (313, 420), (289, 467)), ((313, 420), (343, 415), (289, 467))):
        plate(points, .042, DEEP)


@shape("battery")
def battery(h):
    """A simple white cube. All six sides are the same, with the warning sign for high voltage, so it can be turned in any way."""
    e, c = 1.32, Vector((0, 0, h / 2))
    s.box(frame(c, X, Y, Z), (e * 2, e * 2, e * 2), SHELL, .1, .5)
    for n in (X, -X, Y, -Y, Z, -Z):
        up = Y if n in (Z, -Z) else Z
        high_voltage(frame(c + n * e, up.cross(n), up, n), 1.7)


@shape("power_distributor")
def power_distributor(h):
    slab(0, 0, 2.5, 2.5, 0, 1.3)
    for x in (-.75, 0, .75):
        drum(x, 0, .16, 1.3, 2.65, DEEP, 12, .03)
        for z in (1.5, 1.85, 2.2):
            drum(x, 0, .3, z, z + .16, SHELL, 16, .04)


# ---------------------------------------------------------------- where people are: closed bodies, the free side has a cut edge
def wall(outer, inner, z0, z1, m):
    """A wall along an outline, open at the back."""
    n = len(outer)
    points = [Vector((x, y, z)) for line, z in ((outer, z0), (outer, z1), (inner, z1), (inner, z0)) for x, y in line]
    s.add(points, [(f * n + k, f * n + k + 1, (f + 1) * n + k + 1, (f + 1) * n + k) for f in range(3) for k in range(n - 1)], m, tone=.5)


def pane(poly, glass, inset=.15, thick=.16):
    """A flat piece of the hull with a window in it, or only the glass of it. The rim is dark, so all windows together look like one."""
    n = (poly[1] - poly[0]).cross(poly[2] - poly[1]).normalized()
    if n.dot(sum(poly, Vector()) / len(poly) - Vector((-.5, 0, 2.4))) < 0:
        poly, n = poly[::-1], -n
    k = len(poly)
    inner = []
    for i in range(k):
        a, b = n.cross((poly[i] - poly[i - 1]).normalized()), n.cross((poly[(i + 1) % k] - poly[i]).normalized())
        inner.append(poly[i] + (a + b) * (inset / (1 + a.dot(b))))
    if glass:
        s.add([p - n * .05 for p in inner], [tuple(range(k))], "clear", tone=.5)
        return
    around = lambda a, b: [(a + i, a + (i + 1) % k, b + (i + 1) % k, b + i) for i in range(k)]
    s.add([p.copy() for p in poly + inner], around(0, k), DEEP, tone=.5)
    s.add([p.copy() for p in inner] + [p - n * thick for p in inner], around(0, k), DEEP, tone=.5)
    s.add([p - n * thick for p in inner] + [p - n * thick for p in poly], around(0, k), DEEP, tone=.5)


def closed(poly):
    """A flat piece of the hull without a window, seen from both sides."""
    n = (poly[1] - poly[0]).cross(poly[2] - poly[1]).normalized()
    if n.dot(sum(poly, Vector()) / len(poly) - Vector((-.5, 0, 2.4))) < 0:
        poly, n = poly[::-1], -n
    s.add([p.copy() for p in poly], [tuple(range(len(poly)))], SHELL, tone=.5)
    s.add([p - n * .12 for p in poly], [tuple(range(len(poly)))[::-1]], SHELL, tone=.5)


# The hull around the rooms for people of a ship: one body from the bridge to the tail. In all of it Z is where the ship flies to, X points away from the spine.
WIDE, ROOF, FOOT, EDGE = 2.5, 2.2, 1.0, 1.3  # half of its width, height of the roof, where the slope beside the roof begins, half of the width of the roof
TRENCH = (-2.3, -1.5, .3)  # a groove for pipes along the whole hull: from, to, how deep
BOTTOM = -2.73


def surf(poly, hint, plates=(), base=DEEP, back=0.0):
    """A flat piece of the hull and the plates on it. plates: (outline, height, material); the outline counts from 0 to 1 along Z and upwards. The gaps between them are the joints."""
    poly = [Vector(p) for p in poly]
    n = (poly[1] - poly[0]).cross(poly[2] - poly[1]).normalized()
    if n.dot(Vector(hint)) < 0:
        poly, n = poly[::-1], -n
    u = Z if abs(n.z) < .95 else Y
    u = (u - n * u.dot(n)).normalized()
    v = n.cross(u)
    if v.x < -1e-6 or abs(v.x) < 1e-6 and v.y < 0:
        v = -v
    s.add([p.copy() for p in poly], [tuple(range(len(poly)))], base, tone=.5)
    if back:
        s.add([p - n * back for p in poly], [tuple(range(len(poly)))[::-1]], DEEP, tone=.5)
    flat = [(p.dot(u), p.dot(v)) for p in poly]
    area = lambda q: sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(q, q[1:] + q[:1]))
    if area(flat) < 0:
        flat.reverse()
    turned = u.cross(v).dot(n) < 0
    d = poly[0].dot(n)
    a0, a1, b0, b1 = min(p[0] for p in flat), max(p[0] for p in flat), min(p[1] for p in flat), max(p[1] for p in flat)
    for k, (line, high, m) in enumerate(plates):
        q = inside([(a0 + (a1 - a0) * a, b0 + (b1 - b0) * b) for a, b in line], flat)
        if len(q) < 3:
            continue
        if area(q) < 0:
            q.reverse()
        mid = [sum(p[i] for p in q) / len(q) for i in (0, 1)]
        c = min(.02, high * .5)
        small = [tuple(g - math.copysign(min(c, abs(g - h)), g - h) for g, h in zip(p, mid)) for p in q]
        at = lambda p, z: u * p[0] + v * p[1] + n * (d + z)
        c = len(q)
        faces = [tuple(range(c, 2 * c))] + [(i, (i + 1) % c, c + (i + 1) % c, c + i) for i in range(c)]
        f = [at(p, 0) for p in q] + [at(p, high) for p in small]
        if m.startswith("pane"):
            face = tuple(range(c))
            s.uvs[len(s.faces)] = [((p.x + HALF) / CELL, (p.z + HALF) / HALF) for p in (f[:c][::-1] if turned else f[:c])]
            s.add([at(p, high) for p in (q[::-1] if turned else q)], [face], m, tone=0)
        else:
            s.add(f, [g[::-1] for g in faces] if turned else faces, m, tone=.38 + .24 * (k * 7 % 5) / 4)


def quad(a0, a1, b0, b1, lean=0.0):
    """An outline for surf. lean: its ends are cut at an angle."""
    return [(a0 - lean, b0), (a1 - lean, b0), (a1 + lean, b1), (a0 + lean, b1)]


def body(q, z0, z1, low=(ROOF, FOOT), high=(ROOF, FOOT), side=True, rooms=False, plain=False):
    """One half of the hull between two heights. q: 1 or -1, which half. low and high: roof and foot of the slope at both ends. side: nothing beside it."""
    P = lambda x, y, z: (x, q * y, z)
    edge = EDGE if side else HALF
    seam = lambda *plates: plates if not plain else ()
    surf([P(low[0], 0, z0), P(low[0], edge, z0), P(high[0], edge, z1), P(high[0], 0, z1)], X, seam(
        (quad(.004, .55, .2, .97), .06, SHELL), (quad(.556, .996, .2, .6), .06, SHELL), (quad(.556, .996, .63, .97), .045, SHELL),
        (quad(.1, .2, .42, .62), .075, DEEP), (quad(.7, .76, .74, .86), .06, "steel"), (quad(.36, .4, .72, .84), .075, "steel"), (quad(.86, .93, .3, .5), .075, DEEP)))
    if side:
        surf([P(low[0], EDGE, z0), P(low[1], WIDE, z0), P(high[1], WIDE, z1), P(high[0], EDGE, z1)], P(1, 1, 0), seam(
            (quad(.004, .4, .03, .8, -.03), .06, SHELL), (quad(.41, .996, .03, .45, -.02), .06, SHELL), (quad(.44, .996, .48, .8, -.01), .06, SHELL),
            (quad(.12, .16, .3, .5), .075, DEEP), (quad(.8, .9, .15, .28), .075, DEEP), (quad(.6, .64, .58, .7), .075, "steel")))
        a, b, t = TRENCH
        ends = [P(b, WIDE, z0), P(b, WIDE, z1), P(high[1], WIDE, z1), P(low[1], WIDE, z0)]
        plates = [(quad(.004, .3, .02, .22, .02), .06, SHELL), (quad(.31, .996, .02, .22, .02), .06, SHELL), (quad(.004, .996, .8, .985), .06, SHELL)]
        if rooms:
            for k in (0, .5):  # two decks. The windows lie together in a dark band, so one sees how high a deck is
                plates.append((quad(k + .004, k + .17, .25, .77), .06, SHELL))
                plates.append((quad(k + .35, k + .496, .25, .77), .06, SHELL))
                for c in (.365, .595):
                    plates.append(([(k + .185, c - .095), (k + .325, c - .095), (k + .335, c - .07), (k + .335, c + .07), (k + .325, c + .095), (k + .185, c + .095), (k + .175, c + .07), (k + .175, c - .07)], .012, "pane_home"))
                plates.append((quad(k + .175, k + .335, .71, .765), .05, "steel"))
                plates.append((quad(k + .39, k + .43, .6, .7), .075, DEEP))
            plates.append((quad(.08, .13, .06, .16), .075, DEEP))
            plates.append((quad(.7, .74, .06, .12), .075, "steel"))
        else:
            plates.append((quad(.004, .996, .25, .77), .06, SHELL))
        surf(ends, P(0, 1, 0), seam(*plates))
        surf([P(a, WIDE - t, z0), P(b, WIDE - t, z0), P(b, WIDE - t, z1), P(a, WIDE - t, z1)], P(0, 1, 0))
        for x, h in ((a, X), (b, -X)):
            surf([P(x, WIDE, z0), P(x, WIDE - t, z0), P(x, WIDE - t, z1), P(x, WIDE, z1)], h)
        surf([P(BOTTOM, WIDE, z0), P(a, WIDE, z0), P(a, WIDE, z1), P(BOTTOM, WIDE, z1)], P(0, 1, 0), seam((quad(.004, .996, .05, .95), .05, SHELL)))
        for x, r, m in ((-1.68, .07, "steel"), (-1.9, .05, "copper"), (-2.08, .07, "steel")):
            s.tube(P(x, WIDE - .16, z0), P(x, WIDE - .16, z1), r, m, 8)
        if low == high:
            s.tube(P(ROOF + .03, EDGE + .1, z0), P(ROOF + .03, EDGE + .1, z1), .075, "steel", 10)
        for k in range(int((z1 - z0) / 1.375)):
            z = z0 + .69 + k * 1.375
            s.box(frame(Vector(P(-1.88, WIDE - .17, z)), X, Y, Z), (.72, .2, .12), DEEP, .02, .5)
            if low == high:
                s.box(frame(Vector(P(ROOF, EDGE + .08, z)), X, Y, Z), (.2, .26, .14), DEEP, .02, .5)
        if rooms:  # a box covers a part of the groove
            s.box(frame(Vector(P(-1.9, WIDE - .05, z0 + 1.5)), X, Y, Z), (.74, .24, 1.7), SHELL, .05, .5)
    surf([P(BOTTOM, 0, z0), P(BOTTOM, WIDE if side else HALF, z0), P(BOTTOM, WIDE if side else HALF, z1), P(BOTTOM, 0, z1)], -X, seam((quad(.004, .49, .02, .97), .015, SHELL), (quad(.5, .996, .02, .97), .015, SHELL)))


def cap(q, z, hint, top=(ROOF, FOOT), side=True):
    """Closes one half of the hull at its end."""
    P = lambda x, y: (x, q * y, z)
    a, b, t = TRENCH
    if side:
        for poly in ([P(top[0], 0), P(top[0], EDGE), P(top[1], WIDE), P(b, WIDE), P(b, 0)], [P(b, 0), P(b, WIDE - t), P(a, WIDE - t), P(a, 0)], [P(a, 0), P(a, WIDE), P(BOTTOM, WIDE), P(BOTTOM, 0)]):
            surf(poly, Z * hint, base=SHELL)
    else:
        surf([P(top[0], 0), P(top[0], HALF), P(BOTTOM, HALF), P(BOTTOM, 0)], Z * hint, base=SHELL)


def cockpit(glass):
    """The head of the hull: a large white body that is almost closed, above it a flat bridge with a narrow band of windows under a brow, below it a chin full of machines."""
    both = lambda a, b: [a, b, (b[0], -b[1], b[2]), (a[0], -a[1], a[2])]
    rb, t0, t1, wt = (2.7, 1.9, 2.3), (2.6, 1.5, 5.0), (2.15, 1.55, 5.05), (2.1, 1.4, 4.75)
    wb, c1, d1, k1, g1 = (.65, 1.5, 5.12), (.45, 1.55, 5.38), (-1.0, 1.6, 5.42), (-1.0, 1.4, 4.85), (BOTTOM, 1.2, 4.55)
    mix = lambda a, b, f: Vector(a).lerp(Vector(b), f)

    def windows(a, b, c, d, n):
        """a and b are the upper corners, d and c the lower ones."""
        for k in range(n):
            pane([mix(a, b, k / n), mix(a, b, (k + 1) / n), mix(d, c, (k + 1) / n), mix(d, c, k / n)], glass, .07, .12)
    windows((2.1, -1.4, 4.75), wt, wb, (.65, -1.5, 5.12), 3)
    if not glass:
        for q in (1, -1):
            body(q, 0, 1.3)
            cap(q, .005, -1)
        plain = [(quad(.01, .99, .01, .99), .035, SHELL)]
        surf(both((ROOF, 1.3, 1.3), rb), X - Z * .5, plain, back=.1)
        surf(both(rb, t0), X, [(quad(.02, .5, .01, .99), .05, SHELL), (quad(.52, .98, .01, .49), .05, SHELL), (quad(.52, .98, .51, .99), .05, SHELL),
                               (quad(.2, .4, .4, .6), .09, DEEP), (quad(.6, .75, .2, .28), .055, DEEP), (quad(.6, .75, .72, .8), .055, "steel")], back=.1)
        surf(both(t0, t1), Z, base=SHELL, back=.06)
        surf(both(t1, wt), -X, base=DEEP)
        surf(both(wb, c1), X, base=SHELL)
        surf(both(c1, d1), Z, [([(.01, .02), (.99, .02), (.99, .3), (.01, .3)], .05, SHELL), (quad(0, 1, .32, .98), .05, SHELL)])
        surf(both(d1, k1), -X, base=SHELL)
        surf(both(k1, g1), Z)
        surf(both(g1, (BOTTOM, 1.2, 1.3)), -X, base=SHELL)
        for k in range(9):  # a row of small lamps along the brow
            y = (k - 4) * .33
            s.box(frame(Vector((2.38, y, 5.05)), X, Y, Z), (.2, .22, .08), DEEP, .02, .5)
            if k % 4 != 2:
                s.box(frame(Vector((2.38, y, 5.095)), X, Y, Z), (.1, .13, .02), "glow", .004, .5)
        # machines in the chin: upright columns, boxes and pipes
        for k, (w, d, m) in enumerate(((.42, .5, DEEP), (.3, .42, "steel"), (.5, .56, SHELL), (.34, .4, "steel"), (.46, .52, DEEP), (.3, .44, "steel"))):
            y = -1.2 + k * .48
            s.box(frame(Vector((-1.85, y, 4.6 + d / 2)), X, Y, Z), (1.55, w, d), m, .05, .5)
            s.box(frame(Vector((-1.4 - .5 * (k % 2), y, 4.62 + d)), X, Y, Z), (.3, w * .6, .06), DEEP if m != DEEP else "steel", .01, .5)
        for x in (-1.2, -2.35):
            s.tube((x, -1.45, 5.15), (x, 1.45, 5.15), .05, "copper", 8)
        letters("M-12", frame(Vector((-.1, 0, 5.462)), -Y, X, Z), .55, DEEP, .012)
        letters("MERCATOR HAULING", frame(Vector((-.76, 0, 5.467)), -Y, X, Z), .22, DEEP, .012)
        for y in (-1.2, 1.2):  # handles on the roof
            s.tube((2.735, y, 2.8), (2.735, y, 3.8), .025, "paint_yellow", 6)
    for q in (1, -1):
        P = lambda x, y, z: (x, q * y, z)
        side = P(0, 1, 0)
        r, f, m0, b0 = P(ROOF, EDGE, 1.3), P(FOOT, WIDE, 1.3), P(-1.5, WIDE, 1.3), P(BOTTOM, WIDE, 1.3)
        rq, fb, fl, sb, lb, bb = P(*rb), P(2.3, 2.5, 2.3), P(2.1, 2.55, 2.3), P(.45, 2.6, 2.3), P(-1.0, 2.6, 2.3), P(BOTTOM, 2.5, 2.3)
        tq, tl, e0, e1 = P(*t0), P(*t1), P(2.3, 2.2, 4.2), P(2.1, 2.25, 4.2)
        a, ws, v = P(*wt), P(2.1, 2.1, 4.05), P(2.1, 2.4, 2.5)
        b, wc, vb = P(*wb), P(.65, 2.42, 4.2), P(.65, 2.58, 2.5)
        c, c2, d, d2 = P(*c1), P(.45, 2.58, 4.35), P(*d1), P(-1.0, 2.58, 4.3)
        k, k2, k3, g, g2, g3 = P(*k1), P(-1.0, 2.3, 3.85), P(-1.0, 2.3, 2.3), P(*g1), P(BOTTOM, 2.0, 3.55), P(BOTTOM, 2.3, 2.3)
        windows(a, ws, wc, b, 1)
        windows(ws, v, vb, wc, 2)
        if glass:
            continue
        plain = [(quad(.02, .98, .02, .98), .035, SHELL)]
        for poly, hint in (([r, f, fl], P(1, 1, -.5)), ([r, fl, fb], P(1, 1, -.5)), ([r, fb, rq], P(1, 1, -.5)), ([m0, b0, bb, lb], side), ([fl, sb, vb, v], side), ([rq, fb, e0, tq], P(1, .3, 0)),
                           ([fb, e0, e1, fl], side), ([tq, e0, e1, tl], P(0, 1, 1)), ([tl, e1, ws, a], -X), ([e1, fl, v, ws], -X), ([b, wc, c2, c], X), ([wc, vb, sb, c2], X)):
            surf(poly, hint, base=SHELL, back=.06)
        surf([f, m0, lb, sb, fl], side, [(quad(.02, .98, .02, .5), .035, SHELL), (quad(.02, .98, .52, .98), .035, SHELL)], back=.1)
        surf([c, c2, d2, d], P(0, 1, 1), [(quad(.02, .98, .3, .985), .05, SHELL), (quad(.02, .98, .015, .28), .05, SHELL)], back=.1)
        surf([c2, sb, lb, d2], side, [(quad(.02, .6, .02, .985), .05, SHELL), (quad(.62, .98, .02, .6), .05, SHELL), (quad(.62, .98, .63, .985), .05, SHELL),
                                      (quad(.7, .9, .72, .88), .065, DEEP), (quad(.1, .16, .1, .3), .065, DEEP)], back=.1)
        surf([d, d2, lb, k3, k2, k], -X, base=SHELL)
        surf([k, k2, g2, g], P(0, 1, 1))
        surf([k2, k3, g3, g2], side)
        surf([k3, lb, bb, g3], Z, base=SHELL)
        surf([P(BOTTOM, 0, 1.3), b0, bb, g3, g2, g, P(BOTTOM, 0, 4.55)], -X, base=SHELL)
        for z, w, m in ((2.7, .5, "steel"), (3.35, .45, DEEP)):  # the machines go on around the corner
            s.box(frame(Vector(P(-1.8, 2.24, z)), X, Y, Z), (1.5, .4, w), m, .05, .5)
        for x in (-1.3, -2.2):
            s.tube(P(x, 2.42, 2.3), P(x, 2.42, 3.7), .045, "copper", 8)
        u, w = (Vector(c2) - Vector(c)).normalized(), (Vector(d) - Vector(c)).normalized()
        n = u.cross(w).normalized()
        n = n if n.z > 0 else -n
        w = n.cross(u)
        for f_ in (.32, .68):  # two lamps in every cheek
            at = mix(mix(c, c2, f_), mix(d, d2, f_), .86) + n * .05
            s.lathe(frame(at, u, w, n), [(.21, 0), (.21, .08), (.17, .09)], DEEP, 20, .5)
            s.lathe(frame(at, u, w, n), [(.15, .08), (.15, .1)], "glow", 16, .5)


@shape("bridge")
def bridge(h):
    """The front of the hull. Z is where the ship flies to: the crew lies in its seats and looks ahead through the large windows."""
    cockpit(False)
    CUT = -1.6
    s.add([Vector((CUT, y, z)) for y, z in ((-2.2, .6), (2.2, .6), (2.2, 3.4), (1.2, 4.35), (-1.2, 4.35), (-2.2, 3.4))], [tuple(range(6))], DEEP, tone=.5)
    s.add([Vector((x, y, .615)) for x, y in ((CUT, -2.2), (.95, -2.2), (2.1, -1.2), (2.1, 1.2), (.95, 2.2), (CUT, 2.2))], [tuple(range(6))], DEEP, tone=.5)
    slab(CUT + .04, 0, .08, 1.1, .6, 2.75, "steel", .02)
    slab(CUT + .07, 0, .06, .9, .65, 2.65, DEEP, .01)
    for y in (-1.55, 1.55):
        slab(CUT + .2, y, .45, 1.5, .6, 1.5, DEEP)
        slab(CUT + .05, y, .08, 1.4, 1.75, 2.9, "screen", .01)
    slab(CUT + .06, 0, .08, 2.4, 3.3, 3.4, "glow", .01)

    def desk(x, y, turn, z=.6):
        """A desk with two screens. turn: where the crew looks."""
        n = Vector((math.cos(turn), math.sin(turn), 0))
        u = Z.cross(n)
        at = Vector((x, y, z))
        s.box(frame(at + n * .75 + Z * .36, u, n, Z), (1.45, .55, .72), DEEP, .05, .5)
        for k in (-.36, .36):
            tilt = (Z * .75 + n * .45).normalized()
            s.box(frame(at + n * .9 + u * k + Z * .92, u, u.cross(tilt), tilt), (.66, .05, .42), "screen", .01, .5)
        # a seat that leans back, and somebody in it
        lean = (Z * .9 - n * .42).normalized()
        s.box(frame(at - n * .25 + Z * .42, u, n, Z), (.62, .6, .18), DEEP, .05, .5)
        s.box(frame(at - n * .62 + Z * .95, u, lean.cross(u), lean), (.62, .2, 1.2), DEEP, .05, .5)
        s.box(frame(at - n * .25 + Z * .17, u, n, Z), (.2, .2, .34), DEEP, .03, .5)
        s.box(frame(at - n * .42 + Z * .84, u, lean.cross(u), lean), (.46, .28, .66), "suit", .1, .5)
        for k in (-.13, .13):
            s.box(frame(at + n * .02 + u * k + Z * .56, u, n, Z), (.18, .6, .17), "suit", .05, .5)
        for k in (-.3, .3):
            strut(tuple(at - n * .45 + u * k + Z * 1.05), tuple(at + n * .35 + u * k * .9 + Z * .8), .12, .12, "suit")
        head = [(max(.01, .15 * math.cos(a)), .19 * math.sin(a)) for a in (math.pi * i / 10 - math.pi / 2 for i in range(11))]
        s.lathe(frame(at - n * .6 + Z * 1.36, X, Y, Z), head, "skin", 16, .5)

    # the two pilots sit on a platform right behind the windows, the others below them at the walls
    slab(.75, 0, 2.3, 3.6, 2.2, 2.3, "steel", .02)
    for y in (-1.6, 1.6):
        s.tube((-.3, y, .6), (-.3, y, 2.25), .06, "steel", 8)
    desk(.7, -.85, 0, 2.3)
    desk(.7, .85, 0, 2.3)
    desk(-.6, 1.2, math.pi / 2)
    desk(-.6, -1.2, -math.pi / 2)


@shape("bridge_glass")
def bridge_glass(h):
    cockpit(True)


@shape("common_room")
def common_room(h):
    slab(0, 0, CELL, CELL, 0, 3.4, c=.03)
    s.lathe(frame(Vector((0, 0, 0)), Vector((.924, .383, 0)), Vector((-.383, .924, 0)), Z), [(2.75, 3.4), (2.75, 4.7), (1.9, h)], SHELL, 8, .5)


@shape("workshop")
def workshop(h):
    slab(0, 0, CELL, CELL, 0, 4.2, c=.03)
    slab(-.9, 0, 3.0, 4.6, 4.2, h)
    slab(1.75, 0, 1.5, 3.6, 4.2, 4.5, DEEP)


@shape("sickbay")
def sickbay(h):
    slab(0, 0, CELL, CELL, 0, h - .4, c=.03)
    slab(0, 0, 4.2, 1.4, h - .4, h)
    slab(0, 0, 1.4, 4.2, h - .4, h)


@shape("shelter")
def shelter(h):
    taper((CELL, CELL), (3.4, 3.4), 0, h)


@shape("airlock")
def airlock(h):
    slab(0, 0, 5.0, 5.0, 0, .9)
    drum(0, 0, 2.2, .9, 2.4)
    drum(0, 0, 1.4, 2.4, h, DEEP)


@shape("rescue_capsule")
def rescue_capsule(h):
    drum(0, 0, 2.5, 0, .4, DEEP)
    s.lathe(frame(Vector((0, 0, .4)), X, Y, Z), [(2.1, 0), (2.3, .25), (1.0, h - .75), (.7, h - .45)], SHELL, 32, .5)


# ---------------------------------------------------------------- small machines, an eighth of a block each
@shape("water_splitter")
def water_splitter(h):
    slab(0, 0, 2.5, 2.5, 0, .6)
    for x in (-.62, .62):
        drum(x, 0, .5, .6, h - .05, n=24)


@shape("air_cleaner")
def air_cleaner(h):
    slab(0, 0, 2.5, 2.5, 0, .8)
    drum(0, 0, 1.2, .8, 2.3)
    drum(0, 0, .95, 2.28, 2.36, DEEP, c=.02)


@shape("water_recycler")
def water_recycler(h):
    slab(0, 0, 2.5, 2.5, 0, .5)
    for i in range(4):
        slab(-.93 + i * .62, 0, .42, 2.2, .5, 2.4)


@shape("climate")
def climate(h):
    slab(0, 0, 2.5, 2.5, 0, 1.9)
    slab(0, 0, 2.0, 2.0, 1.9, 2.02, DEEP, .02)
    for i in range(5):
        slab(-.8 + i * .4, 0, .12, 2.1, 1.9, 2.35, c=.03)


@shape("fire_protection")
def fire_protection(h):
    slab(0, 0, 2.5, 1.2, 0, 1.5)
    drum(-.6, 0, .35, 1.5, 2.6, n=20)
    drum(.6, 0, .35, 1.5, 2.6, n=20)


@shape("computer")
def computer(h):
    slab(0, 0, 2.4, 2.4, 0, 2.6, c=.1)
    slab(0, 0, .2, 2.44, .3, 2.62, DEEP, .02)


@shape("repair_robot")
def repair_robot(h):
    slab(0, 0, 1.3, 1.0, 1.0, 1.9, c=.2)
    for i in (-1, 1):
        for j in (-1, 1):
            strut((i * .5, j * .4, 1.4), (i * 1.0, j * 1.0, 1.7), .16, .16, DEEP)
            strut((i * 1.0, j * 1.0, 1.75), (i * 1.1, j * 1.1, .05), .16, .16, SHELL)
    slab(0, 0, .5, .5, 1.9, 2.3)


@shape("sensors")
def sensors(h):
    slab(0, 0, 1.6, 1.6, 0, .4)
    drum(0, 0, .2, .4, 1.6, DEEP, 12, .03)
    n = Vector((.45, 0, .9)).normalized()
    s.lathe(frame(Vector((0, 0, 1.45)), Y, n.cross(Y), n), [(.2, 0), (.75, .25), (1.05, .65), (1.0, .67), (.7, .32), (.1, .15)], SHELL, 32, .5)


@shape("antenna")
def antenna(h):
    """A white house, on it a tall bent shell with a fine lattice mast in it, a dark box with two thick rods beside it, and whips."""
    slab(0, 0, 2.6, 2.6, 0, .16, "steel")
    slab(.3, -.25, 1.6, 1.7, .16, 1.15, SHELL, .14)
    for y in (-.65, .1):
        slab(1.11, y, .04, .42, .35, .95, DEEP, .01)
    for x in (-.1, .6):
        slab(x, -1.11, .42, .04, .35, .95, DEEP, .01)
    slab(.3, -.25, 1.0, 1.0, 1.15, 1.75, "steel", .05)
    # the shell: a back and two thin sides, wide at its foot
    for y in (-.62, .12):
        s.add([Vector((x, y + d, z)) for d in (-.03, .03) for x, z in ((-.2, 1.7), (.55, 1.7), (.28, 3.4), (.12, 6.6), (-.2, 6.6))], [(4, 3, 2, 1, 0), (5, 6, 7, 8, 9)] + [(k, (k + 1) % 5, 5 + (k + 1) % 5, 5 + k) for k in range(5)], SHELL, tone=.5)
    slab(-.2, -.25, .08, .8, 1.7, 6.6, SHELL, .02)
    foot, head, top = .3, .08, h - 3.4
    corner = lambda k, z: Vector((.32, -.25, 0)) + Vector(((1, 1, -1, -1)[k % 4], (1, -1, -1, 1)[k % 4], 0)) * (foot + (head - foot) * (z - 1.7) / (top - 1.7)) + Z * z
    levels = [1.7 + (top - 1.7) * k / 17 for k in range(18)]
    for k in range(4):
        s.tube(tuple(corner(k, 1.7)), tuple(corner(k, top)), .035, "steel", 6)
        for j, (a, b) in enumerate(zip(levels, levels[1:])):
            s.tube(tuple(corner(k + j % 2, a)), tuple(corner(k + 1 - j % 2, b)), .02, "steel", 5)
            if j % 2:
                s.tube(tuple(corner(k, a)), tuple(corner(k + 1, a)), .02, DEEP, 5)
    slab(.32, -.25, .3, .3, top, top + .22, DEEP, .03)
    s.tube((.32, -.25, top + .2), (.32, -.25, h - .02), .03, "steel", 6)
    drum(.32, -.25, .06, h - .16, h - .01, "fuel", 10, .02)
    # the dark box with its two rods
    slab(-.8, .75, .8, .9, .16, 1.9, DEEP, .05)
    slab(-.8, .29, .4, .04, .6, 1.4, "steel", .01)
    for y, r, end in ((.55, .13, 8.2), (.95, .1, 7.0)):
        s.tube((-.8, y, 1.85), (-.8, y, end - 3.2), r, SHELL, 12)
        s.tube((-.8, y, end - 3.3), (-.8, y, end - .5), r * .55, DEEP, 10)
        s.tube((-.8, y, end - .6), (-.8, y, end + 3.0), .026, "steel", 6)
    slab(-.8, .55, .3, .3, 3.1, 3.45, "fuel", .02)
    for x, y, end in ((1.12, .95, 5.2), (-.95, -1.0, 4.3), (.6, 1.1, 3.4)):
        slab(x, y, .2, .2, .16, .9, SHELL, .03)
        s.tube((x, y, .9), (x, y, end), .02, "steel", 6)


TUG_CORNER, TUG_HIGH, TUG_BELL = 3.5, 1.0, .24  # the same as in Tug.h


@shape("cargo_tug")
def cargo_tug(h):
    """Lies flat on the lid of a container (z = 0) and holds its four corners. The thrusters are at the ends of four arms, beside the container, so that their jets pass it.
    Two large balls are hydrogen, two small ones oxygen, and the battery is between them."""
    c = TUG_CORNER
    slab(0, 0, 3.0, 3.0, .12, .42, DEEP)
    slab(0, 0, .95, 1.5, .4, 1.25, SHELL, .1)  # battery and computer
    slab(0, 0, .62, 1.1, 1.24, 1.32, DEEP, .02)
    ball = lambda x, y, z, r, m: s.lathe(frame(Vector((x, y, z)), X, Y, Z), [(max(.01, r * math.cos(a)), r * math.sin(a)) for a in (math.pi * i / 16 - math.pi / 2 for i in range(17))], m, 28, .5)
    for i in (-1, 1):
        ball(i * 1.45, 0, 1.33, .95, "gas")
        drum(i * 1.45, 0, .5, .4, .62, "steel", 20, .02)
        skin(frame(Vector((i * 1.45, 0, 1.33)), X, Y, Z), [(.95, -.06), (.97, -.05), (.97, .05), (.95, .06)], DEEP)
        ball(0, i * 1.45, 1.08, .7, SHELL)
        drum(0, i * 1.45, .34, .4, .55, "steel", 20, .02)
        skin(frame(Vector((0, i * 1.45, 1.08)), X, Y, Z), [(.7, -.05), (.72, -.04), (.72, .04), (.7, .05)], DEEP)
        # a frame around the tanks
        slab(i * 2.3, 0, .2, 4.4, .5, .72, "steel", .03)
        slab(0, i * 2.3, 4.4, .2, .5, .72, "steel", .03)
        slab(i * 1.9, 0, .8, .3, .5, .66, "steel", .03)
        slab(0, i * 1.9, .3, .8, .5, .66, "steel", .03)
    for x in (-1, 1):
        for y in (-1, 1):
            # hooks at the dark corners of the container
            slab(x * 2.45, y * 2.45, .62, .62, 0, .5, "steel", .05)
            slab(x * 2.45, y * 2.45, .8, .8, .42, 1.0, SHELL, .08)
            strut((x * 1.1, y * 1.1, .4), (x * 2.4, y * 2.4, .62), .3, .3, SHELL)
            strut((x * 2.4, y * 2.4, .8), (x * (c - .1), y * (c - .1), TUG_HIGH), .36, .36, SHELL)
            for i, j in ((.0, .3), (.3, .0)):  # hydrogen and oxygen run beside the arm
                strut((x * (1.0 + i), y * (1.0 + j), .62), (x * (c - .3 + i * .6), y * (c - .3 + j * .6), TUG_HIGH + .2), .07, .07, "gas" if i else "steel")
            # four bells: two to the sides, one up and one past the container
            slab(x * c, y * c, .52, .52, TUG_HIGH - .3, TUG_HIGH + .3, DEEP, .05)
            at = Vector((x * c, y * c, TUG_HIGH))
            for n in (X * x, Y * y, Z, -Z):
                s.lathe(frame(at + n * .24, Y if abs(n.x) > .5 else X, n.cross(Y if abs(n.x) > .5 else X), n), [(.2, 0), (.2, .07), (.14, .09)], "steel", 16, .5)
                engine_bell(at + n * .28, n, TUG_BELL, .3)
    # who comes near sees where the flames are
    for i in (-1, 1):
        hazard(frame(Vector((0, i * 2.41, .61)), X * -i, Z, Y * i), 1.5, .2, .24, base=False)
        hazard(frame(Vector((i * 2.41, 0, .61)), Y * i, Z, X * i), 1.5, .2, .24, base=False)
    # a mast for the white lamp, green and red ones stand at the hooks
    drum(0, 0, .06, 1.3, 2.2, DEEP, 10, .01)
    for y in (-1, 1):
        drum(0, y * 2.3, .06, .7, 1.05, DEEP, 10, .01)
        # a fork for a searchlight, beside the container so that it can look past it
        for x in (-1, 1):
            strut((x * .37, y * 2.25, .85), (x * .37, y * 3.2, .85), .1, .1, SHELL)


@shape("cargo_tug_light")
def cargo_tug_light(h):
    drum(0, 0, .13, 2.2, 2.45, n=14, c=.04)
    for y in (-1, 1):
        drum(0, y * 2.3, .11, 1.05, 1.27, n=14, c=.04)


@piece("tug_lamp")
def tug_lamp():
    drum(0, 0, .13, 0, .25, n=14, c=.04)


@shape("tug_dock")
def tug_dock(h):
    """Where a tug rests and gets gas and power: four locks for its hooks, a pusher in the middle that sends it off, and the hoses."""
    slab(0, 0, 5.4, 5.4, 0, .3, DEEP)
    for i in (-1, 1):
        slab(i * 2.45, 0, .5, 5.4, .28, .62)
        slab(0, i * 2.45, 4.4, .5, .28, .62)
        for j in (-1, 1):
            slab(i * 2.45, j * 2.45, .58, .58, .6, h - .3, SHELL)
            slab(i * 2.45, j * 2.45, .5, .5, h - .32, h, "steel", .03)
            strut((i * .5, j * .5, .5), (i * 2.2, j * 2.2, .5), .24, .24, "steel")
    drum(0, 0, .75, .28, .8, SHELL)
    drum(0, 0, .42, .78, h - .02, "steel", 24, .03)  # the pusher
    hazard(frame(Vector((1.45, 0, .305)), X, Y, Z), 1.0, 2.4, .4, base=False)
    for i in (-1, 1):
        drum(-1.4, i * .9, .3, .28, .9, "gas" if i > 0 else "steel", 18, .04)
        strut((-1.4, i * .9, .8), (-.3, i * .35, .8), .12, .12, "gas" if i > 0 else "steel")


@shape("grapple_fixture")
def grapple_fixture(h):
    """Where an arm holds a ship: a strong plate, a pin with a head between three guides, a yellow ring to aim at, and stripes that warn."""
    slab(0, 0, 2.5, 2.5, 0, .22, DEEP)
    hazard(frame(Vector((0, 0, .215)), X, Y, Z), 2.4, 2.4, base=False)  # nobody should stand between this and the arm
    drum(0, 0, 1.0, .2, .36, DEEP)
    s.lathe(frame(Vector((0, 0, .3)), X, Y, Z), [(.95, 0), (.95, .13), (.7, .13), (.7, 0)], "paint_yellow", 32, .5)
    drum(0, 0, .34, .34, .6, "steel", 24)
    drum(0, 0, .15, .55, 1.1, "steel", 16, .02)
    drum(0, 0, .28, 1.05, 1.27, "steel", 24, .05)
    for k in range(3):
        a = k * math.tau / 3
        c, n = math.cos(a), math.sin(a)
        strut((c * .95, n * .95, .3), (c * .6, n * .6, .75), .14, .14, SHELL)


@shape("position_lamp")
def position_lamp(h):
    slab(0, 0, .6, .6, 0, .15)
    drum(0, 0, .1, .15, .8, DEEP, 10, .02)


@shape("position_lamp_light")
def position_lamp_light(h):
    drum(0, 0, .28, .7, 1.2, n=16, c=.1)


@shape("flood_light")
def flood_light(h):
    """A mast. Its head is a piece of its own, because it is turned to what it has to light."""
    slab(0, 0, .9, .9, 0, .2, DEEP)
    drum(0, 0, .13, .2, h - .5, SHELL, 14, .02)


@shape("flood_light_head")
def flood_light_head(h):
    """It shines to +Z, the middle is where it turns."""
    m = h / 2  # is taken away again
    slab(0, 0, .5, .5, m - .35, m - .1, DEEP)
    slab(0, 0, 1.15, .8, m - .15, m + .3)
    slab(0, 0, 1.0, .65, m + .28, m + .33, "glow", .01)


@shape("searchlight")
def searchlight(h):
    """The mount of a searchlight: a plate that turns and a fork. Its head is the piece of the same name."""
    slab(0, 0, .8, .8, 0, .12, DEEP)
    drum(0, 0, .3, .12, .24, "steel", 20, .03)
    slab(0, 0, .3, 1.12, .22, .32, SHELL, .03)
    for y in (-1, 1):
        slab(0, y * .52, .22, .08, .3, .95, SHELL, .03)


@piece("searchlight_head")
def searchlight_head():
    """It shines to +Z, the middle is where it turns."""
    m = frame(Vector(), X, Y, Z)
    s.lathe(m, [(.12, -.42), (.24, -.38), (.4, -.1), (.42, .26)], DEEP, 28, .5)
    skin(m, [(.42, .24), (.45, .26), (.45, .4), (.4, .4), (.38, .3)], SHELL, 28)
    s.lathe(m, [(.36, .2), (.39, .31)], "glow", 28, .5)
    for a in (-1, 0, 1):  # cooling fins
        skin(m, [(.3, -.3 + a * .07), (.38, -.28 + a * .07), (.3, -.26 + a * .07)], "steel", 28)


# ---------------------------------------------------------------- where goods are made: rough outlines
@shape("mine")
def mine(h):
    slab(0, 0, 5.2, 5.2, 0, .5)
    for i in (-1, 1):
        for j in (-1, 1):
            strut((i * 2.3, j * 2.3, .4), (i * .8, j * .8, 4.6), .32, .32, SHELL)
    slab(0, 0, 2.2, 2.2, 4.2, 4.8)
    drum(0, 0, .75, .5, 4.2, DEEP)
    s.lathe(frame(Vector((0, 0, 4.8)), X, Y, Z), [(.8, 0), (.08, h - 4.8)], DEEP, 20, .5)


@shape("ice_melter")
def ice_melter(h):
    slab(0, 0, 5.2, 5.2, 0, 1.6)
    taper((2.0, 2.0), (5.2, 5.2), 1.6, h - .4)
    slab(0, 0, 5.3, 5.3, h - .4, h)
    slab(0, 0, 4.6, 4.6, h - .05, h + .01, DEEP, .005)


@shape("refinery")
def refinery(h):
    slab(0, 0, 5.4, 5.4, 0, .6)
    for x, y, r, top in ((-1.4, -1.3, 1.15, 5.45), (1.35, -1.5, .85, 4.5), (1.6, .5, .6, 5.1), (-1.6, 1.5, .85, 3.3)):
        drum(x, y, r, .6, top)
        drum(x, y, r + .09, top * .62, top * .62 + .25, DEEP)
    slab(.5, 1.7, 2.0, 1.4, .6, 2.6)


@shape("factory")
def factory(h):
    """A high hall with a long lit opening, and beside it, lower, three drums where the material goes in."""
    slab(0, 0, CELL, CELL, 0, 2.3, c=.03)
    slab(-1.0, 0, 3.5, CELL, 2.3, h - .02, c=.12)
    slab(.77, 0, .08, 4.4, 3.3, 4.2, DEEP, .01)
    slab(.80, 0, .06, 4.2, 3.4, 4.1, "glow", .01)
    for y in (-1.75, 0, 1.75):
        lying(.9, 2.7, y, 3.0, .78, n=28)
        lying(1.6, 1.85, y, 3.0, .85, DEEP, 28, .04)
    slab(-1.0, 0, 1.4, 4.6, h - .06, h, DEEP, .01)


# ---------------------------------------------------------------- what moves: open frames and arms
def container_sides(draw):
    """Every side of a container: a frame at its middle, seen from outside, and whether it is a wall."""
    c = Vector((0, 0, HALF))
    for n, v in ((X, Z), (-X, Z), (Y, Z), (-Y, Z), (Z, Y), (-Z, Y)):
        draw(frame(c, v.cross(n), v, n), abs(n.z) < .5)


@shape("container_light")
def container_light(h):
    """What has the colour of the goods. Strong edges, and pressed walls behind them on all six sides, so that one always sees where a container ends."""
    e, w = HALF - .02, .36
    s.box(frame(Vector((0, 0, HALF)), X, Y, Z), (2 * e - .4,) * 3, SHELL, .01, .5)
    for i in range(3):
        for a in (-1, 1):
            for b in (-1, 1):
                at, size = [0, 0, 0], [w, w, w]
                size[i] = 2 * e - 1.0
                at[(i + 1) % 3], at[(i + 2) % 3] = a * (e - w / 2), b * (e - w / 2)
                s.box(frame(Vector(at) + Z * HALF, X, Y, Z), size, SHELL, .05, .5)

    def draw(m, wall_):
        low, high = e - .21, e - .06
        def pressed(line):
            k = len(line)
            mid = [sum(p[i] for p in line) / k for i in (0, 1)]
            small = [tuple(q + (.09 if q < g else -.09) for q, g in zip(p, mid)) for p in line]
            s.add([m @ Vector((*p, low)) for p in line] + [m @ Vector((*p, high)) for p in small],
                  [tuple(range(k, 2 * k))] + [(i, (i + 1) % k, k + (i + 1) % k, k + i) for i in range(k)], SHELL, tone=.5)
        if wall_:
            for x in (-1.7, -.85, 0, .85, 1.7):  # ribs, with a field for the name above them
                pressed([(x - .27, -2.1), (x + .27, -2.1), (x + .27, .95), (x - .27, .95)])
            pressed([(-2.05, 1.2), (2.05, 1.2), (2.05, 2.1), (-2.05, 2.1)])
        else:
            pressed([(-2.1, -2.1), (-.1, -2.1), (-.95, .1), (-2.1, .1)])
            pressed([(.35, -2.1), (2.1, -2.1), (2.1, .1), (-.5, .1)])
            pressed([(-2.1, .5), (2.1, .5), (2.1, 2.1), (-2.1, 2.1)])
    container_sides(draw)


def container_frame():
    e, w = HALF - .02, .36
    for i in range(3):
        for a in (-1, 1):
            for b in (-1, 1):
                at, size = [0, 0, 0], [w, w, w]
                size[i] = 2 * e - 1.0
                at[(i + 1) % 3], at[(i + 2) % 3] = a * (e - w / 2), b * (e - w / 2)
                s.box(frame(Vector(at) + Z * HALF, X, Y, Z), size, SHELL, .05, .5)


@shape("container_tank_light")
def container_tank_light(h):
    """The frame of a container and in it a plain ball, as large as the frame allows. Both have the colour of what is in it: light blue is water."""
    container_frame()
    k, r = 16, HALF - .07
    s.lathe(frame(Vector((0, 0, HALF)), X, Y, Z), [(max(.01, r * math.cos(a)), r * math.sin(a)) for a in (math.pi * (i / (2 * k)) - math.pi / 2 for i in range(2 * k + 1))], SHELL, 56, .5)


def container_corners():
    """Dark corners where clamps and cranes hold it, the same on every kind of container."""
    e = HALF - .02
    for x in (-1, 1):
        for y in (-1, 1):
            for z in (-1, 1):
                at = Vector((x, y, z)) * (e - .26) + Z * HALF
                s.box(frame(at, X, Y, Z), (.52, .52, .52), "steel", .05, .5)
                for n, u in ((X, Y), (Y, Z), (Z, X)):
                    n = n * (x if n is X else y if n is Y else z)
                    s.box(frame(at + n * .255, u, n.cross(u), n), (.22, .3, .02), DEEP, .004, .5)


@shape("container_tank")
def container_tank(h):
    """What is the same on every tank container: corners, the arms that hold the ball, and signs."""
    e, c = HALF - .02, Vector((0, 0, HALF))
    container_corners()
    for x in (-1, 1):
        for y in (-1, 1):
            for z in (-1, 1):
                k = Vector((x, y, z))
                strut(tuple(k * (e - .4) + c), tuple(k * 1.5 + c), .3, .3, DEEP)
    for n in (X, -X, Y, -Y):  # a sign on every side, held between the bars
        u = Z.cross(n)
        s.box(frame(c + n * (e - .1) + Z * 1.98, u, Z, n), (3.4, .62, .06), DEEP, .01, .5)
        letters("HIGH PRESSURE", frame(c + n * (e - .07) + Z * 1.98, u, Z, n), .4, "paint_yellow", .01)


@shape("container")
def container(h):
    """What is the same on every container: dark corners where clamps and cranes hold it, and white letters."""
    e = HALF - .02
    container_corners()

    def draw(m, wall_):
        at = lambda x, y: m @ s.Matrix.Translation(Vector((x, y, e - .055)))
        if wall_:
            letters("FREIGHT", at(-.55, 1.65), .52, "paint_white", .012)
            letters("55-M3 166", at(1.4, 1.65), .2, "paint_white", .012)
        else:
            letters("FREIGHT", at(-.5, 1.45), .62, "paint_white", .012)
            letters("BELT TRANSPORT", at(-.75, .85), .24, "paint_white", .012)
    container_sides(draw)


@shape("crane")
def crane(h):
    for y in (-2.3, 2.3):
        slab(0, y, 5.0, .7, 0, .6)
        for x in (-1, 1):
            strut((x * 2.1, y, .5), (x * 1.1, y, 4.4), .42, .42, SHELL)
    slab(0, 0, 3.0, 5.4, 4.3, 4.9)
    slab(0, .4, 1.6, 1.8, 4.9, h)
    slab(0, 0, 1.2, 1.2, 3.4, 4.3, DEEP)


@shape("cargo_rail")
def cargo_rail(h):
    for x in (-1.85, 0, 1.85):
        slab(x, 0, .5, 4.6, 0, .45, DEEP)
    for y in (-1.6, 1.6):
        slab(0, y, CELL, .5, .45, 1.1, c=.04)


@shape("berthing_arm")
def berthing_arm(h):
    """The arm as the game shows it, half open, for the sheet of all components: its three parts put together."""
    turn = lambda x, y, z, degrees: s.Matrix.Translation(Vector((x, y, z))) @ s.Matrix.Rotation(math.radians(degrees), 4, "Z")
    for part, m in ((arm_carriage, turn(-7.5, -3, 1.5, 0)), (arm_upper, turn(-7.5, -3, 1.5, 0)), (arm_fore, turn(6.5, -3, 1.5, 148))):
        first = len(s.verts)
        part()
        s.verts[first:] = [m @ Vector(v) for v in s.verts[first:]]


# the same arm in three parts that move, see AMercatorYard::Draw. X runs along a part, from the joint at 0 to the next one at 14 m
@piece("arm_carriage")
def arm_carriage():
    slab(0, 0, 3.0, 2.6, -1.3, -.55)
    for x in (-1.2, 1.2):
        slab(x, 0, .5, 3.0, -1.5, -.9, DEEP)
    drum(0, 0, 1.0, -.55, -.1, "steel")


@piece("arm_upper")
def arm_upper():
    drum(0, 0, 1.0, -.1, .75)
    slab(7, 0, 12.6, .85, 0, .65)
    slab(7, 0, 9.0, .95, .2, .45, DEEP, .02)
    drum(14, 0, .9, -.1, .75)


@piece("arm_fore")
def arm_fore():
    drum(0, 0, .85, .8, 1.6)
    slab(6.4, 0, 11.6, .7, .9, 1.5)
    slab(6.4, 0, 8.0, .8, 1.08, 1.32, DEEP, .02)
    drum(12.6, 0, .7, -.5, 1.6)
    slab(13.3, 0, .7, 2.6, -.6, .6, "steel")
    for y in (-1.15, 1.15):  # the claws around a beam
        slab(14.1, y, 1.5, .35, -.45, .45, DEEP)
        n = Vector((0, 1 if y > 0 else -1, 0))
        hazard(frame(Vector((14.1, y, 0)) + n * .175, Z.cross(n), Z, n), 1.44, .84, .4)
        hazard(frame(Vector((14.1, y, .45)), X, Y, Z), 1.44, .3, .3)


@shape("transfer_cabin")
def transfer_cabin(h):
    for y in (-1.6, 1.6):
        slab(0, y, 5.2, .5, 0, .5, DEEP)
    slab(0, 0, 5.3, 4.4, .5, 4.9, c=1.1)


# ---------------------------------------------------------------- pieces: the neighbours of a block decide which ones it gets, see FAssembly::Pieces
# The import mirrors Y, so what has to be at +Y in the game is made at -Y here.
CHORD = 2.55


# a beam in a line: a light lattice like the spokes of the first station
@piece("frame_line")
def frame_line():
    for y in (-CHORD, CHORD):
        for z in (-CHORD, CHORD):
            s.box(frame(Vector((0, y, z)), X, Y, Z), (CELL, .38, .38), SHELL, .05, .5)
            for x in (-1, 1):
                s.box(frame(Vector((x * (HALF - .25), y * .985, z * .985)), X, Y, Z), (.5, .5, .5), "steel", .05, .5)
    for x in (-1, 1):  # half of a frame at each end, two beams make a whole one
        for a in (-CHORD, CHORD):
            s.box(frame(Vector((x * (HALF - .08), 0, a)), X, Y, Z), (.16, 4.8, .26), SHELL, .03, .5)
            s.box(frame(Vector((x * (HALF - .08), a, 0)), X, Y, Z), (.16, .26, 4.8), SHELL, .03, .5)


# a side where nothing is attached: a strong strut, and across it a thin one with a damper. Turned by 90 degrees on every second beam, so it makes a zigzag
@piece("frame_lattice")
def frame_lattice():
    strut((-2.45, -2.45, CHORD), (2.45, 2.45, CHORD), .2, .2, SHELL)
    for k in (-1, 1):
        s.tube((k * 2.45, -k * 2.45, CHORD), (0, 0, CHORD), .06, "steel", 8)
        s.tube((k * 1.3, -k * 1.3, CHORD), (0, 0, CHORD), .1, DEEP, 10)
    s.box(frame(Vector((0, 0, CHORD)), (X + Y).normalized(), (Y - X).normalized(), Z), (.5, .4, .3), "steel", .04, .5)


@piece("frame_cargo")
def frame_cargo():
    """A container lies here: the same lattice with four locks."""
    frame_lattice()
    for x in (-1, 1):
        for y in (-1, 1):
            slab(x * 2.2, y * 2.2, .5, .5, 2.45, HALF - .04, DEEP, .05)


@piece("frame_mount")
def frame_mount():
    """Something else stands here: a plate that takes it, held at the four corners."""
    slab(0, 0, 3.4, 3.4, 2.42, 2.6, SHELL, .06)
    slab(0, 0, 3.0, 3.0, 2.58, HALF - .01, DEEP, .04)
    for x in (-1, 1):
        for y in (-1, 1):
            strut((x * 1.6, y * 1.6, 2.51), (x * 2.5, y * 2.5, 2.51), .3, .16, SHELL)


@piece("frame_knot")
def frame_knot():
    """Lines of beams meet: heavy bars all around and a plate in every corner. The same from all six sides, and open in the middle of each."""
    for i in range(3):
        for p in (-1, 1):
            for q in (-1, 1):
                v = [0, 0, 0]
                v[(i + 1) % 3], v[(i + 2) % 3] = p * 2.48, q * 2.48
                size = [.52, .52, .52]
                size[i] = CELL
                s.box(frame(Vector(v), X, Y, Z), size, SHELL, .06, .5)
    for x in (-1, 1):
        for y in (-1, 1):
            for z in (-1, 1):
                s.box(frame(Vector((x, y, z)) * 2.38, X, Y, Z), (.75, .75, .75), "steel", .1, .5)
    for n, u in ((X, Y), (-X, Y), (Y, X), (-Y, X), (Z, X), (-Z, X)):
        v = n.cross(u)
        for a in (-1, 1):
            for b in (-1, 1):
                flat = [(2.3, 2.3), (.55, 2.3), (2.3, .55)]
                if a * b < 0:
                    flat.reverse()
                p = [u * (i * a) + v * (j * b) + n * z for z in (2.45, 2.6) for i, j in flat]
                s.add(p, [(2, 1, 0), (3, 4, 5), (0, 1, 4, 3), (1, 2, 5, 4), (2, 0, 3, 5)], SHELL, tone=.5)


def lines(z0, z1, m, collars):
    """The bundle that carries power, water, air, fuel, gas and cooling: one thick pipe and four thin ones."""
    s.lathe(m, [(.5, z0), (.5, z1)], DEEP, 12, .5)
    for k in range(4):
        a = k * math.tau / 4 + math.tau / 8
        s.lathe(m @ frame(Vector((.72 * math.cos(a), .72 * math.sin(a), 0)), X, Y, Z), [(.15, z0), (.15, z1)], "steel", 10, .5)
    for z in collars:
        s.lathe(m, [(.86, z - .14), (.92, z - .08), (.92, z + .08), (.86, z + .14)], SHELL, 16, .5)


@piece("pipe_line")
def pipe_line():
    lines(-HALF, HALF, frame(Vector(), Y, Z, X), (-HALF / 2, HALF / 2))


@piece("pipe_hub")
def pipe_hub():
    s.box(frame(Vector(), X, Y, Z), (1.9, 1.9, 1.9), DEEP, .3, .5)


@piece("pipe_arm")
def pipe_arm():
    lines(.7, HALF, frame(Vector(), X, Y, Z), (1.5,))


# where people go: a round tube. It opens only to neighbours where one can walk
def ring_at(m, z, r=1.74, wide=.16, high=.16, material="steel"):
    """A collar around a tube."""
    s.lathe(m, [(r - .02, z - wide), (r + high, z - wide * .75), (r + high, z + wide * .75), (r - .02, z + wide)], material, 36, .5)


def bolts(m, z, r, count, size=.13):
    for k in range(count):
        a = k * math.tau / count
        u = m.to_3x3() @ Vector((math.cos(a), math.sin(a), 0))
        n = m.to_3x3() @ Z
        s.box(frame(m @ Vector((r * math.cos(a), r * math.sin(a), z)), u, n.cross(u), n), (size, size, size), DEEP, .02, .5)


@piece("tube_line")
def tube_line():
    m = frame(Vector(), Y, Z, X)
    s.lathe(m, [(1.62, -HALF), (1.62, HALF)], DEEP, 36, .5)
    for a, b in ((-2.42, -.98), (-.86, .86), (.98, 2.42)):  # light covers with dark joints between them
        s.lathe(m, [(1.62, a), (1.74, a + .05), (1.74, b - .05), (1.62, b)], SHELL, 36, .5)
    for x in (-1, 1):  # half of a joint, the next tube has the other half
        z = x * (HALF - .1)
        s.lathe(m, [(1.6, z - .1), (1.92, z - .08), (1.92, z + .08), (1.6, z + .1)], "steel", 36, .5)
        bolts(m, x * (HALF - .24), 1.8, 12)
    for k in range(3):  # cables in two channels
        s.tube((-HALF, 1.32 + k * .08, 1.32 - k * .08), (HALF, 1.32 + k * .08, 1.32 - k * .08), .05, ("copper", DEEP, "steel")[k], 8)
        s.tube((-HALF, -1.32 - k * .08, 1.32 - k * .08), (HALF, -1.32 - k * .08, 1.32 - k * .08), .05, ("steel", DEEP, DEEP)[k], 8)
    for x in (-1.7, 0, 1.7):
        for y in (-1, 1):
            u = Vector((0, y, 1)).normalized()
            s.box(frame(Vector((x, y * 1.33, 1.33)), X, u.cross(X), u), (.14, .5, .16), "steel", .03, .5)


@piece("tube_hub")
def tube_hub():
    """Three short drums through each other: a flat round cover on each of the six sides, for a tube, a window, or nothing."""
    for n, u in ((X, Y), (Y, Z), (Z, X)):
        m = frame(Vector(), u, n.cross(u), n)
        s.lathe(m, [(1.5, -1.96), (1.64, -1.86), (1.64, 1.86), (1.5, 1.96)], SHELL, 36, .5)
        for z in (-1, 1):
            ring_at(m, z * 1.76, 1.62, .1, .1)
            s.lathe(m, [(1.3, z * 1.95 - .015), (1.3, z * 1.95 + .025)], DEEP, 36, .5)
    for x in (-1, 1):
        for y in (-1, 1):
            for z in (-1, 1):
                n = Vector((x, y, z)).normalized()
                u = n.cross(Z).normalized()
                s.box(frame(n * 1.86, u, n.cross(u), n), (1.0, 1.0, .5), DEEP, .12, .5)
                s.box(frame(n * 2.1, u, n.cross(u), n), (.62, .62, .14), "steel", .04, .5)


@piece("tube_arm")
def tube_arm():
    m = frame(Vector(), X, Y, Z)
    s.lathe(m, [(1.62, 1.8), (1.62, HALF)], DEEP, 36, .5)
    s.lathe(m, [(1.62, 2.02), (1.74, 2.06), (1.74, 2.36), (1.62, 2.4)], SHELL, 36, .5)
    s.lathe(m, [(1.6, HALF - .2), (1.92, HALF - .18), (1.92, HALF - .02), (1.6, HALF)], "steel", 36, .5)
    bolts(m, HALF - .24, 1.8, 12)


@piece("tube_window")
def tube_window():
    """A round window, one sees the way behind it. Above and below it a handle for those who work outside."""
    m = frame(Vector(), X, Y, Z)
    s.lathe(m, [(.74, 1.5), (.74, 1.98), (.66, 2.05), (.52, 2.05), (.48, 2.0)], "steel", 32, .5)
    bolts(m, 2.03, .64, 8, .07)
    n = 28
    round_ = [(.5 * math.cos(k * math.tau / n), .5 * math.sin(k * math.tau / n)) for k in range(n)]
    s.uvs[len(s.faces)] = [(.5 - y * .8, .5 + x * .8) for x, y in round_]
    s.add([Vector((x, y, 2.03)) for x, y in round_], [tuple(range(n))], "pane_way", tone=0)
    for x in (-1, 1):
        s.tube((x * .95, -.35, 2.02), (x * .95, .35, 2.02), .035, "paint_yellow", 8)
        for y in (-.35, .35):
            s.tube((x * .95, y, 1.4), (x * .95, y, 2.02), .035, "paint_yellow", 8)


@piece("tube_brace")
def tube_brace():
    """Holds a tube in the lattice around it."""
    for x in (-1.6, 1.6):
        for y in (-1, 1):
            for z in (-1, 1):
                strut((x, y * 1.15, z * 1.15), (x, y * 2.45, z * 2.45), .2, .2, DEEP)


# A room: a dark body, and around it a light skin of eight parts, one for each corner. A corner looks at its three sides: if one is free it is flat, if two are
# free their edge is round, and if all three are free it is a part of a ball. So rooms that touch grow into one body.
ROUND = .22  # small against 5.5 m: a round edge of a metre looked like a toy


@piece("room_body")
def room_body():
    s.box(frame(Vector(), X, Y, Z), (4.9, 4.9, 4.9), DEEP, .8, .5)
    for i in range(3):  # touches what is beside it
        size = [3.4, 3.4, 3.4]
        size[i] = CELL - .02
        s.box(frame(Vector(), X, Y, Z), size, DEEP, .02, .5)


def sheet(points, wide):
    """A curved surface: rows of points, seen from outside in the coordinates of the game."""
    n = len(points) // wide
    s.add([Vector((x, -y, z)) for x, y, z in points], [(r * wide + k, r * wide + k + 1, (r + 1) * wide + k + 1, (r + 1) * wide + k) for r in range(n - 1) for k in range(wide - 1)], SHELL, tone=.5)


# Of flat quarters there are two, at +X +Y and at +X -Y. So nothing has to be turned by 90 degrees, and the grain of the plates has one direction on a whole side.
@piece("skin_flat_a")
def skin_flat_a():
    sheet([(x, y, HALF) for x in (0, HALF) for y in (0, HALF)], 2)


@piece("skin_flat_b")
def skin_flat_b():
    sheet([(x, y, HALF) for x in (0, HALF) for y in (-HALF, 0)], 2)


def bend(k, n=3):
    a = math.pi / 2 * k / n
    return HALF - ROUND + ROUND * math.sin(a), HALF - ROUND + ROUND * math.cos(a)


@piece("skin_edge")
def skin_edge():
    """Free at +Z and +X, it goes on to +Y."""
    line = [(0, HALF)] + [bend(k) for k in range(4)] + [(HALF, 0)]
    sheet([(x, y, z) for x, z in line for y in (0, HALF)], 2)


@piece("skin_corner")
def skin_corner():
    """Free at +X, +Y and +Z."""
    c, n = HALF - ROUND, 3
    # the flat parts of the three sides, the three edges, and an eighth of a ball
    for turn in range(3):
        def at(*p, turn=turn):
            return p[-turn:] + p[:-turn] if turn else p
        sheet([at(x, y, HALF) for x in (0, c) for y in (0, c)], 2)
        sheet([at(x, y, z) for x, z in (bend(k) for k in range(n + 1)) for y in (0, c)], 2)
    points = []
    for i in range(n + 1):
        for k in range(n + 1):
            a, b = math.pi / 2 * i / n, math.pi / 2 * k / n
            points.append((c + ROUND * math.sin(a) * math.cos(b), c + ROUND * math.sin(a) * math.sin(b), c + ROUND * math.cos(a)))
    s.add([Vector((x, -y, z)) for x, y, z in points], [f for i in range(n) for k in range(n) for f in (
        [(i * (n + 1) + k, i * (n + 1) + k + 1, (i + 1) * (n + 1) + k + 1, (i + 1) * (n + 1) + k)] if i else [(0, n + 2 + k, n + 1 + k)])], SHELL, tone=.5)


# The radiation shield, a wall of blocks with cut corners. Z is through the wall, the quarter at +X +Y.
def inside(poly, line):
    """The part of a convex polygon that lies inside of another one, which goes against the clock."""
    for a, b in zip(line, line[1:] + line[:1]):
        side = lambda p: (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
        new = []
        for p, q in zip(poly, poly[1:] + poly[:1]):
            if side(p) >= 0:
                new.append(p)
            if side(p) * side(q) < 0:
                k = side(p) / (side(p) - side(q))
                new.append((p[0] + (q[0] - p[0]) * k, p[1] + (q[1] - p[1]) * k))
        poly = new
        if len(poly) < 3:
            return []
    return poly


def shield(line):
    """Only a black plate, 1.2 m thick. What it is stands on its border, see shield_rim."""
    def build():
        n, d = len(line), .6
        p = [(x, -y) for x, y in line]
        if sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1])) < 0:
            p.reverse()
        c = .08  # cut edges, but not where the next quarter begins
        small = [(x - c if x > HALF - .01 else x, y - math.copysign(c, y) if abs(y) > HALF - .01 else y) for x, y in p]
        s.add([Vector((x, y, z)) for q, z in ((small, -d), (p, c - d), (p, d - c), (small, d)) for x, y in q],
              [tuple(range(n))[::-1], tuple(range(3 * n, 4 * n))] + [(f * n + k, f * n + (k + 1) % n, (f + 1) * n + (k + 1) % n, (f + 1) * n + k) for f in range(3) for k in range(n)], DEEP, tone=.5)
    return build


@piece("shield_rim")
def shield_rim():
    """Letters along a free border, on both faces. X is outwards."""
    for n in (Z, -Z):
        u = X.cross(n)
        m = frame(X * (HALF - .5) + n * .6, u, X, n)
        letters("RADIATION", m @ s.Matrix.Translation(Vector((.35, 0, 0))), .44, "paint_yellow", .012)
        c = m @ s.Matrix.Translation(Vector((-1.25, 0, 0)))  # the sign for radiation: a dot and three blades
        fan = lambda r0, r1, a0, a1: s.add([c @ Vector((r * math.cos(a), r * math.sin(a), .012)) for r in (r0, r1) for a in (a0 + (a1 - a0) * k / 6 for k in range(7))],
                                           [(k, 7 + k, 8 + k, k + 1) for k in range(6)], "paint_yellow", tone=.5)
        for k in range(3):
            fan(.09, .26, math.pi / 2 + k * math.tau / 3 - .52, math.pi / 2 + k * math.tau / 3 + .52)
        s.lathe(c, [(.055, 0), (.055, .012)], "paint_yellow", 12, .5)


for name, line in (("flat", [(0, 0), (HALF, 0), (HALF, HALF), (0, HALF)]), ("round", [(0, 0), (HALF, 0), (HALF, HALF - 1.2), (HALF - 1.2, HALF), (0, HALF)])):
    PIECES["shield_%s_a" % name] = shield(line)
    PIECES["shield_%s_b" % name] = shield([(0, 0)] + [(x, -y) for x, y in line[:0:-1]])


# X is up. s stands alone, m goes on to both sides, p ends at +Y, n ends at -Y
END = ROUND + .1  # so far from the side it ends, it does not reach the round edge
ENDS = {"s": (True, True), "m": (False, False), "p": (False, True), "n": (True, False)}


def rect(x0, x1, y0, y1, c=.0):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)] if not c else [(x0 + c, y0), (x1 - c, y0), (x1, y0 + c), (x1, y1 - c), (x1 - c, y1), (x0 + c, y1), (x0, y1 - c), (x0, y0 + c)]


SEES = (-1.95, -1.1, -.25)  # the middle of the windows


def outside(kind, end):
    """The wall of a room, two storeys. Small windows at the height of the eyes and many plates show how large it is. Between the windows of two rooms is a field
    for machines. X is up; an open end stops before the edge of the room. Without a kind nobody looks out."""
    def build():
        lo, hi = -HALF + (END if ENDS[end][0] else .02), HALF - (END if ENDS[end][1] else .02)
        up = lambda line, z=.07, m=SHELL, tone=.5: plate(line, HALF - .02, HALF + z, .02, m, tone)
        for b in (-HALF, 0):
            low = b + (END if b < 0 else .1)
            for y0, y1, tone in ((lo, -1.55, .4), (-1.5, .08, .6), (.13, hi, .5)):
                up(rect(low, b + .9, y0, y1), tone=tone)
            for y0, y1 in ((lo, -.68), (-.63, 1.2), (1.25, hi)):
                up(rect(b + 1.98, b + (2.68 if b < 0 else HALF - END), y0, y1), tone=.5)
            if not kind:  # nothing but large plates
                for y0, y1 in ((lo, -1.2), (-1.15, .2)):
                    up(rect(b + .94, b + 1.94, y0, y1), tone=.45)
            else:
                up(rect(b + .93, b + 1.95, lo + .05, .17), .008, DEEP)
            sides = [lo] + [v for c in SEES for v in (c - .33, c + .33)] + [.2]
            for y0, y1 in zip(sides[::2], sides[1::2]) if kind else ():
                up(rect(b + .94, b + 1.94, y0, y1))
            for c in SEES if kind else ():
                line = rect(b + 1.0, b + 1.88, c - .3, c + .3, .07)
                s.uvs[len(s.faces)] = [((y + HALF) / CELL, (x + HALF) / HALF) for x, y in line][::-1]
                s.add([Vector((x, -y, HALF + .02)) for x, y in line][::-1], [tuple(range(len(line)))], "pane_" + kind, tone=0)
            # the field for machines: below a grille and pipes, above two flaps
            if b < 0:
                up(rect(b + .94, b + 1.94, .26, 1.2), .03, DEEP)
                for k in range(8):
                    s.box(frame(Vector((b + 1.02 + k * .12, -.73, HALF + .04)), X, Y, Z), (.05, .86, .06), "steel", .01, .5)
                up(rect(b + .94, b + 1.94, 1.26, hi), tone=.3)
                for y in (1.5, 1.68, 1.86):
                    s.tube((b + .2, -y, HALF + .11), (b + 2.6, -y, HALF + .11), .05, "steel" if y != 1.68 else "copper", 8)
            else:
                for y0, y1 in ((.26, 1.18), (1.24, hi)):
                    up(rect(b + .94, b + 1.94, y0, y1), .05, tone=.35)
                    s.box(frame(Vector((b + 1.44, -(y0 + .16), HALF + .06)), X, Y, Z), (.3, .06, .05), DEEP, .01, .5)
            for y in (-2.2, -.9, .55, 1.9):  # small caps
                s.box(frame(Vector((b + 2.3, -y, HALF + .075)), X, Y, Z), (.12, .2, .03), DEEP if y < 0 else "steel", .005, .5)
    return build


@piece("wall_door")
def wall_door():
    """A door for work outside, as high as people need it, with a lamp and handles. It covers the field for machines in the lower storey."""
    plate(rect(-2.5, -.2, .75, 2.05, .12), HALF, HALF + .17, .03)
    plate(rect(-2.35, -.4, .9, 1.9, .16), HALF + .1, HALF + .2, .03, "steel")
    plate(rect(-1.1, -.75, 1.2, 1.6, .1), HALF + .18, HALF + .22, .02, DEEP)
    s.box(frame(Vector((-.28, -1.4, HALF + .2)), X, Y, Z), (.08, .5, .08), "glow", .01, .5)
    for y in (.82, 1.98):
        s.tube((-1.9, -y, HALF + .26), (-1.0, -y, HALF + .26), .025, "paint_yellow", 8)
        for x in (-1.9, -1.0):
            s.tube((x, -y, HALF + .1), (x, -y, HALF + .26), .025, "paint_yellow", 8)


@piece("wall_ladder")
def wall_ladder():
    """Steps for people who work outside, from the floor to the roof."""
    for y in (1.96, 2.4):
        s.tube((-2.6, -y, HALF + .2), (2.6, -y, HALF + .2), .025, "paint_yellow", 8)
        for x in (-2.5, -.8, .9, 2.5):
            s.tube((x, -y, HALF), (x, -y, HALF + .2), .025, "paint_yellow", 8)
    for k in range(15):
        s.tube((-2.45 + k * .35, -1.96, HALF + .2), (-2.45 + k * .35, -2.4, HALF + .2), .02, "paint_yellow", 6)


def plate(line, z0, z1, inset, m=SHELL, tone=.5):
    """A plate with cut edges from an outline in the coordinates of the game."""
    p = [(x, -y) for x, y in line]
    if sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1])) < 0:
        p.reverse()
    n = len(p)
    mx, my = (min(v[i] for v in p) + max(v[i] for v in p) for i in (0, 1))
    wx, wy = (max(v[i] for v in p) - min(v[i] for v in p) for i in (0, 1))
    def smaller(x, y):
        # an end that goes on to the next block is not cut
        fy = 1 if abs(abs(y) - HALF) < 1e-4 else 1 - 2 * inset / wy
        return mx / 2 + (x - mx / 2) * (1 - 2 * inset / wx), my / 2 + (y - my / 2) * fy
    points = [Vector((x, y, z0)) for x, y in p] + [Vector((*smaller(x, y), z1)) for x, y in p]
    s.add(points, [tuple(range(n, 2 * n))] + [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)], m, tone=tone)


# what stands on some of the roofs; X and Y are along the edges
@piece("roof_plate")
def roof_plate():
    """On every roof: plates with joints between them, and small flaps."""
    e = HALF - END
    for x0, x1, y0, y1, tone in ((-e, -.6, -e, .4, .45), (-.55, e, -e, -.9, .6), (-.55, .9, -.85, .4, .5), (.95, e, -.85, 1.2, .4), (-e, -1.3, .45, e, .6), (-1.25, .9, .45, e, .45), (.95, e, 1.25, e, .55)):
        plate(rect(x0, x1, y0, y1), HALF - .02, HALF + .06, .02, SHELL, tone)
    for x, y, a, b, m in ((-2.1, -1.9, .3, .16, DEEP), (-1.0, -1.2, .16, .16, "steel"), (.3, -2.0, .42, .2, DEEP), (1.9, -1.6, .16, .3, "steel"), (1.6, .3, .3, .3, DEEP), (-1.9, 1.1, .2, .4, "steel"),
                          (-.4, 1.9, .5, .14, DEEP), (.4, 1.0, .14, .14, "steel"), (1.8, 1.9, .3, .16, DEEP)):
        s.box(frame(Vector((x, y, HALF + .065)), X, Y, Z), (a, b, .03), m, .005, .5)


@piece("roof_unit")
def roof_unit():
    """A machine for air, with pipes."""
    s.box(frame(Vector((-.4, .2, HALF + .4)), X, Y, Z), (1.7, 1.3, .7), SHELL, .05, .5)
    for y in (-.15, .55):
        s.lathe(frame(Vector((-.4, y, HALF + .74)), X, Y, Z), [(.28, 0), (.28, .06), (.22, .07)], DEEP, 20, .5)
    for k in range(6):
        s.box(frame(Vector((-1.26, -.25 + k * .18, HALF + .4)), X, Y, Z), (.03, .1, .5), DEEP, .005, .5)
    for y in (0, .22, .44):
        s.tube((.4, y, HALF + .2), (1.9, y, HALF + .2), .06, "steel" if y != .22 else "copper", 8)
    s.box(frame(Vector((1.95, .22, HALF + .15)), X, Y, Z), (.3, .8, .36), "steel", .03, .5)


@piece("roof_hatch")
def roof_hatch():
    plate([(1.45 * math.cos(k * math.tau / 32), 1.45 * math.sin(k * math.tau / 32)) for k in range(32)], HALF - .02, HALF + .12, .04)
    m = frame(Vector((0, 0, HALF)), X, Y, Z)
    s.lathe(m, [(1.0, .08), (1.0, .2), (.9, .26)], "steel", 32, .5)
    s.lathe(m, [(.86, .1), (.8, .23), (.3, .27)], DEEP, 32, .5)
    bolts(m, .2, .93, 12, .09)
    for y in (-1, 1):
        s.tube((-.4, y * 1.2, HALF + .25), (.4, y * 1.2, HALF + .25), .035, "paint_yellow", 8)


@piece("roof_vents")
def roof_vents():
    plate([(-1.6, -1.0), (1.6, -1.0), (1.6, 1.0), (-1.6, 1.0)], HALF - .02, HALF + .1, .06)
    for x in (-.8, .8):
        s.box(frame(Vector((x, 0, HALF + .1)), X, Y, Z), (1.2, 1.5, .06), DEEP, .02, .5)
        for k in range(7):
            s.box(frame(Vector((x, -.6 + k * .2, HALF + .15)), X, (Y + Z * .5).normalized(), X.cross((Y + Z * .5).normalized())), (1.15, .13, .03), "steel", .01, .5)


# A wing of radiators. X leads away from what gives the heat, Z is through the panel
@piece("radiator_panel")
def radiator_panel():
    """A honeycomb of golden tiles. It goes on without a joint in the next panel."""
    s.box(frame(Vector(), X, Y, Z), (CELL, CELL, .08), DEEP, .01, .5)
    dy, dx, line = CELL / 9, CELL / 10, [(-HALF, -HALF), (HALF, -HALF), (HALF, HALF), (-HALF, HALF)]
    for i in range(11):
        for j in range(-1, 10):
            x, y = -HALF + i * dx, -HALF + (j + .5 + .5 * (i % 2)) * dy
            r = [(x + a * dx * .9, y + b * dy * .9) for a, b in ((-2 / 3, 0), (-1 / 3, -.5), (1 / 3, -.5), (2 / 3, 0), (1 / 3, .5), (-1 / 3, .5))]
            r = inside(r, line)
            if len(r) < 3:
                continue
            k = len(r)
            for z in (1, -1):
                f = [Vector((a, b, z * .03)) for a, b in r] + [Vector((a, b, z * .1)) for a, b in r]
                faces = [tuple(range(k, 2 * k))] + [(q, (q + 1) % k, k + (q + 1) % k, k + q) for q in range(k)]
                s.add(f, faces if z > 0 else [g[::-1] for g in faces], "gold", tone=.3 + .4 * ((i * 7 + j * 3) % 5) / 4)


@piece("radiator_root")
def radiator_root():
    """Here the hot coolant comes in and is given to all pipes."""
    s.lathe(frame(Vector((-2.2, 0, 0)), Z, X, Y), [(.3, -HALF), (.3, HALF)], SHELL, 20, .5)
    for y in (-1.9, 0, 1.9):
        s.lathe(frame(Vector((-2.2, y, 0)), Z, X, Y), [(.29, -.16), (.38, -.12), (.38, .12), (.29, .16)], "steel", 20, .5)
    for y in (-.95, .95):
        s.tube((-HALF, y, 0), (-2.2, y, 0), .16, "copper", 12)
        s.box(frame(Vector((-2.67, y, 0)), X, Y, Z), (.14, .7, .7), DEEP, .04, .5)


@piece("radiator_tip")
def radiator_tip():
    s.lathe(frame(Vector((2.58, 0, 0)), Z, X, Y), [(.16, -HALF), (.16, HALF)], SHELL, 16, .5)
    s.box(frame(Vector((2.58, 0, 0)), X, Y, Z), (.2, .5, .44), "paint_yellow", .04, .5)


@piece("radiator_rim")
def radiator_rim():
    s.box(frame(Vector((2.68, 0, 0)), X, Y, Z), (.13, CELL, .34), SHELL, .03, .5)


@piece("solar_panel")
def solar_panel():
    """Two leaves of dark blue cells on a thin frame, on both sides. A wing is folded like paper when it is brought here, so there is a hinge every half block. X leads away from the ship."""
    for y in (-1, 1):
        for x in (-1, 1):
            s.box(frame(Vector((x * 1.375, y * 1.29, 0)), X, Y, Z), (2.62, 2.3, .07), "cells", .005, .5)
        s.tube((-HALF, y * 2.52, 0), (HALF, y * 2.52, 0), .08, "rail", 12)  # round: a part of it always mirrors the sun, a flat edge only from one direction
        s.box(frame(Vector((0, y * .07, 0)), X, Y, Z), (CELL, .07, .14), SHELL, .015, .5)
    s.tube((0, -2.52, 0), (0, 2.52, 0), .065, "rail", 12)
    for x in (-HALF, 0, HALF):
        if x:
            s.box(frame(Vector((x, 0, 0)), X, Y, Z), (.1, 5.1, .13), DEEP, .015, .5)
        for y in (-1.29, 1.29):
            s.box(frame(Vector((x, y, 0)), X, Y, Z), (.2, .3, .2), SHELL, .03, .5)


def mast(at):
    """The mast between two rows of panels: four bars with crosses, and the cable. It runs along Y, X = at."""
    for x in (-.2, .2):
        for z in (-.24, .24):
            s.box(frame(Vector((at + x, 0, z)), X, Y, Z), (.09, CELL, .09), SHELL, .015, .5)
    for k in range(4):
        a, b = -HALF + k * CELL / 4, -HALF + (k + 1) * CELL / 4
        for x in (-.2, .2):
            strut((at + x, a, -.24 if k % 2 else .24), (at + x, b, .24 if k % 2 else -.24), .06, .06, "steel")
        s.box(frame(Vector((at, a, 0)), X, Y, Z), (.52, .1, .6), DEEP, .02, .5)
    s.tube((at, -HALF, 0), (at, HALF, 0), .085, "copper", 10)


@piece("solar_mast")
def solar_mast():
    mast(HALF)


def solar_end(way, root):
    def build():
        if root:  # the drive that turns the wing, and where the current comes in
            s.lathe(frame(Vector((HALF, way * 2.3, 0)), Z, X, Y), [(.3, -.42), (.52, -.36), (.52, .3), (.42, .42)][::1], SHELL, 28, .5)
            s.lathe(frame(Vector((HALF, way * 2.3, 0)), Z, X, Y), [(.53, -.1), (.57, -.08), (.57, .08), (.53, .1)], "paint_yellow", 28, .5)
            s.box(frame(Vector((HALF, way * 2.68, 0)), X, Y, Z), (1.5, .14, 1.1), DEEP, .04, .5)
        else:
            s.box(frame(Vector((HALF, way * 2.7, 0)), X, Y, Z), (1.0, .1, .7), SHELL, .03, .5)
            s.box(frame(Vector((HALF, way * 2.7, 0)), X, Y, Z), (.5, .12, .74), "paint_yellow", .03, .5)
    return build


for way, name in ((1, "a"), (-1, "b")):
    PIECES["solar_root_" + name] = solar_end(way, True)
    PIECES["solar_tip_" + name] = solar_end(way, False)


@piece("solar_foot")
def solar_foot():
    """Holds a panel that has no second one beside it, so no mast. X leads away from the ship."""
    for y in (-1.6, 1.6):
        s.box(frame(Vector((-2.68, y, 0)), X, Y, Z), (.14, .8, .6), DEEP, .03, .5)
        s.box(frame(Vector((-2.5, y, 0)), X, Y, Z), (.4, .3, .3), SHELL, .03, .5)


for end in ENDS:
    for kind in ("home", "dark"):
        PIECES["window_%s_%s" % (kind, end)] = outside(kind, end)


@piece("wall_plain")
def wall_plain():
    """Closes a room where a machine stands beside it: nobody can look in from there."""
    s.box(frame(Vector((0, 0, HALF - .05)), X, Y, Z), (CELL - .06, CELL - .06, .06), SHELL, .01, .5)


def hull_piece(kind, q, side):
    def build():
        a, b = -HALF, HALF
        if kind == "mid":
            body(q, a, b, side=side, rooms=True)
        elif kind == "tail":  # slopes down to the spine
            low = (.75, -.4)
            body(q, a, b, low, side=side, rooms=True)
            cap(q, a + .005, -1, low, side)
        elif kind == "nose":
            high = (1.3, .5)
            body(q, a, b, high=high, side=side, rooms=True)
            cap(q, b - .005, 1, high, side)
        elif kind == "back":
            cap(q, a + .005, -1, side=side)
        else:
            cap(q, b - .005, 1, side=side)
    return build


for kind in ("mid", "tail", "nose", "back", "front"):
    for q, name in ((1, "a"), (-1, "b")):
        for side in (True, False):
            PIECES["hull_%s_%s_%s" % (kind, "side" if side else "inner", name)] = hull_piece(kind, q, side)


@piece("hull_gear")
def hull_gear():
    """Machines on the roof behind the bridge: ribs, a duct and pipes. Z is where the ship flies to, X points away from the spine."""
    for z in (-1.2, 0, 1.2):
        s.box(frame(Vector((ROOF + .2, 0, z)), X, Y, Z), (.5, 1.9, .34), SHELL, .08, .5)
        s.box(frame(Vector((ROOF + .2, 0, z - .4)), X, Y, Z), (.34, 1.6, .3), DEEP, .03, .5)
    for y in (-.55, -.3, .3, .55):
        s.tube((ROOF + .36, y, -1.9), (ROOF + .36, y, 1.9), .06, "copper" if abs(y) < .4 else "steel", 8)
    s.box(frame(Vector((ROOF + .2, 0, -1.95)), X, Y, Z), (.4, 1.5, .3), "steel", .04, .5)


# below the lowest floor of a ring, seen from its middle: 1.4 m thick, Z looks out into space, X runs around the ring. Built like a beam
def truss_frame():
    h = UNIT / 2 - .13
    for z in (-h, h):
        for y in (-1, 1):
            s.box(frame(Vector((0, y * (HALF - .1), z)), X, Y, Z), (CELL, .2, .24), SHELL, .03, .5)
        for x in (-1, 1):
            s.box(frame(Vector((x * (HALF - .09), 0, z)), X, Y, Z), (.18, CELL, .2), SHELL, .03, .5)
    for x in (-1, 1):
        for y in (-1, 1):
            s.box(frame(Vector((x * (HALF - .2), y * (HALF - .2), 0)), X, Y, Z), (.4, .4, UNIT - .04), "steel", .04, .5)
    s.box(frame(Vector((0, 0, -h - .06)), X, Y, Z), (CELL, CELL, .06), DEEP, .01, .5)  # the floor of the lowest rooms
    return h


@piece("truss_mid")
def truss_mid():
    h = truss_frame()
    strut((-2.4, -2.4, h), (2.4, 2.4, h), .2, .2, SHELL)
    for k in (-1, 1):
        s.tube((k * 2.4, -k * 2.4, h), (0, 0, h), .06, "steel", 8)
        s.tube((k * 1.3, -k * 1.3, h), (0, 0, h), .1, DEEP, 10)
    s.box(frame(Vector((0, 0, h)), (X + Y).normalized(), (Y - X).normalized(), Z), (.5, .4, .2), "steel", .04, .5)
    for y, r, m in ((-1.25, .22, DEEP), (-.8, .1, "copper"), (.85, .13, "steel"), (1.2, .13, SHELL)):  # the lines
        s.tube((-HALF, y, -.02), (HALF, y, -.02), r, m, 12)


@piece("truss_plate")
def truss_plate():
    """Closed against dust and small stones: large plates, a hatch and flaps."""
    h, e = UNIT / 2, HALF - .03
    s.box(frame(Vector((0, 0, -.05)), X, Y, Z), (CELL, CELL, UNIT - .12), DEEP, .02, .5)
    for x0, x1, y0, y1, up, tone in ((-e, .9, -e, -.35, .1, .5), (.96, e, -e, .7, .04, .4), (-e, -1.4, -.29, e, .04, .6), (-1.34, .9, -.29, e, .12, .45), (.96, e, .76, e, .1, .55)):
        plate(rect(x0, x1, y0, y1), h - .12, h + up, .04, SHELL, tone)
    plate([(-.25 + .72 * math.cos(k * math.tau / 20), 1.2 + .72 * math.sin(k * math.tau / 20)) for k in range(20)], h + .1, h + .2, .04, "steel")
    for x, y, a, b in ((-2.0, -1.0, .5, .2), (1.8, -1.8, .2, .5), (-2.1, 1.7, .2, .6), (1.8, 1.7, .5, .2)):
        s.box(frame(Vector((x, y, h + .09)), X, Y, Z), (a, b, .06), DEEP, .01, .5)


@piece("truss_tank")
def truss_tank():
    """Water for the farm above: two long drums in the lattice. They also stop radiation."""
    truss_frame()
    for y in (-1.3, 1.3):
        r = .98
        s.lathe(frame(Vector((-2.45, y, .3)), Y, Z, X), [(.01, 0), (r * .6, .06), (r, .42), (r, 4.48), (r * .6, 4.84), (.01, 4.9)], "water", 28, .5)
        for x in (-1.5, 0, 1.5):
            s.lathe(frame(Vector((x - .1, y, .3)), Y, Z, X), [(r, 0), (r + .05, .02), (r + .05, .18), (r, .2)], SHELL, 28, .5)
    s.tube((-HALF, 0, .55), (HALF, 0, .55), .12, "copper", 10)


@piece("truss_box")
def truss_box():
    """Machines that nobody wants to hear at home: a fan behind a grille, pumps and pipes."""
    h = truss_frame()
    s.box(frame(Vector((-.9, .3, .25)), X, Y, Z), (2.7, 3.6, 1.5), SHELL, .08, .5)
    s.box(frame(Vector((-.9, .9, 1.0)), X, Y, Z), (2.1, 2.0, .08), DEEP, .02, .5)
    for k in range(9):
        s.box(frame(Vector((-.9, .1 + k * .2, 1.06)), X, (Y + Z * .5).normalized(), X.cross((Y + Z * .5).normalized())), (2.0, .13, .03), "steel", .01, .5)
    for y in (-1.6, -.4, .8):
        s.lathe(frame(Vector((1.5, y, -.2)), X, Y, Z), [(.45, 0), (.45, .9), (.3, 1.1), (.01, 1.1)], "steel" if y else DEEP, 18, .5)
        s.tube((1.5, y, .7), (1.5, y + 1.2, .7), .1, "copper", 8)
    for y in (-2.2, -1.95):
        s.tube((-HALF, y, h - .1), (HALF, y, h - .1), .1, "copper" if y < -2 else "steel", 10)
    s.box(frame(Vector((-.9, -1.1, 1.02)), X, Y, Z), (.9, .5, .06), "paint_yellow", .01, .5)


@piece("truss_rib")
def truss_rib():
    """A strong girder across the ring. Side by side they make one from rim to rim."""
    for x in (-.55, .55):
        s.box(frame(Vector((x, 0, UNIT / 2 + .3)), X, Y, Z), (.26, CELL, .75), SHELL, .05, .5)
    s.box(frame(Vector((0, 0, UNIT / 2 + .35)), X, Y, Z), (.95, CELL, .2), DEEP, .02, .5)
    for y in (-2.0, -.7, .7, 2.0):
        s.box(frame(Vector((0, y, UNIT / 2 + .5)), X, Y, Z), (1.3, .3, .24), "steel", .04, .5)


@piece("truss_rim")
def truss_rim():
    """X points out of the ring here, so the rim runs along Y: a strong white girder, with the end of a cross bar in the middle."""
    s.box(frame(Vector((HALF - .02, 0, 0)), X, Y, Z), (.34, CELL, UNIT - .02), SHELL, .06, .5)
    s.box(frame(Vector((HALF + .16, 0, 0)), X, Y, Z), (.04, CELL - .5, .34), DEEP, .01, .5)
    for y in (-1.6, 0, 1.6):
        s.box(frame(Vector((HALF + .17, y, 0)), X, Y, Z), (.1, .3, .62), "steel", .03, .5)


# A greenhouse. Z is up, X runs along the ridge of its roof
@piece("grow_beds")
def grow_beds():
    """Three rows of shelves with plants, and lamps above every board: the sun is too weak here."""
    dice = random.Random(7)
    s.box(frame(Vector((0, 0, -HALF + .1)), X, Y, Z), (CELL - .04, CELL - .04, .12), DEEP, .02, .5)
    for row, y in enumerate((-1.75, 0, 1.75)):
        for x in (-2.4, 0, 2.4):
            for d in (-.5, .5):
                s.box(frame(Vector((x, y + d, -.4)), X, Y, Z), (.08, .08, 4.5), "steel", .01, .5)
        for level, z in enumerate((-2.1, -.35, 1.4)):
            s.box(frame(Vector((0, y, z)), X, Y, Z), (5.2, 1.14, .22), SHELL, .03, .5)
            s.box(frame(Vector((0, y, z + .11)), X, Y, Z), (5.1, 1.0, .04), DEEP, .01, .5)
            if level < 2:
                s.box(frame(Vector((0, y, z + 1.6)), X, Y, Z), (5.0, .5, .05), "growlight", .01, .5)
            kind, tall = ("plant", "plant_light")[(row + level) % 2], (.75, .5, .95)[(row * 2 + level) % 3]
            # a bed of leaves that is closed, so that it is still green from far away, and single leaves on it
            across = (-.52, -.44, -.2, .06, .3, .46, .52)
            bed = [Vector((-2.5 + i * .2, y + v, z + .12 + (0 if j in (0, 6) else tall * (.62 if j in (1, 5) else .8) * dice.uniform(.55, 1.15)))) for i in range(26) for j, v in enumerate(across)]
            for i in range(25):
                for j in range(6):
                    q = i * 7 + j
                    s.add([bed[q], bed[q + 7], bed[q + 8], bed[q + 1]], [(0, 1, 2, 3)], kind, tone=dice.uniform(0, 1))
            for k in range(13):
                for side in (-.25, .25):
                    at = Vector((-2.4 + k * .4 + dice.uniform(-.08, .08), y + side + dice.uniform(-.06, .06), z + .12))
                    high = tall * dice.uniform(.75, 1.15)
                    for leaf in range(4):
                        a = leaf * math.tau / 4 + dice.uniform(-.4, .4)
                        u, v = Vector((math.cos(a), math.sin(a), 0)), Vector((-math.sin(a), math.cos(a), 0))
                        reach, up = dice.uniform(.2, .36), high * dice.uniform(.55, 1)
                        p = [at + Z * up * .25, at + u * reach * .6 + v * .13 + Z * up * .8, at + u * reach + Z * up, at + u * reach * .6 - v * .13 + Z * up * .8]
                        s.add(p, [(0, 1, 2, 3), (3, 2, 1, 0)], kind, tone=dice.uniform(.2, .9))
                    if kind == "plant" and k % 3 == row:  # tomatoes
                        s.box(frame(at + Vector((.12, side * .8, high * .55)), X, Y, Z), (.13, .13, .13), "fuel", .04, .5)
    for y in (-.88, .88):  # lamps for the highest board, between the rows, so that one sees the plants from above
        s.box(frame(Vector((0, y, 2.62)), X, Y, Z), (5.2, .14, .08), "growlight", .01, .5)


def panes(corners, across, up, wide=.09):
    """Glass in white bars. corners: seen from outside, against the clock, the first side is the lower one."""
    a, b, c, d = (Vector(p) for p in corners)
    n = (b - a).cross(d - a).normalized()
    s.add([a, b, c, d], [(0, 1, 2, 3)], "farm_glass", tone=.5)
    def bar(p, q, w):
        t = (q - p).normalized()
        s.box(frame((p + q) / 2, t, n.cross(t), n), ((q - p).length, w, w), SHELL, .01, .5)
    for k in range(across + 1):
        t = k / across
        bar(a.lerp(b, t), d.lerp(c, t), wide * (1.8 if k in (0, across) else 1))
    for k in range(up + 1):
        t = k / up
        bar(a.lerp(d, t), b.lerp(c, t), wide * (1.8 if k in (0, up) else 1))


RIDGE, EAVE = HALF + 1.35, HALF + .1


@piece("grow_roof")
def grow_roof():
    e = HALF - .06
    panes([(-e, -e, EAVE), (e, -e, EAVE), (e, 0, RIDGE), (-e, 0, RIDGE)], 5, 2)
    panes([(e, e, EAVE), (-e, e, EAVE), (-e, 0, RIDGE), (e, 0, RIDGE)], 5, 2)
    s.box(frame(Vector((0, 0, RIDGE + .04)), X, Y, Z), (CELL, .26, .16), SHELL, .03, .5)
    for y in (-1, 1):
        s.box(frame(Vector((0, y * (HALF - .1), EAVE - .06)), X, Y, Z), (CELL, .24, .22), SHELL, .03, .5)


@piece("grow_gable")
def grow_gable():
    """The end of the roof is at +X."""
    e = HALF - .06
    s.add([Vector((e, -e, EAVE)), Vector((e, e, EAVE)), Vector((e, 0, RIDGE))], [(0, 1, 2)], "farm_glass", tone=.5)
    for a, b in (((e, -e, EAVE), (e, 0, RIDGE)), ((e, e, EAVE), (e, 0, RIDGE)), ((e, -e, EAVE), (e, e, EAVE)), ((e, 0, EAVE), (e, 0, RIDGE))):
        strut(a, b, .14, .14, SHELL)


@piece("grow_wall")
def grow_wall():
    """A glass wall. Z is out, X is up."""
    e, z = HALF - .06, HALF - .04
    panes([(-e + .55, e, z), (-e + .55, -e, z), (e, -e, z), (e, e, z)], 5, 3)
    s.box(frame(Vector((-HALF + .3, 0, HALF - .06)), X, Y, Z), (.58, CELL, .2), SHELL, .03, .5)
    s.box(frame(Vector((-HALF + .3, 0, HALF + .05)), X, Y, Z), (.2, CELL - .5, .04), DEEP, .01, .5)


@piece("street_light")
def street_light():
    """Glass above a street: Z is up, X runs along the street."""
    slab(0, 0, CELL, CELL - .04, HALF - .1, HALF + .06, SHELL, .04)
    slab(0, 0, CELL - .1, 2.5, HALF, HALF + .32, SHELL, .06)
    slab(0, 0, CELL - .3, 2.1, HALF + .3, HALF + .35, "skylight", .01)
    for x in (-1.75, -.6, .6, 1.75):
        slab(x, 0, .12, 2.2, HALF + .3, HALF + .42, SHELL, .02)
    for y, m in ((-1.75, "copper"), (-2.05, "steel"), (1.9, "steel")):
        s.tube((-HALF, y, HALF + .2), (HALF, y, HALF + .2), .09, m, 10)
    for x in (-1.9, 1.2):
        slab(x, 2.0, .5, .7, HALF, HALF + .4, DEEP, .03)


@piece("person")
def person():
    """1.8 m tall, in a suit for work outside. Stands on the sheet of components, so that one sees how large they are. The feet are at 0."""
    for y in (-.12, .12):
        s.box(frame(Vector((.04, y, .05)), X, Y, Z), (.32, .15, .1), DEEP, .02, .5)
        strut((0, y, .08), (0, y * .9, .9), .18, .18, SHELL)
        strut((0, y * 2.1, 1.42), (.06, y * 2.6, .82), .13, .13, SHELL)
        s.box(frame(Vector((.08, y * 2.65, .76)), X, Y, Z), (.12, .1, .16), DEEP, .02, .5)
    s.box(frame(Vector((0, 0, 1.18)), X, Y, Z), (.27, .42, .62), SHELL, .07, .5)
    s.box(frame(Vector((-.24, 0, 1.22)), X, Y, Z), (.24, .4, .66), "steel", .05, .5)
    s.box(frame(Vector((.14, 0, 1.22)), X, Y, Z), (.05, .22, .16), "suit", .01, .5)
    ball = [(max(.01, .17 * math.cos(a)), .17 * math.sin(a)) for a in (math.pi * i / 10 - math.pi / 2 for i in range(11))]
    s.lathe(frame(Vector((0, 0, 1.63)), X, Y, Z), ball, SHELL, 20, .5)
    s.lathe(frame(Vector((.05, 0, 1.63)), X, Y, Z), [(r * .85, z * .7) for r, z in ball], DEEP, 20, .5)


@piece("link")
def link():
    """Between two small components, an eighth of a block each, and from them to the beam. Only where something is."""
    slab(0, 0, .95, .95, .95, 1.25, "steel", .04)
    drum(0, 0, .36, 1.1, UNIT, DEEP, 16, .02)


# ----------------------------------------------------------------
def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    with open(os.path.join(root, "Data", "components.json"), encoding="utf-8") as f:
        known = {c["id"]: c for c in json.load(f)["components"]}
    missing = [i for i in known if i not in SHAPES and i not in ("beam", "ring_connector") and known[i].get("look", "bridge") == "bridge"]
    assert not missing, "no shape for %s" % missing
    extra = [i for i in SHAPES if i not in known]  # pieces of a component: glass, lights, the head of a lamp
    for i in sys.argv[sys.argv.index("--") + 1:] or list(SHAPES) + list(PIECES):
        if i in PIECES:
            make("piece_" + i, PIECES[i])
            continue
        owner = i if i in known else i.rsplit("_", 1)[0]
        c = known.get(owner, {"size": [4, 4, 4]})
        a, b, h = (v * UNIT for v in stands(c["size"], c.get("rests", "")))

        def build(f=SHAPES[i], h=h, i=i):
            f(h)
            for v in s.verts:
                assert i.endswith("_head") or i == "berthing_arm" or abs(v.x) <= a / 2 + .02 and abs(v.y) <= b / 2 + .02 and -.001 <= v.z <= h + .03, "%s leaves its box at %s" % (i, v)
                v.z -= h / 2
            assert i in extra or min(v.z for v in s.verts) < -h / 2 + .06, "%s does not stand on its foot" % i
        make("base_" + i, build)


def make(name, build):
    for old in (s.verts, s.faces, s.mats, s.flags, s.tones, s.names):
        old.clear()
    s.uvs.clear()
    s.PARTS[name] = build
    sys.argv = ["blender", "--", name]
    s.main()


main()
