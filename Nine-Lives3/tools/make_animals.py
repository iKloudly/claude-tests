"""Sculpts, rigs and colours every animal in the game. All share one skeleton.

blender -b --python tools/make_animals.py -- <output folder> [--only cat,dog] [--preview]
Shapes are described in metres and written in centimetres, which is what Unreal uses.
Animals face +X with Z up.
"""
import math
import os
import sys

import bmesh
import bpy
import numpy as np
import openvdb

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import animal_moves
from mathutils import Matrix, Vector

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = ARGS[0]
ONLY = ARGS[ARGS.index("--only") + 1].split(",") if "--only" in ARGS else None
# Voxel size, layers of fur and detail of the round parts, for close up, across the street and far away
LEVELS = ((0.013, 12, 1.0), (0.018, 6, .5), (0.024, 0, .3))
TILE = 0.13  # Metres covered by one repeat of the strand picture

# name: (parent, head, tail). Mirrored bones are added below.
BONES = {
    "root": (None, (0, 0, 0), (0.1, 0, 0)),
    "pelvis": ("root", (-0.30, 0, 0.55), (-0.12, 0, 0.56)),
    "spine": ("pelvis", (-0.12, 0, 0.56), (0.06, 0, 0.57)),
    "chest": ("spine", (0.06, 0, 0.57), (0.26, 0, 0.60)),
    "neck": ("chest", (0.26, 0, 0.60), (0.40, 0, 0.74)),
    "head": ("neck", (0.40, 0, 0.74), (0.62, 0, 0.80)),
    "jaw": ("head", (0.50, 0, 0.735), (0.64, 0, 0.715)),
    "tail1": ("pelvis", (-0.42, 0, 0.60), (-0.54, 0, 0.64)),
    "tail2": ("tail1", (-0.54, 0, 0.64), (-0.65, 0, 0.71)),
    "tail3": ("tail2", (-0.65, 0, 0.71), (-0.73, 0, 0.81)),
    "tail4": ("tail3", (-0.73, 0, 0.81), (-0.77, 0, 0.93)),
}
for s, y in (("l", 1), ("r", -1)):
    BONES[f"ear_{s}"] = ("head", (0.46, 0.085 * y, 0.90), (0.45, 0.115 * y, 1.04))
    BONES[f"farm_{s}"] = ("chest", (0.20, 0.095 * y, 0.50), (0.14, 0.10 * y, 0.29))
    BONES[f"flow_{s}"] = (f"farm_{s}", (0.14, 0.10 * y, 0.29), (0.18, 0.10 * y, 0.075))
    BONES[f"fpaw_{s}"] = (f"flow_{s}", (0.18, 0.10 * y, 0.075), (0.27, 0.10 * y, 0.03))
    BONES[f"thigh_{s}"] = ("pelvis", (-0.31, 0.10 * y, 0.50), (-0.22, 0.115 * y, 0.29))
    BONES[f"shin_{s}"] = (f"thigh_{s}", (-0.22, 0.115 * y, 0.29), (-0.40, 0.11 * y, 0.14))
    BONES[f"hpaw_{s}"] = (f"shin_{s}", (-0.40, 0.11 * y, 0.14), (-0.31, 0.11 * y, 0.03))

BASE = dict(body=1.0, belly=1.0, leg=1.0, paw=1.0, head=1.0, cheek=1.0, muzzle=0.0, muzzle_w=1.0,
            ear="point", ear_s=1.0, tail=1.0, tail_tip=1.0, ruff=0.0, eye=1.0, brow=0.0, fur=1.0,
            pat="solid", a=(.94, .53, .20), b=(1, .93, .84), c=(.70, .32, .09),
            eye_c=(.50, .80, .22), nose=(.85, .42, .42), collar=(.10, .70, .66), whisker=True, lid=1.0, shells=12, whisk=1.0, fluff=0.0)

def kind(**k):
    """Everybody gets a slightly big head and big eyes, which is most of what makes them appealing."""
    k = {**BASE, **k}
    k["head"] *= 1.20
    k["eye"] *= 1.18
    return k

