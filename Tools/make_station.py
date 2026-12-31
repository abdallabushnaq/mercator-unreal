"""Builds the parts of the station and writes them to Models/: ring_a ring_b ring_c spoke tower dock top.

blender --background --factory-startup --python-exit-code 1 --python Tools/make_station.py -- PART [--preview FOLDER]

Every part stands where it belongs, seen from the middle of the station; Tools/build_level.py turns copies of it around the Z axis.
1 unit = 1 m, Z is up. The colours of the corners are no paint: red says how open a place is, green marks edges (paint wears off there),
blue is a different number for every plate. A window has one square of UV for every room.
"""
import math
import os
import random
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCK_X, DOCK_Z = 292, -88  # where a ship lands, see Data/made-up-world.json
R = 210  # middle of the ring
SEGMENT = 15  # degrees of one part of the ring
FLOOR = 3.6
rnd = random.Random(7)
X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))

# ---------------------------------------------------------------- the mesh
verts, faces, mats, flags, tones, uvs = [], [], [], [], [], {}
names = []


def add(points, polygons, material, edges=(), tone=None):
    if material not in names:
        names.append(material)
    start, tone = len(verts), rnd.random() if tone is None else tone
    verts.extend(points)
    for i, p in enumerate(polygons):
        faces.append([start + k for k in p])
        mats.append(names.index(material))
        flags.append(1.0 if i in edges else 0.0)
        tones.append(tone)


def chamfer_box():
    signs = [(a, b, c) for a in (-1, 1) for b in (-1, 1) for c in (-1, 1)]
    index = {(s, k): i for i, (s, k) in enumerate((s, k) for s in signs for k in range(3))}
    polys = []
    for k in range(3):  # sides
        for d in (-1, 1):
            polys.append([index[s, k] for s in signs if s[k] == d])
    for a, b in ((0, 1), (0, 2), (1, 2)):  # edges
        for da in (-1, 1):
            for db in (-1, 1):
                polys.append([index[s, k] for k in (a, b) for s in signs if s[a] == da and s[b] == db])
    polys += [[index[s, k] for k in range(3)] for s in signs]
    points = [Vector(s) * .7 + Vector([.3 * s[i] * (i == k) for i in range(3)]) for s in signs for k in range(3)]
    result = []
    for p in polys:  # put the corners in order around the middle, seen from outside
        mid = sum((points[i] for i in p), Vector()) / len(p)
        n = (points[p[1]] - points[p[0]]).cross(points[p[2]] - points[p[0]]).normalized()
        n = n if n.dot(mid) > 0 else -n
        e = (points[p[0]] - mid).normalized()
        result.append(sorted(p, key=lambda i: math.atan2((points[i] - mid).dot(n.cross(e)), (points[i] - mid).dot(e))))
    return [(s, k) for s in signs for k in range(3)], result


BOX_POINTS, BOX_FACES = chamfer_box()
BOX_EDGES = set(range(6, 26))


def box(m, size, material, c=None, tone=None):
    x, y, z = (s / 2 for s in size)
    c = min(.12, min(x, y, z) * .45) if c is None else min(c, min(x, y, z) * .9)
    half = (x, y, z)
    add([m @ Vector([s[i] * (half[i] - (c if i != k else 0)) for i in range(3)]) for s, k in BOX_POINTS], BOX_FACES, material, BOX_EDGES, tone)


def lathe(m, profile, material, segments=16, tone=None):
    """profile: (radius, height), from the bottom to the top. The ends are closed."""
    points = [m @ Vector((r * math.cos(k * math.tau / segments), r * math.sin(k * math.tau / segments), h)) for r, h in profile for k in range(segments)]
    polys = [(i * segments + k, i * segments + (k + 1) % segments, (i + 1) * segments + (k + 1) % segments, (i + 1) * segments + k)
             for i in range(len(profile) - 1) for k in range(segments)]
    n = (len(profile) - 1) * segments
    polys += [tuple(range(segments))[::-1], tuple(range(n, n + segments))]
    edge = {i * segments + k for i in range(len(profile) - 1) if 0 < math.dist(profile[i], profile[i + 1]) < .13 for k in range(segments)}
    add(points, polys, material, edge, tone)


def along(a, b):
    a, b = Vector(a), Vector(b)
    return Matrix.Translation(a) @ (b - a).to_track_quat("Z", "Y").to_matrix().to_4x4(), (b - a).length


def tube(a, b, r, material, segments=10):
    m, length = along(a, b)
    c = min(.08, r * .3)
    lathe(m, [(r - c, 0), (r, c), (r, length - c), (r - c, length)] if r > .3 else [(r, 0), (r, length)], material, segments)


def strut(a, b, w, h, material):
    a, b = Vector(a), Vector(b)
    d = (b - a).normalized()
    side = d.cross(Z if abs(d.z) < .95 else X).normalized()
    box(frame((a + b) / 2, d, side, side.cross(d) * -1), ((b - a).length, w, h), material)


def frame(at, u, v, n):
    m = Matrix((u, v, n)).transposed().to_4x4()
    m.translation = at
    return m


def arc(r, z, radius, a0, a1, material, segments=8, step=1.25):
    """A pipe around the axis of the station, angles in degrees."""
    n = max(1, round(abs(a1 - a0) / step))
    points = []
    for i in range(n + 1):
        a = math.radians(a0 + (a1 - a0) * i / n)
        for k in range(segments):
            t = k * math.tau / segments
            q = r + radius * math.cos(t)
            points.append(Vector((q * math.cos(a), q * math.sin(a), z + radius * math.sin(t))))
    polys = [(i * segments + k, (i + 1) * segments + k, (i + 1) * segments + (k + 1) % segments, i * segments + (k + 1) % segments) for i in range(n) for k in range(segments)]
    polys += [tuple(range(segments)), tuple(range(n * segments, (n + 1) * segments))[::-1]]
    add(points, polys, material)


def sweep(profile, a0, a1, material, step=1.25, closed=False):
    """A wall around the axis; profile: (radius, z), the outside is on the right hand when it is seen from below to above."""
    n = max(1, round((a1 - a0) / step))
    k = len(profile)
    points = [Vector((r * math.cos(a), r * math.sin(a), z)) for i in range(n + 1) for a in [math.radians(a0 + (a1 - a0) * i / n)] for r, z in profile]
    add(points, [(i * k + j, (i + 1) * k + j, (i + 1) * k + (j + 1) % k, i * k + (j + 1) % k) for i in range(n) for j in range(k if closed else k - 1)], material, tone=.5)


# ---------------------------------------------------------------- places: at(u, v, n) is u to the right, v up, n outwards
class Round:
    """The wall between two points (radius, z) around the axis. u is measured along the curve, 0 is in the middle of the part."""

    def __init__(self, p0, p1):
        self.p0, self.length = p0, math.dist(p0, p1)
        self.d = ((p1[0] - p0[0]) / self.length, (p1[1] - p0[1]) / self.length)
        self.r = (p0[0] + p1[0]) / 2

    def at(self, u, v, n=0.0):
        a = u / self.r
        out = Vector((math.cos(a), math.sin(a), 0))
        normal = out * self.d[1] - Z * self.d[0]
        return frame(out * (self.p0[0] + self.d[0] * v) + Z * (self.p0[1] + self.d[1] * v) + normal * n, Vector((-out.y, out.x, 0)), out * self.d[0] + Z * self.d[1], normal)

    def edge(self, degrees):
        return math.radians(degrees) * self.r


