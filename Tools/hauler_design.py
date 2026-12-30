"""Reads the design of the hauler: Design/Cargo_Hauler.glb and Design/Cargo_Hauler_joints.json.

python Tools/hauler_design.py      writes Data/hauler.json: where the thrusters and the joints of the legs are, in Unreal's
coordinates (cm, X to the nose, Y to the right, Z up, 0 is the ground when the ship stands). Tools/make_hauler.py uses the shapes.
"""
import json
import os
import struct

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LEG_PARTS = ("piston", "foot", "brace_front_upper", "brace_front_lower", "brace_back_upper", "brace_back_lower")
TYPES = {5121: "<u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


class Part:
    """A piece of the design. matrix: from the piece to the ship, in the axes of the file (metres, X to the nose, Y up, Z to the right)."""

    def __init__(self, name, parent, matrix, shapes):
        self.name, self.parent, self.matrix, self.shapes = name, parent, matrix, shapes  # shapes: (points, normals, triangles, material)


def read():
    with open(os.path.join(ROOT, "Design", "Cargo_Hauler.glb"), "rb") as f:
        data = f.read()
    size = struct.unpack("<I", data[12:16])[0]
    g, binary = json.loads(data[20:20 + size]), data[28 + size:]

    def values(index):
        a = g["accessors"][index]
        view, width = g["bufferViews"][a["bufferView"]], WIDTH[a["type"]]
        if view.get("byteStride", 0) not in (0, width * np.dtype(TYPES[a["componentType"]]).itemsize):
            raise ValueError("mixed data is not supported")
        start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(binary, TYPES[a["componentType"]], a["count"] * width, start).reshape(-1, width)

    meshes = [[(values(p["attributes"]["POSITION"]).astype(float), values(p["attributes"]["NORMAL"]).astype(float), values(p["indices"]).reshape(-1, 3).astype(int),
                g["materials"][p["material"]]["name"]) for p in m["primitives"]] for m in g["meshes"]]
    parts = {}

    def visit(index, parent, matrix):
        n = g["nodes"][index]
        m = np.eye(4)
        x, y, z, w = n.get("rotation", (0, 0, 0, 1))
        m[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
        m[:3, 3] = n.get("translation", (0, 0, 0))
        m = matrix @ m
        parts[n["name"]] = Part(n["name"], parent, m, meshes[n["mesh"]] if "mesh" in n else [])
        for c in n.get("children", ()):
            visit(c, n["name"], m)

    for r in g["scenes"][g.get("scene", 0)]["nodes"]:
        visit(r, None, np.eye(4))
    return parts


def unreal(v):
    """From the axes of the file to Unreal, still in metres."""
    return np.array([v[0], v[2], v[1]])


def main():
    parts = read()
    with open(os.path.join(ROOT, "Design", "Cargo_Hauler_joints.json"), encoding="utf-8") as f:
        joints = {j["child"]: j for j in json.load(f)["joints"]}
    thrusters, legs = [], []
    for p in parts.values():
        if p.name.startswith("thruster_"):
            points = np.concatenate([s[0] for s in p.shapes])
            lip = points[points[:, 0] > points[:, 0].max() - .002]
            thrusters.append({"name": p.name, "at": (unreal(p.matrix @ [lip[:, 0].max(), 0, 0, 1]) * 100).round(1).tolist(),
                              "jet": (unreal(p.matrix[:3, 0]).round(3) + 0.0).tolist(), "radius": round(float(np.hypot(lip[:, 1], lip[:, 2]).min()) * 100, 1)})
    for leg in ("front_left", "front_right", "rear_left", "rear_right"):
        entry = {"name": leg}
        for kind in LEG_PARTS:
            p = parts["leg_%s_%s" % (leg, kind)]
            at = unreal(p.matrix[:3, 3]) * 100
            told = np.array(joints[p.name]["origin_in_ship_cm"])
            if np.abs(at - told).max() > .1:
                raise SystemExit("%s: the model says %s, the list of joints says %s" % (p.name, at, told))
            entry[kind] = at.round(2).tolist()
        legs.append(entry)
    if len(thrusters) != 20:
        raise SystemExit("expected 20 thrusters, found %d" % len(thrusters))
    with open(os.path.join(ROOT, "Data", "hauler.json"), "w") as f:
        f.write('{\n"thrusters": [\n' + ",\n".join(json.dumps(t) for t in thrusters) + '\n],\n"legs": [\n' + ",\n".join(json.dumps(x) for x in legs) + "\n]\n}\n")
    for t in thrusters[:5]:
        print(t)
    print("THRUSTERS", len(thrusters), "LEGS", len(legs), "- model and list of joints agree")


if __name__ == "__main__":
    main()
