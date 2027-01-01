"""Draws the tiling pictures no photo library has: wear, a clipped hedge, water and foam.

blender -b --python tools/make_textures.py -- <texture folder>      (Blender only lends its numpy and JPEG writer)
"""
import math
import os
import sys

import bpy
import numpy as np

OUT = sys.argv[sys.argv.index("--") + 1]
N = 1024
rng = np.random.default_rng(9)
fy, fx = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N, indexing="ij")


def noise(beta, stretch=1.0, low=1.0, high=1e9):
    """Noise that tiles. A larger beta is softer, and stretch pulls it out along the picture's height."""
    f = np.hypot(fx, fy * stretch)
    a = np.where((f >= low) & (f <= high), np.maximum(f, 1e-6) ** -beta, 0)
    return np.fft.ifft2(a * np.exp(2j * np.pi * rng.random((N, N)))).real


def even(a):
    """Spreads the values evenly over 0 to 1, so that a threshold of .2 covers a fifth of the surface."""
    r = np.empty(a.size)
    r[np.argsort(a, axis=None)] = np.linspace(0, 1, a.size)
    return r.reshape(a.shape)


def save(name, rgb):
    """Row 0 of the array is the top of the picture."""
    rgb = np.clip(rgb, 0, 1)
    if rgb.ndim == 2:
        rgb = np.repeat(rgb[..., None], 3, 2)
    im = bpy.data.images.new(name, rgb.shape[1], rgb.shape[0])
    im.colorspace_settings.name = "Non-Color"
    im.pixels.foreach_set(np.concatenate([rgb[::-1], np.ones((*rgb.shape[:2], 1))], 2).astype(np.float32).ravel())
    im.filepath_raw, im.file_format = os.path.join(OUT, f"T_{name}.jpg"), "JPEG"
    im.save(quality=94)


def normal(h, k):
    """DirectX style: green points down the picture."""
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * k
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * k
    n = np.stack([-dx, -dy, np.ones_like(h)], 2)
    return n / np.linalg.norm(n, axis=2, keepdims=True) * .5 + .5


def cells(count):
    """Distance to the nearest and second nearest of some scattered points."""
    p = rng.random((count, 2)) * N
    y, x = np.mgrid[0:N, 0:N]
    a, b = np.full((N, N), 1e9), np.full((N, N), 1e9)
    for px, py in p:
        d = np.hypot((x - px + N / 2) % N - N / 2, (y - py + N / 2) % N - N / 2)
        b = np.minimum(b, np.maximum(a, d))
        a = np.minimum(a, d)
    return a, b


def warp(a, amount):
    y, x = np.mgrid[0:N, 0:N]
    u, v = noise(1.7), noise(1.7)
    return a[(y + (v / v.std() * amount)).astype(int) % N, (x + (u / u.std() * amount)).astype(int) % N]


# Wear. Red: broad clouds. Green: streaks that run down. Blue: ragged chips
save("Wear_Roughness", np.stack([even(noise(1.7)), even(noise(1.15, 11) + .02 * noise(1.5)), even(noise(1.35, low=3))], 2))

# Water: a wind-blown swell with ripples on it
wind = np.abs(np.cos(np.arctan2(fy, fx) - .6)) ** 1.5 + .12
f = np.maximum(np.hypot(fx, fy), 1e-6)
h = np.fft.ifft2(np.where(f >= 2, f ** -1.75 * wind * np.exp(-(f / 150) ** 2), 0) * np.exp(2j * np.pi * rng.random((N, N)))).real
save("Water_NormalDX", normal(h / h.std(), 5.0))

# Foam. Red: lace. Green: fine bubbles. Blue: patches
a, b = cells(150)
c, d = cells(1100)
lace = 1 - np.clip((b - a) / 26, 0, 1)
save("Foam_Roughness", np.stack([warp(lace ** 1.6, 9), warp((1 - np.clip((d - c) / 9, 0, 1)) ** 1.4, 4), even(noise(1.6))], 2))

# Hedge: a few thousand leaves laid over one another, the deep ones in the dark
S = 1024
shade, height, hue = np.full((S, S), .10), np.zeros((S, S)), np.zeros((S, S))
slope = np.zeros((S, S, 2))
COUNT = 5200
for i in range(COUNT):
    up = i / COUNT
    L, W = rng.uniform(24, 36), rng.uniform(10, 15)
    t, cx, cy = rng.random() * math.tau, rng.random() * S, rng.random() * S
    r = int(L) + 2
    y, x = np.mgrid[-r:r + 1, -r:r + 1]
    u, v = (x * math.cos(t) + y * math.sin(t)) / L, (-x * math.sin(t) + y * math.cos(t)) / W
    wide = np.clip(1 - np.abs(u) ** 1.7, 0, None) * (1 - .28 * u)
    on = np.abs(v) < wide * .92
    yy, xx = (y + int(cy)) % S, (x + int(cx)) % S
    tilt = rng.normal(0, .34, 2)
    fold = np.sign(v) * .30
    light = (.20 + .80 * up ** 1.3) * rng.uniform(.80, 1.18) * (1 - .30 * np.exp(-(v * W / 1.3) ** 2)) * (.86 + .14 * np.abs(v))
    k = (yy[on], xx[on])
    shade[k], height[k], hue[k] = light[on], up, rng.normal(0, 1)
    slope[k] = np.stack([tilt[0] - math.sin(t) * fold, tilt[1] + math.cos(t) * fold], -1)[on]
lift = 1 + .13 * np.clip(hue, -2, 2)
save("Hedge_Color", np.stack([shade * lift * .66, shade * .80, shade * .42 * (2 - lift)], 2) ** (1 / 1.6))
n = np.concatenate([slope, np.ones((S, S, 1))], 2)
save("Hedge_NormalDX", n / np.linalg.norm(n, axis=2, keepdims=True) * .5 + .5)
save("Hedge_Roughness", .50 + .35 * (1 - height))
print("NL3 textures drawn in", OUT)