class Flat:
    def __init__(self, at, u, v):
        self.o, self.u, self.v = Vector(at), Vector(u).normalized(), Vector(v).normalized()
        self.n = self.u.cross(self.v)

    def at(self, u, v, n=0.0):
        return frame(self.o + self.u * u + self.v * v + self.n * n, self.u, self.v, self.n)


def pos(s, u, v, n=0.0):
    return s.at(u, v, n).translation


# ---------------------------------------------------------------- details
def bolts(s, u, v, w, h, n):
    for a in (-1, 1):
        for b in (-1, 1):
            lathe(s.at(u + a * (w / 2 - .22), v + b * (h / 2 - .22), n), [(.07, 0), (.07, .05), (.04, .07)], "steel", 6)


def hatch(s, u, v, w, h, n):
    w, h = min(w * .7, 1.7), min(h * .8, 2.3)
    box(s.at(u, v, n + .07), (w, h, .2), "paint_yellow" if rnd.random() < .35 else "steel")
    box(s.at(u, v, n + .16), (w - .35, h - .35, .16), "hull")
    tube(pos(s, u + w * .25, v - .25, n + .32), pos(s, u + w * .25, v + .25, n + .32), .04, "chrome", 6)
    box(s.at(u, v + h / 2 + .18, n + .1), (.5, .12, .2), "lamp")


def grille(s, u, v, w, h, n):
    w, h = w * .78, h * .72
    box(s.at(u, v, n + .02), (w, h, .1), "vent")
    for a in (-1, 1):
        box(s.at(u + a * w / 2, v, n + .1), (.14, h + .14, .28), "steel")
        box(s.at(u, v + a * h / 2, n + .1), (w + .14, .14, .28), "steel")
    k = max(2, int(h / .3))
    for i in range(k):
        box(s.at(u, v - h / 2 + h * (i + .5) / k, n + .12) @ Matrix.Rotation(.6, 4, "X"), (w, .2, .05), "steel_dark")


def fan(s, u, v, w, h, n):
    r = min(w, h) * .4
    box(s.at(u, v, n + .06), (r * 2.25, r * 2.25, .2), "steel")
    m = s.at(u, v, n + .16)
    lathe(m, [(r * .93, 0), (r * .93, .02)], "vent", 24)
    k = 24  # a real ring with a hole
    ring = [(r * .9, 0), (r * 1.02, 0), (r * 1.02, .32), (r * .9, .32)]
    add([m @ Vector((a * math.cos(t), a * math.sin(t), z)) for t in [i * math.tau / k for i in range(k)] for a, z in ring],
        [(i * 4 + j, (i + 1) % k * 4 + j, (i + 1) % k * 4 + (j + 1) % 4, i * 4 + (j + 1) % 4) for i in range(k) for j in range(4)], "steel")
    for i in range(8):
        box(m @ Matrix.Rotation(i * math.tau / 8, 4, "Z") @ Matrix.Translation((r * .5, 0, .14)) @ Matrix.Rotation(.5, 4, "X"), (r * .82, r * .3, .04), "steel_dark")
    lathe(m, [(r * .2, 0), (r * .2, .24), (r * .12, .3)], "paint_yellow", 12)


def machine(s, u, v, w, h, n):
    w, h, t = w * rnd.uniform(.55, .85), h * rnd.uniform(.55, .85), rnd.uniform(.5, 1.5)
    box(s.at(u, v, n + t / 2), (w, h, t), rnd.choice(["steel", "hull", "steel_dark", "paint_yellow"]))
    if min(w, h) > 1.2 and rnd.random() < .6:
        (fan if rnd.random() < .5 else grille)(s, u, v, w, h, n + t)
    else:
        box(s.at(u, v, n + t + .06), (w * .6, h * .6, .16), "steel")
    for a in (-1, 1):
        tube(pos(s, u + a * w * .3, v - h / 2 - .28, n), pos(s, u + a * w * .3, v - h / 2 - .28, n + t * .7), .09, "steel", 8)
        tube(pos(s, u + a * w * .3, v - h / 2 - .28, n + t * .7), pos(s, u + a * w * .3, v - h / 2 + .1, n + t * .7), .09, "steel", 8)


def pipes(s, u, v, w, h, n):
    turn = w < h
    long, wide = (h, w) if turn else (w, h)
    k = max(2, min(5, int(wide / .45)))
    p = (lambda a, b, c: pos(s, u + b, v + a, c)) if turn else (lambda a, b, c: pos(s, u + a, v + b, c))
    for i in range(k):
        b, r, e = (i - (k - 1) / 2) * .42, rnd.choice((.09, .12, .16)), long * rnd.uniform(.36, .47)
        m = rnd.choice(["steel", "chrome", "steel_dark", "paint_yellow"] if i % 3 == 0 else ["steel", "steel_dark"])
        tube(p(-e, b, n + .36), p(e, b, n + .36), r, m, 8)
        for a in (-e, e):
            tube(p(a, b, n), p(a, b, n + .36 + r), r * 1.35, "steel", 8)
    for a in (-.2, .2):
        box(s.at(*((u, v + a * long) if turn else (u + a * long, v)), n + .22), (k * .45, .2, .42) if turn else (.2, k * .45, .42), "steel_dark")


def tank(m, r, length, material="paint_white"):
    """Along the X direction of m, with bands, a valve and two feet."""
    t = m @ Matrix.Rotation(math.pi / 2, 4, "Y")
    h = length / 2 - r * .55
    dome = [(r * math.cos(a), h + r * .55 * math.sin(a)) for a in (0, .3, .6, .9, 1.2)]
    lathe(t, [(a, -b) for a, b in reversed(dome)] + dome, material, 28)
    for z in (-h * .75, 0, h * .75):
        lathe(t @ Matrix.Translation((0, 0, z - r * .09)), [(r * 1.0, 0), (r * 1.05, .06), (r * 1.05, r * .18 - .06), (r, r * .18)], "paint_white" if z else "paint_yellow", 28)
    for e in (-1, 1):
        lathe(t @ Matrix.Translation((0, 0, e * (h + r * .48))) @ Matrix.Rotation(0 if e > 0 else math.pi, 4, "X"), [(r * .3, 0), (r * .3, r * .14), (r * .16, r * .2), (r * .16, r * .42)], "steel", 14)
        box(m @ Matrix.Translation((e * h * .55, 0, -r * .85)), (r * .35, r * 1.5, r * .5), "steel_dark")


def small_tank(s, u, v, w, h, n):
    r = min(w, h) * .28
    m = s.at(u, v, n + r * 1.15)
    tank(m if w > h else m @ Matrix.Rotation(math.pi / 2, 4, "Z"), r, max(w, h) * .85)


def boxes(s, u, v, w, h, n):
    for _ in range(rnd.randint(4, 8)):
        a, b, t = rnd.uniform(.2, .7), rnd.uniform(.2, .7), rnd.uniform(.12, .5)
        box(s.at(u + rnd.uniform(-.5, .5) * (w - 1), v + rnd.uniform(-.5, .5) * (h - 1), n + t / 2), (a, b, t), rnd.choice(["steel", "steel_dark", "hull", "paint_yellow"]))
    tube(pos(s, u - w * .4, v, n + .1), pos(s, u + w * .4, v, n + .1), .05, "steel_dark", 6)


DETAILS = [hatch, grille, grille, fan, machine, machine, pipes, pipes, pipes, small_tank, boxes, boxes]


