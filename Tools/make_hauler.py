"""Turns the design of the cargo hauler (see Tools/hauler_design.py) into models for the game.

blender --background --factory-startup --python-exit-code 1 --python Tools/make_hauler.py -- hauler|container|container_cold

hauler.glb holds the hull and every moving part of the legs; each of them has its joint at 0. Besides the model it calculates two
pictures: NAME_mask (red: how open a place is, green: edges where paint wears off) and NAME_normal (rounded edges).
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hauler_design

ROOT = hauler_design.ROOT
NAMES = {"M_Beam_Grey": "steel_dark", "M_Panel_Cream": "lamp", "M_Glass_Navy": "glass", "M_Vent_Dark": "vent", "M_Metal_Grey": "steel",
         "M_Hull_Mustard": "paint_yellow", "M_Tank_White": "paint_white", "M_Lamp_Warm": "flood", "M_Engine_Copper": "copper", "M_Piston_Light": "chrome",
         "M_Container_Teal": "cargo", "M_Container_Sand": "cargo"}
SIZE = {"hauler": 4096, "container": 2048, "container_cold": 2048}
SOURCE = {"container": "container_teal_01", "container_cold": "container_sand_01"}


def build(name):
    """One mesh of everything. Also returns the number of the part of every face, and the parts with their joints."""
    design = hauler_design.read()
    chosen = [design[SOURCE[name]]] if name in SOURCE else [p for p in design.values() if p.shapes and not p.name.startswith("container_")]
    moving = {p.name: p.matrix[:3, 3] for p in chosen if p.name.startswith("leg_") and not p.name.endswith("_upper") or "_brace_" in p.name}
    parts = ["hull", *moving]
    turn = np.array([[1, 0, 0], [0, 0, -1], [0, 1, 0]], dtype=float)  # from Y up to Z up
    places, normals, triangles, slots, owner, used, start = [], [], [], [], [], [], 0
    for part in chosen:
        for p, n, i, material in part.shapes:
            m = np.eye(4) if name in SOURCE else part.matrix
            places.append((p @ m[:3, :3].T + m[:3, 3]) @ turn.T)
            normals.append(n @ m[:3, :3].T @ turn.T)
            triangles.append(i + start)
            start += len(p)
            if NAMES[material] not in used:
                used.append(NAMES[material])
            slots += [used.index(NAMES[material])] * len(i)
            owner += [parts.index(part.name) if part.name in moving else 0] * len(i)
    places, normals, triangles = np.concatenate(places), np.concatenate(normals), np.concatenate(triangles)
    slots, owner = np.array(slots, dtype=np.int32), np.array(owner)
    if name in SOURCE:  # the pegs and sockets are only for the printed toy
        places[:, 2] -= places[:, 2].min()
        z = places[triangles][:, :, 2]
        keep = ~(z.min(1) >= 5.5 - 1e-3) | (np.abs(z - 5.5).max(1) < 1e-3)
        xy = places[triangles].mean(1)
        keep &= ~((z.max(1) < .9) & (z.min(1) > 1e-3) & (np.abs(xy[:, 0]) < 1) & (np.abs(np.abs(xy[:, 1]) - 4 * 5.5 / 15) < .95))
        triangles, slots, owner = triangles[keep], slots[keep], owner[keep]
        points, triangles = np.unique(triangles, return_inverse=True)  # only the points that are still used
        places, normals, triangles = places[points], normals[points], triangles.reshape(-1, 3)
    obj = new_object(name, places, triangles, slots, [bpy.data.materials.new(n) for n in used])
    obj.data.normals_split_custom_set_from_vertices(normals.tolist())
    if name in SOURCE:  # close the round openings of pegs and sockets with two lids
        for z, up in ((5.5 - .004, 1), (.004, -1)):
            bpy.ops.mesh.primitive_plane_add(size=5.0, location=(0, 0, z), rotation=(0 if up > 0 else math.pi, 0, 0))
            lid = bpy.context.object
            lid.data.materials.append(obj.data.materials[0])
            lid.select_set(True)
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
            bpy.ops.object.join()
    return obj, owner, [(p, turn @ moving[p] if p in moving else np.zeros(3)) for p in parts]


def new_object(name, places, triangles, slots, materials):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(places.tolist(), [], triangles.tolist())
    mesh.polygons.foreach_set("material_index", slots)
    mesh.polygons.foreach_set("use_smooth", np.ones(len(triangles), dtype=bool))
    for m in materials:
        mesh.materials.append(m)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def separate(whole, owner, parts):
    """Cuts the whole into its parts and moves the joint of every part to 0. They keep their places in the common pictures."""
    mesh = whole.data
    count = len(mesh.polygons)
    corner, uv, normal, places, slots = np.empty(count * 3, int), np.empty(count * 6), np.empty(count * 9), np.empty(len(mesh.vertices) * 3), np.empty(count, int)
    mesh.loops.foreach_get("vertex_index", corner)
    mesh.uv_layers.active.data.foreach_get("uv", uv)
    mesh.corner_normals.foreach_get("vector", normal)
    mesh.vertices.foreach_get("co", places)
    mesh.polygons.foreach_get("material_index", slots)
    corner, uv, normal, places = corner.reshape(-1, 3), uv.reshape(-1, 6), normal.reshape(-1, 9), places.reshape(-1, 3)
    materials, made = list(mesh.materials), []
    for number, (name, joint) in enumerate(parts):
        mine = owner == number
        points, triangles = np.unique(corner[mine], return_inverse=True)
        kinds, slot = np.unique(slots[mine], return_inverse=True)
        obj = new_object(name, places[points] - joint, triangles.reshape(-1, 3), slot.astype(np.int32), [materials[k] for k in kinds])
        obj.data.uv_layers.new(name="UVMap").data.foreach_set("uv", uv[mine].ravel())
        obj.data.normals_split_custom_set(normal[mine].reshape(-1, 3).tolist())
        made.append(obj)
    bpy.data.objects.remove(whole)
    return made


def bake(obj, size):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"  # the graphics card would first compile its programs for minutes
    scene.render.threads_mode, scene.render.threads = "FIXED", 14
    scene.cycles.samples = 10
    for o in bpy.context.selected_objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=8.0 / size, margin_method="FRACTION")
    bpy.ops.object.mode_set(mode="OBJECT")

    material = bpy.data.materials.new("bake")
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    out, principled = nodes["Material Output"], nodes["Principled BSDF"]
    round_edge = nodes.new("ShaderNodeBevel")
    round_edge.samples, round_edge.inputs["Radius"].default_value = 8, .07
    links.new(round_edge.outputs[0], principled.inputs["Normal"])
    wide = nodes.new("ShaderNodeBevel")
    wide.samples, wide.inputs["Radius"].default_value = 8, .2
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
        bpy.ops.object.bake(type=kind, margin=4, margin_type="EXTEND")
        image.filepath_raw = os.path.join(ROOT, "Models", image.name + ".png")
        image.file_format = "PNG"
        image.save()
        print("PICTURE", image.name, os.path.getsize(image.filepath_raw) // 1024, "KB")
    for i, m in enumerate(real):
        obj.data.materials[i] = m


name = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
model, owner, parts = build(name)
bake(model, SIZE[name])
objects = [model] if name in SOURCE else separate(model, owner, parts)
for o in bpy.context.scene.objects:
    o.select_set(o in objects)
path = os.path.join(ROOT, "Models", name + ".glb")
bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True)
for o in objects:
    box = np.array([Vector(c) for c in o.bound_box])
    print("MODEL", o.name, "faces", len(o.data.polygons), "from", box.min(0).round(2).tolist(), "to", box.max(0).round(2).tolist())
