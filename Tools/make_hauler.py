"""Turns the design of the cargo hauler (Design/hauler.json, exported from the 3D design) into models for the game.

blender --background --factory-startup --python-exit-code 1 --python Tools/make_hauler.py -- hauler|container|container_cold

Besides the model it calculates two pictures: NAME_mask (red: how open a place is, green: edges where paint wears off)
and NAME_normal (rounded edges). In the design 15 mm is one container, in the game 5.5 m. X is forward, Z is up, 0 is the ground.
"""
import base64
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCALE = 5.5 / 15
NAMES = {"#d0a04a": "paint_yellow", "#7b838b": "steel_dark", "#8b9094": "steel", "#e0dccf": "paint_white", "#dfe3e6": "chrome",
         "#f6efd2": "lamp", "#fff3c4": "flood", "#22394a": "glass", "#33383c": "vent", "#e08a4a": "engine",
         "#2f8f8b": "cargo", "#e3d9bd": "cargo"}
WANTED = {"hauler": (["beam", "cab", "engine", "cab_frame", "engine_frame"], 4096),
          "container": (["teal_top[0]"], 2048), "container_cold": (["sand_top[0]"], 2048)}


def numbers(text, kind):
    return np.frombuffer(base64.b64decode(text), dtype=kind)


def build(name):
    with open(os.path.join(ROOT, "Design", "hauler.json"), encoding="utf-8") as f:
        design = json.load(f)
    places, normals, triangles, slots, used, start = [], [], [], [], [], 0
    turn = np.array([[0, -1, 0], [1, 0, 0], [0, 0, 1]], dtype=np.float64)  # the front of the design is -Y
    for body in design["bodies"]:
        if body["id"].split("#")[1] not in WANTED[name][0]:
            continue
        shape = design["shapes"][body["shape"]]
        m = np.array(body["matrix"], dtype=np.float64).reshape(4, 4).T  # columns first
        p, n = numbers(shape["positions"], "<f4").reshape(-1, 3), numbers(shape["normals"], "<f4").reshape(-1, 3)
        if name == "hauler":
            p, n = p @ m[:3, :3].T + m[:3, 3], n @ m[:3, :3].T
        i = numbers(shape["indices"], "<u4").reshape(-1, 3)
        places.append(p @ turn.T * SCALE)
        normals.append(n @ turn.T)
        triangles.append(i + start)
        start += len(p)
        for face in shape["faces"]:
            material = NAMES[face.get("color") or body["color"]]
            if material not in used:
                used.append(material)
            slots += [used.index(material)] * face["count"]
    places, normals, triangles = np.concatenate(places), np.concatenate(normals), np.concatenate(triangles)
    keep = np.ones(len(triangles), dtype=bool)
    if name != "hauler":  # the pegs and sockets are only for the printed toy
        z = places[triangles][:, :, 2]
        keep = ~(z.min(1) >= 5.5 - 1e-3) | (np.abs(z - 5.5).max(1) < 1e-3)
        xy = places[triangles].mean(1)
        keep &= ~((z.max(1) < .9) & (z.min(1) > 1e-3) & (np.abs(xy[:, 0]) < 1) & (np.abs(np.abs(xy[:, 1]) - 4 * SCALE) < .95))
    triangles, slots = triangles[keep], np.array(slots, dtype=np.int32)[keep]
    points, triangles = np.unique(triangles, return_inverse=True)  # only the points that are still used
    places, normals, triangles = places[points], normals[points], triangles.reshape(-1, 3)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(places.tolist(), [], triangles.tolist())
    mesh.polygons.foreach_set("material_index", slots)
    mesh.polygons.foreach_set("use_smooth", np.ones(len(triangles), dtype=bool))
    for n in used:
        mesh.materials.append(bpy.data.materials.new(n))
    mesh.normals_split_custom_set_from_vertices(normals.tolist())
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    if name != "hauler":  # close the round openings of pegs and sockets with two lids
        for z, up in ((5.5 - .004, 1), (.004, -1)):
            bpy.ops.mesh.primitive_plane_add(size=5.0, location=(0, 0, z), rotation=(0 if up > 0 else math.pi, 0, 0))
            lid = bpy.context.object
            lid.data.materials.append(mesh.materials[0])
            lid.select_set(True)
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
            bpy.ops.object.join()
    glow = [p.center[:] for p in obj.data.polygons if used[p.material_index] == "engine"]
    if glow:
        g = np.array(glow)
        for side in (g[g[:, 1] > 0], g[g[:, 1] < 0]):
            print("ENGINE from", side.min(0).round(2), "to", side.max(0).round(2))
    return obj


def bake(obj, size):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"  # the graphics card would first compile its programs for minutes
    scene.render.threads_mode, scene.render.threads = "FIXED", 14
    scene.cycles.samples = 6
    for o in bpy.context.selected_objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=2.0 / size, margin_method="FRACTION")
    bpy.ops.object.mode_set(mode="OBJECT")

    material = bpy.data.materials.new("bake")
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    out, principled = nodes["Material Output"], nodes["Principled BSDF"]
    round_edge = nodes.new("ShaderNodeBevel")
    round_edge.samples, round_edge.inputs["Radius"].default_value = 8, .07
    links.new(round_edge.outputs[0], principled.inputs["Normal"])
    wide = nodes.new("ShaderNodeBevel")
    wide.samples, wide.inputs["Radius"].default_value = 8, .16
    flat = nodes.new("ShaderNodeNewGeometry")
    dot = nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    links.new(wide.outputs[0], dot.inputs[0])
    links.new(flat.outputs["Normal"], dot.inputs[1])
    edge = nodes.new("ShaderNodeMapRange")
    edge.inputs["From Min"].default_value, edge.inputs["From Max"].default_value = 1.0, .82
    links.new(dot.outputs["Value"], edge.inputs["Value"])
    open_ = nodes.new("ShaderNodeAmbientOcclusion")
    open_.samples, open_.inputs["Distance"].default_value = 12, 2.5
    pack = nodes.new("ShaderNodeCombineColor")
    links.new(open_.outputs["AO"], pack.inputs[0])
    links.new(edge.outputs[0], pack.inputs[1])
    emit = nodes.new("ShaderNodeEmission")
    links.new(pack.outputs[0], emit.inputs[0])
    real = list(obj.data.materials)
    for i in range(len(real)):
        obj.data.materials[i] = material
    for kind, tag in (("NORMAL", "normal"), ("EMIT", "mask")):
        image = bpy.data.images.new(obj.name + "_" + tag, size, size)
        image.colorspace_settings.name = "Non-Color"
        target = nodes.new("ShaderNodeTexImage")
        target.image = image
        nodes.active = target
        links.new((principled if kind == "NORMAL" else emit).outputs[0], out.inputs["Surface"])
        bpy.ops.object.bake(type=kind, margin=6)
        image.filepath_raw = os.path.join(ROOT, "Models", image.name + ".png")
        image.file_format = "PNG"
        image.save()
        print("PICTURE", image.name, os.path.getsize(image.filepath_raw) // 1024, "KB")
    for i, m in enumerate(real):
        obj.data.materials[i] = m


args = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
model = build(args[0])
bake(model, WANTED[args[0]][1])
path = os.path.join(ROOT, "Models", args[0] + ".glb")
bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True)
box = [model.matrix_world @ Vector(c) for c in model.bound_box]
print("MODEL", args[0], "faces", len(model.data.polygons), "from", [round(min(p[i] for p in box), 2) for i in range(3)], "to", [round(max(p[i] for p in box), 2) for i in range(3)], os.path.getsize(path) // 1024, "KB")