def clad(s, u0, u1, v0, v1, cell=3.2, material="hull", fancy=.45, details=DETAILS):
    """Covers a wall with plates of different sizes and heights and puts machines, pipes and hatches on them."""
    w, h = u1 - u0, v1 - v0
    if w < .15 or h < .15:
        return
    if max(w, h) > cell * (1.0 if min(w, h) > cell * .6 else 1.8) or (max(w, h) > cell * .7 and rnd.random() < .3):
        f = rnd.choice((.33, .4, .5, .5, .6, .67))
        if w > h:
            clad(s, u0, u0 + w * f, v0, v1, cell, material, fancy, details), clad(s, u0 + w * f, u1, v0, v1, cell, material, fancy, details)
        else:
            clad(s, u0, u1, v0, v0 + h * f, cell, material, fancy, details), clad(s, u0, u1, v0 + h * f, v1, cell, material, fancy, details)
        return
    u, v, t = (u0 + u1) / 2, (v0 + v1) / 2, rnd.choice((.12, .18, .18, .28, .4))
    other = rnd.random()
    box(s.at(u, v, t / 2), (w - .1, h - .1, t), material if not fancy else "paint_yellow" if other < .03 else "steel" if other < .10 else "steel_dark" if other < .13 else material, .07)
    if min(w, h) > 1.1 and rnd.random() < fancy:
        rnd.choice(details)(s, u, v, w, h, t)
    elif min(w, h) > .9 and rnd.random() < .5:
        bolts(s, u, v, w, h, t)


def rooms(r):
    """Rooms around the whole circle, a multiple of 6 and of the parts of the ring."""
    return 24 * round(math.tau * r / 2.3 / 24) if r > 100 else 6 * round(math.tau * r / 2.3 / 6)


window_number = 0


def windows(s, u0, u1, v0, floors, count, deep=.7, frame_material="hull"):
    """Real windows: glass that is set back, posts between the rooms, a ledge below and a roof above every floor."""
    global window_number
    step = (u1 - u0) / count
    for f in range(floors):
        window_number += 37
        v = v0 + f * FLOOR
        for i in range(count):
            u = u0 + (i + .5) * step
            corner = [pos(s, u + a * step / 2, v + b, -deep) for a, b in ((-1, .55), (1, .55), (1, FLOOR - .35), (-1, FLOOR - .35))]
            uvs[len(faces)] = [(window_number + i + a, f + b) for a, b in ((0, 0), (1, 0), (1, 1), (0, 1))]
            add(corner, [(0, 1, 2, 3)], "window", tone=0)
            thick = i % 4 == 0
            box(s.at(u - step / 2, v + FLOOR / 2, -deep / 2 + (.25 if thick else .0)), (.5 if thick else .16, FLOOR, deep + (.5 if thick else .1)), frame_material if thick else "steel_dark")
            box(s.at(u, v + .28, -deep / 2 + .12), (step - .04, .5, deep + .34), frame_material)
            box(s.at(u, v + FLOOR - .16, -deep / 2 + .3), (step - .04, .3, deep + .7), "steel" if f % 2 else frame_material)
            if i % 4 == 2:
                box(s.at(u, v + .62, .12), (step * .8, .1, .3), "steel_dark")
                for a in range(4):
                    tube(pos(s, u + (a - 1.5) * step * .25, v + .5, .24), pos(s, u + (a - 1.5) * step * .25, v + 1.2, .24), .035, "steel", 6)
                tube(pos(s, u - step * .42, v + 1.2, .24), pos(s, u + step * .42, v + 1.2, .24), .045, "paint_yellow", 6)
    box(s.at((u0 + u1) / 2, v0 + .05, -deep), (.1, .1, .1), "steel")


def truss(a, b, width, height, bay, chord=.9, material="steel_dark", numbers=True):
    """A heavy beam as on the hauler: thick chords, posts with blocks at the corners, crossed struts, pistons."""
    a, b = Vector(a), Vector(b)
    d = (b - a).normalized()
    side = d.cross(Z).normalized()
    corner = [side * (y * width / 2) + Z * (z * height / 2) for y, z in ((1, 1), (-1, 1), (-1, -1), (1, -1))]
    n = max(1, round((b - a).length / bay))
    for c in corner:
        strut(a + c, b + c, chord, chord, material)
    for i in range(n + 1):
        p = a + (b - a) * (i / n)
        for k in range(4):
            strut(p + corner[k], p + corner[(k + 1) % 4], chord * .7, chord * .7, material)
            box(frame(p + corner[k], d, side, d.cross(side)), (chord * 1.9, chord * 1.35, chord * 1.35), "steel" if i % 2 else "paint_yellow" if i % 4 == 0 else "steel_dark")
            if i < n:
                q = a + (b - a) * ((i + 1) / n)
                flip = (i + k) % 2
                s, e = p + corner[(k + flip) % 4], q + corner[(k + 1 - flip) % 4]
                strut(s, e, chord * .45, chord * .45, material)
                if k in (0, 2):
                    m = (s + e) / 2
                    s2, e2 = p + corner[(k + 1 - flip) % 4], q + corner[(k + flip) % 4]
                    tube(s2, m, chord * .24, "chrome", 10)
                    tube(e2, m, chord * .32, "steel", 10)
                    box(frame(m, d, side, d.cross(side)), (chord, chord, chord), "steel")


def rail(points, height=1.1, material="paint_yellow"):
    points = [Vector(p) for p in points]
    for a, b in zip(points, points[1:]):
        for h in (height, height * .55):
            tube(a + Z * h, b + Z * h, .045, material, 6)
        n = max(1, round((b - a).length / 2.4))
        for i in range(n + 1):
            p = a + (b - a) * (i / n)
            tube(p, p + Z * height, .045, "steel", 6)


def dish(m, r):
    lathe(m, [(r * .1, 0), (r * .1, r * .5)], "steel", 10)
    b = m @ Matrix.Translation((0, 0, r * .5))
    lathe(b, [(r * .12, 0), (r * .5, r * .08), (r * .82, r * .24), (r, r * .42), (r * .97, r * .44), (r * .8, r * .29), (r * .48, r * .13), (r * .05, r * .07)], "paint_white", 32)
    for i in range(3):
        t = i * math.tau / 3
        tube(b @ Vector((r * .8 * math.cos(t), r * .8 * math.sin(t), r * .25)), b @ Vector((0, 0, r * .8)), r * .02, "steel", 6)
    lathe(b, [(r * .08, r * .72), (r * .08, r * .86)], "steel_dark", 10)


def mast(at, height):
    at = Vector(at)
    box(Matrix.Translation(at + Z * .3), (1.6, 1.6, .7), "steel_dark")
    lathe(Matrix.Translation(at), [(.3, 0), (.24, height * .5), (.1, height)], "steel", 8)
    for i in range(3):
        z = height * (.45 + i * .16)
        box(Matrix.Translation(at + Z * z), (2.6 - i * .6, .1, .1), "steel")
        box(Matrix.Translation(at + Z * (z + .3)), (.1, 2.2 - i * .5, .1), "steel")
    box(Matrix.Translation(at + Z * (height + .2)), (.5, .5, .5), "light_red")


def text(s, words, u, v, size, n, material):
    curve = bpy.data.curves.new("text", "FONT")
    curve.body, curve.size, curve.align_x, curve.align_y, curve.extrude, curve.resolution_u = words, size, "CENTER", "CENTER", .06, 3
    obj = bpy.data.objects.new("text", curve)
    mesh = obj.to_mesh()
    # every letter follows the curve of the wall
    points = [s.at(u + p.co.x, v + p.co.y, n + p.co.z).translation for p in mesh.vertices]
    add(points, [tuple(p.vertices) for p in mesh.polygons], material, tone=.5)
    obj.to_mesh_clear()


