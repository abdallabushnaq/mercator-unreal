"""Makes Models/asteroid.glb, Models/rock_1.glb to rock_7.glb and the pictures of their surface from the downloads of Tools/get_rocks.py. Needs numpy, scipy and Pillow.

The asteroid is Bennu as a probe of NASA has measured it. Its 18 million triangles become 1.3 million: every corner of an even ball gets the mean distance of
the measured points around it. The asteroid is 1000 m large and the rocks 1 m, in the mean, Z is up; the game makes them as big as it needs them.
"""
import json
import struct
import sys

import numpy as np
from PIL import Image
from scipy.spatial import cKDTree

KINDS = {5120: "i1", 5121: "u1", 5122: "i2", 5123: "u2", 5125: "u4", 5126: "f4"}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def accessor(doc, data, index):
    a = doc["accessors"][index]
    v = doc["bufferViews"][a["bufferView"]]
    kind, n = np.dtype("<" + KINDS[a["componentType"]]), WIDTH[a["type"]]
    start, step = v.get("byteOffset", 0) + a.get("byteOffset", 0), v.get("byteStride", 0) or kind.itemsize * n
    raw = np.ndarray((a["count"], n), kind, data, start, (step, kind.itemsize))
    return np.array(raw)


def parts(doc, data):
    for mesh in doc["meshes"]:
        for p in mesh["primitives"]:
            if "KHR_draco_mesh_compression" in p.get("extensions", {}):
                raise RuntimeError("the file is packed with Draco")
            yield accessor(doc, data, p["attributes"]["POSITION"]).astype(np.float64), accessor(doc, data, p["indices"]).reshape(-1, 3) if "indices" in p else None


def read_glb(path):
    whole = np.memmap(path, "u1", "r")
    size = struct.unpack("<I", whole[12:16].tobytes())[0]
    return json.loads(whole[20:20 + size].tobytes()), whole[28 + size:]


def write(path, points, faces):
    """A file with one mesh. glTF has Y up."""
    a, b, c = (points[faces[:, k]] for k in range(3))
    flat, normals = np.cross(b - a, c - a), np.zeros_like(points)
    for k in range(3):
        for axis in range(3):
            normals[:, axis] += np.bincount(faces[:, k], flat[:, axis], len(points))
    normals /= np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-12)
    turn = lambda p: np.stack([p[:, 0], p[:, 2], -p[:, 1]], 1).astype("<f4")
    blobs = [turn(points).tobytes(), turn(normals).tobytes(), faces.astype("<u4").tobytes()]
    views, at = [], 0
    for blob, target in zip(blobs, (34962, 34962, 34963)):
        views.append({"buffer": 0, "byteOffset": at, "byteLength": len(blob), "target": target})
        at += len(blob)
    p = turn(points)
    doc = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}], "buffers": [{"byteLength": at}], "bufferViews": views,
           "materials": [{"name": "rock"}],
           "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1}, "indices": 2, "material": 0}]}],
           "accessors": [{"bufferView": 0, "componentType": 5126, "count": len(p), "type": "VEC3", "min": p.min(0).tolist(), "max": p.max(0).tolist()},
                         {"bufferView": 1, "componentType": 5126, "count": len(p), "type": "VEC3"},
                         {"bufferView": 2, "componentType": 5125, "count": faces.size, "type": "SCALAR"}]}
    text = json.dumps(doc).encode()
    text += b" " * (-len(text) % 4)
    with open(path, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + at) + struct.pack("<I4s", len(text), b"JSON") + text + struct.pack("<I4s", at, b"BIN\0"))
        for blob in blobs:
            f.write(blob)
    print("MODEL %s triangles %d size %s" % (path, len(faces), np.round(np.ptp(points, 0), 3)))


def ball(times):
    """An even ball of triangles."""
    g = (1 + 5 ** .5) / 2
    p = np.array([(-1, g, 0), (1, g, 0), (-1, -g, 0), (1, -g, 0), (0, -1, g), (0, 1, g), (0, -1, -g), (0, 1, -g), (g, 0, -1), (g, 0, 1), (-g, 0, -1), (-g, 0, 1)], float)
    f = np.array([(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8),
                  (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)])
    p /= np.linalg.norm(p, axis=1, keepdims=True)
    for _ in range(times):
        edges = np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), 1)
        keys, back = np.unique(edges[:, 0].astype(np.int64) * len(p) + edges[:, 1], return_inverse=True)
        middle = p[keys // len(p)] + p[keys % len(p)]
        ab, bc, ca = (back.reshape(3, -1) + len(p))
        p = np.concatenate([p, middle / np.linalg.norm(middle, axis=1, keepdims=True)])
        f = np.concatenate([np.stack(t, 1) for t in ((f[:, 0], ab, ca), (f[:, 1], bc, ab), (f[:, 2], ca, bc), (ab, bc, ca))])
    return p, f


def asteroid(times):
    doc, data = read_glb("Raw/bennu/bennu.glb")
    points = np.concatenate([p for p, _ in parts(doc, data)])
    print("Bennu has %d points, from %s to %s" % (len(points), points.min(0), points.max(0)))
    points -= (points.min(0) + points.max(0)) / 2
    size = np.ptp(points, 0)
    axis = int(np.argmin(size))  # it turns around its shortest side, that is up
    points = np.roll(points, 2 - axis, 1)
    far = np.linalg.norm(points, axis=1)
    where, faces = ball(times)
    distance, near = cKDTree(points / far[:, None], leafsize=32, balanced_tree=False).query(where, 8, workers=-1)
    print("largest hole in the measurement: %.4f" % distance[:, 0].max())
    radius = far[near].mean(1)
    write("Models/asteroid.glb", where * (radius / radius.mean() * 500)[:, None], faces)  # 1000 m: Nanite rounds places in a small model too much


def rocks():
    for i in range(1, 8):
        name = "Raw/moon_rock_%02d/moon_rock_%02d.gltf" % (i, i)
        doc = json.load(open(name))
        data = np.fromfile(name.rsplit("/", 1)[0] + "/" + doc["buffers"][0]["uri"], "u1")
        points, faces, at = [], [], 0
        for p, f in parts(doc, data):
            points.append(np.stack([p[:, 0], -p[:, 2], p[:, 1]], 1))
            faces.append(f.astype(np.int64) + at)
            at += len(p)
        points, faces = np.concatenate(points), np.concatenate(faces)
        # corners at the borders of a picture are double, together they give a smooth surface
        points, back = np.unique(np.round(points, 6), axis=0, return_inverse=True)
        faces = back.reshape(-1)[faces]
        faces = faces[(faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 2] != faces[:, 0])]
        points -= (points.min(0) + points.max(0)) / 2
        write("Models/rock_%d.glb" % i, points / np.ptp(points, 0).mean(), faces)


def surface():
    for kind, name in (("Diffuse", "rock_colour"), ("nor_dx", "rock_normal"), ("Rough", "rock_rough")):
        picture = Image.open("Raw/rock/%s.jpg" % kind).convert("L" if kind == "Rough" else "RGB").resize((2048, 2048), Image.LANCZOS)
        picture.save("Models/%s.png" % name)
        print("PICTURE", name, np.round(np.asarray(picture, float).mean((0, 1)) / 255, 3))


what = sys.argv[1:] or ["rocks", "surface", "asteroid"]
if "rocks" in what:
    rocks()
if "surface" in what:
    surface()
if "asteroid" in what:
    asteroid(8)
