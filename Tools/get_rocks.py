"""Downloads the free originals of the asteroid and the rocks to Raw/, which is not in the repository. Tools/make_rocks.py makes our models from them.

Bennu: NASA's Scientific Visualization Studio, https://svs.gsfc.nasa.gov/5069. Rocks and the surface: Poly Haven, CC0."""
import json
import os
import urllib.request

BENNU = "https://assets.science.nasa.gov/content/dam/science/cds/svs/a000000/a005000/a005069/bennu_OLA_v21_PTM_very-high.glb"


def get(url, path=None):
    request = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0 (rock download)"})
    with urllib.request.urlopen(request, timeout=60) as answer:
        if not path:
            return answer.read()
        if os.path.exists(path) and os.path.getsize(path) == int(answer.headers["Content-Length"]):
            return
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            while part := answer.read(1 << 20):
                f.write(part)
    print("%s %.1f MB" % (path, os.path.getsize(path) / 1e6), flush=True)


def files(name):
    return json.loads(get("https://api.polyhaven.com/files/" + name))


for i in range(1, 8):
    name = "moon_rock_%02d" % i
    f = files(name)["gltf"]["2k"]["gltf"]
    get(f["url"], "Raw/%s/%s.gltf" % (name, name))
    for path, part in f["include"].items():
        if ".." in path or os.path.isabs(path):
            raise RuntimeError("strange path " + path)
        get(part["url"], "Raw/%s/%s" % (name, path))
f = files("rock_boulder_dry")
for kind in ("Diffuse", "nor_dx", "Rough"):
    get(f[kind]["4k"]["jpg"]["url"], "Raw/rock/%s.jpg" % kind)
get(BENNU, "Raw/bennu/bennu.glb")