# ---------------------------------------------------------------- the ring
EDGE = [(9, -13), (15, -7.4), (15, 7.4), (9, 13), (-9, 13), (-15, 7.4), (-15, -7.4), (-9, -13)]
WALLS = ["low out", "out", "high out", "roof", "high in", "in", "low in", "floor"]


def ring_walls():
    points = [(R + x, z) for x, z in EDGE]
    return {name: Round(points[i], points[(i + 1) % 8]) for i, name in enumerate(WALLS)}


def ring(kind):
    half = SEGMENT / 2
    s = ring_walls()
    inset = 1.0
    sweep([(R + x - math.copysign(inset, x), z - math.copysign(inset * .6, z)) for x, z in EDGE], -half, half, "steel_dark", closed=True)
    for name, wall in s.items():  # the big rib between two parts
        a, L = -wall.edge(half), wall.length
        box(wall.at(a, L / 2, .5), (2.4, L + .6, 2.0), "hull", .3)
        box(wall.at(a, L / 2, 1.35), (1.3, L * .8, .9), "paint_yellow" if name in ("out", "in") else "steel_dark", .15)
        for i in range(5):
            for e in (-1, 1):
                lathe(wall.at(a + e * .92, L * (i + .5) / 5, 1.48), [(.14, 0), (.14, .1), (.08, .14)], "steel", 6)
        box(wall.at(a, L * .5, 1.9), (.5, 1.0, .3), "lamp")
    e = half - .42  # up to the ribs
    around = rooms(R + 14.3)
    n = around // 24
    for name in ("out", "in"):
        wall = s[name]
        a = wall.edge(half) * (1 - 1 / n)  # half a room is hidden behind the rib
        v = 1.6
        if kind == "b" and name == "out":
            # tanks in an open frame
            sweep([(R + 11.5, -7.4), (R + 11.5, 7.4)], -half, half, "vent")
            for row in (-1, 1):
                for i in range(4):
                    tank(wall.at((i - 1.5) * a * .5, 7.4 + row * 3.4, -1.6), 2.5, a * .47)
            for i in range(9):
                u = (i - 4) * a / 4.1
                strut(pos(wall, u, 0, .6), pos(wall, u, 14.8, .6), .5, .7, "steel_dark")
                if i < 8:
                    w = u + a / 4.1
                    strut(pos(wall, *((u, 7.4) if i % 2 else (u, .4)), .9), pos(wall, *((w, .4) if i % 2 else (w, 7.4)), .9), .3, .3, "paint_yellow")
            for z in (0.3, 7.4, 14.5):
                arc(R + 15.7, z - 7.4, .32, -e, e, "steel")
            for z in (4.2, 10.8):
                for k in range(3):
                    arc(R + 15.1 + k * .1, z - 7.4 + (k - 1) * .5, .15, -e, e, ("steel", "chrome", "paint_yellow")[k])
            continue
        sweep([(R + math.copysign(14.2, wall.d[1]), z) for z in ((-7.4, 7.4) if name == "out" else (7.4, -7.4))], -half, half, "vent")
        if kind == "c":  # two high halls and a band with machines between them
            windows(wall, -a, a, .5, 1, n - 1)
            clad(wall, -a, a, .5 + FLOOR, 14.3 - 2 * FLOOR, 2.8, "hull", .75)
            windows(wall, -a, a, 14.4 - 2 * FLOOR, 2, n - 1)
        else:
            clad(wall, -a, a, .1, v, 1.8, "paint_yellow", .0)
            windows(wall, -a, a, v, 3, n - 1)
            clad(wall, -a, a, v + 3 * FLOOR + .05, 14.7, 2.0, "hull", .5, [boxes, grille])
    if kind == "a":
        text(s["high out"], "MERCATOR", 0, 4.1, 5.2, .75, "steel_dark")
    for name in ("low out", "low in", "high in", "high out"):
        wall, L = s[name], s[name].length
        u = wall.edge(e)
        if name == "high out" and kind == "a":
            clad(wall, -u, u, .2, L - .2, 5.0, "hull", 0)
        else:
            clad(wall, -u, u, .2, L - .2, 4.6, "hull", .35)
    roof, floor = s["roof"], s["floor"]
    ur, uf = roof.edge(e), floor.edge(e)
    clad(roof, -ur, ur, .2, 17.8, 4.0, "hull", .5)
    clad(floor, -uf, uf, .2, 17.8, 3.6, "hull", .6)
    # pipes that run through the whole ring, on brackets
    for r, z, w, m in ((R + 7.6, 14.0, .5, "steel"), (R + 6.4, 13.9, .32, "paint_yellow"), (R - 7.6, 14.0, .5, "steel"), (R - 6.5, 13.9, .3, "chrome"),
                       (R + 7.4, -14.1, .6, "steel"), (R + 6.0, -14.0, .3, "steel_dark"), (R - 7.4, -14.1, .6, "steel"), (R - 6.2, -14.0, .3, "paint_yellow"),
                       (R + 15.9, 7.9, .22, "steel"), (R + 15.9, -7.9, .22, "steel"), (R - 15.9, 7.9, .22, "steel"), (R - 15.9, -7.9, .22, "steel")):
        arc(r, z, w, -half, half, m, 10)
        if abs(z) > 10:
            for i in range(9):
                a = math.radians((i - 4) * half / 4.4)
                q = Vector((math.cos(a), math.sin(a), 0))
                box(frame(q * r + Z * (z - math.copysign(.35, z)), Vector((-q.y, q.x, 0)), q, Z), (.5, w * 2 + .5, w + .8), "steel_dark")
    if kind == "a":  # a skylight and big air machines
        for i in (-1, 1):
            m = roof.at(i * 12, 9, .3)
            lathe(m, [(3.6, 0), (3.6, .5), (3.3, .6)], "steel", 40)
            lathe(m, [(3.2, .5), (3.0, 1.1), (2.4, 1.8), (1.4, 2.3), (.3, 2.5)], "glass", 40)
            for k in range(8):
                t = m @ Matrix.Rotation(k * math.tau / 8, 4, "Z")
                for (r0, z0), (r1, z1) in zip([(3.2, .5), (3.0, 1.1), (2.4, 1.8), (1.4, 2.3)], [(3.0, 1.1), (2.4, 1.8), (1.4, 2.3), (.2, 2.5)]):
                    strut(t @ Vector((r0, 0, z0 + .05)), t @ Vector((r1, 0, z1 + .05)), .14, .14, "hull")
        box(roof.at(0, 9, 1.6), (6, 8, 3), "hull", .35)
        for i in (-1, 1):
            fan(roof, 0, 9 + i * 1.9, 4.6, 3.8, 3.1)
        mast(pos(roof, 22, 9, .3), 14)
    elif kind == "b":  # plates that give off heat
        for i in range(9):
            u = (i - 4) * 5.2
            box(roof.at(u, 9, 4.6), (.3, 13, 8), "paint_white", .08)
            for v in range(5):
                box(roof.at(u, 9 + (v - 2) * 2.7, 4.6), (.42, .25, 8.1), "steel")
            box(roof.at(u, 9, .7), (1.2, 13.4, 1.0), "steel_dark")
        for v in (4, 14):
            tube(pos(roof, -21.5, v, 1.3), pos(roof, 21.5, v, 1.3), .32, "steel", 12)
    else:  # round towers, tanks, a big dish
        for i, r in ((-1, 2.6), (1, 2.1)):
            m = roof.at(i * 17, 9, .2)
            lathe(m, [(r + .4, 0), (r + .4, .8), (r, 1), (r, 5.5), (r + .3, 5.6), (r + .3, 6.1), (r * .6, 7), (r * .6, 7.6)], "hull", 32)
            for k in range(12):
                box(m @ Matrix.Rotation(k * math.tau / 12, 4, "Z") @ Matrix.Translation((r + .05, 0, 3.2)), (.3, .4, 4.2), "steel_dark")
        dish(roof.at(0, 9, .4) @ Matrix.Rotation(.5, 4, "X"), 4.6)
        for i in (-1, 1):
            tank(roof.at(i * 8.5, 9, 2) @ Matrix.Rotation(math.pi / 2, 4, "Z"), 1.6, 11)
    # keel
    for i in range(8):
        u = (i - 3.5) * 6.2
        box(floor.at(u, 9, 1.4), (1.2, 12.5, 2.4), "steel_dark", .2)
    for v in (4, 9, 14):
        for i in range(7):
            u = (i - 3) * 6.2
            strut(pos(floor, u - 3.1, v, 2.5), pos(floor, u + 3.1, v, 2.5), .7, .7, "steel")


