"""The shape of the glow around very bright places: Models/star.exr, six thin short rays and a soft halo. See AMercatorDust, mercator.Star.

python Tools/make_star.py. The engine takes the brightest pixel as the middle: that is the light that stays where it is, all others are where the rest goes.
"""
import os
import struct
import zlib

import numpy as np

SIZE, RAYS, TURN = 512, 6, 15  # pixels, how many, degrees from the vertical: not along the edges of the picture
HALO = .6  # how much of the scattered light is in the halo, the rest is in the rays
y, x = np.mgrid[0:SIZE, 0:SIZE] - SIZE // 2
r, angle = np.hypot(x, y), np.arctan2(x, y)
end = np.clip(1 - r / (SIZE / 2 - 4), 0, 1) ** 2  # nothing is left at the edge, or one sees a square
halo = end / (r + 3) ** 2.2
step = 2 * np.pi / RAYS
beside = r * np.abs(np.sin((angle - np.radians(TURN) + step / 2) % step - step / 2))  # pixels from the middle of the next ray
rays = np.exp(-(beside / 1.1) ** 2) * end ** 1.5 / (r + 4) ** 1.1
halo[r == 0] = rays[r == 0] = 0
star = HALO * halo / halo.sum() + (1 - HALO) * rays / rays.sum()
star[r == 0] = 1  # half of the light stays, half is scattered
star = (star * 60000).astype("<f2")


def text(name, kind, data):
    return name.encode() + b"\0" + kind.encode() + b"\0" + struct.pack("<i", len(data)) + data


box = struct.pack("<4i", 0, 0, SIZE - 1, SIZE - 1)
channels = b"".join(c + b"\0" + struct.pack("<iB3xii", 1, 0, 1, 1) for c in (b"B", b"G", b"R")) + b"\0"
head = b"\x76\x2f\x31\x01\x02\0\0\0" + text("channels", "chlist", channels) + text("compression", "compression", b"\x02") + text("dataWindow", "box2i", box) \
    + text("displayWindow", "box2i", box) + text("lineOrder", "lineOrder", b"\0") + text("pixelAspectRatio", "float", struct.pack("<f", 1)) \
    + text("screenWindowCenter", "v2f", struct.pack("<2f", 0, 0)) + text("screenWindowWidth", "float", struct.pack("<f", 1)) + b"\0"
lines = []
for k, row in enumerate(star):
    raw = np.frombuffer(row.tobytes() * 3, np.uint8)
    raw = np.concatenate([raw[::2], raw[1::2]]).astype(np.int32)
    raw[1:] = (raw[1:] - raw[:-1] + 128) % 256
    plain, packed = row.tobytes() * 3, zlib.compress(raw.astype(np.uint8).tobytes(), 9)
    packed = packed if len(packed) < len(plain) else plain
    lines.append(struct.pack("<2i", k, len(packed)) + packed)
at, places = len(head) + 8 * SIZE, []
for line in lines:
    places.append(at)
    at += len(line)
path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Models", "star.exr")
with open(path, "wb") as f:
    f.write(head + struct.pack("<%dQ" % SIZE, *places) + b"".join(lines))
print("STAR", SIZE, "pixels", os.path.getsize(path) // 1024, "KB")
