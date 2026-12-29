"""Calculates the pictures of the starry sky and of the planet and writes them to Models/.

blender --background --factory-startup --python-exit-code 1 --python Tools/make_sky.py -- [sky|planet]
"""
import os
import sys

import bpy
import numpy as np

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Models")


def directions(width, height):
    lon = (np.arange(width, dtype=np.float32) + .5) / width * 2 * np.pi
    lat = (np.arange(height, dtype=np.float32) + .5) / height * np.pi - np.pi / 2  # row 0 is the south pole, as in Blender
    lon, lat = np.meshgrid(lon, lat)
    return np.stack([np.cos(lat) * np.cos(lon), np.cos(lat) * np.sin(lon), np.sin(lat)], -1)


def noise(points, seed):
    """Smooth random numbers from 0 to 1 in space, so that a picture has no seam."""
    grid = np.random.default_rng(seed).random((64, 64, 64), dtype=np.float32)
    base = np.floor(points).astype(np.int32)
    f = points - base
    f = f * f * (3 - 2 * f)
    total = 0
    for corner in range(8):
        bits = [(corner >> k) & 1 for k in range(3)]
        weight = 1
        for k in range(3):
            weight = weight * (f[..., k] if bits[k] else 1 - f[..., k])
        i = [(base[..., k] + bits[k]) & 63 for k in range(3)]
        total = total + weight * grid[i[0], i[1], i[2]]
    return total


def clouds(points, seed, octaves):
    total, size = 0, .5
    for o in range(octaves):
        total = total + noise(points * 2 ** o + 17 * o, seed + o) * size
        size /= 2
    return total / (1 - .5 ** octaves)


def save(name, rgb):
    height, width, _ = rgb.shape
    image = bpy.data.images.new(name, width, height)
    image.colorspace_settings.name = "sRGB"
    pixels = np.ones((height, width, 4), dtype=np.float32)
    pixels[..., :3] = np.clip(rgb, 0, 1)
    image.pixels.foreach_set(pixels.ravel())
    image.filepath_raw = os.path.join(OUT, name + ".png")
    image.file_format = "PNG"
    image.save()
    print("PICTURE", name, width, height, os.path.getsize(image.filepath_raw) // 1024, "KB")


def sky():
    width, height = 8192, 4096
    small = directions(width // 4, height // 4)
    band = np.exp(-(small @ np.array([.35, .3, .887], dtype=np.float32)) ** 2 / .06)  # the milky way
    dust = clouds(small * 3, 1, 6)
    gas = np.clip(clouds(small * 2, 20, 6) - .47, 0, 1) * 3
    glow = band * np.clip(dust * 1.7 - .45, 0, 1)
    rgb = glow[..., None] * np.array([.30, .27, .33]) + (gas * (.25 + band))[..., None] * np.array([.05, .13, .20])
    rgb = np.repeat(np.repeat(rgb, 4, 0), 4, 1).astype(np.float32)
    rng = np.random.default_rng(5)
    count = 60000
    d = rng.normal(size=(count, 3))
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    keep = rng.random(count) < .3 + .7 * np.exp(-(d @ np.array([.35, .3, .887])) ** 2 / .06)
    d = d[keep]
    x = ((np.arctan2(d[:, 1], d[:, 0]) / (2 * np.pi)) % 1 * width).astype(int)
    y = np.clip(((np.arcsin(d[:, 2]) / np.pi + .5) * height).astype(int), 2, height - 3)
    light = np.minimum(.12 + rng.pareto(2.2, len(d)) * .13, 1.6)
    warm = rng.random(len(d))[:, None]
    colour = warm * np.array([1, .82, .62]) + (1 - warm) * np.array([.7, .83, 1])
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            fall = np.exp(-(dx * dx + dy * dy) / np.where(light > .8, 1.6, .45))
            np.add.at(rgb, (y + dy, (x + dx) % width), (light * fall)[:, None] * colour)
    save("sky", rgb)


def planet():
    p = directions(4096, 2048)
    lat = p[..., 2]
    warp = clouds(p * np.array([3, 3, 9], dtype=np.float32), 40, 5) - .5
    fine = clouds(p * np.array([7, 7, 26], dtype=np.float32) + warp[..., None] * 5, 60, 6) - .5
    t = lat + warp * .10 + fine * .055
    stops = np.linspace(-1, 1, 15)
    ramp = np.array([[.20, .27, .36], [.27, .36, .44], [.45, .50, .52], [.33, .42, .50], [.66, .62, .55], [.50, .40, .34],
                     [.78, .71, .60], [.84, .78, .68], [.58, .43, .34], [.74, .66, .56], [.42, .46, .50], [.62, .60, .56],
                     [.36, .44, .51], [.28, .36, .44], [.20, .27, .36]])
    rgb = np.stack([np.interp(t, stops, ramp[:, k]) for k in range(3)], -1)
    rgb = rgb * (1 + fine[..., None] * .9)
    save("planet", rgb.astype(np.float32))


for wanted in sys.argv[sys.argv.index("--") + 1:] or ["sky", "planet"]:
    globals()[wanted]()