# ---------------------------------------------------------------- the ways from the tower to the ring
def eight_sided(x0, x1, y, z, r, cell, fancy, material="hull"):
    """A long eight-sided way along X, covered with plates."""
    side = 2 * r * math.tan(math.pi / 8)
    for k in range(8):
        t = k * math.pi / 4
        n = Vector((0, math.cos(t), math.sin(t)))
        v = Vector((0, -math.sin(t), math.cos(t)))
        s = Flat(Vector((x0, y, z)) + n * r, X, v)
        if s.n.dot(n) < 0:
            s = Flat(Vector((x0, y, z)) + n * r, X, -v)
        clad(s, 0, x1 - x0, -side / 2 + .06, side / 2 - .06, cell, material, fancy, [hatch, grille, pipes, pipes, boxes, small_tank])
    lathe(along((x0, y, z), (x1, y, z))[0], [(r * .98, 0), (r * .98, x1 - x0)], "steel_dark", 16)


def spoke():
    x0, x1 = 36.5, R - 15.2
    eight_sided(x0, x1, 0, 0, 4.0, 3.0, .45)
    truss((x0, 0, 0), (x1, 0, 0), 14, 13, 9.9)
    for i in range(6):
        x = x0 + 14 + i * 26
        lathe(along((x, 0, 0), (x + 3, 0, 0))[0], [(4.4, 0), (5.0, .1), (5.0, 2.9), (4.4, 3)], "paint_yellow" if i % 2 == 0 else "steel", 32)
        for k in range(4):
            t = k * math.pi / 2 + math.pi / 4
            strut((x + 1.5, 4.6 * math.cos(t), 4.6 * math.sin(t)), (x + 1.5, 8.6 * math.cos(t), 8.2 * math.sin(t)), .8, .8, "steel_dark")
        for y in (-1, 1):
            tank(Matrix.Translation((x + 13, y * 5.9, -3.6)), 1.25, 9)
    for y in (-3, 0, 3):
        tube((x0, y, 7.4), (x1, y, 7.4), .3 if y else .5, "steel" if y else "chrome", 12)
    rail([(x0 + 4, 5.4, 7.0), (x1 - 4, 5.4, 7.0)])
    for x, r in ((x0 - 1.5, 9), (x1 - 3.5, 9.5)):  # heavy collars at both ends
        lathe(along((x, 0, 0), (x + 4, 0, 0))[0], [(r - .8, 0), (r, .4), (r, 3.6), (r - .8, 4)], "hull", 8)
        for k in range(16):
            t = k * math.tau / 16
            box(Matrix.Translation((x + 2, (r - .2) * math.cos(t), (r - .2) * math.sin(t))) @ Matrix.Rotation(t, 4, "X"), (2.4, 1.2, 1.0), "steel_dark" if k % 4 else "paint_yellow")


# ---------------------------------------------------------------- the tower: a sixth of it, 60 degrees
def tower():
    half = 30

    def wall(r0, z0, r1, z1):
        s = Round((r0, z0), (r1, z1))
        sweep([(r0 - .75, z0), (r1 - .75, z1)], -half, half, "vent" if r0 == r1 else "steel_dark", 5)
        return s

    def plates(r0, z0, r1, z1, cell=3.2, fancy=.4, material="hull", details=DETAILS):
        s = wall(r0, z0, r1, z1)
        if min(r0, r1) > 5:
            clad(s, -s.edge(half) * min(r0, r1) / s.r, s.edge(half) * min(r0, r1) / s.r, .05, s.length - .05, cell, material, fancy, details)
        return s

    def glass(r, z, floors):
        s = wall(r, z, r, z + floors * FLOOR)
        n = rooms(r) // 6
        windows(s, -s.edge(half), s.edge(half), 0, floors, n)

    def band(r, z, material="steel", w=.6):
        arc(r, z, w, -half, half, material, 10, 5)

    plates(9, -152, 17, -140, 2.4, .5)
    glass(17, -139.6, 2)
    plates(17, -132.4, 17, -120, 2.6, .6)
    plates(17, -120, 27, -112, 4, .35)
    # tanks that stand around the tower
    sweep([(23, -112), (23, -80)], -half, half, "vent", 5)
    s = Round((27, -112), (27, -80))
    for i in range(5):
        u = (i - 2) * s.edge(12)
        if i % 2 == 0:
            strut(pos(s, u, 0, .2), pos(s, u, 32, .2), 1.6, 1.4, "hull")
            for v in range(7):
                box(s.at(u, 2.5 + v * 4.5, .9), (1.0, 2.0, .5), "steel_dark" if v % 3 else "paint_yellow")
        else:
            for v in (8.2, 23.8):
                tank(s.at(u, v, .2) @ Matrix.Rotation(math.pi / 2, 4, "Z"), 3.4, 15)
            for e in (-1, 1):
                tube(pos(s, u + e * 4.2, .5, -.5), pos(s, u + e * 4.2, 31.5, -.5), .35, "steel" if e > 0 else "paint_yellow", 10)
    for z in (-111.5, -96, -80.5):
        band(28.2, z, "steel_dark", .8)
    glass(27, -79.8, 4)
    plates(27, -65.4, 33, -58, 4.0, .35)
    plates(33, -58, 33, -53, 2.6, .7)
    glass(33, -53, 3)
    plates(33, -42.2, 33, -36, 2.8, .8)
    text(Round((33, -42), (33, -36)), "MERCATOR", 0, 3, 4.6, 1.15, "paint_yellow")
    glass(33, -36, 2)
    plates(33, -28.8, 37, -22, 2.6, .4)
    # the middle carries the ring: heavy ribs, machines between them
    s = plates(37, -22, 37, 22, 4.4, .65)
    for i in range(6):
        u = (i - 2.5) * s.edge(10)
        box(s.at(u, 22, 1.0), (1.5, 45, 2.4), "hull", .3)
        for v in range(9):
            box(s.at(u, 2 + v * 5, 2.3), (.9, 2.2, .5), "steel_dark" if v % 4 else "paint_yellow")
    for z in (-21, 21):
        band(39.4, z, "steel", .9)
    plates(37, 22, 33, 29, 2.6, .4)
    glass(33, 29, 4)
    s = plates(33, 43.4, 33, 52, 2.8, .85)
    glass(33, 52, 4)
    plates(33, 66.4, 25, 74, 4.2, .3)
    glass(25, 74, 5)
    plates(25, 92, 25, 101, 2.4, .85)
    plates(25, 101, 17, 108, 2.4, .5)
    glass(17, 108, 5)
    plates(17, 126, 17, 131, 2.2, .7)
    plates(17, 131, 8, 138, 2.2, .3)
    for r, z in ((17.6, -120), (17.6, -140), (27.6, -65.4), (33.6, -58), (33.6, 29), (33.6, 66.6), (25.6, 74), (25.6, 101), (17.6, 108), (17.6, 131)):
        band(r, z, "paint_yellow", .4)
    # a balcony with a railing, lights around the tower
    for r, z in ((35.5, 43.4), (27.6, 92)):
        sweep([(r - 2.6, z - .4), (r, z - .4), (r, z), (r - 2.6, z)], -half, half, "steel", 5)
        for h in (.55, 1.1):
            band(r - .15, z + h, "paint_yellow", .05)
        for i in range(24):
            t = math.radians(-half + 2.5 * i)
            q = Vector(((r - .15) * math.cos(t), (r - .15) * math.sin(t), z))
            tube(q, q + Z * 1.1, .05, "steel", 6)
    for r, z in ((34.6, -47), (38.8, 0), (34.6, 48), (26.4, 97)):
        for i in range(2):
            t = math.radians(-15 + 30 * i)
            box(frame(Vector((r * math.cos(t), r * math.sin(t), z)), Vector((-math.sin(t), math.cos(t), 0)), Z, Vector((math.cos(t), math.sin(t), 0))), (1.2, .5, .4), "lamp")