ANIMALS = {
    "Biscuit": kind(pat="tabby"),
    "Duchess": kind(body=1.22, belly=1.25, leg=1.3, paw=1.15, head=1.10, cheek=1.35, ear_s=.72, tail=2.1, tail_tip=1.5, ruff=1.0, fur=1.7,
                    a=(.86, .80, .77), b=(.95, .91, .88), c=(.66, .57, .64), eye_c=(.95, .58, .12), collar=(1, .28, .55), pat="smoke"),
    "Shadow": kind(body=.93, a=(.035, .035, .05), b=(.07, .07, .10), c=(.02, .02, .03), eye_c=(1, .80, .12), nose=(.08, .07, .09), collar=(.55, .30, 1)),
    "Tank": kind(body=1.30, belly=1.18, leg=1.35, paw=1.35, head=1.12, cheek=1.2, ear_s=1.12, tail=2.0, tail_tip=1.4, ruff=.9, brow=.5, fur=1.55,
                 a=(.42, .31, .22), b=(.85, .76, .64), c=(.14, .09, .06), pat="tabby", eye_c=(.80, .68, .20), collar=(.85, .16, .14)),
    "Miso": kind(body=.84, belly=.82, leg=.84, head=.93, cheek=.85, ear_s=1.25, tail=.8, a=(.88, .79, .65), b=(.95, .88, .78), c=(.14, .085, .06),
                 pat="points", eye_c=(.18, .55, 1), nose=(.16, .10, .09), collar=(1, .72, .20)),
    "Pharaoh": kind(body=.80, belly=.92, leg=.72, head=.92, cheek=.82, ear_s=1.55, tail=.5, tail_tip=.5, fur=.10, a=(.89, .66, .56), b=(.95, .78, .70),
                    c=(.74, .47, .40), pat="smoke", eye_c=(.25, .88, .80), nose=(.82, .45, .45), collar=(1, .74, .12), whisker=False),
    "TownCat": kind(pat="patch", a=(.93, .90, .86), b=(1, .98, .95), c=(.24, .22, .25), collar=(.2, .5, .9)),
    "Rocco": kind(body=1.05, a=(.25, .23, .27), b=(.90, .85, .80), c=(.11, .10, .12), pat="tuxedo", eye_c=(1, .74, .12), collar=(.30, .10, .45), brow=.4),
    "Dog": kind(body=1.12, belly=.95, leg=1.12, paw=1.12, head=.98, muzzle=.10, ear="flop", ear_s=1.1, tail=.85, tail_tip=.8, eye=.80, fur=.85,
                a=(.66, .42, .22), b=(.95, .87, .74), c=(.27, .15, .08), pat="saddle", eye_c=(.33, .17, .06), nose=(.05, .045, .05), collar=(.75, .12, .12), whisker=False),
    "Bulldog": kind(body=1.42, belly=1.2, leg=1.5, paw=1.35, head=1.22, cheek=1.45, muzzle=.035, muzzle_w=1.7, ear="flop", ear_s=.72, tail=.7, tail_tip=.6,
                    eye=.76, brow=1.0, fur=.4, a=(.60, .47, .37), b=(.94, .88, .80), c=(.30, .20, .15), pat="tuxedo", eye_c=(.65, .20, .08), nose=(.05, .045, .05), collar=(.08, .08, .10), whisker=False),
    "PoliceDog": kind(body=1.12, leg=1.1, paw=1.1, muzzle=.11, ear_s=1.25, tail=1.2, eye=.80, a=(.60, .40, .22), b=(.80, .62, .40), c=(.07, .055, .05),
                      pat="saddle", eye_c=(.35, .18, .06), nose=(.04, .04, .045), collar=(.06, .14, .42), whisker=False),
    "Raccoon": kind(body=1.18, belly=1.22, cheek=1.25, muzzle=.045, ear="round", ear_s=.72, tail=2.0, tail_tip=1.3, eye=.86, fur=1.35, a=(.42, .41, .40), b=(.88, .86, .82),
                    c=(.065, .06, .07), pat="mask", eye_c=(.30, .16, .06), nose=(.04, .04, .045), collar=(.90, .42, .10)),
    "Munji": kind(body=1.10, belly=1.18, leg=1.10, paw=1.12, head=1.02, cheek=1.22, ear_s=.98, tail=2.3, tail_tip=1.7, ruff=1.0, fur=2.0, shells=20, whisk=1.75, fluff=1.0,
                  a=(.50, .50, .53), b=(.98, .97, .95), c=(.34, .35, .38), pat="munji", eye_c=(.70, .70, .22), nose=(.20, .17, .19), collar=(.98, .52, .60)),
    "Leo": kind(body=1.14, belly=1.16, leg=1.12, paw=1.12, head=1.0, cheek=1.12, ear_s=1.22, tail=1.05, tail_tip=.95, fur=.85, lid=.36, whisk=1.3,
                a=(.50, .405, .29), b=(.74, .61, .43), c=(.10, .08, .065), pat="bengal", eye_c=(.62, .70, .42), nose=(.52, .27, .21), collar=(.16, .42, .78)),
    "Matcha": kind(body=.96, belly=.94, leg=1.02, paw=.98, head=1.0, cheek=1.06, ear_s=1.12, tail=1.35, tail_tip=1.2, ruff=.3, fur=1.15, lid=.62, whisk=1.2,
                   a=(.95, .925, .87), b=(1, .99, .97), c=(.80, .72, .60), pat="points", eye_c=(.42, .72, .30), nose=(.88, .52, .52), collar=(.42, .62, .24)),
    "Latte": kind(body=1.30, belly=1.42, leg=1.18, paw=1.22, head=1.06, cheek=1.36, ear="round", ear_s=.80, tail=1.0, tail_tip=1.25, ruff=.35, fur=1.35, whisk=1.1,
                  a=(.52, .315, .17), b=(.95, .83, .66), c=(.34, .19, .10), pat="smoke", eye_c=(.42, .22, .07), nose=(.22, .11, .08), collar=(1, .68, .12)),
    "Mouse": kind(body=.98, belly=1.15, leg=.72, paw=.85, head=.98, muzzle=.05, muzzle_w=.7, ear="round", ear_s=1.7, tail=.36, tail_tip=.3, eye=.95, fur=.6,
                  a=(.62, .58, .55), b=(.93, .90, .87), c=(.45, .41, .39), pat="smoke", eye_c=(.05, .045, .05), nose=(.92, .55, .58), collar=(.15, .85, .80)),
}

# The neighbours. The owner chose these looks from a picture
ANIMALS |= {
    "Tofu": kind(body=1.02, belly=1.10, leg=1.05, head=1.04, cheek=1.02, ear_s=.86, tail=1.2, fur=1.1, lid=.70,
                 a=(.97, .955, .92), b=(1, .99, .97), c=(.62, .60, .60), pat="cap", eye_c=(.36, .62, .92), nose=(.93, .62, .62), collar=(.22, .56, .38)),
    "Hotteok": kind(body=1.22, belly=1.34, leg=1.16, paw=1.12, head=1.06, cheek=1.08, ear_s=.80, tail=1.15, tail_tip=1.2, fur=.95,
                    a=(.86, .56, .25), b=(1, .90, .72), c=(.47, .22, .07), pat="disc", eye_c=(.72, .52, .14), nose=(.62, .30, .24), collar=(.80, .20, .14)),
    "Mochi": kind(body=1.12, belly=1.32, leg=1.0, paw=1.08, head=1.10, cheek=1.10, ear_s=.72, tail=1.3, tail_tip=1.5, ruff=.4, fur=1.4, whisk=1.1,
                  a=(.97, .94, .92), b=(1, .98, .96), c=(.88, .50, .22), d=(.24, .20, .21), pat="calico", eye_c=(.62, .74, .30), nose=(.96, .58, .62), collar=(.98, .60, .72)),
    "Tuna": kind(body=.96, belly=.92, leg=.94, head=.98, cheek=.98, ear_s=1.18, tail=.95, tail_tip=.8, fur=.75, lid=.80,
                 a=(.36, .44, .56), b=(.90, .92, .95), c=(.13, .17, .26), pat="fish", eye_c=(.95, .74, .20), nose=(.26, .26, .32), collar=(.95, .52, .14)),
    "Sundae": kind(body=1.26, belly=1.24, leg=1.26, paw=1.22, head=1.08, cheek=1.04, ear_s=.96, tail=1.7, tail_tip=1.3, ruff=.7, brow=.3, fur=1.45,
                   a=(.115, .080, .075), b=(.90, .82, .72), c=(.52, .25, .10), d=(.80, .58, .34), pat="tortie", eye_c=(.90, .60, .14), nose=(.18, .11, .11), collar=(.94, .86, .72)),
    "Barley": kind(body=1.18, belly=1.16, leg=1.2, paw=1.18, head=1.04, cheek=1.15, muzzle=.085, ear="flop", ear_s=1.28, tail=1.7, tail_tip=1.4, ruff=.7, eye=.84, fur=1.7, whisker=False,
                   a=(.84, .62, .33), b=(.98, .90, .74), c=(.66, .42, .18), pat="smoke", eye_c=(.30, .16, .06), nose=(.10, .07, .07), collar=(.20, .46, .70)),
    "Potato": kind(body=1.10, belly=1.42, leg=.80, paw=.90, head=1.02, cheek=1.20, muzzle=.045, muzzle_w=.75, ear="round", ear_s=1.35, tail=.36, tail_tip=.3, eye=.92, fur=.7,
                   a=(.76, .60, .38), b=(.95, .87, .70), c=(.50, .36, .20), pat="spud", eye_c=(.05, .045, .05), nose=(.72, .44, .40), collar=(.40, .60, .22)),
}


