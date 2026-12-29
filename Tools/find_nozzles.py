"""Finds the small thrusters of the hauler in Design/hauler.json and writes Data/hauler-thrusters.json (metres, X forward, Z up).

python Tools/find_nozzles.py      A thruster is a round steel opening; "jet" is the direction in which its flame points.
"""
import base64
import json
import os

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCALE = 5.5 / 15
TURN = np.array([[0, -1, 0], [1, 0, 0], [0, 0, 1]], dtype=float)
AXES = [v * s for v in np.eye(3) for s in (1, -1)]
design = json.load(open(os.path.join(ROOT, "Design", "hauler.json"), encoding="utf-8"))
found, flat = [], []
for body in design["bodies"]:
    if body["id"].split("#")[1] not in ("cab", "engine", "cab_frame", "engine_frame"):
        continue
    shape = design["shapes"][body["shape"]]
    m = np.array(body["matrix"], dtype=float).reshape(4, 4).T
    read = lambda key, kind, width: np.frombuffer(base64.b64decode(shape[key]), dtype=kind).reshape(-1, width)
    p = (read("positions", "<f4", 3) @ m[:3, :3].T + m[:3, 3]) @ TURN.T * SCALE
    n = read("normals", "<f4", 3) @ m[:3, :3].T @ TURN.T
    tri = read("indices", "<u4", 3)
    for face in shape["faces"]:
        if (face.get("color") or body["color"]) != "#8b9094":
            continue
        ids = np.unique(tri[face["first"]:face["first"] + face["count"]])
        q, k = p[ids], n[ids]
        for axis in AXES:  # the lip of a bell is a flat ring
            if (k @ axis).min() > .99:
                flat.append((q, axis))
halves = {}
for q, axis in flat:  # some openings are split into two halves that belong to two parts
    middle = (q.max(0) + q.min(0)) / 2
    halves.setdefault((round(middle[0]) if axis[0] else int(middle[0] > 0), *middle[1:].round(1), *axis), []).append(q)
for (_, _, _, *axis), parts in halves.items():
    q = np.concatenate(parts)
    size = np.ptp(q, axis=0)[np.abs(axis) < .5]
    middle = (q.max(0) + q.min(0)) / 2
    inner = np.linalg.norm(q - middle, axis=1).min()
    if abs(size[0] - size[1]) < .1 and size[0] > 3 and inner > 1.2:
        found.append((middle.round(2).tolist(), [int(x) for x in axis], round(float(inner), 2)))
for f in sorted(found, key=str):
    print(*f)
small = [f for f in found if f[2] < 1.4]  # the rings of 1.46 m are the joints of the legs
print("THRUSTERS", len(small), "ENGINES", sum(f[2] > 2 for f in found))
if len(small) != 20:
    raise SystemExit("expected 4 groups of 5")
with open(os.path.join(ROOT, "Data", "hauler-thrusters.json"), "w") as out:
    out.write("[\n" + ",\n".join(json.dumps({"at": f[0], "jet": f[1], "radius": f[2]}) for f in small) + "\n]\n")