# ---------------------------------------------------------------- above and below the tower
def top():
    lathe(Matrix.Translation((0, 0, 137)), [(8.6, 0), (9, .4), (9, 3), (8.2, 3.5), (5, 4.5), (5, 9), (4.4, 9.5), (2, 11)], "hull", 48)
    for k in range(12):
        t = Matrix.Rotation(k * math.tau / 12, 4, "Z")
        box(t @ Matrix.Translation((8.7, 0, 138.6)), (1.0, 1.4, 2.2), "steel_dark" if k % 3 else "paint_yellow")
        box(t @ Matrix.Translation((5, 0, 143.6)), (.6, .8, 3.6), "steel")
    truss((0, 0, 148), (0, .01, 148.5), 3, 3, 9)
    for i in range(6):  # the big antenna
        z = 147 + i * 9
        w = 3.2 - i * .4
        for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            strut((a * w / 2, b * w / 2, z), (a * (w - .4) / 2, b * (w - .4) / 2, z + 9), .3, .3, "steel")
            strut((a * w / 2, b * w / 2, z), (-b * (w - .4) / 2, a * (w - .4) / 2, z + 9), .16, .16, "steel_dark")
        box(Matrix.Translation((0, 0, z)), (w + .8, w + .8, .4), "paint_yellow" if i % 2 else "steel")
        for k in range(i % 3 + 1):
            t = Matrix.Rotation(k * 2.2 + i, 4, "Z")
            box(t @ Matrix.Translation((w * .5 + .6, 0, z + 3)), (1.0, .8, 3.0), "paint_white")
    tube((0, 0, 201), (0, 0, 216), .25, "steel", 8)
    box(Matrix.Translation((0, 0, 216.3)), (.8, .8, .8), "light_red")
    for a, r, z in ((.6, 5.5, 128), (2.7, 4.2, 122), (4.6, 6.2, 126)):
        q = Vector((math.cos(a), math.sin(a), 0))
        strut(q * 14 + Z * z, q * 24 + Z * (z + 1), 1.4, 1.4, "steel")
        box(Matrix.Translation(q * 24.5 + Z * (z + 1)), (2.6, 2.6, 2.6), "steel_dark", .4)
        dish(Matrix.Translation(q * 24.5 + Z * (z + 2)) @ Matrix.Rotation(.7, 4, Vector((-q.y, q.x, 0))), r)
    for e in (-1, 1):  # solar wings
        truss((0, e * 17, 120), (0, e * 128, 120), 4.4, 4.4, 7.4, .5)
        lathe(along((0, e * 18, 120), (0, e * 24, 120))[0], [(3.4, 0), (4, .4), (4, 5.4), (3.4, 6)], "hull", 24)
        for i in range(6):
            y = e * (36 + i * 16.4)
            for x in (-1, 1):
                strut((x * 2, y, 120), (x * 40, y, 120), .7, .5, "steel")
                for j in range(4):
                    c = (x * (7.4 + j * 9), y, 120.2)
                    for q in (-1, 1):
                        p = Matrix.Translation(Vector(c) + Vector((0, q * 3.9, 0)))
                        box(p, (8.6, 7.2, .3), "steel", .05)
                        for g in range(4):
                            for h in range(3):
                                box(p @ Matrix.Translation(((g - 1.5) * 2.1, (h - 1) * 2.32, .17)), (2.0, 2.2, .06), "solar", .02)
        # heat plates with pipes
        tube((e * 25, 0, 79.6), (e * 70, 0, 79.6), 1.0, "steel", 16)
        for i in range(11):
            x = e * (32 + i * 3.6)
            for q in (-1, 1):
                box(Matrix.Translation((x, q * 9, 79.6)), (.35, 15, 17), "paint_white", .1)
                for k in range(6):
                    box(Matrix.Translation((x, q * 9, 72.6 + k * 2.8)), (.5, 15.2, .22), "steel")
            box(Matrix.Translation((x, 0, 79.6)), (1.2, 3.4, 3.4), "steel_dark")
        for q in (-1, 1):
            tube((e * 30, q * 16.8, 79.6), (e * 70, q * 16.8, 79.6), .4, "paint_yellow", 10)
    # the lower end: thrusters that keep the station in place
    lathe(Matrix.Translation((0, 0, -158)), [(3, 0), (6.6, 1.5), (9, 6), (9, 6.4)], "steel_dark", 48)
    for k in range(6):
        t = Matrix.Rotation(k * math.tau / 6, 4, "Z")
        box(t @ Matrix.Translation((8.4, 0, -154)), (3, 3, 4), "hull", .4)
        lathe(t @ Matrix.Translation((10, 0, -154)) @ Matrix.Rotation(math.pi / 2, 4, "Y"), [(.6, 0), (.7, 1), (1.2, 2.2), (1.7, 3), (1.6, 3), (1.1, 2.2), (.4, 1)], "steel", 24)
    tube((0, 0, -158), (0, 0, -178), .3, "steel", 8)
    box(Matrix.Translation((0, 0, -178)), (.8, .8, .8), "light_red")