def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)


def capsule(P, a, b, ra, rb, flat=None):
    """Distance to a tapered capsule. flat squeezes space along an axis."""
    a, b = np.array(a, float), np.array(b, float)
    ab = b - a
    t = np.clip(((P - a) @ ab) / max(ab @ ab, 1e-9), 0, 1)
    d = P - (a + t[..., None] * ab)
    if flat is not None:
        axis, amount = np.array(flat[0], float), flat[1]
        axis /= np.linalg.norm(axis)
        d = d + (d @ axis)[..., None] * axis * (amount - 1)
    return np.linalg.norm(d, axis=-1) - (ra + (rb - ra) * t)


def ball(P, c, r):
    r = np.array(r if hasattr(r, "__len__") else (r, r, r), float)
    q = (P - np.array(c, float)) / r
    n = np.linalg.norm(q, axis=-1)
    return (n - 1) * r.min()


def head_points(k):
    h = k["head"]
    c = np.array((0.50, 0, 0.80))
    snout = 0.115 * h + k["muzzle"]
    return h, c, snout


def body_sdf(P, k):
    """The whole animal as one smooth surface."""
    b, l, h = k["body"], k["leg"], k["head"]
    d = capsule(P, (-0.30, 0, 0.545), (-0.05, 0, 0.535), 0.135 * b, 0.128 * b * k["belly"])
    d = smin(d, capsule(P, (-0.05, 0, 0.535), (0.20, 0, 0.565), 0.128 * b * k["belly"], 0.142 * b), 0.06)
    d = smin(d, capsule(P, (0.20, 0, 0.60), (0.42, 0, 0.76), 0.104 * b, 0.074 * h), 0.07)
    if k["ruff"]:
        d = smin(d, ball(P, (0.31, 0, 0.62), (0.13, 0.175 * b, 0.175 * b)), 0.06)
    for y in (1, -1):
        d = smin(d, capsule(P, (0.20, .085 * y, 0.52), (0.14, .10 * y, 0.29), .078 * l, .050 * l), .05)
        d = smin(d, capsule(P, (0.14, .10 * y, 0.29), (0.18, .10 * y, 0.07), .050 * l, .040 * l), .03)
        d = smin(d, capsule(P, (0.19, .10 * y, 0.045), (0.245, .10 * y, 0.043), .047 * k["paw"], .044 * k["paw"]), .03)
        for toe in (-1, 0, 1):
            for x in (.268, -.282):
                d = smin(d, ball(P, (x - abs(toe) * .010, .10 * y + toe * .026 * k["paw"], .034), .024 * k["paw"]), .010)
        d = smin(d, capsule(P, (-0.30, .085 * y, 0.50), (-0.22, .115 * y, 0.30), .105 * l, .062 * l), .05)
        d = smin(d, capsule(P, (-0.22, .115 * y, 0.29), (-0.395, .11 * y, 0.14), .058 * l, .038 * l), .03)
        d = smin(d, capsule(P, (-0.395, .11 * y, 0.14), (-0.36, .11 * y, 0.05), .038 * l, .040 * l), .03)
        d = smin(d, capsule(P, (-0.36, .11 * y, 0.045), (-0.305, .11 * y, 0.043), .046 * k["paw"], .044 * k["paw"]), .03)
    pts = [(-0.40, 0, .59), (-0.54, 0, .64), (-0.65, 0, .71), (-0.73, 0, .81), (-0.77, 0, .93)]
    rad = [.046, .042, .044, .044, .030]
    for i in range(4):
        r0 = rad[i] * (k["tail"] if i else (1 + k["tail"]) / 2)
        r1 = rad[i + 1] * (k["tail"] if i < 3 else k["tail_tip"])
        d = smin(d, capsule(P, pts[i], pts[i + 1], r0, r1), .025)
    # Head
    _, c, snout = head_points(k)
    d = smin(d, ball(P, c, (.150 * h, .158 * h, .138 * h)), .05)
    for y in (1, -1):
        d = smin(d, ball(P, c + (.035 * h, .075 * y * h, -.040 * h), .078 * h * k["cheek"]), .04)
        d = smin(d, ball(P, c + (snout, .030 * y * k["muzzle_w"], -.042 * h), .046 * h * (1 + .25 * (k["muzzle_w"] - 1))), .028)
        if k["brow"]:
            d = smin(d, capsule(P, c + (.118 * h, .025 * y, .055 * h), c + (.095 * h, .10 * y, .075 * h), .022 * k["brow"], .018 * k["brow"]), .02)
    if k["muzzle"]:
        w = k["muzzle_w"]
        d = smin(d, capsule(P, c + (.08 * h, 0, -.02 * h), c + (snout, 0, -.022 * h), .075 * h * w ** .5, .045 * h * w ** .5), .04)
    d = smin(d, ball(P, c + (snout - .012, 0, -.082 * h), (.040 * h, .034 * h * k["muzzle_w"], .024 * h)), .02)
    for y in (1, -1):
        d = np.minimum(d, 9) if k["ear"] is None else smin(d, ear_sdf(P, k, c, y), .018)
    return d


def ear_sdf(P, k, c, y):
    h, s = k["head"], k["ear_s"]
    base = c + np.array((-.035 * h, .088 * y * h, .100 * h))
    if k["ear"] == "point":
        tip = base + np.array((-.012, .035 * y, .140)) * s
        e = capsule(P, base, tip, .064 * s ** .5, .010, ((1, 0, 0), 2.1))
        cut = capsule(P, base + (.040, 0, .030 * s), tip + (.024, 0, -.022 * s), .040 * s ** .5, .003, ((1, 0, 0), 1.4))
        return np.maximum(e, -cut)
    if k["ear"] == "round":
        o = base + np.array((0, .030 * y, .050)) * s
        e = ball(P, o, (.024, .066 * s, .066 * s))
        cut = ball(P, o + np.array((.026, 0, 0)), (.020, .046 * s, .046 * s))
        return np.maximum(e, -cut)
    top = base + np.array((.0, .020 * y, .0))
    low = top + np.array((.035, .105 * y, -.150 * s))
    return capsule(P, top + np.array((0, .03 * y, .01)), low, .034, .056 * s, ((0, 1, .35 * y), 2.2))


def surface(k, voxel):
    lo, hi = np.array((-1.0, -.34, -.03)), np.array((.86, .34, 1.26))
    n = np.ceil((hi - lo) / voxel).astype(int)
    ax = [lo[i] + np.arange(n[i]) * voxel for i in range(3)]
    d = np.empty(n, np.float32)
    for i in range(0, n[0], 24):
        g = np.stack(np.meshgrid(ax[0][i:i + 24], ax[1], ax[2], indexing="ij"), -1)
        d[i:i + 24] = body_sdf(g, k)
    band = voxel * 3
    grid = openvdb.FloatGrid(band)
    grid.copyFromArray(np.clip(d, -band, band))
    v, quads = grid.convertToQuads(0.0)
    return v * voxel + lo, quads


