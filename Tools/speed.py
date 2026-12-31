"""Where the time of a frame goes, for Tools/build.sh speed. Reads the newest file in Saved/Profiling/CSV, the last seconds of it: speed.py NAME."""
import csv
import glob
import os
import sys

path = max(glob.glob("Saved/Profiling/CSV/*.csv"), key=os.path.getmtime)
with open(path, encoding="utf-8", errors="ignore") as f:
    rows = list(csv.reader(f))
head, body = rows[0], []
for row in rows[1:]:
    try:
        body.append([float(c or 0) for c in row[2:]])
    except ValueError:  # the head again, and what the engine writes about itself
        pass
size = len(head) - 2
body = [b for b in body if len(b) >= size - 1][-330:-30]
# the frame in which a picture jumps to a stage of a voyage calculates minutes of traffic, the game never does that
times = [head[2:].index(n) for n in ("FrameTime", "GameThreadTime")]
body = [b for b in body if max(b[i] for i in times) < 500]
if not body:
    sys.exit("no frames in " + path)
mean = {name: sum(b[i] for b in body if i < len(b)) / len(body) for i, name in enumerate(head[2:])}


def get(name):
    return mean.get(name, 0)


def best(start, count):
    found = sorted(((v, k[len(start):]) for k, v in mean.items() if k.startswith(start) and v > 0.05), reverse=True)[:count]
    return ", ".join("%s %.1f" % (k, v) for v, k in found)


print("SPEED %s: %.0f frames per second. Milliseconds: game %.1f, drawing %.1f, graphics card %.1f"
      % (sys.argv[1], 1000 / get("FrameTime"), get("GameThreadTime"), get("RenderThreadTime"), get("GPUTime")))
print("  our code:      " + best("Mercator/", 12))
print("  game:          " + best("Exclusive/GameThread/", 6))
print("  drawing:       " + best("Exclusive/RenderThread/", 10))
print("  graphics card: " + best("GPU/", 14))