# ---------------------------------------------------------------- a dock with its arm
def dock():
    z0 = DOCK_Z - 8.5
    truss((28, 0, z0), (234, 0, z0), 17, 12, 10.3, 1.1)
    eight_sided(28, 236, 0, z0, 3.3, 3.0, .45)
    for i in range(10):
        x = 38 + i * 20.6
        lathe(along((x, 0, z0), (x + 2, 0, z0))[0], [(3.6, 0), (4.1, .1), (4.1, 1.9), (3.6, 2)], "paint_yellow" if i % 2 else "steel", 24)
        for y in (-1, 1):
            if i % 3 == 0:
                tank(Matrix.Translation((x + 10, y * 5.8, z0 - 2.6)), 1.5, 11)
            else:
                box(Matrix.Translation((x + 10, y * 5.9, z0 - 3)), (rnd.uniform(4, 8), 2.6, 3), rnd.choice(["hull", "steel", "steel_dark"]), .25)
    for y in (-6, -5, 5, 6):
        tube((28, y, z0 + 6.9), (234, y, z0 + 6.9), .28, "steel" if abs(y) > 5 else "paint_yellow", 10)
    rail([(34, -8.3, z0 + 6.6), (232, -8.3, z0 + 6.6)])

    # the platform: thin plates on girders, every plate is real
    x0, x1, w = DOCK_X - 59, DOCK_X + 59, 38
    deck = Flat((DOCK_X, 0, DOCK_Z - .5), X, Y)
    box(Matrix.Translation((DOCK_X, 0, DOCK_Z - 1.4)), (118, 76, 1.7), "steel_dark", .3)
    for i in range(20):
        for j in range(13):
            u, v = -56 + i * 5.9, -34.8 + j * 5.8
            box(deck.at(u, v, .22), (5.8, 5.7, .5), "deck", .06)
            if rnd.random() < .16 and abs(v) > 18:
                grille(deck, u, v, 3.4, 2.6, .42)
            elif rnd.random() < .3:
                bolts(deck, u, v, 5.4, 5.3, .47)
    for y in (-1, 1):  # the sides
        s = Flat((DOCK_X, y * w, DOCK_Z - 4.6), X * -y, Z)
        clad(s, -58.8, 58.8, 0, 4.0, 2.8, "hull", .5)
        for i in range(12):
            box(s.at(-55 + i * 10, 2, .8), (1.3, 4.6, 1.8), "steel_dark" if i % 3 else "paint_yellow", .25)
    for e in (-1, 1):
        s = Flat((DOCK_X + e * 59, 0, DOCK_Z - 4.6), Y * e, Z)
        clad(s, -w, w, 0, 4.0, 2.8, "hull", .5)
    under = Flat((DOCK_X, 0, DOCK_Z - 4.6), X, -Y)
    box(Matrix.Translation((DOCK_X, 0, DOCK_Z - 3.4)), (117, 75, 2.4), "steel_dark", .2)
    clad(under, -58, 58, -37, 37, 5.2, "hull", .75)
    for y in (-26, -9, 9, 26):
        truss((x0 + 3, y, DOCK_Z - 8), (x1 - 3, y, DOCK_Z - 8), 3, 3.6, 7, .6)
    for i in range(6):
        for y in (-17.5, 17.5):
            tank(Matrix.Translation((DOCK_X - 45 + i * 18, y, DOCK_Z - 8.2)), 2.3, 14)
    for a in (-1, 1):  # thrusters at the corners
        for b in (-1, 1):
            c = Vector((DOCK_X + a * 55, b * 34, DOCK_Z - 8))
            box(Matrix.Translation(c), (5, 5, 5), "paint_yellow", .8)
            for d in (X * a, Y * b, -Z):
                lathe(along(c + d * 2.3, c + d * 5)[0], [(.6, 0), (.7, .8), (1.2, 1.9), (1.6, 2.6), (1.5, 2.6), (1.0, 1.8), (.4, .8)], "steel", 20)

    # markings
    for y in (-1, 1):
        box(deck.at(0, y * 19.6, .5), (96, .45, .05), "paint_yellow", .01)
        box(deck.at(y * 48, 0, .5), (.45, 39.6, .05), "paint_yellow", .01)
        for i in range(24):
            box(deck.at(-46 + i * 4, y * 19.0, .5) @ Matrix.Rotation(.8, 4, "Z"), (1.2, .4, .05), "paint_white", .01)
        for i in range(16):
            u = -50.1 + i * 5.9
            if abs(u) > 48 or abs(abs(u) - 41.5) < 4:  # the cranes stand there
                continue
            lathe(deck.at(u, y * 21.1, .45), [(.42, 0), (.42, .12), (.3, .2)], "steel", 12)
            lathe(deck.at(u, y * 21.1, .6), [(.26, 0), (.26, .1), (.1, .2)], "light_green", 12)
        rail([(x0 + 1, y * 37.4, DOCK_Z), (x1 - 1, y * 37.4, DOCK_Z)])
        for i in range(12):
            box(deck.at(-56 + i * 10.2, y * 36.2, 1.0), (1.4, .7, 1.4), rnd.choice(["steel", "paint_yellow", "hull"]))
    for k in range(48):  # the circle around the middle
        t = k * math.tau / 48
        if k % 12 not in (0, 11):
            box(deck.at(9 * math.cos(t), 9 * math.sin(t), .5) @ Matrix.Rotation(t, 4, "Z"), (.5, 1.2, .05), "paint_white", .01)
    for k in range(4):
        t = k * math.pi / 2
        box(deck.at(11 * math.cos(t), 11 * math.sin(t), .5) @ Matrix.Rotation(t, 4, "Z"), (8, .5, .05), "paint_white", .01)

    # masts with floodlights
    for a in (-54, 54):
        for b in (-1, 1):
            p = Vector((DOCK_X + a, b * 34, DOCK_Z))
            box(Matrix.Translation(p + Z * .7), (2.2, 2.2, 1.4), "steel_dark", .2)
            for c, d in ((-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5)):
                strut(p + Vector((c, d, 0)), p + Vector((c * .6, d * .6, 23)), .16, .16, "steel")
            for i in range(11):
                f = 1 - i * .036
                box(Matrix.Translation(p + Z * (2 + i * 2)), (1.2 * f, 1.2 * f, .14), "steel_dark")
            box(Matrix.Translation(p + Z * 23.6), (4.4, 1.2, 1.6), "steel_dark", .2)
            for i in range(4):
                box(Matrix.Translation(p + Vector((-1.5 + i, -b * .62, 23.6))), (.75, .2, 1.0), "flood", .04)

    # two cranes that reach over the stacks
    for x, y in ((42.5, 1), (-41, -1)):
        c = Vector((DOCK_X + x, y * 28.2, DOCK_Z))
        for b in (-7.0, 7.0):
            tube(c + Vector((-4, b, .35)), c + Vector((4, b, .35)), .2, "chrome", 8)
            for a in (-2.4, 2.4):
                box(Matrix.Translation(c + Vector((a, b, .9))), (2.2, 1.3, 1.5), "steel_dark", .2)
                strut(c + Vector((a, b, 1.4)), c + Vector((a * .75, b, 27)), .9, .9, "paint_yellow")
            for i in range(5):
                q = 1 - i * .05
                strut(c + Vector((-2.3 * q, b, 2 + i * 5)), c + Vector((2.2 * q, b, 7 + i * 5)), .35, .35, "steel")
        truss(c + Vector((0, -10, 28)), c + Vector((0, 10, 28)), 3.6, 2.4, 4, .6, "paint_yellow")
        box(Matrix.Translation(c + Vector((0, 2, 26.0))), (3.4, 4, 1.6), "steel_dark", .2)
        box(Matrix.Translation(c + Vector((2.6, -8.4, 25.6))), (2.2, 2.6, 2.6), "hull", .3)
        box(Matrix.Translation(c + Vector((3.72, -8.4, 25.8))), (.1, 2.0, 1.2), "glass")
        for a in (-1.4, 1.4):
            for b in (.6, 3.4):
                tube(c + Vector((a, b, 25.4)), c + Vector((a, b, 19.6)), .06, "steel", 6)
        box(Matrix.Translation(c + Vector((0, 2, 19.3))), (5.2, 5.2, .6), "paint_yellow", .15)

    # the house of the dock master, with real rooms
    hx, hy = DOCK_X - 53, 11
    box(Matrix.Translation((hx, hy, DOCK_Z + 5.2)), (9, 15, 10.2), "steel_dark", .3)
    for o, u, a in (((hx + 5.3, hy, DOCK_Z), Y, 7.6), ((hx, hy + 8.3, DOCK_Z), -X, 4.8), ((hx, hy - 8.3, DOCK_Z), X, 4.8), ((hx - 5.3, hy, DOCK_Z), -Y, 7.6)):
        s = Flat(o, u, Z)
        clad(s, -a, a, .1, 2.6, 2.2, "hull", .5, [hatch, grille, boxes])
        windows(s, -a, a, 2.7, 2, round(a / 1.15), .75)
        clad(s, -a, a, 10, 11, 2.2, "hull", 0)
    roof = Flat((hx, hy, DOCK_Z + 10.4), X, Y)
    clad(roof, -5.2, 5.2, -8.2, 8.2, 3.2, "hull", .9)
    mast((hx - 3, hy + 5, DOCK_Z + 10.6), 9)
    dish(roof.at(2, -5, .3) @ Matrix.Rotation(.6, 4, "Y"), 2.2)
    for i in range(5):  # machines on the other side
        box(Matrix.Translation((DOCK_X - 53, -26 + i * 5, DOCK_Z + 1.7)), (6, 3.8, 3.4), ("hull", "steel", "paint_yellow", "hull", "steel_dark")[i], .3)
        (fan if i % 2 else grille)(Flat((DOCK_X - 53, -26 + i * 5, DOCK_Z + 3.4), X, Y), 0, 0, 5, 3.4, 0)