def noise(P, f, seed=0):
    r = np.random.RandomState(seed)
    out = np.zeros(len(P))
    for _ in range(5):
        out += np.sin(P @ (r.normal(size=3) * f) + r.uniform(0, 6.28))
    return out / 5


def mix(a, b, t):
    t = np.clip(t, 0, 1)[:, None]
    return a * (1 - t) + b * t


def step(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def coat(P, k):
    """Colours each vertex, which gives every animal its markings."""
    A, B, C = (np.array(k[i], float)[None] for i in "abc")
    x, y, z = P.T
    ay = np.abs(y)
    h, c, snout = head_points(k)
    head = step(.36, .44, x) * step(.62, .70, z)
    tail = step(-.44, -.50, x) * step(.50, .58, z)
    legs = step(.40, .28, z) * (1 - tail)
    n = noise(P, 14)
    col = np.repeat(A, len(P), 0)
    belly = step(.50, .43, z) * step(.13, .05, ay) * (1 - legs * .7) * (1 - tail)
    bib = step(.16, .27, x) * step(.62, .54, z) * step(.11, .06, ay)
    muzzle = head * step(c[0] + .085 * h, c[0] + .125 * h, x) * step(c[2] + .02, c[2] - .02, z)
    pat = k["pat"]
    if pat == "tabby":
        w = np.sin(x * 46 + n * 1.8 + ay * 7)
        col = mix(col, C, step(.25, .6, w) * step(.47, .56, z) * (1 - head) * (1 - tail) * .85)
        col = mix(col, C, step(.2, .55, np.sin(z * 62 + n)) * legs * .7)
        col = mix(col, C, step(.1, .5, np.sin((x - z) * 40)) * tail * .9)
        col = mix(col, C, head * step(.3, .7, np.cos(y * 62)) * step(c[2] + .055 * h, c[2] + .085 * h, z) * .9)
        col = mix(col, C, head * step(.4, .8, np.sin(z * 75)) * step(.105 * h, .125 * h, ay) * .7)
    elif pat == "points":
        col = mix(col, C, np.maximum.reduce([tail, legs * step(.30, .12, z), head * step(c[0] + .05, c[0] + .11, x), head * step(c[2] + .10, c[2] + .14, z)]))
    elif pat == "mask":
        col = mix(col, B, head * step(c[2] + .02, c[2] + .06, z) * step(c[0] + .02, c[0] + .08, x))
        band = head * step(.05, .015, np.abs(z - c[2] - .008)) * step(c[0] + .02, c[0] + .06, x) * step(.018, .035, ay)
        col = mix(col, C, band)
        col = mix(col, C, tail * step(-.1, .3, np.sin((x - z) * 34)))
        col = mix(col, C, legs * step(.22, .12, z))
    elif pat == "saddle":
        col = mix(col, C, step(.53, .60, z + n * .02) * (1 - head) * step(.30, .20, x))
        col = mix(col, C, head * step(c[2] + .09, c[2] + .13, z))
    elif pat == "patch":
        col = mix(col, C, step(.15, .3, noise(P, 9, 4)) * (1 - belly))
    elif pat == "tuxedo":
        col = mix(col, B, legs * step(.16, .11, z))
        col = mix(col, B, head * step(.035, .012, ay) * step(c[0] + .05, c[0] + .10, x))
        bib = np.maximum(bib, step(.18, .26, x) * step(.70, .60, z) * step(.13, .08, ay) * (1 - head))
    elif pat == "munji":
        col = mix(col, C, step(.58, .74, z + n * .03) * .55 * (1 - head) + tail * .35 + head * step(c[2] + .03, c[2] + .12, z) * .45)
        # A white shirt front, white socks and a white muzzle that slipped to one side
        shirt = step(.10, .22, x) * step(.70, .62, z + ay * .25 + n * .015) * step(.17, .11, ay) * (1 - legs) * (1 - head)
        col = mix(col, B, np.maximum.reduce([shirt, belly, legs * step(.13, .09, z + n * .01)]))
        side = y / h + n * .006
        front = head * step(c[0] + .07 * h, c[0] + .11 * h, x)
        col = mix(col, B, front * step(-.030, -.012, side) * step(.082, .066, side) * step(c[2] - .002 * h, c[2] - .022 * h, z - y * .35))
        col = mix(col, B, front * step(.012, .030, -side) * step(c[2] - .052 * h, c[2] - .066 * h, z))
        col = mix(col, C, front * step(.022, .012, np.hypot(side + .012, (z - c[2]) / h + .083)))
        col = mix(col, B, head * step(.012, .004, np.abs(side - .004)) * step(c[2] + .045 * h, c[2] + .06 * h, z) * step(c[2] + .115 * h, c[2] + .09 * h, z) * .45)
        col = mix(col, B, head * step(c[2] - .085 * h, c[2] - .12 * h, z) * step(.12 * h, .07 * h, ay))
    elif pat == "bengal":
        body = (1 - head) * (1 - tail) * (1 - legs)
        # Upright stripes that break into spots lower down, over a warm belly
        col = mix(col, B, step(.56, .46, z + n * .02) * body * .8)
        w = np.sin(x * 84 + n * 2.2 + ay * 10)
        broken = np.sin(z * 58 + np.floor(x * 84 / 6.283) * 2.1 + n)
        col = mix(col, C, step(.0, .6, w) * np.maximum(step(.50, .60, z), step(-.25, .15, broken)) * body * .92)
        col = mix(col, C, step(.035, .015, ay) * step(.60, .64, z) * body * .8)
        col = mix(col, C, step(.15, .5, np.sin(z * 92 + n)) * legs * step(.06, .09, z) * .88)
        col = mix(col, C, np.maximum(step(.0, .35, np.sin((x - z) * 36)), step(.84, .90, z)) * tail * .95)
        # The M on his forehead, stripes on the cheeks, pale round the eyes and a white chin
        up, q = (z - c[2]) / h, ay / h
        brow = step(.050, .062, up) * head
        col = mix(col, C, brow * np.maximum.reduce([step(.010, .005, np.abs(q - .058 + (up - .06) * .15)), step(.009, .004, np.abs(q - .020 - (up - .062) * .35)),
                                                    step(.008, .003, np.abs(q - .088))]) * .95)
        for e, rad, _ in eye_spots(k):
            col = mix(col, B, head * step(rad * 2.1, rad * 1.0, np.linalg.norm(P - e, axis=1)) * .55)
        col = mix(col, C, head * step(.35, .7, np.sin(up * 95 - q * 30)) * step(.098, .118, q) * step(.05, .03, up) * .85)
        col = mix(col, np.array([[.62, .38, .22]]), head * step(.020, .010, q) * step(.045, .02, up) * step(c[0] + .09 * h, c[0] + .13 * h, x) * .7)
        col = mix(col, np.array([[.94, .90, .84]]), muzzle * step(-.030, -.050, up))
    elif pat == "cap":  # White as a block of tofu, with a grey cap that slipped over one ear, and a grey tail tip
        cap = head * step(c[2] + .070 * h, c[2] + .095 * h, z + y * .55 + n * .006)
        col = mix(col, C, np.maximum(cap, tail * step(.86, .92, z + n * .02)))
    elif pat == "disc":  # Golden dough, with brown sugar in the middle
        r = np.hypot((x + .06) / .25, ay / .17) + n * .10
        col = mix(col, C, step(1.0, .86, r) * step(.52, .60, z) * (1 - head) * (1 - tail) * .92)
        col = mix(col, C, np.maximum(tail * step(.80, .90, z + n * .02), legs * step(.13, .08, z)) * .85)
        col = mix(col, C, head * step(.040, .026, np.hypot(y / h * .9, (z - c[2]) / h - .105) + n * .004) * .85)
    elif pat in ("calico", "tortie"):
        D = np.array(k["d"], float)[None]
        big, small = noise(P, 7, 2) + noise(P, 15, 6) * .35, noise(P, 8, 11) + noise(P, 19, 3) * .35
        if pat == "calico":
            top = np.maximum(step(.44, .56, z), head)
            half = head * step(c[2] + .040 * h, c[2] + .062 * h, z + n * .008)
            col = mix(col, C, np.maximum(step(.18, .28, big) * (1 - head), half * step(.002, .014, y + n * .004)) * top)
            col = mix(col, D, np.maximum(step(.26, .36, small) * (1 - head), half * step(-.002, -.014, y + n * .004)) * top)
            col = mix(col, C, tail * step(.15, .4, np.sin((x - z) * 20)))
        else:
            col = mix(col, C, step(.05, .30, big) * .9)
            col = mix(col, D, step(.32, .46, small) * .85)
            col = mix(col, C, head * step(-.002, .010, y + n * .006) * step(c[2] - .02 * h, c[2] + .01 * h, z) * .8)
            col = mix(col, D, head * step(.014, .006, ay) * step(c[2] + .035 * h, c[2] + .05 * h, z) * .9)
    elif pat == "fish":  # Dark along the back, silver below, and a thin bright line between, like the real thing
        edge = z + n * .012 + np.sin(x * 9) * .012
        side = (1 - head) * (1 - tail) * (1 - legs)
        col = mix(col, C, step(.55, .62, edge) * side)
        col = mix(col, B, step(.50, .44, edge) * side * .95)
        col = mix(col, B, step(.012, .004, np.abs(edge - .53)) * side * .7)
        w = np.sin(x * 60 + z * 24 + n)
        col = mix(col, A, step(.45, .8, w) * step(.58, .66, edge) * side * .8)
        col = mix(col, C, np.maximum(head * step(c[2] + .045 * h, c[2] + .085 * h, z + n * .006), tail * step(.62, .80, z)))
        col = mix(col, B, legs * step(.12, .08, z))
    elif pat == "spud":  # Speckles, and a darker crown
        col = mix(col, C, step(.42, .52, noise(P, 34, 5)) * (1 - belly) * .75 + head * step(c[2] + .08 * h, c[2] + .14 * h, z) * .35)
    elif pat == "smoke":
        col = mix(col, C, step(.60, .74, z + n * .03) * .35 + tail * .3)
    if pat not in ("solid", "points", "munji", "bengal"):
        col = mix(col, B, np.maximum.reduce([belly * .9, bib * .95, muzzle if pat != "saddle" or k["ear"] == "flop" else muzzle * 0]))
    if pat == "tabby":
        col = mix(col, B, legs * step(.10, .06, z))
    # Pink inside the ears
    for s in (1, -1):
        e = c + np.array((-.02 * h, .095 * s * h, .155 * h * k["ear_s"] ** .5))
        if k["ear"] != "flop":
            r = np.linalg.norm((P - e) / (.05, .045, .07), axis=1)
            col = mix(col, np.array([[.90, .55, .52]]) * (.35 if k["a"][0] < .1 else 1), step(1.0, .5, r) * step(c[0] - .034 * h, c[0] - .020 * h, x))
    return np.clip(col * (1 + n[:, None] * .035), 0, 1)


def eye_spots(k):
    """Centre and radius of each eye."""
    h, c, _ = head_points(k)
    ey, ez, r = .068 * h, c[2] + .022 * h, .040 * h * k["eye"]
    return [(np.array((surface_x(k, ey * y, ez) - r * .64, ey * y, ez)), r, y) for y in (1, -1)]


def pelt(P, N, k):
    """How long the fur is at each point, in metres, and which way it is combed."""
    x, y, z = P.T
    ay = np.abs(y)
    h, c, snout = head_points(k)
    head = step(.36, .44, x) * step(.62, .70, z)
    tail = step(-.42, -.50, x) * step(.50, .58, z)
    legs = step(.42, .26, z) * (1 - tail)
    n = noise(P, 22, 7)
    long = np.full(len(P), .027)
    long += .010 * step(.10, .30, x) * step(.66, .54, z) * (1 - legs)  # Chest
    long += .006 * step(.50, .43, z) * (1 - legs)  # Belly
    long = long * (1 - legs) + .012 * legs
    long = long * (1 - tail) + .028 * tail * step(-.40, -.60, x) + .016 * tail * (1 - step(-.40, -.60, x))
    front = step(c[0] - .02, c[0] + .09 * h, x)
    cheek = step(.075 * h, .125 * h, ay) * step(c[2] + .05, c[2] - .05, z)
    long = long * (1 - head) + head * (.0125 * (1 - front) + .0055 * front + .020 * cheek * (1 - front * .4))
    ears = head * step(c[2] + .125 * h, c[2] + .16 * h, z) if k["ear"] != "flop" else 0 * x
    long = long * (1 - ears) + .005 * ears
    long *= 1 - legs * step(.09, .04, z) * .45
    if k["fluff"]:
        long += k["fluff"] * (.016 * cheek * head * (1 - front) + .014 * step(.12, .26, x) * step(.72, .60, z) * (1 - legs) * (1 - head)
                              + .010 * step(-.15, -.30, x) * step(.55, .42, z) * (1 - tail) * step(.16, .26, z) + .006 * ears)
    long *= (1 + n * .22) * k["fur"]
    # Nothing grows over the eyes, the nose, inside the ears or under the collar
    for e, r, _ in eye_spots(k):
        long *= step(r * 1.02, r * 1.75, np.linalg.norm(P - e, axis=1))
    nose = np.array((surface_x(k, 0, c[2] - .012 * h), 0, c[2] - .012 * h))
    long *= step(.020, .055, np.linalg.norm(P - nose, axis=1))
    if k["ear"] != "flop":
        for s in (1, -1):
            e = c + np.array((-.02 * h, .095 * s * h, .155 * h * k["ear_s"] ** .5))
            r = np.linalg.norm((P - e) / (.05, .045, .07), axis=1)
            long *= 1 - step(1.0, .6, r) * step(c[0] - .034 * h, c[0] - .020 * h, x)
    ring = np.abs((P - (.335, 0, .675)) @ (np.array((.70, 0, .71)) / np.hypot(.70, .71)))
    long *= .25 + .75 * step(.010, .045, ring * step(.20, .28, x) + (1 - step(.20, .28, x)))
    # Combed back from the nose, along the body, down the legs and out to the tip of the tail
    flow = np.repeat([[-1.0, 0, -.45]], len(P), 0)
    flow = mix(flow, np.repeat([[-.15, 0, -1.0]], len(P), 0), legs)
    out = P - (c + (snout, 0, -.02))
    out /= np.linalg.norm(out, axis=1)[:, None]
    flow = mix(flow, out, head)
    up = np.repeat([[-.72, 0, .69]], len(P), 0)
    flow = mix(flow, up, tail)
    flow = flow + np.c_[noise(P, 16, 1), noise(P, 16, 2), noise(P, 16, 3)] * .30
    flow -= (flow * N).sum(1)[:, None] * N
    return np.maximum(long, 0), flow


def strands(path):
    """The picture that cuts the layers into hairs. Red is how tall the hair here is, green tells hairs apart."""
    size, count = 512, 62
    r = np.random.RandomState(5)
    px = (np.stack(np.meshgrid(np.arange(size), np.arange(size), indexing="ij"), -1) + .5) / size * count
    cell = np.floor(px).astype(int)
    jitter, tall, tone = r.uniform(.12, .88, (count, count, 2)), r.uniform(.45, 1, (count, count)), r.uniform(0, 1, (count, count))
    best, who = np.zeros((size, size)), np.zeros((size, size))
    for i in (-1, 0, 1):
        for j in (-1, 0, 1):
            q = cell + (i, j)
            w = q % count
            d = np.linalg.norm(px - q - jitter[w[..., 0], w[..., 1]], axis=-1)
            v = tall[w[..., 0], w[..., 1]] * np.clip(1.12 - d / .62, 0, 1)
            who = np.where(v > best, tone[w[..., 0], w[..., 1]], who)
            best = np.maximum(best, v)
    img = bpy.data.images.new("T_Strands", size, size, float_buffer=False)
    img.colorspace_settings.name = "Non-Color"
    img.pixels.foreach_set(np.stack([best, who, best * 0, best * 0 + 1], -1).astype(np.float32).ravel())
    img.filepath_raw, img.file_format = path, "PNG"
    img.save()


def seg_dist(P, a, b):
    a, b = np.array(a, float), np.array(b, float)
    ab = b - a
    t = np.clip(((P - a) @ ab) / (ab @ ab), 0, 1)
    return np.linalg.norm(P - a - t[:, None] * ab, axis=1)


def weights(P, k):
    """Blends each vertex between its nearest bones. Limbs never pull on the far side."""
    names = [n for n in BONES if n != "root"]
    size = dict(pelvis=.14, spine=.14, chest=.145, neck=.10, head=.15, jaw=.030)
    W = np.zeros((len(P), len(names)))
    x, y, z = P.T
    for i, n in enumerate(names):
        _, a, b = BONES[n]
        r = size.get(n, .045)
        if n.startswith("thigh"):
            r = .085
        if n.startswith("farm"):
            r = .065
        d = np.maximum(seg_dist(P, a, b) - r, 0) + .004
        w = 1 / d ** 3
        if n.endswith("_l"):
            w *= step(-.005, .03, y)
        if n.endswith("_r"):
            w *= step(.005, -.03, y)
        if n.startswith(("flow", "fpaw", "shin", "hpaw")):
            w *= step(.40, .33, z)
        if n.startswith("farm") or n.startswith("thigh"):
            w *= step(.60, .47, z)
        if n in ("pelvis", "spine", "chest"):
            w *= step(.33, .43, z)
        if n.startswith("tail"):
            w *= step(-.38, -.46, x)
        if n == "jaw":
            w *= step(.725, .710, z) * step(.52, .56, x) * 8
        if n.startswith("ear"):
            w *= step(.90, .94, z) if k["ear"] != "flop" else step(.13, .16, np.abs(y)) * step(.70, .74, z)
        if n in ("head", "neck"):
            w *= step(.20, .32, x)
        W[:, i] = w
    order = np.argsort(-W, 1)
    np.put_along_axis(W, order[:, 4:], 0, 1)
    return names, W / W.sum(1, keepdims=True)


def material(name):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    if name not in seen_mats:
        seen_mats.add(name)
        bsdf = m.node_tree.nodes["Principled BSDF"]
        col = m.node_tree.nodes.new("ShaderNodeVertexColor")
        col.layer_name = "Col"
        m.node_tree.links.new(col.outputs[0], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = .08 if name == "Eye" else (.35 if name == "Gloss" else .85)
    return m


seen_mats = set()


def add_part(parts, verts, faces, colour, mat, bone):
    parts.append((np.array(verts, float), faces, np.array(colour, float), mat, bone))


def uv_ball(c, r, colour_fn, parts, mat, bone, seg=20, rings=14, aim=(1, 0, 0)):
    """Sphere whose pole points along aim, so eyes can be coloured in rings."""
    q = Vector((0, 0, 1)).rotation_difference(Vector(aim)).to_matrix()
    v, col, f = [], [], []
    r = np.array(r if hasattr(r, "__len__") else (r, r, r), float)
    for i in range(rings + 1):
        th = math.pi * i / rings
        for j in range(seg):
            p = Vector((math.sin(th) * math.cos(j * 2 * math.pi / seg), math.sin(th) * math.sin(j * 2 * math.pi / seg), math.cos(th)))
            v.append(np.array(c) + np.array(q @ p) * r)
            col.append(colour_fn(th, np.array(q @ p)))
    for i in range(rings):
        for j in range(seg):
            f.append((i * seg + j, (i + 1) * seg + j, (i + 1) * seg + (j + 1) % seg, i * seg + (j + 1) % seg))
    add_part(parts, v, f, col, mat, bone)


def tube(points, radius, colour, parts, mat, bone, seg=5, closed=False):
    v, f = [], []
    pts = [Vector(p) for p in points]
    n = len(pts)
    for i, p in enumerate(pts):
        t = (pts[(i + 1) % n] - pts[i - 1]) if closed else (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)])
        t.normalize()
        side = t.cross(Vector((0, 0, 1)) if abs(t.z) < .9 else Vector((1, 0, 0))).normalized()
        up = side.cross(t)
        r = radius(i / (n - 1)) if callable(radius) else radius
        for j in range(seg):
            a = j * 2 * math.pi / seg
            v.append(np.array(p + (side * math.cos(a) + up * math.sin(a)) * r))
    for i in range(n if closed else n - 1):
        for j in range(seg):
            f.append((i * seg + j, i * seg + (j + 1) % seg, ((i + 1) % n) * seg + (j + 1) % seg, ((i + 1) % n) * seg + j))
    add_part(parts, v, f, np.repeat([colour], len(v), 0), mat, bone)


