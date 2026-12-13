"""Bake game-ready insect color, roughness, tangent normals and height maps."""
import runpy
from pathlib import Path

import numpy as np

here = Path(__file__).resolve().parent
helpers = runpy.run_path(str(here / "export_scorpion_runtime.py"))
out, png, size = (helpers[key] for key in ("OUT", "png", "SIZE"))
import bpy


def read(name):
    image = bpy.data.images.load(str(out / name), check_existing=False)
    image.colorspace_settings.name = "Non-Color"
    values = np.empty(size * size * 4, dtype=np.float32)
    image.pixels.foreach_get(values)
    bpy.data.images.remove(image)
    return values.reshape(size, size, 4)


def noise(x, y, seed):
    grid = np.random.default_rng(seed).random((y, x))
    u = np.arange(size) * (x / size)
    v = np.arange(size) * (y / size)
    i, j = u.astype(int), v.astype(int)
    a, b = u-i, v-j
    a, b = a*a*(3-2*a), b*b*(3-2*b)
    lo = grid[j[:, None], i]*(1-a) + grid[j[:, None], (i+1) % x]*a
    hi = grid[(j+1)[:, None] % y, i]*(1-a) + grid[(j+1)[:, None] % y, (i+1) % x]*a
    return lo*(1-b[:, None]) + hi*b[:, None]


def smooth(a, b, values):
    t = np.clip((values-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def normal_height(height, magnitude, original=None):
    dx = (np.roll(height, -1, 1)-np.roll(height, 1, 1))*magnitude
    dy = (np.roll(height, -1, 0)-np.roll(height, 1, 0))*magnitude
    normal = np.dstack((-dx, -dy, np.ones_like(height)))
    if original is not None:
        normal[..., :2] += original[..., :2] * 2 - 1
        normal[..., 2] = np.maximum(.20, original[..., 2]*2-1)
    normal /= np.linalg.norm(normal, axis=2)[..., None]
    return np.dstack((normal*.5+.5, height))


base = read("scorpion_color_rough.png")
original = read("scorpion_normal_height.png")
luminance = base[..., :3] @ np.array([.299, .587, .114])
shell = smooth(.18, .60, luminance)
crease = smooth(.38, .80, base[..., 3]) * (1-.68*shell)
groove = 1-smooth(.19, .48, noise(115, 205, 31))
abrasion = smooth(.57, .84, noise(320, 56, 11))
sand = smooth(.43, .76, noise(39, 33, 23)) * (.24 + crease*.55)
cast = base[..., :3] * (.64+.22*shell[..., None]) * np.array([1., .87, .80])
cast *= (1-.29*crease-.26*groove)[..., None]
cast += abrasion[..., None] * [.10, .065, .030]
color = cast*(1-sand[..., None])+sand[..., None]*[.68, .53, .34]
roughness = np.clip(base[..., 3] + .26*sand + .13*groove - .12*abrasion, .20, .92)
height = np.clip(.54-.23*groove-.18*crease+.08*abrasion + .07*noise(360, 380, 6), 0, 1)
png(out / "boss_scorpion_color_rough.png", np.dstack((color, roughness)))
png(out / "boss_scorpion_normal_height.png", normal_height(height, 3.4, original))

coarse = noise(37, 47, 19)
fibers = noise(300, 45, 37)
grit = noise(390, 370, 53)
grooves = 1-smooth(.22, .50, noise(102, 192, 65))
height = np.clip(.49+.19*fibers+.10*coarse+.10*grit-.22*grooves, 0, 1)
pigment = np.clip(.76+.18*coarse+.17*fibers-.37*grooves, .28, 1)
roughness = np.clip(.38+.34*grooves+.11*grit, 0, 1)
png(out / "wasp_detail_color_rough.png",
    np.dstack((pigment, pigment*.95, pigment*.87, roughness)))
png(out / "wasp_detail_normal_height.png", normal_height(height, 2.8))
