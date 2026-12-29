"""Builds the models of the prototype and writes them to Models/.

blender --background --factory-startup --python-exit-code 1 --python Tools/make_models.py -- [flame|ball] [--preview FOLDER]

1 unit = 1 m, X is forward, Z is up. The names of the materials are the contract with Tools/build_level.py.
"""
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CARGO = ["cargo_green", "cargo_pink", "cargo_blue", "cargo_grey"]
# name: colour, metallic, roughness, emission strength (only for the preview; Unreal has its own materials)
MATERIALS = {
    "hull": ((.62, .64, .66), .6, .45, 0), "dark": ((.06, .065, .075), .8, .4, 0), "accent": ((.85, .33, .04), .3, .45, 0),
    "cargo_green": ((0, .38, .31), .2, .5, 0), "cargo_pink": ((.69, .01, .2), .2, .5, 0),
    "cargo_blue": ((0, .32, .62), .2, .5, 0), "cargo_grey": ((.25, .28, .33), .2, .5, 0),
    "window": ((1, .75, .42), 0, .5, 6), "engine": ((.3, .6, 1), 0, .5, 20),
    "light_red": ((1, .05, .03), 0, .5, 12), "light_green": ((.05, 1, .2), 0, .5, 12),
}


class Builder:
    def __init__(self, name):
        self.bm = bmesh.new()
        self.names = list(MATERIALS)
        self.name = name

    def _finish(self, verts, material, matrix, smooth=False):
        bmesh.ops.transform(self.bm, matrix=matrix, verts=verts)
        for f in {f for v in verts for f in v.link_faces}:
            f.material_index = self.names.index(material)
            f.smooth = smooth and len(f.verts) == 4

    def box(self, at, size, material, turn=None, taper=1.0):
        """taper scales the +X end."""
        verts = bmesh.ops.create_cube(self.bm, size=1)["verts"]
        for v in verts:
            if v.co.x > 0:
                v.co.y *= taper
                v.co.z *= taper
        self._finish(verts, material, (turn or Matrix()) @ Matrix.Translation(at) @ Matrix.Diagonal((*size, 1)))

    def tube(self, at, r1, r2, length, material, axis="Z", turn=None, segments=32):
        verts = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=segments, radius1=r1, radius2=r2, depth=length)["verts"]
        rot = {"Z": Matrix(), "X": Matrix.Rotation(math.pi / 2, 4, "Y"), "Y": Matrix.Rotation(-math.pi / 2, 4, "X")}[axis]
        self._finish(verts, material, (turn or Matrix()) @ Matrix.Translation(at) @ rot, True)

    def plates(self, rnd, at, size, cell, height, turn=None, sides=("+y", "-y", "+z", "-z")):
        """Covers the sides of a box with plates of different size and height."""
        for side in sides:
            axis = "xyz".index(side[1])
            sign = 1 if side[0] == "+" else -1
            u, v = [i for i in range(3) if i != axis]
            nu, nv = max(1, round(size[u] / cell)), max(1, round(size[v] / cell))
            taken = set()
            for i in range(nu):
                for j in range(nv):
                    if (i, j) in taken or rnd.random() < .18:
                        continue
                    wide = 2 if i + 1 < nu and (i + 1, j) not in taken and rnd.random() < .4 else 1
                    taken.update((i + k, j) for k in range(wide))
                    h = height * rnd.uniform(.25, 1)
                    c, s = list(at), [0, 0, 0]
                    s[u], s[v], s[axis] = size[u] / nu * wide * .93, size[v] / nv * .9, h
                    c[u] += -size[u] / 2 + size[u] / nu * (i + wide / 2)
                    c[v] += -size[v] / 2 + size[v] / nv * (j + .5)
                    c[axis] += sign * (size[axis] / 2 + h / 2)
                    self.box(c, s, rnd.choices(["hull", "dark", "accent"], [82, 16, 2])[0], turn)

    def save(self):
        mesh = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(mesh)
        for n in self.names:
            mesh.materials.append(bpy.data.materials[n])
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.collection.objects.link(obj)
        bevel = obj.modifiers.new("bevel", "BEVEL")  # edges that catch the light
        bevel.width = .06 if self.name == "freighter" else .25
        bevel.limit_method = "ANGLE"
        bevel.angle_limit = math.radians(50)
        bevel.harden_normals = True
        return obj


def flame():
    """The flame of one thruster: radius 1 at the opening, 1 long to -X, wider at the end as in empty space. The game changes its size."""
    mesh = bpy.data.meshes.new("flame")
    rings, around = 14, 32
    verts = [(-k / rings, r * math.cos(t), r * math.sin(t)) for k in range(rings + 1) for r in [.8 + .7 * (k / rings) ** .7]
             for t in [i * math.tau / around for i in range(around)]]
    faces = [(k * around + i, k * around + (i + 1) % around, (k + 1) * around + (i + 1) % around, (k + 1) * around + i) for k in range(rings) for i in range(around)]
    mesh.from_pydata(verts, [], faces)
    mesh.polygons.foreach_set("use_smooth", [True] * len(faces))
    mesh.materials.append(bpy.data.materials["engine"])
    obj = bpy.data.objects.new("flame", mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def ball():
    """A sphere that is still round when it fills the screen, with coordinates for a map of the world."""
    bpy.ops.mesh.primitive_uv_sphere_add(segments=256, ring_count=128, radius=1)
    obj = bpy.context.object
    obj.name = obj.data.name = "ball"
    bpy.ops.object.shade_smooth()
    obj.data.materials.append(bpy.data.materials["hull"])
    return obj


NAMES = ("flame", "ball")


def preview(obj, folder):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 12  # leaves room for the other work on this computer
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    scene.world = bpy.data.worlds.new("w")
    scene.world.color = (.012, .015, .025)
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 4
    sun.rotation_euler = (math.radians(50), 0, math.radians(35))
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    cam.data.clip_end = 10000
    size = max(obj.dimensions)
    cam.location = Vector((.75, -.95, .45)) * size
    cam.rotation_euler = (-cam.location).to_track_quat("-Z", "Y").to_euler()
    for o in (sun, cam):
        scene.collection.objects.link(o)
    scene.camera = cam
    scene.render.filepath = os.path.join(folder, obj.name + ".png")
    bpy.ops.render.render(write_still=True)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    folder = args[args.index("--preview") + 1] if "--preview" in args else None
    wanted = [a for a in args if a in NAMES] or NAMES
    for name in wanted:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        for n, (colour, metallic, roughness, glow) in MATERIALS.items():
            m = bpy.data.materials.new(n)
            m.use_nodes = True
            p = m.node_tree.nodes["Principled BSDF"].inputs
            p["Base Color"].default_value = (*colour, 1)
            p["Metallic"].default_value, p["Roughness"].default_value = metallic, roughness
            p["Emission Color"].default_value = (*colour, 1)
            p["Emission Strength"].default_value = glow
        obj = globals()[name]()
        bpy.context.view_layer.update()
        path = os.path.join(ROOT, "Models", name + ".glb")
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_apply=True, export_texcoords=name == "ball")
        print("MODEL", name, "faces", len(obj.data.polygons), "size", [round(d, 1) for d in obj.dimensions], os.path.getsize(path) // 1024, "KB")
        if folder:
            preview(obj, folder)


main()