def surface_x(k, y, z, start=.95):
    """Finds the front of the face at (y, z), so eyes and nose sit on the skin."""
    xs = np.linspace(start, .45, 400)
    d = body_sdf(np.stack([xs, np.full(400, y), np.full(400, z)], -1), k)
    hit = np.argmax(d < 0)
    return xs[hit]


def details(k, fine):
    parts = []
    h, c, snout = head_points(k)
    for (ex, ey, ez), r, y in eye_spots(k):
        cat_pupil = k["whisker"] and k["pat"] != "mask"
        iris = np.array(k["eye_c"])

        def paint(th, p, iris=iris, slit=cat_pupil):
            wide = abs(p[1] - .28 * y) / (.36 if slit else .50)
            pup = wide ** 2 + (p[2] / (.66 if slit else .50)) ** 2
            def soft(a, b, x):
                t = min(max((x - a) / (b - a), 0), 1)
                return t * t * (3 - 2 * t)
            # Light pools at the bottom of the iris, which darkens at its edge and ends in a lash line
            c = np.clip(iris * (1.0 - .42 * p[2]) * (1 - .6 * soft(.92, 1.10, th)), 0, 1)
            c = c + (np.array((.03, .022, .02)) - c) * soft(1.14, 1.24, th)
            if p[0] > 0:
                c = c + (np.array((.008, .008, .01)) - c) * soft(1.25, .85, pup)
                c = c + (1 - c) * soft(.20, .13, math.hypot(p[1] - .28 * y - .20, p[2] - .36))
                c = c + (.8 - c) * soft(.12, .06, math.hypot(p[1] - .28 * y + .22, p[2] + .34))
            # A heavy eyelid for the unimpressed
            return c + (np.array(k["a"]) * .55 - c) * soft(k["lid"], k["lid"] + .05, p[2])
        uv_ball((ex, ey, ez), (r * .85, r, r * 1.08), paint, parts, "Eye", "head", int(72 * fine), int(56 * fine), (1, .28 * y, .05))
    nx = surface_x(k, 0, c[2] - .012 * h)
    big = 1.5 if k["muzzle"] > .03 and not k["whisker"] else 1
    uv_ball((nx, 0, c[2] - .012 * h), (.016 * big, .022 * big, .014 * big), lambda t, p: k["nose"], parts, "Gloss", "head", 12, 8)
    # A small smile
    mz = c[2] - .012 * h
    for y in (1, -1):
        line = []
        for q, dz in ((0, .026), (.010, .040), (.024, .047), (.040, .042), (.052, .032)):
            yy, zz = q * y * h * k["muzzle_w"] ** .5, mz - dz * h
            line.append((surface_x(k, yy, zz) + .0012, yy, zz))
        tube(line, .0026, (.10, .055, .05), parts, "Fur", "head", 5)
    if k["whisker"]:
        tone = (.92, .92, .92) if k["a"][0] < .5 or k["pat"] in ("tabby", "bengal", "munji") else (.35, .33, .32)
        for y in (1, -1):
            for i in range(3):
                z = c[2] - (.034 + .016 * i) * h
                x = c[0] + snout + .012
                f = k["whisk"]
                tube([(x, .050 * y, z), (x - .02 * f, (.05 + .08 * f) * y, z + .012 - .014 * i), (x - .07 * f, (.05 + .165 * f) * y, z + .008 - .032 * i * f)],
                     lambda t: .0021 * f ** .5 * (1 - t * .8), tone, parts, "Fur", "head", 4)
    # Collar fitted to the neck
    o, d = Vector((.335, 0, .675)), Vector((.70, 0, .71)).normalized()
    u, w = Vector((0, 1, 0)), d.cross(Vector((0, 1, 0)))
    ring = []
    for i in range(32):
        a = i * 2 * math.pi / 32
        q = u * math.cos(a) + w * math.sin(a)
        ts = np.linspace(.02, .30, 160)
        s = body_sdf(np.array(o)[None] + ts[:, None] * np.array(q)[None], k)
        ring.append(o + q * (ts[np.argmax(s > 0)] + .003))
    tube(ring, .013, k["collar"], parts, "Gloss", "neck", 8, True)
    low = min(ring, key=lambda p: p.z - p.x)
    uv_ball(low + Vector((.016, 0, -.020)), .019, lambda t, p: (1, .74, .18), parts, "Gloss", "neck", 14, 10)
    return parts


