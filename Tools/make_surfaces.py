"""Calculates the pictures for the surfaces and writes them to Models/. All of them can be repeated without a visible edge.

blender --background --factory-startup --python-exit-code 1 --python Tools/make_surfaces.py
grunge: red clouds, green scratches, blue fine dirt.   panels: normal map of hull plates.   panels_mask: red joints, green
a different value for every plate, blue rivets.
"""
import os

import bpy
import numpy as np

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Models")
N = 2048
rng = np.random.default_rng(3)


def clouds(power, low=1, stretch=(1, 1)):
    f = np.fft.fftfreq(N) * N
    r = np.hypot(f[None, :] * stretch[0], f[:, None] * stretch[1])
    with np.errstate(divide="ignore"):
        a = np.where(r >= low, r ** -power, 0)
    v = np.fft.ifft2(np.fft.fft2(rng.normal(size=(N, N))) * a).real
    v = (v - v.mean()) / v.std()
    return np.clip(v * .22 + .5, 0, 1)


def save(name, *channels):
    h, w = channels[0].shape
    pixels = np.ones((h, w, 4), dtype=np.float32)
    pixels[..., :3] = np.clip(np.stack(channels, -1), 0, 1)[::-1]
    image = bpy.data.images.new(name, w, h)
    image.colorspace_settings.name = "Non-Color"  # the numbers are written as they are
    image.pixels.foreach_set(pixels.ravel())
    image.filepath_raw, image.file_format = os.path.join(OUT, name + ".png"), "PNG"
    image.save()
    print("PICTURE", name)


def grunge():
    scratches = np.zeros((N, N))
    for _ in range(1500):
        x, y, angle = rng.random() * N, rng.random() * N, rng.normal(0, .5) + (np.pi / 2 if rng.random() < .3 else 0)
        length = int(rng.pareto(1.6) * 40 + 20)
        t = np.arange(min(length, 900))
        bend = rng.normal(0, .0006)
        px = (x + np.cos(angle + bend * t) * t).astype(int) % N
        py = (y + np.sin(angle + bend * t) * t).astype(int) % N
        scratches[py, px] = np.maximum(scratches[py, px], rng.uniform(.3, 1) * np.sin(np.pi * (t + 1) / (len(t) + 1)))
    save("grunge", clouds(1.5, 2), scratches, clouds(.75, 12))


def panels():
    height, value, rivets = np.ones((N, N)), np.zeros((N, N)), np.zeros((N, N))
    joints = np.zeros((N, N))
    unit = N // 16

    def split(x, y, w, h):
        if (w > 5 or h > 5 or (w > 1 and h > 1 and rng.random() < .55)) and max(w, h) > 1:
            if w >= h:
                c = rng.integers(1, w)
                split(x, y, c, h), split(x + c, y, w - c, h)
            else:
                c = rng.integers(1, h)
                split(x, y, w, c), split(x, y + c, w, h - c)
            return
        x0, y0, x1, y1 = x * unit, y * unit, (x + w) * unit, (y + h) * unit
        value[y0:y1, x0:x1] = rng.random()
        height[y0:y1, x0:x1] = 1 + rng.choice([0, 0, .25, .5])
        g = 3
        for a, b in ((slice(y0, y0 + g), slice(x0, x1)), (slice(y1 - g, y1), slice(x0, x1)), (slice(y0, y1), slice(x0, x0 + g)), (slice(y0, y1), slice(x1 - g, x1))):
            height[a, b], joints[a, b] = 0, 1
        if rng.random() < .6:
            for px in range(x0 + 14, x1 - 8, 32):
                for py in (y0 + 14, y1 - 15):
                    rivets[py - 2:py + 3, px - 2:px + 3] = 1
            for py in range(y0 + 14, y1 - 8, 32):
                for px in (x0 + 14, x1 - 15):
                    rivets[py - 2:py + 3, px - 2:px + 3] = 1
        if w > 1 and h > 1 and rng.random() < .45:  # a hatch or a grille
            cx, cy, r = (x0 + x1) // 2, (y0 + y1) // 2, unit // 2
            if rng.random() < .5:
                for k in range(-r, r, 14):
                    height[cy + k:cy + k + 7, cx - r:cx + r] = .2
                    joints[cy + k:cy + k + 7, cx - r:cx + r] = .7
            else:
                height[cy - r:cy + r, cx - r:cx + r] += .4
                for a, b in ((slice(cy - r, cy - r + 3), slice(cx - r, cx + r)), (slice(cy + r - 3, cy + r), slice(cx - r, cx + r)),
                             (slice(cy - r, cy + r), slice(cx - r, cx - r + 3)), (slice(cy - r, cy + r), slice(cx + r - 3, cx + r))):
                    joints[a, b] = 1

    split(0, 0, 16, 16)
    height = height + rivets * .5
    f = np.fft.fftfreq(N)
    blur = np.exp(-2 * (np.pi * 1.1) ** 2 * (f[None, :] ** 2 + f[:, None] ** 2))
    soft = np.fft.ifft2(np.fft.fft2(height) * blur).real + clouds(1.8, 3) * .25
    dx, dy = np.roll(soft, 1, 1) - np.roll(soft, -1, 1), np.roll(soft, 1, 0) - np.roll(soft, -1, 0)
    n = np.stack([dx * 1.6, dy * 1.6, np.ones_like(dx)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    save("panels", *(n[..., k] * .5 + .5 for k in range(3)))
    wide = np.fft.ifft2(np.fft.fft2(joints) * np.exp(-2 * (np.pi * 5) ** 2 * (f[None, :] ** 2 + f[:, None] ** 2))).real
    save("panels_mask", np.clip(joints * .8 + wide * 1.2, 0, 1), value, rivets)


grunge()
panels()