PARTS = {"ring_a": lambda: ring("a"), "ring_b": lambda: ring("b"), "ring_c": lambda: ring("c"), "spoke": spoke, "tower": tower, "dock": dock, "top": top}


def openness(obj):
    """How much of the surroundings every corner can see, as a number for every corner of every face."""
    mesh, scene = obj.data, bpy.context.scene
    scene.render.engine, scene.cycles.device, scene.cycles.samples = "CYCLES", "CPU", 4
    scene.render.threads_mode, scene.render.threads = "FIXED", 9
    scene.render.bake.target = "VERTEX_COLORS"
    layer = mesh.color_attributes.new("Color", "FLOAT_COLOR", "CORNER")
    mesh.color_attributes.active_color = layer
    m = bpy.data.materials.new("bake")
    m.use_nodes = True
    nodes = m.node_tree.nodes
    ao, emit = nodes.new("ShaderNodeAmbientOcclusion"), nodes.new("ShaderNodeEmission")
    ao.samples, ao.inputs["Distance"].default_value = 12, 3
    m.node_tree.links.new(ao.outputs["AO"], emit.inputs[0])
    m.node_tree.links.new(emit.outputs[0], nodes["Material Output"].inputs["Surface"])
    real = list(mesh.materials)
    for i in range(len(real)):
        mesh.materials[i] = m
    bpy.ops.object.bake(type="EMIT")
    for i, r in enumerate(real):
        mesh.materials[i] = r
    data = np.empty(len(mesh.loops) * 4, dtype=np.float32)
    mesh.color_attributes["Color"].data.foreach_get("color", data)
    return data.reshape(-1, 4)


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    part = args[0]
    rnd.seed(part)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    PARTS[part]()
    mesh = bpy.data.meshes.new(part)
    mesh.from_pydata([tuple(v) for v in verts], [], faces)
    mesh.polygons.foreach_set("material_index", mats)
    for n in names:
        m = bpy.data.materials.new(n)
        m.diffuse_color = (.5, .5, .5, 1)
        mesh.materials.append(m)
    uv = mesh.uv_layers.new(name="UVMap")
    for i, corner in uvs.items():
        for loop, c in zip(mesh.polygons[i].loop_indices, corner):
            uv.data[loop].uv = c
    obj = bpy.data.objects.new(part, mesh)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(35))
    colour = openness(obj)
    sizes = np.array([len(f) for f in faces])
    colour[:, 1], colour[:, 2], colour[:, 3] = np.repeat(flags, sizes), np.repeat(tones, sizes), 1
    print("OPEN from %.2f to %.2f, middle %.2f" % (colour[:, 0].min(), colour[:, 0].max(), colour[:, 0].mean()))
    mesh.color_attributes["Color"].data.foreach_set("color", colour.ravel())
    path = os.path.join(ROOT, "Models", part + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_vertex_color="ACTIVE")
    print("MODEL", part, "triangles", int((sizes - 2).sum()), "size", [round(d) for d in obj.dimensions], os.path.getsize(path) // 1024, "KB")
    if "--preview" in args:
        preview(obj, args[args.index("--preview") + 1], part)


def preview(obj, folder, part):
    colours = {"hull": (.5, .49, .46), "paint_yellow": (.56, .27, .035), "steel": (.27, .29, .31), "steel_dark": (.09, .1, .11), "vent": (.01, .01, .01), "chrome": (.7, .7, .7),
               "paint_white": (.62, .6, .53), "window": (1, .7, .4), "lamp": (1, .8, .5), "flood": (1, .9, .7), "light_red": (1, 0, 0), "light_green": (0, 1, .1),
               "solar": (.01, .02, .08), "deck": (.12, .12, .13), "glass": (.01, .02, .03)}
    for m in obj.data.materials:
        m.use_nodes = True
        nodes, links = m.node_tree.nodes, m.node_tree.links
        p, v, s, x = nodes["Principled BSDF"], nodes.new("ShaderNodeVertexColor"), nodes.new("ShaderNodeSeparateColor"), nodes.new("ShaderNodeMix")
        v.layer_name = "Color"
        links.new(v.outputs[0], s.inputs[0])
        x.data_type, x.blend_type, x.inputs[0].default_value, x.inputs[6].default_value = "RGBA", "MULTIPLY", 1, (*colours[m.name], 1)
        links.new(s.outputs[0], x.inputs[7])
        links.new(x.outputs[2], p.inputs["Base Color"])
        if m.name == "window":
            p.inputs["Emission Color"].default_value, p.inputs["Emission Strength"].default_value = (1, .7, .4, 1), .6
    scene = bpy.context.scene
    scene.cycles.samples, scene.cycles.use_denoising = 16, True
    scene.render.resolution_x, scene.render.resolution_y = 1400, 800
    scene.world = bpy.data.worlds.new("w")
    scene.world.color = (.1, .12, .16)
    sun, cam = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")), bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sun.data.energy, sun.rotation_euler, cam.data.clip_end = 4, (.9, .3, .6), 5000
    scene.collection.objects.link(sun), scene.collection.objects.link(cam)
    scene.camera = cam
    at, to = {"spoke": ((70, -50, 25), (110, 0, 0)), "tower": ((130, -40, 40), (20, 0, 10)), "dock": ((372, -92, -40), (290, 0, -88)), "top": ((120, -130, 170), (0, 0, 110))}.get(part, ((272, -38, 30), (215, 2, 0)))
    cam.location, cam.rotation_euler = at, (Vector(to) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = os.path.join(folder, part + ".png")
    bpy.ops.render.render(write_still=True)


if __name__ != "make_station":  # other scripts use the functions
    main()