def build_rig():
    arm = bpy.data.armatures.new("Armature")
    ob = bpy.data.objects.new("Armature", arm)
    bpy.context.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    for n, (p, a, b) in BONES.items():
        e = arm.edit_bones.new(n)
        e.head, e.tail = Vector(a) * 100, Vector(b) * 100
        e.roll = 0
        if p:
            e.parent = arm.edit_bones[p]
    bpy.ops.object.mode_set(mode="OBJECT")
    return ob


def grow(me, body, W, k, shells):
    """Adds the layers of fur. Alpha holds the height of each layer."""
    n = len(me.vertices)
    co, no, col = np.empty(n * 3), np.empty(n * 3), np.empty(n * 4)
    me.vertices.foreach_get("co", co)
    me.vertices.foreach_get("normal", no)
    me.color_attributes["Col"].data.foreach_get("color", col)
    co, no, col = co.reshape(-1, 3), no.reshape(-1, 3), col.reshape(-1, 4)
    P, N = co[:body] / 100, no[:body]
    long, flow = pelt(P, N, k)
    # The skin's alpha says how bare it is. The material darkens it under the fur.
    col[:body, 3] = 1 - step(.001, .010, long) if shells else 1
    faces = [tuple(p.vertices) for p in me.polygons]
    mats = [p.material_index for p in me.polygons]
    hairy = [f for f in faces if max(f) < body and max(long[i] for i in f) > .0012]
    verts, cols, groups, where = [co], [col], [W], [np.concatenate([P, co[body:] / 100])]
    out, slot = list(faces), list(mats)
    used = np.unique(np.array([i for f in hairy for i in f], int)) if hairy else np.empty(0, int)
    index = np.zeros(body, int)
    index[used] = np.arange(len(used))
    base = n
    for s in range(1, shells + 1) if len(used) else ():
        t = s / shells
        lift = long[used, None] * (N[used] * t * (1 - .25 * t) + flow[used] * t ** 1.8 * .95)
        verts.append((P[used] + lift) * 100)
        cols.append(np.c_[col[used, :3], np.full(len(used), t * .98)])
        groups.append(W[used])
        where.append(P[used])
        out += [tuple(int(index[i]) + base for i in f) for f in hairy]
        slot += [3] * len(hairy)
        base += len(used)
    V, C, G, R = np.concatenate(verts), np.concatenate(cols), np.concatenate(groups), np.concatenate(where)
    new = bpy.data.meshes.new(me.name + "_furry")
    new.from_pydata(V.tolist(), [], out)
    for m in me.materials:
        new.materials.append(m)
    new.polygons.foreach_set("material_index", slot)
    new.polygons.foreach_set("use_smooth", [True] * len(out))
    new.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", C.ravel())
    # Hairs are laid out by where they grow on the skin, so every layer lines up with the one below
    li, starts = np.empty(len(new.loops), int), np.empty(len(out), int)
    new.loops.foreach_get("vertex_index", li)
    new.polygons.foreach_get("loop_start", starts)
    q = R[li]
    first = np.repeat(np.arange(len(out)), [len(f) for f in out])
    A, B, D = q[starts], q[starts + 1], q[starts + 2]
    axis = np.abs(np.cross(B - A, D - A)).argmax(1)[first]
    uv = np.where((axis == 0)[:, None], q[:, [1, 2]], np.where((axis == 1)[:, None], q[:, [0, 2]], q[:, [0, 1]])) / TILE
    new.uv_layers.new(name="UVMap").data.foreach_set("uv", uv.ravel())
    new.update()
    return new, G, used


def build(name, k, rig, level=0):
    voxel, shells, fine = LEVELS[level]
    shells = shells * k["shells"] // 12
    v, quads = surface(k, voxel)
    names, W = weights(v, k)
    verts, faces, cols, mats, groups = [v], [tuple(q[::-1]) for q in quads], [coat(v, k)], ["Fur"] * len(quads), [W]
    off = len(v)
    for pv, pf, pc, pm, pb in details(k, fine):
        verts.append(pv)
        faces += [tuple(i + off for i in f) for f in pf]
        cols.append(pc)
        mats += [pm] * len(pf)
        w = np.zeros((len(pv), len(names)))
        w[:, names.index(pb)] = 1
        groups.append(w)
        off += len(pv)
    V, Cc, W = np.concatenate(verts), np.concatenate(cols), np.concatenate(groups)
    me = bpy.data.meshes.new(name)
    me.from_pydata((V * 100).tolist(), [], faces)
    slots = ["Fur", "Eye", "Gloss", "Shell"]
    for s in slots:
        me.materials.append(material(s))
    me.polygons.foreach_set("material_index", [slots.index(m) for m in mats])
    me.polygons.foreach_set("use_smooth", [True] * len(faces))
    ca = me.color_attributes.new("Col", "FLOAT_COLOR", "POINT")
    ca.data.foreach_set("color", np.c_[np.clip(Cc, 0, 1) ** 2.2, np.ones(len(Cc))].ravel())
    uv = me.uv_layers.new(name="UVMap")
    li = np.empty(len(me.loops), int)
    me.loops.foreach_get("vertex_index", li)
    uv.data.foreach_set("uv", (V[li][:, [0, 2]] * .8).ravel())
    me.validate()
    # Unreal hides faces that point inwards. Blender does not, so a mistake here is invisible in previews.
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    volume = bm.calc_volume(signed=True)
    bm.to_mesh(me)
    bm.free()
    if volume <= 0:
        raise RuntimeError(f"{name} is inside out")
    me.update()
    me, W, skin = grow(me, len(v), W, k, shells)
    ob = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(ob)
    for i, n in enumerate(names):
        g = ob.vertex_groups.new(name=n)
        for j in np.nonzero(W[:, i] > .004)[0]:
            g.add([int(j)], float(W[j, i]), "REPLACE")
    ob.parent = rig
    ob.modifiers.new("Armature", "ARMATURE").object = rig
    return ob


def preview(obs, path):
    sc = bpy.context.scene
    n = len(obs)
    cols = 5
    obs[0].parent.scale = (.01, .01, .01)
    for i, o in enumerate(obs):
        o.location = ((i % cols) * 115, 0, -(i // cols) * 135)
        o.rotation_euler = (0, 0, math.radians(-52))
    rows = (n - 1) // cols + 1
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    sc.collection.objects.link(cam)
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = cols * 1.18
    cam.location = ((min(n, cols) - 1) * .575 if n >= cols else (n - 1) * .575, -8, 1.6 - (rows - 1) * .675)
    cam.rotation_euler = (math.radians(82), 0, 0)
    sc.camera = cam
    for e, rot in ((3.2, (45, 0, 35)), (1.4, (60, 0, -60))):
        l = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
        l.data.energy, l.data.angle = e, .2
        l.rotation_euler = [math.radians(a) for a in rot]
        sc.collection.objects.link(l)
    sc.world = bpy.data.worlds.new("W")
    sc.world.use_nodes = True
    sc.world.node_tree.nodes["Background"].inputs[0].default_value = (.55, .62, .75, 1)
    sc.world.node_tree.nodes["Background"].inputs[1].default_value = .7
    sc.view_settings.view_transform = "Standard"
    sc.render.engine = "BLENDER_EEVEE_NEXT"
    sc.render.resolution_x, sc.render.resolution_y = 1700, int(1700 * rows * 1.35 / (cols * 1.18)) + 40
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    os.makedirs(OUT, exist_ok=True)
    strands(os.path.join(OUT, "T_Strands.png"))
    rig = build_rig()
    obs = []
    for name, k in ANIMALS.items():
        if ONLY and name not in ONLY:
            continue
        ob = build(name, k, rig)
        obs.append(ob)
        if "--export" in ARGS:
            for level in (1, 2):
                far = build(f"{name}_LOD{level}", k, rig, level)
                animal_moves.export(rig, [far], OUT, False)
                bpy.data.objects.remove(far)
        print("ANIMAL", name, len(ob.data.vertices), "verts")
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "animals.blend"))
    if "--export" in ARGS:
        animal_moves.export(rig, obs, OUT, "--no-moves" not in ARGS)
    if "--moves" in ARGS:
        animal_moves.contact_sheet(rig, obs[0], os.path.join(OUT, "moves.png"))
    elif "--preview" in ARGS:
        rig.animation_data_clear()
        for pb in rig.pose.bones:
            pb.matrix_basis = Matrix.Identity(4)
        preview(obs, os.path.join(OUT, "animals.png"))


if __name__ == "__main__":
    main()
