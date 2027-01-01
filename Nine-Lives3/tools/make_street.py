"""Models for what lies between the buildings: paving, plants, market, park and harbour. make_city.py builds and exports them.

Same rules as there: metres, vertex colours, one shape per name. make_scatter.py decides where they go.
"""
import math
import random

import numpy as np
from mathutils import Matrix, Vector, noise

KIT = {}  # Name: function that returns a finished Model
TAU = math.tau
SOIL, IRON, ROPE = (.20, .15, .11), (.10, .13, .14), (.74, .62, .44)
MUSTARD, TERRA, SEA, BLUSH, SAIL = (.87, .62, .22), (.74, .40, .27), (.17, .46, .47), (.86, .52, .46), (.93, .88, .77)


def setup(city):
    """Borrows the helpers and colours from make_city.py, which runs as the main script."""
    for k in ("Model", "SLOTS", "WOOD", "CREAM", "WHITE", "DARK", "STEEL", "CORAL", "TEAL", "PINK", "GOLD", "NAVY", "BRICK", "SAND", "OLIVE"):
        globals()[k] = city[k]


def kit(f):
    def make(name=f.__name__):
        m = Model(name)
        f(m, random.Random(name))
        return m
    KIT[f.__name__] = make
    return f


def variants(count):
    """The same model with other dice, as Name0, Name1..."""
    def deco(f):
        for i in range(count):
            def make(name=f"{f.__name__}{i}", i=i):
                m = Model(name)
                f(m, random.Random(name), i)
                return m
            KIT[f"{f.__name__}{i}"] = make
        return f
    return deco


def tone(c, r, a=.08, warm=.02):
    k = 1 + r.uniform(-a, a)
    w = r.uniform(-warm, warm)
    return (min(1, max(0, c[0] * k + w)), min(1, max(0, c[1] * k)), min(1, max(0, c[2] * k - w)))


def mix(a, b, t):
    return tuple(a[i] * (1 - t) + b[i] * t for i in range(3))


def merge(m, sub, x=0, y=0, z=0, yaw=0, s=1, pitch=0, roll=0):
    """Adds a finished model to another one, turned and moved."""
    T = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(yaw), 4, "Z") @ Matrix.Rotation(math.radians(pitch), 4, "Y") @ Matrix.Rotation(math.radians(roll), 4, "X") @ Matrix.Scale(s, 4)
    R = T.to_3x3().normalized()
    o = len(m.v)
    m.v += [tuple(T @ Vector(p)) for p in sub.v]
    at = len(m.f)
    m.f += [tuple(i + o for i in f) for f in sub.f]
    m.c += sub.c
    m.s += sub.s
    m.smooth += sub.smooth
    for k, n in sub.normals.items():
        m.normals[k + o] = tuple(R @ Vector(n))
    for k, c in sub.corners.items():
        m.corners[k + at] = c


def block(m, P, z0, z1, colour, slot, rnd, r, flat=False, tilt=0.0):
    """One worn stone: P is its four corners seen from above, anticlockwise. The edges are rounded off."""
    p = [Vector((*q, 0)) for q in P]
    lu, lv = max(.01, (p[1] - p[0]).length), max(.01, (p[3] - p[0]).length)
    dz = [r.uniform(-tilt, tilt) for _ in range(4)]
    rings = [(0, z0), (0, z1 - rnd), (rnd * .32, z1 - rnd * .3), (rnd, z1)] + ([(rnd * 2.4, z1)] if flat else [])
    v, f, c = [], [], []
    for inset, z in rings:
        a, b = inset / lu, inset / lv
        for k, (u, w) in enumerate(((a, b), (1 - a, b), (1 - a, 1 - b), (a, 1 - b))):
            q = p[0] * (1 - u) * (1 - w) + p[1] * u * (1 - w) + p[2] * u * w + p[3] * (1 - u) * w
            v.append((q.x, q.y, z + (dz[k] if z > z0 else 0)))
    for i in range(len(rings) - 1):
        for k in range(4):
            f.append((i * 4 + k, i * 4 + (k + 1) % 4, i * 4 + 4 + (k + 1) % 4, i * 4 + 4 + k))
            c.append(mix(colour, SOIL, (.55, .22, .06, 0)[i]))
    n = (len(rings) - 1) * 4
    f.append((n, n + 1, n + 2, n + 3))
    c.append(colour)
    m.add(v, f, c, slot, smooth=True)


def sheet(m, f, nu, nv, colour, slot="Cloth", t=.012):
    """Cloth: a surface f(u, v) with a front and a back. Colour may be a function of u and v."""
    g = [[Vector(f(i / nu, j / nv)) for j in range(nv + 1)] for i in range(nu + 1)]
    at = lambda i, j: g[min(max(i, 0), nu)][min(max(j, 0), nv)]
    top, back = [], []
    for i in range(nu + 1):
        for j in range(nv + 1):
            n = (at(i + 1, j) - at(i - 1, j)).cross(at(i, j + 1) - at(i, j - 1))
            n = n.normalized() * t / 2 if n.length > 1e-9 else Vector((0, 0, t / 2))
            top.append(g[i][j] + n)
            back.append(g[i][j] - n)
    q = [(i * (nv + 1) + j, (i + 1) * (nv + 1) + j, (i + 1) * (nv + 1) + j + 1, i * (nv + 1) + j + 1) for i in range(nu) for j in range(nv)]
    c = [colour((i + .5) / nu, (j + .5) / nv) for i in range(nu) for j in range(nv)] if callable(colour) else colour
    m.add(top, q, c, slot, smooth=True)
    m.add(back, [x[::-1] for x in q], c, slot, smooth=True)


def tube(m, pts, r, colour, slot="Metal", seg=8):
    """A bent pipe or rope through the points."""
    pts = [Vector(p) for p in pts]
    v, f = [], []
    side = None
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        if side is None:
            side = d.cross(Vector((0, 0, 1)) if abs(d.z) < .9 else Vector((1, 0, 0))).normalized()
        side = (side - d * side.dot(d)).normalized()
        up = d.cross(side)
        q = r(i / (len(pts) - 1)) if callable(r) else r
        v += [p + (side * math.cos(k * TAU / seg) + up * math.sin(k * TAU / seg)) * q for k in range(seg)]
    for i in range(len(pts) - 1):
        f += [(i * seg + k, i * seg + (k + 1) % seg, (i + 1) * seg + (k + 1) % seg, (i + 1) * seg + k) for k in range(seg)]
    m.add(v, f, colour, slot, smooth=True)
    n = (len(pts) - 1) * seg
    m.add(v, [tuple(range(seg))[::-1], tuple(range(n, n + seg))], colour, slot)


def ring(m, c, r, thick, colour, slot="Metal", axis="z", seg=28, small=8):
    pts = []
    for i in range(seg + 1):
        a = i * TAU / seg
        p = (math.cos(a) * r, math.sin(a) * r)
        pts.append(Vector(c) + Vector((p[0], p[1], 0) if axis == "z" else (0, p[0], p[1]) if axis == "x" else (p[0], 0, p[1])))
    tube(m, pts, thick, colour, slot, small)


# ---------------------------------------------------------------- plants
LEAF = np.array([(0, 0), (.22, .75), (.55, 1), (.85, .55), (1, 0), (.85, -.55), (.55, -1), (.22, -.75)])


def leaves(m, r, blobs, mid, dark, light, count, size, wide=.34, droop=.45, spread=.6, core=True, accents=None, normal=.6, flat=1.0):
    """Leaves over a cluster of balls. Each ball is dark underneath and light on top, which gives the crown its puffs of light and shade.

    blobs are (centre, radius). accents are (colours, share, size) for flowers or fruit-coloured leaves.
    """
    g = np.random.default_rng(r.randrange(1 << 30))
    C = np.array([tuple(c) for c, _ in blobs])
    R = np.array([q for _, q in blobs])
    pick = g.choice(len(blobs), size=int(count * 1.5), p=R ** 2 / (R ** 2).sum())
    d = g.normal(size=(len(pick), 3))
    d /= np.linalg.norm(d, axis=1)[:, None]
    far = g.uniform(.70, 1.08, len(pick))
    p = C[pick] + d * (R[pick] * far)[:, None] * (1, 1, flat)
    gap = np.linalg.norm(p[:, None] - C[None], axis=2) / R[None]
    gap[np.arange(len(pick)), pick] = 9
    keep = np.nonzero(gap.min(axis=1) > .74)[0][:count]
    p, d, pick, far = p[keep], d[keep], pick[keep], far[keep]
    n = len(p)
    up3 = np.array((0, 0, 1.))
    out = d + g.uniform(-spread, spread, (n, 3)) - up3 * droop * g.uniform(.2, 1.4, n)[:, None]
    out /= np.linalg.norm(out, axis=1)[:, None]
    side = np.cross(out, d + g.uniform(-.7, .7, (n, 3)))
    side /= np.linalg.norm(side, axis=1)[:, None] + 1e-9
    up = np.cross(side, out)
    s = size * g.uniform(.72, 1.28, n)
    crown = p - np.array(tuple(mid))
    crown /= np.linalg.norm(crown, axis=1)[:, None] + 1e-9
    N = crown * normal + d * (1 - normal) + up3 * .15
    N /= np.linalg.norm(N, axis=1)[:, None]
    lo, hi = p[:, 2].min(), p[:, 2].max()
    t = np.clip(.50 * (d[:, 2] * .5 + .5) + .32 * (p[:, 2] - lo) / max(.01, hi - lo) + .18 * (far - .7) / .38, 0, 1) ** 1.15
    col = np.array(dark)[None] * (1 - t)[:, None] + np.array(light)[None] * t[:, None]
    col *= g.uniform(.86, 1.14, n)[:, None] * np.stack([g.uniform(.95, 1.07, n), np.ones(n), g.uniform(.90, 1.06, n)], 1)
    w = np.full(n, wide)
    if accents:
        hit = g.random(n) < accents[1]
        hit &= d[:, 2] > -.35
        col[hit] = np.array(accents[0])[g.integers(0, len(accents[0]), hit.sum())] * g.uniform(.88, 1.06, hit.sum())[:, None]
        s[hit] *= accents[2]
        w[hit] = .46
    V = p[:, None] + out[:, None] * (s[:, None] * LEAF[None, :, 0])[..., None] + side[:, None] * ((s * w)[:, None] * LEAF[None, :, 1])[..., None] \
        + up[:, None] * ((s * w)[:, None] * .32 * np.abs(LEAF[None, :, 1]))[..., None]
    o = len(m.v)
    m.v += [tuple(q) for q in V.reshape(-1, 3).tolist()]
    col = np.clip(col, 0, 1).tolist()
    slot = SLOTS.index("Leaf")
    for i in range(n):
        a = o + i * 8
        m.f += [(a, a + 1, a + 2, a + 3, a + 4), (a + 4, a + 5, a + 6, a + 7, a)]
        c = (*col[i], 1.0)
        m.c += [c, c]
        m.s += [slot, slot]
        m.smooth += [True, True]
        nn = tuple(N[i])
        for k in range(8):
            m.normals[a + k] = nn
    if core:  # Something dark behind the leaves, so that the sky does not show through everywhere
        for c, q in blobs:
            m.ball(tuple(c), (q * .70, q * .70, q * .70 * flat), mix(dark, (0, 0, 0), .35), "Leaf", 10)


def crown(r, at, size, count, puff, top=1.0):
    """Puffs over the skin of an egg shape, evenly spread, plus one to fill the middle."""
    out = [(Vector(at), min(size) * .62)]
    for i in range(count):
        z = 1 - 2 * (i + .5) / count
        a = i * 2.39996 + r.uniform(-.3, .3)
        q = math.sqrt(1 - z * z)
        k = r.uniform(.60, 1.04)
        out.append((Vector((at[0] + math.cos(a) * q * size[0] * k, at[1] + math.sin(a) * q * size[1] * k, at[2] + z * size[2] * k * (top if z > 0 else 1))), puff * r.uniform(.62, 1.28)))
    return out


def trunk(m, r, pts, r0, r1, bark, blobs=(), roots=5):
    """A trunk with a flared foot, and boughs that reach into the crown."""
    pts = [Vector(p) for p in pts]
    n = 12
    path = []
    for i in range(n + 1):
        t = i / n * (len(pts) - 1)
        k = min(int(t), len(pts) - 2)
        path.append(pts[k].lerp(pts[k + 1], t - k) + Vector((r.uniform(-1, 1), r.uniform(-1, 1), 0)) * r0 * .12 * (i > 0))
    tube(m, path, lambda t: r0 + (r1 - r0) * t + r0 * .75 * max(0, 1 - t * 9) ** 2, bark, "Bark", 14)
    for k in range(roots):
        a = k * TAU / roots + r.uniform(-.3, .3)
        d = Vector((math.cos(a), math.sin(a), 0))
        tube(m, [pts[0] + d * r0 * 2.6 + Vector((0, 0, -r0 * .5)), pts[0] + d * r0 * 1.7 + Vector((0, 0, -.02)), pts[0] + d * r0 * .8 + Vector((0, 0, r0 * 1.2)), pts[0] + d * r0 * .3 + Vector((0, 0, r0 * 3.4))], lambda t: r0 * (.42 + .14 * t), bark, "Bark", 9)
    top = path[-1]
    for c, q in list(blobs)[:9]:
        a = path[r.randint(n - 4, n)]
        mid = a.lerp(c, .5) + Vector((0, 0, -.12 * (c - a).length))
        tube(m, [a, a.lerp(mid, .6), mid, c], lambda t: r1 * (.75 - .60 * t), bark, "Bark", 7)
    return top


@variants(2)
def Plane(m, r, i):
    """Street tree with a broad, layered crown high enough to walk under."""
    # Several masses at different heights, with sky between them
    blobs = [b for at, s in (((.9, .3, 5.5), (1.7, 1.6, 1.35)), ((-1.1, -.5, 4.75), (1.55, 1.7, 1.15)), ((-.1, 1.2 - 2.2 * i, 4.3), (1.6, 1.2, .95)), ((.1, -.2 + .5 * i, 6.6), (1.2, 1.3, .95))) for b in crown(r, at, s, 11, .66)]
    trunk(m, r, [(0, 0, 0), (.10, .05, 1.5), (.02, -.06, 3.0), (.05, 0, 4.0)], .17, .11, (.60, .55, .46), [blobs[k] for k in (0, 12, 24, 36, 3, 15, 27, 8, 20)])
    leaves(m, r, blobs, (0, 0, 3.9), ((.10, .21, .09), (.13, .23, .08))[i], ((.46, .58, .23), (.54, .61, .24))[i], 23000, .18)
    m.hull((0, 0, 1.4), (.34, .34, 2.8))


@kit
def Lime(m, r):
    blobs = crown(r, (0, 0, 3.9), (1.65, 1.65, 1.85), 24, .72)
    trunk(m, r, [(0, 0, 0), (-.05, .03, 1.3), (0, 0, 2.9)], .12, .08, (.44, .36, .29), blobs[1:])
    leaves(m, r, blobs, (0, 0, 3.2), (.13, .25, .10), (.58, .66, .27), 15000, .145)
    m.hull((0, 0, 1.2), (.30, .30, 2.4))


@variants(2)
def OliveTree(m, r, i):
    """Old, knotted and silvery."""
    lean = .35 if i else -.25
    pts = [(0, 0, 0), (lean * .3, .08, .5), (lean, -.05, 1.05), (lean * .8, .1, 1.6)]
    blobs = [(Vector((lean + math.cos(a) * q, math.sin(a) * q, z)), s) for a, q, z, s in [(k * TAU / 6 + r.uniform(-.3, .3), r.uniform(.75, 1.15), r.uniform(1.95, 2.55), r.uniform(.50, .68)) for k in range(6)] + [(0, .2, 2.95, .68), (2.2, .45, 3.05, .52), (4.1, .3, 2.5, .6)]]
    trunk(m, r, pts, .20, .13, (.46, .40, .33), blobs, 6)
    tube(m, [(lean * .4, .05, .55), (lean * .2 - .25, .25, 1.1), (lean - .5, .5, 1.75)], lambda t: .12 - .06 * t, (.44, .38, .31), "Wood", 9)
    leaves(m, r, blobs, (lean, 0, 1.7), (.20, .27, .17), (.64, .69, .50), 15000, .115, wide=.20, droop=.2)
    m.hull((0, 0, .8), (.4, .4, 1.6))


@variants(2)
def StonePine(m, r, i):
    """The umbrella pine of every southern harbour."""
    lean = (.55, -.35)[i]
    blobs = []
    for k in range(24):
        a, q = k * 2.39996, math.sqrt((k + .5) / 24)
        blobs.append((Vector((lean + math.cos(a) * 2.7 * q, math.sin(a) * 2.7 * q, 6.55 - .75 * q * q + r.uniform(-.12, .16))), r.uniform(.62, .84)))
    trunk(m, r, [(0, 0, 0), (lean * .15, .05, 2.0), (lean * .6, -.03, 4.2), (lean, 0, 5.4)], .20, .12, (.50, .38, .29), [blobs[k] for k in (18, 19, 20, 21, 22, 23, 12, 14, 16)])
    leaves(m, r, blobs, (lean, 0, 4.6), (.07, .18, .09), (.36, .50, .20), 21000, .20, wide=.10, droop=-.35, spread=.5, flat=.62)
    m.hull((0, 0, 1.5), (.4, .4, 3))


@variants(2)
def Cypress(m, r, i):
    H = 6.4 + 1.3 * i
    blobs = []
    for k in range(20):
        t = k / 19
        w = .62 * math.sin(math.pi * min(1, .16 + t * .86)) ** .75
        a = k * 2.4
        blobs.append((Vector((math.cos(a) * w * .16, math.sin(a) * w * .16, .55 + t * (H - .9))), max(.14, w * .82)))
    trunk(m, r, [(0, 0, 0), (0, 0, .8)], .12, .10, (.40, .32, .25), (), 4)
    leaves(m, r, blobs, (0, 0, H * .3), (.06, .16, .09), (.27, .42, .20), 15000, .15, wide=.17, droop=-1.6, spread=.3)
    m.hull((0, 0, 1.2), (.5, .5, 2.4))


@variants(2)
def Blossom(m, r, i):
    blobs = crown(r, (0, 0, 3.35), (2.0, 2.0, 1.25), 24, .74)
    trunk(m, r, [(0, 0, 0), (.12, -.05, .8), (-.08, .06, 1.6), (0, 0, 2.5)], .15, .10, (.34, .24, .21), blobs[1:])
    a, b = (((.60, .24, .36), (.97, .74, .78)), ((.66, .44, .46), (.98, .92, .88)))[i]
    leaves(m, r, blobs, (0, 0, 2.6), a, b, 16500, .135, wide=.42, droop=.1, accents=([(.42, .50, .22), (.98, .84, .86)], .12, 1.0))
    m.hull((0, 0, 1.1), (.32, .32, 2.2))


def pot(m, x, y, r0, h, colour=TERRA, soil=True):
    m.lathe((x, y, 0), [(r0 * .62, 0), (r0 * .70, h * .08), (r0 * .92, h * .62), (r0 * .98, h * .84), (r0 * 1.12, h * .86), (r0 * 1.14, h * .97), (r0 * 1.05, h), (r0 * .92, h * .95)], colour, "Plaster", 24)
    if soil:
        m.cyl((x, y, h * .80), (x, y, h * .90), r0 * .97, colour=SOIL, slot="Soil", seg=20)


@kit
def Lemon(m, r):
    """A lemon tree in a clay pot."""
    pot(m, 0, 0, .30, .50)
    trunk(m, r, [(0, 0, .42), (.03, 0, .8), (0, .02, 1.15)], .035, .025, (.42, .33, .25), (), 0)
    blobs = crown(r, (0, 0, 1.52), (.42, .42, .40), 12, .24)
    leaves(m, r, blobs, (0, 0, 1.3), (.10, .23, .08), (.40, .56, .18), 2600, .10)
    for _ in range(15):
        d = Vector((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, .7))).normalized()
        m.ball(Vector((0, 0, 1.50)) + d * r.uniform(.50, .58), (.040, .040, .052), (.96, .78, .16), "Paint", 10)


@variants(3)
def PotPlant(m, r, i):
    c = (TERRA, (.30, .50, .52), (.88, .82, .72))[i]
    pot(m, 0, 0, (.24, .28, .22)[i], (.40, .36, .48)[i], c)
    h = (.40, .36, .48)[i]
    if i == 0:  # Geraniums
        leaves(m, r, [(Vector((math.cos(a) * .15, math.sin(a) * .15, h + .14)), .17) for a in (0, 1.6, 3.1, 4.7)] + [(Vector((0, 0, h + .26)), .18)], (0, 0, h), (.12, .26, .10), (.42, .58, .24), 700, .085, wide=.5, accents=([(.86, .20, .17), (.93, .32, .26)], .34, .9))
    elif i == 1:  # Big blades
        for k in range(26):
            a, L = k * 2.4, r.uniform(.45, .8)
            d = Vector((math.cos(a), math.sin(a), 0))
            s = Vector((-d.y, d.x, 0))
            pts = [Vector((0, 0, h * .9)) + d * L * .62 * t + Vector((0, 0, L * (1.25 * t - .55 * t * t))) for t in (0, .3, .6, .85, 1)]
            ws = (.012, .036, .034, .018, 0)
            g = mix((.14, .30, .13), (.46, .60, .26), r.random())
            for q in range(4):
                m.add([pts[q] - s * ws[q], pts[q] + s * ws[q], pts[q + 1] + s * ws[q + 1], pts[q + 1] - s * ws[q + 1]], [(0, 1, 2, 3)], g, "Leaf", smooth=True, normal=(d * .5 + Vector((0, 0, 1))).normalized())
    else:  # A clipped ball
        m.cyl((0, 0, h * .8), (0, 0, h + .2), .025, colour=(.42, .33, .25), slot="Wood")
        leaves(m, r, [(Vector((0, 0, h + .42)), .29)], (0, 0, h + .2), (.10, .24, .10), (.38, .54, .22), 1500, .062, droop=0, spread=.35)


@kit
def Hedge(m, r):
    """Clipped box hedge, two metres of it."""
    blobs = [(Vector((-.9 + .2 * k, y, z)), .27) for k in range(10) for y in (-.13, .13) for z in (.22, .50, .74)]
    leaves(m, r, blobs, (0, 0, .1), (.08, .20, .09), (.34, .50, .20), 6500, .075, droop=0, spread=.35, normal=.35)


@variants(3)
def Shrub(m, r, i):
    """Hydrangea, oleander and a plain glossy bush."""
    n = 7
    blobs = [(Vector((math.cos(k * 2.4) * .34, math.sin(k * 2.4) * .34, .30 + .12 * (k % 3))), r.uniform(.26, .36)) for k in range(n)] + [(Vector((0, 0, .62)), .34)]
    leaves(m, r, blobs, (0, 0, .1), (.09, .22, .10), (.42, .57, .23), 2400, .12, wide=.42, accents=(None, ([(.93, .45, .55), (.97, .80, .80)], .26, .95), None)[i])
    if i == 0:
        for k in range(17):
            d = Vector((r.gauss(0, 1), r.gauss(0, 1), abs(r.gauss(0, .9)) + .25)).normalized()
            c = r.choice([(.48, .56, .88), (.62, .55, .86), (.86, .60, .78), (.70, .76, .93)])
            leaves(m, r, [(Vector((0, 0, .42)) + d * .50, .10)], Vector((0, 0, .42)) + d * .3, mix(c, (.2, .2, .3), .35), c, 110, .042, wide=.55, droop=0, core=False)


def blades(m, r, x0, x1, y0, y1, count, tall, colours, lean=.45, width=.010):
    """Single blades of grass, thick enough to read as a lawn or a meadow."""
    for _ in range(count):
        x, y, a, h = r.uniform(x0, x1), r.uniform(y0, y1), r.uniform(0, TAU), tall * r.uniform(.55, 1.2)
        d = Vector((math.cos(a), math.sin(a), 0)) * h * r.uniform(.1, lean)
        s = Vector((-math.sin(a), math.cos(a), 0)) * width * r.uniform(.7, 1.3)
        b = Vector((x, y, 0))
        c = tone(r.choice(colours), r, .12)
        dark = mix(c, (.06, .14, .04), .5)
        up = Vector((0, 0, 1))
        m.add([b - s, b + s, b + d * .35 + s * .8 + up * h * .55, b + d * .35 - s * .8 + up * h * .55, b + d + up * h], [(0, 1, 2, 3), (3, 2, 4)], [dark, c], "Leaf", smooth=True, normal=(d * .8 + up).normalized())


@variants(3)
def Turf(m, r, i):
    """A square of lawn, 2 by 2 metres."""
    blades(m, r, -1.05, 1.05, -1.05, 1.05, 1900, (.085, .105, .12)[i], [(.36, .52, .17), (.44, .58, .22), (.30, .46, .15), (.52, .60, .26)])
    for _ in range((0, 9, 20)[i]):
        p = Vector((r.uniform(-1, 1), r.uniform(-1, 1), .11 + r.uniform(0, .04)))
        c = r.choice([(.97, .95, .90), (.97, .95, .90), (.96, .80, .24)])
        for k in range(6):
            a = k * TAU / 6
            e, s = Vector((math.cos(a), math.sin(a), .25)) * .034, Vector((-math.sin(a), math.cos(a), 0)) * .012
            m.add([p, p + e * .6 + s, p + e, p + e * .6 - s], [(0, 1, 2, 3)], c, "Leaf", smooth=True, normal=Vector((0, 0, 1)))
        m.ball(p + Vector((0, 0, .005)), .010, (.93, .70, .16), "Leaf", 6)


@variants(3)
def Meadow(m, r, i):
    """A drift of taller flowers: lavender, poppies and daisies, or mixed cottage flowers."""
    blades(m, r, -.62, .62, -.42, .42, 420, .34, [(.36, .50, .20), (.46, .56, .26), (.28, .42, .18)], .5, .009)
    for _ in range((130, 46, 60)[i]):
        x, y, h = r.uniform(-.6, .6), r.uniform(-.4, .4), r.uniform(.30, .56)
        q = Vector((x + r.uniform(-.06, .06), y + r.uniform(-.06, .06), h))
        m.cyl((x, y, 0), q, .004, colour=(.36, .48, .22), slot="Leaf", seg=4)
        if i == 0:
            for k in range(9):
                a = k * 2.4
                p = q + Vector((0, 0, -.12 + k * .017))
                e = Vector((math.cos(a), math.sin(a), .7)) * .026
                s = Vector((-math.sin(a), math.cos(a), 0)) * .012
                m.add([p, p + e * .6 + s, p + e, p + e * .6 - s], [(0, 1, 2, 3)], tone((.50, .42, .74), r, .15), "Leaf", smooth=True, normal=Vector((e.x * 20, e.y * 20, 1)).normalized())
        else:
            c = r.choice([(.85, .20, .14), (.88, .28, .18), (.97, .94, .88)] if i == 1 else [(.93, .52, .60), (.95, .76, .34), (.96, .92, .88), (.62, .50, .82)])
            L = r.uniform(.045, .065)
            for k in range(7):
                a = k * TAU / 7
                e, s = Vector((math.cos(a), math.sin(a), .5)) * L, Vector((-math.sin(a), math.cos(a), 0)) * L * .38
                m.add([q, q + e * .6 + s, q + e, q + e * .6 - s], [(0, 1, 2, 3)], tone(c, r, .08), "Leaf", smooth=True, normal=Vector((e.x * 6, e.y * 6, 1)).normalized())
            m.ball(q + Vector((0, 0, .012)), .013, (.30, .22, .12) if c[1] < .4 else (.92, .70, .18), "Leaf", 6)


@kit
def Weeds(m, r):
    """What grows where the wall meets the pavement: 1.6 metres."""
    for _ in range(16):
        x, y = r.uniform(-.8, .8), r.uniform(0, .10)
        blades(m, r, x - .03, x + .03, y - .02, y + .03, r.randint(5, 12), r.uniform(.06, .19), [(.38, .50, .20), (.50, .56, .28), (.30, .42, .18)], .8, .006)
    for _ in range(5):
        p = Vector((r.uniform(-.8, .8), r.uniform(.02, .10), .10))
        m.ball(p, .014, r.choice([(.95, .82, .30), (.96, .94, .90)]), "Leaf", 6)


@variants(2)
def Fallen(m, r, i):
    """Leaves or petals that the wind has gathered."""
    cs = ([(.62, .56, .20), (.50, .54, .20), (.70, .46, .18), (.44, .50, .20)], [(.96, .72, .77), (.97, .84, .84)])[i]
    for _ in range((95, 210)[i]):
        a, q = r.uniform(0, TAU), abs(r.gauss(0, .75))
        L = r.uniform(.05, .09) if i == 0 else r.uniform(.022, .034)
        p, b = Vector((math.cos(a) * q, math.sin(a) * q * .8, .006)), r.uniform(0, TAU)
        e, s = Vector((math.cos(b), math.sin(b), 0)) * L, Vector((-math.sin(b), math.cos(b), 0)) * L * .36
        z = Vector((0, 0, L * .30))
        m.add([p, p + e * .5 + s + z * .6, p + e + z * r.random(), p + e * .5 - s + z * .6], [(0, 1, 2, 3)], tone(r.choice(cs), r, .12), "Leaf", smooth=True, normal=Vector((0, 0, 1)))


@variants(2)
def Climber(m, r, i):
    """Bougainvillea or ivy against a wall that faces +X: 2.6 wide, 4 high."""
    blobs = []
    for k in range(62):
        t = r.random()
        w = 1.25 * (.30 + .70 * math.sin(math.pi * min(1, .10 + .75 * t)))
        blobs.append((Vector((r.uniform(.02, .16), r.uniform(-w, w), .15 + t * 3.8)), r.uniform(.17, .32)))
    for k in range(4):
        y = r.uniform(-.25, .25)
        tube(m, [(.06, y, 0), (.05, y * 1.8, .9), (.05, y * 3, 2.0), (.04, y * 4, 3.0)], lambda t: .035 - .022 * t, (.38, .29, .22), "Wood", 7)
    acc = ([(.80, .22, .46), (.88, .34, .54), (.74, .18, .42)], .55, 1.0) if i == 0 else None
    leaves(m, r, blobs, (-1.4, 0, 1.6), ((.12, .25, .10), (.07, .19, .08))[i], ((.44, .58, .22), (.34, .50, .19))[i], 7000, .105, wide=.44, core=False, accents=acc)


@kit
def Trailer(m, r):
    """Hangs over the edge of a wall or balcony: 1.6 wide."""
    blobs = [(Vector((.05 + r.uniform(0, .10), r.uniform(-.75, .75), -r.random() ** 1.6 * .9)), r.uniform(.10, .19)) for _ in range(30)]
    leaves(m, r, blobs, (-.6, 0, -.2), (.10, .24, .10), (.44, .58, .24), 1700, .085, wide=.42, core=False, accents=([(.93, .45, .50), (.97, .85, .82)], .14, 1.0))


@kit
def Reeds(m, r):
    blades(m, r, -.45, .45, -.35, .35, 190, 1.15, [(.40, .52, .22), (.52, .58, .28), (.32, .44, .20)], .28, .014)
    for _ in range(9):
        x, y, h = r.uniform(-.35, .35), r.uniform(-.25, .25), r.uniform(.95, 1.35)
        m.cyl((x, y, 0), (x, y, h), .006, colour=(.46, .50, .26), slot="Leaf", seg=5)
        m.cyl((x, y, h - .16), (x, y, h), .020, colour=(.38, .24, .14), slot="Cloth", seg=8)


# ---------------------------------------------------------------- the ground
COBBLE = [(.50, .47, .43), (.56, .52, .46), (.45, .43, .41), (.61, .55, .47), (.52, .46, .40), (.42, .41, .42), (.58, .50, .43)]


def fan(y, a=.16, w=1.25):
    """The arched courses of old European streets."""
    t = (y / w) % 1
    return a * 4 * t * (1 - t)


def setts(m, r, L, W, long=.192, deep=.125, top=0.0, colours=COBBLE, arch=True, bay=False):
    """Rows of small stones across a road. Tiles interlock: a row's last stone reaches into the next tile's gap."""
    m.quad([(-L / 2, -W / 2, top - .030), (L / 2, -W / 2, top - .030), (L / 2, W / 2, top - .030), (-L / 2, W / 2, top - .030)], (.20, .18, .14), "Roof")
    rows, n = round(L / deep), round(W / long)
    long, deep = W / n, L / rows
    f = (lambda y: fan(y + W / 2)) if arch else (lambda y: 0)
    for i in range(rows):
        shift = long / 2 if i % 2 else 0
        cut = [k * long + (r.uniform(-.16, .16) * long if 0 < k < n else 0) for k in range(n + 1)]
        for k in range(n):
            y0, y1 = -W / 2 + cut[k] + shift + .005, -W / 2 + cut[k + 1] + shift - .005
            if y1 > W / 2 + .01:
                y1 = W / 2 - .004  # The outer edge stays straight
            x0, x1 = -L / 2 + i * deep + .005, -L / 2 + (i + 1) * deep - .005
            if y1 - y0 < .03:
                continue
            old = r.random() < .012
            c = tone(r.choice(colours), r, .10)
            if bay and i in (0, 1):
                c = tone((.86, .84, .78), r, .06)
            block(m, [(x0 + f(y0), y0), (x1 + f(y0), y0), (x1 + f(y1), y1), (x0 + f(y1), y1)], top - .034, top + r.uniform(-.007, .003) - (.016 if old else 0), c, "Roof", .013, r, tilt=.0022)
        if i % 2:  # The half stone that the shift leaves open
            x0, x1 = -L / 2 + i * deep + .005, -L / 2 + (i + 1) * deep - .005
            y0, y1 = -W / 2 + .004, -W / 2 + shift - .005
            block(m, [(x0 + f(y0), y0), (x1 + f(y0), y0), (x1 + f(y1), y1), (x0 + f(y1), y1)], top - .034, top + r.uniform(-.007, .003), tone(r.choice(colours), r, .10), "Roof", .013, r, tilt=.002)


@variants(3)
def Setts(m, r, i):
    setts(m, r, 5, 5)


@variants(2)
def Gutter(m, r, i):
    """The cobbled strip along an asphalt road where cars park. Pale stones mark off the bays."""
    setts(m, r, 5, 2.1, arch=False, bay=i == 1, colours=COBBLE[:3] + COBBLE[5:6])


FLAG = [(.70, .64, .55), (.66, .61, .54), (.74, .67, .57), (.62, .58, .53), (.72, .62, .52), (.67, .64, .60)]


def flags(m, r, x0, x1, y0, y1, courses, top, wrap, colours=FLAG, lengths=(.55, 1.05)):
    """Courses of flagstones, each starting a little further along than the last."""
    total = sum(courses)
    y = y0
    for k, h in enumerate(courses):
        h = h * (y1 - y0) / total
        off = (wrap * ((k * .37) % 1)) if wrap else 0
        x, end = x0 + off, x1 + off
        while x < end - .01:
            L = r.uniform(*lengths)
            if end - x - L < lengths[0] * .8:
                L = end - x
            c = tone(r.choice(colours), r, .07)
            block(m, [(x + .006, y + .006), (x + L - .006, y + .006), (x + L - .006, y + h - .006), (x + .006, y + h - .006)], top - .045, top + r.uniform(-.006, .004), c, "Roof", .012, r, flat=True, tilt=.003)
            x += L
        y += h


def kerb(m, r, x0, x1, y, top, foot):
    x = x0
    while x < x1 - .01:
        L = r.uniform(.8, 1.15)
        if x1 - x - L < .6:
            L = x1 - x
        z = top + r.uniform(-.004, .006)
        block(m, [(x + .004, y), (x + L - .004, y), (x + L - .004, y + .27), (x + .004, y + .27)], foot, z, tone((.68, .66, .62), r, .08), "Roof", .028, r, flat=True, tilt=.002)
        x += L


@variants(3)
def Walk(m, r, i):
    """Five metres of pavement, three deep. The kerb is on the +Y side, the buildings on the other."""
    m.quad([(-2.5, -1.5, -.030), (2.5, -1.5, -.030), (2.5, 1.45, -.030), (-2.5, 1.45, -.030)], (.26, .23, .18), "Roof")
    flags(m, r, -2.5, 2.5, -1.5, 1.23, (.62, .50, .68, .46, .50), 0, 1.0)
    kerb(m, r, -2.5, 2.5, 1.24, .004, -.19)


@kit
def WalkCorner(m, r):
    """The corner of a pavement, 3 by 3 metres, with kerbs on the +X and +Y sides."""
    m.quad([(-1.5, -1.5, -.030), (1.40, -1.5, -.030), (1.40, 1.40, -.030), (-1.5, 1.40, -.030)], (.26, .23, .18), "Roof")
    flags(m, r, -1.5, 1.23, -1.5, 1.23, (.62, .50, .68, .46, .50), 0, 0)
    kerb(m, r, -1.5, 1.08, 1.24, .004, -.19)
    side = Model("k")
    kerb(side, r, -1.08, 1.5, 1.24, .004, -.19)
    merge(m, side, yaw=-90)
    n, pts = 7, []
    for i in range(n + 1):  # The rounded stone at the corner itself
        a = i * math.pi / 2 / n
        pts.append((1.09 + math.cos(a) * .42, 1.09 + math.sin(a) * .42))
    poly = [(1.09, 1.09)] + pts
    m.add([(*p, .004) for p in poly] + [(*p, -.19) for p in pts], [tuple(range(len(poly)))] + [(1 + i, len(poly) + i, len(poly) + i + 1, 2 + i) for i in range(n)], (.68, .66, .62), "Roof")


def plaza(m, r, colours, border):
    """Four by four metres of square paving, framed by darker stones."""
    m.quad([(-2, -2, -.030), (2, -2, -.030), (2, 2, -.030), (-2, 2, -.030)], (.26, .22, .17), "Roof")
    b = .20
    flags(m, r, -2 + b, 2, -2 + b, 2, (.60, .46, .68, .52, .74, .46, .34), 0, 0, colours, (.45, .95))
    for k in range(20):
        for (x, y) in ((-2 + k * .2, -2), (-2, -2 + k * .2)):
            if k or x == -2:
                block(m, [(x + .005, y + .005), (x + .195, y + .005), (x + .195, y + .195), (x + .005, y + .195)], -.045, r.uniform(-.006, .002), tone(r.choice(border), r, .08), "Roof", .013, r, tilt=.002)


@variants(2)
def Plaza(m, r, i):
    plaza(m, r, [(.76, .64, .50), (.72, .58, .46), (.79, .68, .54), (.70, .60, .50), (.74, .56, .43)], [(.52, .36, .28), (.56, .40, .30), (.47, .34, .28)])


@kit
def PlazaPale(m, r):
    plaza(m, r, [(.80, .75, .66), (.76, .72, .65), (.83, .78, .69), (.74, .70, .64)], [(.46, .47, .48), (.42, .43, .45)])


@variants(3)
def Patch(m, r, i):
    """Asphalt that somebody mended once."""
    w, d = ((1.2, .8), (2.2, 1.1), (.8, 2.6))[i]
    n = 18
    pts = [Vector((w * .5 * max(-1, min(1, 1.35 * math.cos(k * TAU / n))), d * .5 * max(-1, min(1, 1.35 * math.sin(k * TAU / n))), 0)) * r.uniform(.94, 1.05) for k in range(n)]
    m.add([p * 1.02 for p in pts] + [p * .97 + Vector((0, 0, .008)) for p in pts], [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)] + [tuple(range(n, 2 * n))], (.21, .21, .23), "Asphalt", smooth=False)


@variants(3)
def Crack(m, r, i):
    """A crack in the road, drawn as a thin dark ribbon with side branches."""
    def run(p, a, L, w):
        k = 0
        while L > 0 and k < 40:
            s = r.uniform(.06, .16)
            a += r.uniform(-.55, .55)
            q = p + Vector((math.cos(a), math.sin(a), 0)) * s
            n = Vector((-math.sin(a), math.cos(a), 0))
            w2 = max(.002, w * r.uniform(.7, 1.15))
            m.add([p - n * w, p + n * w, q + n * w2, q - n * w2], [(0, 3, 2, 1)], (.10, .10, .11), "Rubber")
            if r.random() < .14 and w > .005:
                run(q, a + r.choice((-1, 1)) * r.uniform(.7, 1.3), L * .45, w * .55)
            p, w, L, k = q, max(.003, w2 * .985), L - s, k + 1
    for _ in range(1 + i):
        run(Vector((r.uniform(-1.4, -.8), r.uniform(-.6, .6), .006)), r.uniform(-.4, .4), r.uniform(1.8, 3.0), .011)


@kit
def Manhole(m, r):
    c = (.27, .26, .26)
    m.cyl((0, 0, -.03), (0, 0, .006), .40, colour=(.36, .35, .34), slot="Concrete", seg=36)
    m.cyl((0, 0, -.02), (0, 0, .010), .345, colour=c, slot="Metal", seg=36)
    ring(m, (0, 0, .010), .315, .010, c, seg=36, small=6)
    for a in range(12):
        t = a * TAU / 12
        for q in (.10, .19, .27):
            m.box((math.cos(t) * q, math.sin(t) * q, .013), (.055, .024, .008), c, "Metal", .003, yaw=math.degrees(t))


@kit
def Drain(m, r):
    m.box((0, 0, -.02), (.62, .40, .05), (.42, .41, .39), "Concrete", .012)
    m.box((0, 0, -.002), (.52, .30, .024), (.05, .05, .05), "Rubber", .003)
    for k in range(9):
        m.box((-.224 + k * .056, 0, .009), (.022, .30, .012), (.24, .23, .23), "Metal", .003)


@kit
def TreePit(m, r):
    """The iron grate round the foot of a street tree."""
    c = (.17, .17, .17)
    m.box((0, 0, -.01), (1.30, 1.30, .04), SOIL, "Soil", .004)
    for s in (-1, 1):
        m.box((s * .63, 0, .012), (.07, 1.33, .03), c, "Metal", .006)
        m.box((0, s * .63, .012), (1.33, .07, .03), c, "Metal", .006)
    ring(m, (0, 0, .014), .27, .016, c, seg=28, small=6)
    for k in range(28):
        a = k * TAU / 28
        d = Vector((math.cos(a), math.sin(a), 0))
        far = .61 / max(abs(d.x), abs(d.y))
        m.cyl(d * .27 + Vector((0, 0, .014)), d * far + Vector((0, 0, .014)), .011, colour=c, seg=5)
    blades(m, r, -.24, .24, -.24, .24, 40, .10, [(.38, .50, .20), (.46, .54, .26)], .7, .006)


@variants(3)
def Verge(m, r, i):
    """A bed that pushes the kerb out into the parking strip: 4.4 long, 1.9 wide, the street on the +Y side."""
    L, W, q = 4.4, 1.9, .55
    path = [(-L / 2, -W / 2), (L / 2, -W / 2)]
    for cx, a0 in ((L / 2 - q, 0), (-L / 2 + q, 90)):
        path += [(cx + math.cos(math.radians(a0 + k * 15)) * q, W / 2 - q + math.sin(math.radians(a0 + k * 15)) * q) for k in range(7)]
    m.add([(*p, .10) for p in path], [tuple(range(len(path)))], SOIL, "Soil")
    for k in range(1, len(path)):
        a, b = Vector((*path[k], 0)), Vector((*path[(k + 1) % len(path)], 0))
        n = max(1, round((b - a).length / .55))
        for j in range(n):
            p, s = a.lerp(b, j / n), a.lerp(b, (j + 1) / n)
            t = (s - p).normalized()
            inn = Vector((-t.y, t.x, 0)) * .15
            block(m, [(p + t * .004)[:2], (s - t * .004)[:2], (s - t * .004 + inn)[:2], (p + t * .004 + inn)[:2]], -.06, .155 + r.uniform(-.004, .004), tone((.68, .66, .62), r, .08), "Roof", .022, r)
    green = ((.09, .22, .10), (.42, .57, .23))
    for k in range(14):  # Low bushes, something in bloom between them
        x, y0 = -1.75 + (k % 7) * .58, (-.48, .22)[k // 7]
        blobs = [(Vector((x + r.uniform(-.14, .14), y0 + r.uniform(-.16, .16), .20 + r.uniform(0, .14))), r.uniform(.20, .31)) for _ in range(3)]
        acc = (([(.95, .92, .88), (.93, .60, .66)], .22, .9), ([(.92, .68, .22), (.95, .86, .60)], .20, .9), ([(.60, .50, .82), (.80, .74, .94)], .26, .9))[i]
        leaves(m, r, blobs, (x, 0, 0), *green, 420, .095, wide=.4, accents=acc if k % 2 else None)
    blades(m, r, -L / 2 + .3, L / 2 - .3, -W / 2 + .1, W / 2 - .28, 420, .26, [(.42, .54, .22), (.54, .60, .30), (.32, .46, .19)], .6, .008)
    for q in range(3):
        sub = Model("s")
        blades(sub, r, -.10, .10, -.10, .10, 80, .62, [(.60, .62, .34), (.70, .66, .40), (.48, .56, .28)], .55, .006)
        merge(m, sub, -1.5 + q * 1.5 + r.uniform(-.2, .2), r.uniform(.1, .4), .08)


# ---------------------------------------------------------------- overhead
def sag(x, half, drop):
    return -drop * (1 - (x / half) ** 2)


@kit
def Festoon(m, r):
    """A string of warm bulbs, 16 metres from end to end along X."""
    tube(m, [(-8 + k * .5, 0, sag(-8 + k * .5, 8, .95)) for k in range(33)], .010, (.08, .08, .08), "Rubber", 5)
    for k in range(23):
        x = -7.55 + k * .686
        z = sag(x, 8, .95)
        m.cyl((x, 0, z - .07), (x, 0, z), .020, colour=(.10, .10, .10), slot="Rubber", seg=8)
        m.ball((x, 0, z - .115), (.046, .046, .060), (1, .80, .48), "Lamp", 10)


@variants(2)
def Bunting(m, r, i):
    cs = ([SAIL, BLUSH, SEA, MUSTARD], [SAIL, (.42, .55, .66), SAIL, TERRA])[i]
    tube(m, [(-8 + k * .5, 0, sag(-8 + k * .5, 8, 1.1)) for k in range(33)], .008, (.85, .80, .70), "Cloth", 5)
    for k in range(38):
        x = -7.6 + k * .41
        z, a = sag(x, 8, 1.1), r.uniform(-.35, .35)
        d = Vector((0, math.sin(a), -math.cos(a)))
        w = Vector((.135, 0, sag(x + .135, 8, 1.1) - z))
        tip = d * .34 + Vector((r.uniform(-.02, .02), 0, 0))
        c = tone(cs[k % 4], r, .06)
        p = Vector((x, 0, z))
        sheet(m, lambda u, v: p + w * (2 * u - 1) * (1 - v) + tip * v + Vector((0, math.sin(v * 3) * .02, 0)), 1, 3, c, t=.006)


@kit
def Wires(m, r):
    """Two power lines across a street."""
    for y, d in ((0, .55), (.32, .75)):
        tube(m, [(-8 + k, y, sag(-8 + k, 8, d)) for k in range(17)], .009, (.07, .07, .08), "Rubber", 5)


def garment(m, r, x, z, kind, c):
    y = 0
    if kind == "sheet":
        w, h = r.uniform(.8, 1.1), r.uniform(.8, 1.05)
        f = r.uniform(0, 6)
        stripe = r.random() < .5
        sheet(m, lambda u, v: (x + w * (u - .5), .05 * math.sin(u * 9 + f) * (.3 + v), z - h * v), 12, 6, (lambda u, v: c if int(u * 8) % 2 or not stripe else SAIL), t=.008)
        return w
    if kind == "shirt":
        w, h = .46, .62
        out = [(-.5, 0), (.5, 0), (.5, 1), (-.5, 1)]
        sheet(m, lambda u, v: (x + w * (u - .5) * (1 + .1 * v), .05 * math.sin(u * 5) * v, z - h * v), 6, 5, c, t=.05)
        for s in (-1, 1):
            sheet(m, lambda u, v: (x + s * (w * .5 + .24 * u - .05), .02, z - .02 - .30 * u - .19 * v), 3, 2, c, t=.045)
        return w + .4
    w, h = .16, .30  # A sock
    sheet(m, lambda u, v: (x + w * (u - .5) * .8 + .07 * max(0, v - .6), .01, z - h * v), 3, 5, c, t=.03)
    return w


@variants(2)
def Laundry(m, r, i):
    """Washing on a line, 5 metres along X."""
    tube(m, [(-2.5 + k * .25, 0, sag(-2.5 + k * .25, 2.5, .16)) for k in range(21)], .007, (.88, .84, .76), "Cloth", 5)
    x = -2.2
    while x < 2.0:
        k = r.choice(["sheet", "shirt", "shirt", "sock", "sock", "sheet"])
        c = tone(r.choice([SAIL, BLUSH, (.52, .66, .74), MUSTARD, SEA, WHITE, (.72, .46, .40), (.62, .66, .52)]), r, .06)
        half = {"sheet": .5, "shirt": .4, "sock": .1}[k]
        x += half
        z = sag(x, 2.5, .16) - .01
        garment(m, r, x, z, k, c)
        for s in (-.6, .6):
            m.box((x + half * s * .7, 0, z + .005), (.014, .02, .07), WOOD, "Wood", .003)
        x += half + r.uniform(.05, .14)


@kit
def Pole(m, r):
    """A power pole against the back of a pavement."""
    m.cyl((0, 0, 0), (0, 0, 8.4), .13, .095, (.36, .27, .20), "Wood", 14)
    for z, w in ((7.9, 1.9), (7.2, 1.3)):
        m.box((0, 0, z), (.10, w, .12), (.38, .29, .21), "Wood", .012)
        for y in np.linspace(-w / 2 + .1, w / 2 - .1, 4):
            m.lathe((0, y, z + .06), [(.02, 0), (.05, .02), (.035, .06), (.05, .09), (.02, .14)], (.42, .60, .56), "Paint", 12)
    m.cyl((.26, 0, 5.9), (.26, 0, 6.7), .19, colour=(.46, .48, .48), slot="Metal")
    m.box((.14, 0, 1.55), (.03, .30, .42), SAIL, "Cloth", .004)
    m.box((.135, .04, 1.95), (.02, .26, .34), BLUSH, "Cloth", .004, rot=(4, 0, 0))
    for k in range(9):
        s = 1 if k % 2 else -1
        m.cyl((0, s * .10, 2.6 + k * .42), (0, s * .24, 2.6 + k * .42), .012, colour=STEEL, seg=6)
    m.hull((0, 0, 2.0), (.28, .28, 4.0))


@variants(4)
def Sign(m, r, i):
    """A painted board on an iron bracket. The wall is at x = 0."""
    m.box((.02, 0, .10), (.03, .12, .62), IRON, "Metal", .01)
    tube(m, [(0, 0, .34), (.5, 0, .36), (1.0, 0, .34)], .017, IRON, seg=8)
    tube(m, [(.02, 0, -.12), (.18, 0, -.02), (.34, 0, .16), (.52, 0, .33)], .012, IRON, seg=8)
    ring(m, (.20, 0, .20), .09, .009, IRON, axis="y", seg=20, small=6)
    for x in (.34, .86):
        m.cyl((x, 0, .34), (x, 0, .20), .007, colour=IRON, seg=5)
    c = [SEA, TERRA, MUSTARD, (.36, .24, .32)][i]
    n, w, h = 28, .40, .29
    P = [(.60 + w * math.copysign(abs(math.cos(k * TAU / n)) ** .7, math.cos(k * TAU / n)), -.09 + h * math.copysign(abs(math.sin(k * TAU / n)) ** .7, math.sin(k * TAU / n))) for k in range(n)]
    for s, sc, t, col in ((1, 1, .022, mix(c, (0, 0, 0), .45)), (1, .90, .029, c)):
        F = [(.60 + (x - .60) * sc, -t, -.09 + (z + .09) * sc) for x, z in P]
        B = [(x, t, z) for x, _, z in F]
        m.add(F + B, [tuple(range(n)), tuple(range(n, 2 * n))[::-1]] + [(k, n + k, n + (k + 1) % n, (k + 1) % n) for k in range(n)], col, "Paint" if sc < 1 else "Wood")
    for y in (-.034, .034):  # The picture on both sides
        if i == 0:
            m.ball((.57, y, -.09), (.17, .012, .085), SAIL, "Paint", 18)
            m.add([(.72, y, -.09), (.84, y, .0), (.84, y, -.18)], [(0, 1, 2), (2, 1, 0)], SAIL, "Paint")
        elif i == 1:
            m.box((.58, y, -.11), (.24, .014, .20), SAIL, "Paint", .02)
            ring(m, (.73, y, -.11), .06, .014, SAIL, "Paint", "y", 18, 6)
        elif i == 2:
            m.box((.60, y, -.09), (.28, .016, .055), SAIL, "Paint", .01)
            for sx in (-1, 1):
                for sz in (-1, 1):
                    m.ball((.60 + sx * .15, y, -.09 + sz * .036), (.05, .012, .05), SAIL, "Paint", 12)
        else:
            m.ball((.60, y, -.09), (.15, .012, .15), BLUSH, "Paint", 22)
            for k in range(-2, 3):
                m.box((.60, y * 1.25, -.09 + k * .05), (.26 - abs(k) * .05, .010, .010), SAIL, "Paint", .002)


# ---------------------------------------------------------------- the market
def crate(m, x, y, z, w=.56, d=.38, h=.21, c=(.66, .50, .33), r=None):
    """An open slatted box."""
    m.box((x, y, z + .012), (w - .02, d - .02, .02), mix(c, (0, 0, 0), .3), "Wood", .003)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.box((x + sx * (w / 2 - .02), y + sy * (d / 2 - .02), z + h / 2), (.036, .036, h), c, "Wood", .004)
        for k in (.27, .74):
            m.box((x + sx * w / 2, y, z + h * k), (.014, d, h * .36), tone(c, r, .1) if r else c, "Wood", .004)
    for sy in (-1, 1):
        for k in (.27, .74):
            m.box((x, y + sy * d / 2, z + h * k), (w, .014, h * .36), tone(c, r, .1) if r else c, "Wood", .004)


PRODUCE = {
    "Tomato": ((.80, .17, .10), (.045, .045, .038)), "Orange": ((.95, .52, .12), (.048, .048, .046)), "Lemons": ((.96, .80, .20), (.040, .052, .040)), "Apple": ((.56, .68, .20), (.045, .045, .043)),
    "Plum": ((.36, .16, .30), (.034, .038, .034)), "Aubergine": ((.27, .11, .24), (.050, .115, .050)), "Pepper": ((.86, .62, .14), (.045, .060, .042)), "Carrot": ((.92, .46, .14), (.022, .110, .022)),
    "Potatoes": ((.72, .56, .36), (.045, .060, .038)), "Fish": ((.62, .72, .78), (.040, .150, .030)), "Bread": ((.80, .56, .28), (.055, .160, .045)), "Cabbage": ((.52, .66, .30), (.095, .095, .085))}


def heap(m, r, x, y, z, w, d, kind):
    """A mound of one kind of thing, higher in the middle."""
    c, s = PRODUCE[kind]
    if kind == "Fish":  # On crushed ice
        m.box((x, y, z), (w, d, .10), (.88, .94, .97), "Paint", .03)
        z += .02
    n = int(w * d * 1.35 / (s[0] * s[1] * 4)) + 3
    for k in range(int(n * 1.5)):
        u, v = r.uniform(-1, 1), r.uniform(-1, 1)
        px, py = x + u * (w / 2 - s[0]), y + v * max(0, d / 2 - s[1])
        pz = z + .05 + .07 * (1 - max(abs(u), abs(v)) ** 2) + r.uniform(-.015, .015)
        col = tone(c, r, .13, .03)
        if kind == "Cabbage":
            sub = Model("c")
            leaves(sub, r, [(Vector((0, 0, 0)), .085)], (0, 0, -.1), mix(c, (.1, .2, .05), .4), c, 46, .11, wide=.55, droop=-.5, spread=.3)
            merge(m, sub, px, py, pz, r.uniform(0, 360))
            continue
        sub = Model("p")
        sub.ball((0, 0, 0), s, col, "Paint" if kind != "Bread" and kind != "Potatoes" else "Plaster", 10)
        if kind == "Fish":
            sub.add([(0, .13, 0), (.045, .20, .005), (-.045, .20, .005)], [(0, 1, 2), (2, 1, 0)], mix(col, (.3, .4, .5), .3), "Paint")
            sub.ball((.018, -.10, .016), .009, (.05, .05, .06), "Paint", 6)
        if kind in ("Tomato", "Aubergine", "Pepper"):
            sub.ball((0, s[1] * .92 if s[1] > .055 else 0, .034 if s[1] < .055 else 0), (.016, .016, .010), (.30, .46, .16), "Leaf", 6)
        merge(m, sub, px, py, pz, r.uniform(0, 360) if s[1] < .1 or kind in ("Aubergine", "Bread") else r.uniform(-14, 14), 1, r.uniform(-12, 12))


def fruit(kind):
    def make(name=f"Box{kind}"):
        m, r = Model(name), random.Random(name)
        crate(m, 0, 0, 0, r=r, c=(.42, .56, .66) if kind == "Fish" else (.68, .52, .34))
        heap(m, r, 0, 0, .13, .52, .34, kind)
        return m
    return make


for k in PRODUCE:
    KIT[f"Box{k}"] = fruit(k)


@variants(4)
def Booth(m, r, i):
    """A market stall under a sagging cloth. The front is +X. Four trades: greengrocer, fishmonger, baker, cloth and rugs."""
    cs = [(SAIL, (.72, .34, .27)), (SAIL, (.30, .50, .56)), (SAIL, MUSTARD), ((.44, .30, .36), (.76, .50, .40))][i]
    wood = (.44, .31, .21)
    for y in (-1.35, 1.35):
        m.cyl((.95, y, 0), (.95, y, 2.25), .035, colour=wood, slot="Wood", seg=10)
        m.cyl((-.85, y, 0), (-.85, y, 2.75), .035, colour=wood, slot="Wood", seg=10)
        m.cyl((-.85, y, 2.72), (.98, y, 2.22), .026, colour=wood, slot="Wood", seg=8)
    for x, z in ((.95, 2.22), (-.85, 2.72)):
        m.cyl((x, -1.42, z), (x, 1.42, z), .028, colour=wood, slot="Wood", seg=8)

    def roof(u, v):  # u from the back to the front, v along the stall. It hangs between the poles
        return (-.92 + 2.25 * u, -1.5 + 3.0 * v, 2.80 - .62 * u - .17 * math.sin(math.pi * u) * (.5 + .5 * math.sin(math.pi * v)) - .035 * math.sin(v * 9.4) ** 2)
    sheet(m, roof, 12, 24, lambda u, v: cs[int(v * 12) % 2], t=.014)
    for k in range(12):  # A scalloped edge along the front
        y0 = -1.5 + k * .25
        z = roof(1, (k + .5) / 12)[2]
        sheet(m, lambda u, v: (1.33 + .02 * math.sin(u * 6), y0 + .25 * u, z - .20 * v * math.sqrt(max(0, 1 - (2 * u - 1) ** 2)) - .03 * v), 6, 3, cs[k % 2], t=.010)
    m.box((.10, 0, .80), (1.30, 2.66, .06), wood, "Wood", .01)
    for y in (-1.2, 0, 1.2):
        m.box((-.45, y, .39), (.07, .07, .78), wood, "Wood", .01)
        m.box((.62, y, .39), (.07, .07, .78), wood, "Wood", .01)
    f = r.uniform(0, 6)
    skirt = mix(cs[1], SAIL, .25)
    sheet(m, lambda u, v: (.77 + .035 * math.sin(u * 40 + f) * v, -1.33 + 2.66 * u, .82 - .72 * v), 64, 4, skirt, t=.010)
    if i == 3:
        for k in range(6):  # Folded cloth, rolled rugs, and one hung up to be admired
            h = 0
            for q in range(r.randint(4, 7)):
                m.box((.12 + r.uniform(-.02, .02), -1.12 + k * .45, .87 + h), (.42, .36, .055), tone(r.choice([BLUSH, SEA, MUSTARD, SAIL, TERRA, (.40, .30, .46)]), r, .1), "Cloth", .022)
                h += .056
        for k in range(5):
            m.cyl((.95, -1.0 + k * .24, .06), (.80, -1.0 + k * .24, 1.15), .085, colour=tone(r.choice([TERRA, SEA, MUSTARD, (.56, .22, .20)]), r, .1), slot="Cloth")
        rug(m, lambda u, v: (-.80, -1.1 + 1.3 * u, 2.5 - 1.55 * v), (.56, .20, .17), SAIL, (.18, .30, .34))
    else:
        kinds = [["Tomato", "Orange", "Aubergine", "Lemons", "Cabbage", "Pepper", "Carrot", "Apple"], ["Fish"] * 8, ["Bread"] * 8][i]
        for k in range(8):
            x, y = (.42, -.12)[k // 4], -.98 + (k % 4) * .65
            crate(m, x, y, .83 + (k // 4) * .10, .50, .60, .13, (.62, .74, .80) if i == 1 else (.66, .50, .33), r)
            heap(m, r, x, y, .90 + (k // 4) * .10, .46, .56, kinds[k])
        for k in range(3):
            b = Model("b")
            crate(b, 0, 0, 0, r=r)
            heap(b, r, 0, 0, .13, .52, .34, r.choice(kinds))
            merge(m, b, 1.02 + r.uniform(-.03, .03), -.95 + k * .72, 0, r.uniform(80, 100), 1, 16)
    for y in (-.75, .75):  # Lanterns
        m.cyl((.35, y, 2.0), (.35, y, 2.42), .006, colour=IRON, seg=5)
        m.lathe((.35, y, 1.74), [(.03, 0), (.085, .03), (.095, .13), (.05, .22), (.02, .26)], (1, .78, .46), "Lamp", 14)
        m.cyl((.35, y, 1.95), (.35, y, 2.01), .07, .015, IRON, "Metal", 12)
    m.box((.80, .9 * (1 if i % 2 else -1), 1.12), (.02, .34, .22), (.14, .17, .16), "Trim", .006, rot=(0, -12, 0))
    m.hull((.10, 0, .43), (1.5, 2.7, .86))
    m.hull((.10, 0, 2.5), (2.2, 2.9, .12))


def rug(m, f, a, b, c):
    """A woven rug: borders inside borders, and a row of diamonds."""
    def col(u, v):
        e = min(u, 1 - u, (v if v < .5 else 1 - v) * 1.4)
        if e < .05:
            return c
        if e < .09 or .20 < e < .23:
            return b
        if e < .20:
            return a if int((u + v) * 22) % 2 else mix(a, c, .5)
        d = abs(u - .5) * 2.2 + abs((v * 3) % 1 - .5) * 1.5
        return b if .42 < d < .55 else c if d < .42 else a
    sheet(m, f, 26, 38, col, t=.014)


@variants(3)
def Rug(m, r, i):
    cs = [((.60, .22, .18), SAIL, (.16, .28, .34)), ((.20, .40, .42), (.90, .80, .62), (.62, .28, .20)), ((.80, .56, .22), SAIL, (.44, .20, .20))][i]
    w, h = ((1.5, 2.3), (1.2, 1.9), (1.8, 2.6))[i]
    f = r.uniform(0, 6)
    rug(m, lambda u, v: (h * (v - .5), w * (u - .5), .012 + .010 * (1 + math.sin(v * 11 + f) * math.sin(u * 7 + f))), *cs)
    for s in (-1, 1):
        for k in range(30):
            m.box((s * (h / 2 + .025), w * (-.49 + k * .0338), .008), (.06, .012, .006), SAIL, "Cloth", .002)


@variants(3)
def Sail(m, r, i):
    """A cloth stretched overhead for shade, 5 by 4 metres, with its lines. It hangs from z = 0."""
    a, b = [(SAIL, (.76, .40, .30)), (SAIL, SEA), (SAIL, MUSTARD)][i]
    k = [0, .28, .06, -.22]

    def f(u, v):
        z = (k[0] * (1 - u) * (1 - v) + k[1] * u * (1 - v) + k[2] * u * v + k[3] * (1 - u) * v)
        p = .22 * math.sin(math.pi * v)  # The edges curve in
        q = .18 * math.sin(math.pi * u)
        return ((u - .5) * (5 - 2 * p), (v - .5) * (4 - 2 * q), z - .42 * math.sin(math.pi * u) * math.sin(math.pi * v))
    sheet(m, f, 24, 18, lambda u, v: a if int(u * 12) % 2 else b, t=.010)
    for u in (0, 1):
        for v in (0, 1):
            p = Vector(f(u, v))
            tube(m, [p, p + Vector(((u - .5) * 1.6, (v - .5) * 1.6, .30))], .010, ROPE, "Cloth", 5)


@kit
def Mast(m, r):
    """A post that carries the cloths and lights over the market."""
    m.lathe((0, 0, 0), [(.20, 0), (.20, .10), (.12, .16), (.07, .30), (.055, .7), (.05, 2.0), (.045, 4.2)], (.13, .24, .23), "Paint", 18)
    m.ball((0, 0, 4.26), .08, MUSTARD, "Metal", 16)
    m.hull((0, 0, 2.1), (.18, .18, 4.2))


@kit
def Barrel(m, r):
    m.lathe((0, 0, 0), [(.24, 0), (.285, .22), (.30, .42), (.285, .62), (.24, .84)], (.50, .34, .21), "Wood", 22)
    m.cyl((0, 0, .78), (0, 0, .80), .235, colour=(.44, .30, .19), slot="Wood")
    for z, q in ((.10, .264), (.27, .294), (.57, .294), (.74, .264)):
        m.cyl((0, 0, z), (0, 0, z + .035), q, colour=(.24, .23, .23), slot="Metal", seg=28)
    m.hull((0, 0, .42), (.5, .5, .84))


@variants(2)
def Sacks(m, r, i):
    for k in range(4 + i):
        x, y = (k % 3 - 1) * .42 + r.uniform(-.05, .05), (k // 3) * -.36 + r.uniform(-.05, .05)
        c = tone((.76, .66, .48), r, .08)
        h = r.uniform(.46, .60)
        m.lathe((x, y, 0), [(.12, 0), (.21, .04), (.23, h * .4), (.20, h * .75), (.17, h * .92), (.20, h), (.16, h * .97)], c, "Cloth", 16)
        g = r.choice([(.90, .80, .56), (.50, .30, .16), (.82, .34, .18), (.72, .60, .30)])
        m.ball((x, y, h * .88), (.165, .165, .09), g, "Sand", 14)


@variants(2)
def Basket(m, r, i):
    """Wicker, with cut flowers or bread in it."""
    c = (.68, .50, .30)
    for k in range(9):
        q = .17 + .012 * k
        ring(m, (0, 0, .015 + k * .028), q, .016, tone(c, r, .12), "Wood", seg=24, small=6)
    for k in range(20):
        a = k * TAU / 20
        m.cyl((math.cos(a) * .17, math.sin(a) * .17, 0), (math.cos(a) * .275, math.sin(a) * .275, .26), .011, colour=c, slot="Wood", seg=5)
    m.cyl((0, 0, .02), (0, 0, .05), .17, colour=mix(c, (0, 0, 0), .4), slot="Wood")
    if i == 0:
        tube(m, [(0, math.cos(a) * .27, .24 + math.sin(a) * .34) for a in np.linspace(0, math.pi, 13)], .014, c, "Wood", 6)
        leaves(m, r, [(Vector((math.cos(a) * .12, math.sin(a) * .12, .30)), .15) for a in range(0, 6)], (0, 0, .1), (.14, .28, .12), (.44, .58, .26), 420, .085, wide=.45, accents=([(.95, .70, .30), (.94, .50, .52), (.97, .93, .88), (.66, .52, .84)], .5, 1.0))
    else:
        for k in range(8):
            a = k * .8
            m.cyl((math.cos(a) * .10, math.sin(a) * .10, .06), (math.cos(a) * .20, math.sin(a) * .20, .56 + r.uniform(-.06, .05)), .034, .026, tone((.82, .58, .30), r, .08), "Plaster", 10)


@kit
def Hay(m, r):
    m.box((0, 0, .23), (.95, .50, .46), (.80, .66, .34), "Sand", .05, solid=True)
    blades(m, r, -.46, .46, -.24, .24, 260, .07, [(.86, .74, .42), (.78, .64, .32)], .9, .005)
    for s in (-1, 1):
        sub = Model("h")
        blades(sub, r, -.46, .46, -.22, .22, 200, .06, [(.86, .74, .42), (.74, .60, .30)], .9, .005)
        merge(m, sub, 0, s * .245, .23, 0, 1, 0, -90 * s)
    for x in (-.25, .25):
        for y in (-.253, .253):
            m.box((x, y, .23), (.018, .008, .47), (.60, .36, .20), "Cloth", .002)
        m.box((x, 0, .462), (.018, .51, .008), (.60, .36, .20), "Cloth", .002)


@kit
def Churn(m, r):
    m.lathe((0, 0, 0), [(.15, 0), (.165, .03), (.165, .40), (.10, .50), (.095, .58), (.12, .62), (.12, .65), (.02, .67)], (.70, .72, .72), "Metal", 20)
    for s in (-1, 1):
        ring(m, (s * .13, 0, .52), .045, .010, (.60, .62, .62), axis="y", seg=16, small=6)


@kit
def Pallet(m, r):
    for y in (-.45, 0, .45):
        m.box((0, y, .05), (1.1, .09, .09), (.56, .43, .30), "Wood", .008)
    for k in range(8):
        m.box((-.50 + k * .143, 0, .105), (.11, 1.0, .022), tone((.62, .48, .34), r, .12), "Wood", .004)


@kit
def FlowerCart(m, r):
    """A barrow full of cut flowers."""
    c = (.24, .40, .38)
    m.box((0, 0, .62), (1.5, .80, .06), c, "Wood", .01)
    for y in (-.41, .41):
        m.box((0, y, .74), (1.5, .03, .22), c, "Wood", .008)
        m.cyl((-.7, y * .8, .62), (-1.35, y * .8, .74), .024, colour=WOOD, slot="Wood", seg=8)
        ring(m, (.25, y * 1.14, .42), .40, .026, (.34, .24, .17), "Wood", "y", 32, 8)
        for k in range(10):
            a = k * TAU / 10
            m.cyl((.25, y * 1.14, .42), (.25 + math.cos(a) * .39, y * 1.14, .42 + math.sin(a) * .39), .013, colour=(.40, .28, .19), slot="Wood", seg=6)
        m.cyl((-.6, y * .8, 0), (-.6, y * .8, .60), .024, colour=WOOD, slot="Wood", seg=8)
    m.cyl((.25, -.52, .42), (.25, .52, .42), .03, colour=IRON)
    for k in range(10):
        x, y = -.6 + (k % 5) * .30, -.18 + (k // 5) * .36
        m.lathe((x, y, .65), [(.09, 0), (.12, .20), (.13, .24)], (.62, .66, .66), "Metal", 14)
        col = [(.93, .46, .52), (.96, .78, .30), (.97, .93, .88), (.62, .50, .82), (.90, .32, .24)][(k * 3) % 5]
        leaves(m, r, [(Vector((x, y, 1.04)), .16), (Vector((x + .03, y, .95)), .15)], (x, y, .8), (.14, .28, .12), (.40, .56, .24), 230, .085, wide=.5, droop=0, accents=([col, mix(col, WHITE, .3)], .72, 1.05), core=False)
    m.hull((0, 0, .55), (1.5, .95, 1.1))


@variants(2)
def Bike(m, r, i):
    """Leaning a little, on its stand."""
    c = [(.20, .48, .47), (.80, .36, .28)][i]
    t = Model("b")
    for x in (-.52, .52):
        ring(t, (x, 0, .33), .315, .020, (.08, .08, .08), "Rubber", "y", 36, 8)
        ring(t, (x, 0, .33), .290, .009, STEEL, "Metal", "y", 36, 6)
        for k in range(16):
            a = k * TAU / 16
            t.cyl((x, .012 * (-1) ** k, .33), (x + math.cos(a) * .29, 0, .33 + math.sin(a) * .29), .0022, colour=STEEL, seg=3)
        t.cyl((x, -.035, .33), (x, .035, .33), .024, colour=STEEL, seg=10)
        tube(t, [(x + math.cos(a) * .345, 0, .33 + math.sin(a) * .345) for a in np.linspace(.35, 2.4 if x > 0 else 2.9, 12)], .012, c, "Paint", 6)
    A, B, S, H = (-.08, 0, .30), (-.52, 0, .33), (-.20, 0, .80), (.36, 0, .78)
    for a, b in ((A, B), (A, S), (B, S), (A, H), ((-.10, 0, .46), H)):
        t.cyl(a, b, .017, colour=c, slot="Paint", seg=10)
    tube(t, [(.33, 0, .93), (.36, 0, .78), (.44, 0, .52), (.52, 0, .33)], .016, c, "Paint", 8)
    t.cyl(S, (-.22, 0, .90), .013, colour=STEEL)
    t.ball((-.24, 0, .92), (.13, .075, .035), (.42, .26, .16), "Rubber", 14)
    tube(t, [(.18, -.26, .98), (.30, -.20, 1.0), (.33, 0, .96), (.30, .20, 1.0), (.18, .26, .98)], .011, STEEL, seg=7)
    for s in (-1, 1):
        t.cyl((.18, s * .26, .98), (.08, s * .27, .975), .016, colour=(.42, .26, .16), slot="Rubber", seg=8)
    t.cyl((-.08, -.05, .30), (-.08, .05, .30), .085, colour=(.24, .24, .24), slot="Metal", seg=20)
    b = Model("k")
    for k in range(6):
        ring(b, (0, 0, k * .035), .12 + k * .008, .013, (.66, .48, .29), "Wood", seg=18, small=5)
    if i == 0:
        leaves(b, r, [(Vector((0, 0, .22)), .13)], (0, 0, .1), (.14, .28, .12), (.44, .58, .26), 180, .075, wide=.5, accents=([(.97, .93, .88), (.95, .75, .36)], .5, 1.0), core=False)
    merge(t, b, .55, 0, .70)
    merge(m, t, roll=-7)


@kit
def Chalkboard(m, r):
    for s in (-1, 1):
        m.box((s * .16, 0, .48), (.030, .56, .96), (.50, .35, .23), "Wood", .008, rot=(0, s * -17, 0))
        m.box((s * .178, 0, .50), (.012, .46, .74), (.13, .17, .16), "Trim", .003, rot=(0, s * -17, 0))
        for k in range(5):  # Chalk scribbles
            m.box((s * (.186 + .0 * k) + s * (.60 - k * .12 - .36) * -.30, r.uniform(-.05, .05), .74 - k * .12), (.004, r.uniform(.18, .36), .018), (.90, .88, .80) if k else MUSTARD, "Trim", .001, rot=(0, s * -17, 0))


@kit
def Bowl(m, r):
    """Water for whoever passes by."""
    m.lathe((0, 0, 0), [(.12, 0), (.14, .03), (.12, .075), (.105, .075), (.09, .03)], (.36, .58, .62), "Paint", 20)
    m.cyl((0, 0, .04), (0, 0, .058), .108, colour=(.40, .60, .66), slot="Glass", seg=20, glow=0)


@variants(2)
def Bags(m, r, i):
    """Rubbish that missed the collection."""
    for k in range(3 + 2 * i):
        x, y, s = r.uniform(-.5, .5), r.uniform(-.25, .25), r.uniform(.20, .30)
        m.lathe((x, y, 0), [(s * .5, 0), (s * 1.05, s * .3), (s * 1.0, s * .9), (s * .45, s * 1.45), (s * .10, s * 1.62), (s * .26, s * 1.9), (s * .05, s * 1.85)], tone((.13, .14, .16) if k % 3 else (.32, .36, .34), r, .2), "Rubber", 13)


@kit
def Woodpile(m, r):
    for j in range(6):
        for k in range(9 - j % 2):
            y, z = -.62 + k * .155 + (j % 2) * .077, .08 + j * .135
            q = r.uniform(.060, .078)
            m.cyl((-.22, y, z), (.22 + r.uniform(-.03, .03), y, z), q, colour=tone((.62, .46, .30), r, .12), slot="Wood", seg=9)
    m.hull((0, 0, .45), (.5, 1.4, .9))


# ---------------------------------------------------------------- the park
@kit
def Pergola(m, r):
    """Six metres of shade over a path that runs along X."""
    c = (.80, .75, .66)
    for x in (-2.8, 0, 2.8):
        for y in (-1.45, 1.45):
            m.box((x, y, .20), (.42, .42, .40), (.72, .66, .56), "Concrete", .03, solid=True)
            m.box((x, y, 1.45), (.15, .15, 2.2), c, "Wood", .015)
            m.hull((x, y, 1.3), (.2, .2, 2.4))
    for y in (-1.45, 1.45):
        m.box((0, y, 2.62), (6.6, .12, .18), c, "Wood", .015)
    for k in range(13):
        m.box((-3.0 + k * .5, 0, 2.76), (.07, 3.7, .13), c, "Wood", .012)
    blobs = [(Vector((r.uniform(-3.0, 3.0), r.uniform(-1.7, 1.7), 2.90 + r.uniform(-.05, .18))), r.uniform(.22, .40)) for _ in range(46)]
    leaves(m, r, blobs, (0, 0, 1.6), (.10, .24, .10), (.46, .60, .24), 8200, .12, wide=.36, core=False, flat=.7)
    for _ in range(48):  # Wisteria
        x, y, L = r.uniform(-3.0, 3.0), r.choice((-1, 1)) * r.uniform(.5, 1.75), r.uniform(.28, .6)
        cl = [(Vector((x, y, 2.68 - L * t)), .085 * (1 - .75 * t)) for t in (0, .25, .5, .75, 1)]
        leaves(m, r, cl, (x, y, 2.6), (.42, .34, .62), (.76, .68, .90), 90, .048, wide=.6, core=False)
    for s in (-1, 1):
        tube(m, [(s * 2.8, s * 1.38, 0), (s * 2.7, s * 1.36, .9), (s * 2.86, s * 1.36, 1.8), (s * 2.5, s * 1.3, 2.7)], .045, (.42, .33, .26), "Wood", 8)


@kit
def Pads(m, r):
    """Water lilies: a group 1.6 metres wide."""
    for k in range(13):
        a, q, s = r.uniform(0, TAU), r.uniform(0, .75), r.uniform(.11, .19)
        x, y, b = math.cos(a) * q, math.sin(a) * q, r.uniform(0, TAU)
        n = 16
        P = [(x, y, .012)] + [(x + math.cos(b + .22 + t * (TAU - .44) / n) * s, y + math.sin(b + .22 + t * (TAU - .44) / n) * s, .012 + .008 * (t % 2)) for t in range(n + 1)]
        m.add(P, [(0, t + 1, t + 2) for t in range(n)], tone((.28, .46, .22), r, .15), "Leaf", smooth=True, normal=(0, 0, 1))
        if k % 4 == 0:
            for t in range(16):
                e = b + t * 2.4
                L = .075 - .02 * (t > 8)
                d = Vector((math.cos(e), math.sin(e), .5 + .7 * (t > 8))) * L
                s2 = Vector((-math.sin(e), math.cos(e), 0)) * .018
                p = Vector((x, y, .02))
                m.add([p, p + d * .6 + s2, p + d, p + d * .6 - s2], [(0, 1, 2, 3)], (.97, .82, .86), "Leaf", smooth=True, normal=(0, 0, 1))


@kit
def BirdHouse(m, r):
    m.cyl((0, 0, 0), (0, 0, 1.7), .035, colour=WOOD, slot="Wood", seg=8)
    m.box((0, 0, 1.86), (.24, .24, .30), SEA, "Wood", .01)
    for s in (-1, 1):
        m.box((0, s * .085, 2.06), (.34, .22, .025), TERRA, "Wood", .005, rot=(s * -38, 0, 0))
    m.cyl((.118, 0, 1.90), (.126, 0, 1.90), .040, colour=(.05, .04, .04), slot="Rubber")


# ---------------------------------------------------------------- the harbour
def hull_shape(L, W, H, sheer=.25):
    """A boat's skin: u from the stern to the bow, v from one gunwale down round the keel to the other."""
    def f(u, v):
        x = (u - .5) * L
        w = W / 2 * (1 - max(0, (u - .45) / .55) ** 2.2) * (.80 + .20 * min(1, u * 4))
        a = math.pi * v
        rise = sheer * (max(0, u - .4) / .6) ** 2 + sheer * .25 * (max(0, .3 - u) / .3) ** 2
        y = -math.copysign(abs(math.cos(a)) ** .62, math.cos(a)) * w
        z = rise + H - (H * abs(math.sin(a)) ** .55) * (1 - .35 * max(0, u - .75) / .25)
        return (x + .28 * max(0, u - .6) * (z / H), y, z)
    return f


def boat(m, L, W, H, colour, band, inside, sheer=.25, planks=6):
    f = hull_shape(L, W, H, sheer)
    sheet(m, f, 30, 22, lambda u, v: band if min(v, 1 - v) < .10 else mix(colour, (.05, .08, .08), .5) if .30 < v < .70 else colour, "Wood", t=.05)
    for s in (0, 1):
        tube(m, [Vector(f(k / 30, s)) + Vector((0, 0, .01)) for k in range(31)], .032, inside, "Wood", 8)
    w = [f(0, k / 12) for k in range(13)]  # The flat stern
    for q in (0, 1):
        m.add(w, [tuple(range(13))[::-1] if q else tuple(range(13))], band, "Wood")
    return f


@variants(2)
def RowBoat(m, r, i):
    c = [((.24, .46, .50), SAIL), ((.74, .34, .26), SAIL)][i]
    boat(m, 3.2, 1.3, .52, c[0], c[1], (.56, .40, .26))
    for x in (-1.0, -.1, .75):
        m.box((x, 0, .36), (.24, 1.12 if x < .5 else .84, .035), (.60, .44, .29), "Wood", .006)
    for s in (-1, 1):  # Oars laid inside
        m.cyl((-1.3, s * .22, .42), (.9, s * .30, .45), .018, colour=(.68, .52, .35), slot="Wood", seg=8)
        m.box((-1.42, s * .215, .42), (.36, .11, .018), (.68, .52, .35), "Wood", .005)
    ring(m, (-.55, .05, .12), .20, .028, ROPE, "Cloth", seg=20, small=6)
    ring(m, (-.55, .05, .16), .17, .028, ROPE, "Cloth", seg=20, small=6)


@variants(2)
def Trawler(m, r, i):
    """A small fishing boat, 7.6 metres."""
    c = [((.18, .38, .46), (.92, .88, .78), TERRA), ((.88, .84, .74), (.72, .30, .24), SEA)][i]
    f = boat(m, 7.6, 2.7, 1.30, c[0], c[1], (.52, .38, .26), .75)
    deck = [Vector(f(k / 20, .16)) for k in range(21)]
    other = [Vector(f(k / 20, .84)) for k in range(21)]
    sheet(m, lambda u, v: Vector((deck[int(u * 20)].lerp(other[int(u * 20)], v)).xy).to_3d() + Vector((0, 0, deck[int(u * 20)].z * .4 + .62)), 20, 8, lambda u, v: tone((.60, .47, .33), r, .10), "Wood", .03)
    x = -1.5  # Wheelhouse
    m.box((x, 0, 1.75), (1.7, 1.55, 1.7), c[1], "Wood", .05)
    m.box((x + .05, 0, 2.66), (2.15, 1.85, .10), c[2], "Wood", .03)
    for y in (-.42, .42):
        m.box((x + .855, y, 2.10), (.03, .60, .55), (.18, .24, .27), "Glass", .01)
        for s in (-1, 1):
            m.box((x + y, s * .78, 2.10), (.58, .03, .55), (.18, .24, .27), "Glass", .01)
    m.box((x - .86, .1, 1.62), (.03, .62, 1.35), c[2], "Wood", .01)
    m.cyl((.55, 0, 1.0), (.45, 0, 4.7), .065, .045, (.60, .44, .28), "Wood", 12)
    m.cyl((.52, 0, 2.2), (2.5, 0, 3.3), .040, .030, (.60, .44, .28), "Wood", 10)
    for a, b in (((.45, 0, 4.6), (3.9, 0, 2.2)), ((.45, 0, 4.6), (-2.3, 0, 2.7)), ((.45, 0, 4.6), (.4, 1.2, 1.5)), ((.45, 0, 4.6), (.4, -1.2, 1.5)), ((.45, 0, 4.6), (2.5, 0, 3.3))):
        m.cyl(a, b, .010, colour=(.22, .20, .18), slot="Rubber", seg=5)
    for k in range(6):  # Pennants on the forestay
        p = Vector((.45, 0, 4.6)).lerp(Vector((3.9, 0, 2.2)), .12 + k * .14)
        sheet(m, lambda u, v: p + Vector((.22 * u, .03 * math.sin(v * 3), -.15 * u - .26 * v * (1 - abs(2 * u - 1)))), 2, 2, [SAIL, MUSTARD, BLUSH, SEA][k % 4], t=.008)
    net = Model("n")
    netpile(net, r)
    merge(m, net, 1.6, .15, 1.06, 30, .95)
    for k, y in enumerate((-.75, .70)):
        merge(m, KIT["BoxFish"](), .75 + .1 * k, y, 1.02, 90 + 12 * k, 1.1)
    for k in range(4):  # Tyres over the side
        u = .22 + k * .15
        for v in (.055, .945):
            p = f(u, v)
            ring(m, (p[0], p[1] * 1.05, p[2] - .22), .19, .065, (.10, .10, .10), "Rubber", "y", 20, 8)
    ring(m, (x + .2, -.80, 1.72), .20, .048, (.90, .42, .28), "Paint", "y", 22, 8)


def netpile(m, r):
    """A heap of green net with cork floats."""
    def f(u, v):
        a, q = v * TAU, u
        h = .34 * (1 - q ** 1.6) * (1 + .22 * math.sin(a * 3 + 1))
        return (math.cos(a) * q * .75 * (1 + .10 * math.sin(a * 5)), math.sin(a) * q * .55, h + .035 * math.sin(a * 9 + q * 14) * q + .01)
    sheet(m, f, 12, 40, lambda u, v: tone((.24, .42, .38) if int(v * 40) % 3 else (.32, .50, .44), r, .18), "Cloth", .02)
    for k in range(34):
        a = k * TAU / 34 * 3
        q = .45 + .28 * math.sin(k * 1.7)
        p = Vector(f(min(.98, q), (a / TAU) % 1)) + Vector((0, 0, .03))
        m.ball(p, (.045, .045, .032), tone((.86, .46, .26) if k % 3 else SAIL, r, .08), "Plaster", 8)
    tube(m, [Vector(f(.5 + .3 * math.sin(k * .5), (k / 40) % 1)) + Vector((0, 0, .035)) for k in range(41)], .012, ROPE, "Cloth", 6)


@kit
def NetPile(m, r):
    netpile(m, r)


@kit
def NetRack(m, r):
    """Nets hung up to dry: three metres along X."""
    for x in (-1.5, 1.5):
        for s in (-1, 1):
            m.cyl((x, s * .42, 0), (x, 0, 1.95), .035, colour=(.52, .40, .29), slot="Wood", seg=8)
    m.cyl((-1.7, 0, 1.92), (1.7, 0, 1.92), .035, colour=(.52, .40, .29), slot="Wood", seg=8)

    def f(u, v):
        return Vector((-1.4 + 2.8 * u + .05 * math.sin(v * 7), .07 + .28 * v + .06 * math.sin(u * 12), 1.95 - (1.30 + .22 * math.sin(u * 6.3 * 1.5)) * v))
    c = (.26, .44, .40)
    for i in range(37):
        tube(m, [f(i / 36, k / 9) for k in range(10)], .005, c, "Cloth", 4)
    for k in range(18):
        tube(m, [f(i / 24, k / 17) for i in range(25)], .005, c, "Cloth", 4)
    for i in range(12):
        m.ball(f(i / 11, 1), (.05, .05, .035), (.86, .46, .26), "Plaster", 10)


@kit
def LobsterPot(m, r):
    c = (.52, .38, .25)
    for x in (-.36, -.12, .12, .36):
        tube(m, [(x, math.cos(a) * .24, .04 + math.sin(a) * .32) for a in np.linspace(0, math.pi, 11)], .015, c, "Wood", 6)
    for y in (-.24, -.08, .08, .24):
        m.box((0, y, .035), (.80, .045, .022), c, "Wood", .004)
    for a in np.linspace(.15, math.pi - .15, 9):
        m.cyl((-.37, math.cos(a) * .245, .04 + math.sin(a) * .325), (.37, math.cos(a) * .245, .04 + math.sin(a) * .325), .006, colour=(.24, .42, .40), slot="Cloth", seg=4)
    for k in range(13):
        x = -.36 + k * .06
        tube(m, [(x, math.cos(a) * .245, .04 + math.sin(a) * .325) for a in np.linspace(0, math.pi, 9)], .005, (.24, .42, .40), "Cloth", 4)


@kit
def RopeCoil(m, r):
    pts = []
    for k in range(150):
        a = k * TAU / 24
        t = k / 150
        q = .30 - .035 * math.sin(k * .13)
        pts.append((math.cos(a) * q, math.sin(a) * q, .03 + t * .24))
    tube(m, pts + [(.42, .1, .22), (.62, .05, .03), (.95, .2, .025)], .030, ROPE, "Cloth", 7)


@variants(3)
def Buoy(m, r, i):
    c = [(.86, .40, .26), (.90, .70, .24), (.22, .46, .50)][i]
    m.lathe((0, 0, 0), [(.02, 0), (.13, .05), (.19, .18), (.17, .34), (.06, .44), (.03, .48)], c, "Paint", 18)
    m.cyl((0, 0, .19), (0, 0, .25), .194, colour=SAIL, slot="Paint", seg=28)
    m.cyl((0, 0, .44), (0, 0, .85), .014, colour=(.60, .46, .32), slot="Wood", seg=6)
    tube(m, [(0, 0, .02), (.12, .05, .02), (.30, -.05, .02), (.42, .10, .02)], .012, ROPE, "Cloth", 5)


@kit
def Mooring(m, r):
    """An iron bollard with a rope round it."""
    m.lathe((0, 0, 0), [(.20, 0), (.20, .04), (.12, .07), (.10, .26), (.17, .36), (.17, .42), (.05, .46)], (.16, .18, .19), "Metal", 20)
    for k in range(3):
        ring(m, (0, 0, .12 + k * .045), .128, .024, ROPE, "Cloth", seg=20, small=6)


@kit
def Pile(m, r):
    """A post for boats, standing in the sea: z = 0 is the water."""
    c = (.38, .29, .21)
    m.cyl((0, 0, -2.4), (.05, .02, 1.5), .15, .13, c, "Wood", 12)
    m.cyl((0, 0, -.5), (.016, .006, .22), .156, .152, (.20, .28, .16), "Plaster", 12)
    m.cyl((.05, .02, 1.48), (.05, .02, 1.56), .145, .10, SAIL, "Plaster", 14)
    for k in range(4):
        ring(m, (.035, .014, .86 + k * .05), .155, .026, ROPE, "Cloth", seg=18, small=6)


@kit
def LifeRing(m, r):
    m.box((0, 0, .75), (.09, .09, 1.5), SAIL, "Wood", .01)
    m.box((.03, 0, 1.22), (.04, .62, .62), (.80, .36, .26), "Wood", .02)
    for k in range(8):
        a0 = k * TAU / 8
        tube(m, [(.10, math.cos(a0 + t) * .21, 1.22 + math.sin(a0 + t) * .21) for t in np.linspace(0, TAU / 8, 5)], .052, WHITE if k % 2 else (.90, .40, .26), "Paint", 10)


@variants(2)
def Gull(m, r, i):
    """Standing about, being a gull."""
    w, g = (.95, .94, .91), (.60, .65, .70)
    m.ball((0, 0, .24), (.17, .092, .092), w, "Plaster", 18)
    m.cyl((.10, 0, .28), (.155, 0, .40), .058, .046, w, "Plaster", 14)
    hx, hz, turn = .165, .42, (0, .03)[i]
    m.ball((hx, turn, hz), (.062, .054, .054), w, "Plaster", 14)
    m.cyl((hx + .045, turn * 1.5, hz - .006), (hx + .125, turn * 2.4, hz - .018), .020, .006, (.94, .68, .20), "Paint", 8)
    for s in (-1, 1):
        m.ball((hx + .030, turn + s * .044, hz + .014), .009, (.05, .05, .06), "Paint", 8)
        m.ball((-.05, s * .078, .262), (.185, .028, .072), g, "Plaster", 16)
        m.cyl((-.18, s * .062, .255), (-.30, s * .030, .250), .026, .004, (.14, .14, .16), "Plaster", 8)
        m.cyl((.0, s * .035, 0), (.0, s * .035, .17), .007, colour=(.92, .56, .30), slot="Paint", seg=6)
        m.box((.022, s * .035, .005), (.070, .042, .008), (.92, .56, .30), "Paint", .002)


@variants(3)
def Rock(m, r, i):
    """Boulders about a metre and a half across."""
    n, k = 14, r.uniform(0, 50)
    size = [(.8, .65, .5), (.6, .75, .62), (.95, .6, .42)][i]
    v, f = [], []
    for a in range(n + 1):
        t = math.pi * a / n
        for b in range(2 * n):
            p = b * math.pi / n
            d = Vector((math.sin(t) * math.cos(p), math.sin(t) * math.sin(p), math.cos(t)))
            q = max(abs(d.x), abs(d.y), abs(d.z)) ** -.45  # Between a ball and a block
            s = q * (1 + .30 * noise.noise(d * 1.4 + Vector((k, 0, 0))) + .10 * noise.noise(d * 4 + Vector((0, k, 0))))
            v.append((d.x * size[0] * s, d.y * size[1] * s, d.z * size[2] * s + size[2] * .55))
    c = []
    for a in range(n):
        for b in range(2 * n):
            f.append((a * 2 * n + b, (a + 1) * 2 * n + b, (a + 1) * 2 * n + (b + 1) % (2 * n), a * 2 * n + (b + 1) % (2 * n)))
            z = v[f[-1][0]][2]
            c.append(tone(mix((.36, .36, .28), (.66, .61, .53), min(1, max(0, z / size[2]))), r, .05))
    m.add(v, f, c, "Stone", smooth=True)


@variants(2)
def Deckchair(m, r, i):
    c = [SEA, (.86, .46, .34)][i]
    for y in (-.28, .28):
        m.cyl((-.55, y, .95), (.45, y, .05), .020, colour=(.66, .50, .33), slot="Wood", seg=8)
        m.cyl((-.42, y * .92, .04), (.42, y * .92, .52), .020, colour=(.66, .50, .33), slot="Wood", seg=8)
    m.cyl((-.55, -.30, .95), (-.55, .30, .95), .020, colour=(.66, .50, .33), slot="Wood", seg=8)
    m.cyl((.42, -.28, .52), (.42, .28, .52), .020, colour=(.66, .50, .33), slot="Wood", seg=8)
    sheet(m, lambda u, v: (-.55 + .97 * u, -.25 + .5 * v, .95 - .43 * u - .36 * math.sin(math.pi * u)), 16, 8, lambda u, v: c if int(v * 8) % 2 else SAIL, t=.010)


@variants(2)
def Towel(m, r, i):
    c = [(.90, .66, .30), (.84, .46, .46)][i]
    f = r.uniform(0, 6)
    sheet(m, lambda u, v: (1.7 * (u - .5), .8 * (v - .5), .02 + .014 * math.sin(u * 9 + f) * math.sin(v * 5)), 20, 8, lambda u, v: c if int(u * 10) % 3 else SAIL, t=.014)


@kit
def Driftwood(m, r):
    tube(m, [(-1.0, 0, .10), (-.4, .08, .16), (.2, -.04, .14), (.8, .10, .24), (1.2, .06, .40)], lambda t: .10 * (1 - .7 * t), (.66, .60, .52), "Wood", 9)
    tube(m, [(-.1, .02, .14), (.1, .30, .26), (.3, .52, .22)], lambda t: .05 * (1 - .7 * t), (.66, .60, .52), "Wood", 7)


@variants(2)
def Shells(m, r, i):
    """Shells, pebbles and weed along the tide line."""
    for _ in range(34):
        p = (r.uniform(-1.2, 1.2), r.uniform(-.3, .3), .006)
        s = r.uniform(.015, .045)
        m.ball(p, (s, s * r.uniform(.6, 1), s * .5), tone(r.choice([(.86, .80, .70), (.60, .56, .52), (.92, .72, .62), (.44, .44, .44)]), r, .1), "Plaster", 7)
    for _ in range(7):
        x, y = r.uniform(-1, 1), r.uniform(-.25, .25)
        tube(m, [(x + k * .05, y + .03 * math.sin(k * 1.3 + x * 9), .012) for k in range(7)], .010, (.22, .28, .14), "Rubber", 5)


# ---------------------------------------------------------------- street furniture that make_city.py's props() used to draw plainly
def lamp(m, r):
    """Cast iron, with a lantern over the road and a basket of flowers on the other side. The arm runs along +X."""
    c = (.10, .19, .18)
    m.lathe((0, 0, 0), [(.19, 0), (.19, .05), (.15, .09), (.13, .30), (.15, .36), (.09, .44), (.065, .60), (.055, .9), (.05, 2.6), (.045, 4.35)], c, "Paint", 20)
    for z in (1.05, 2.75, 4.30):
        m.lathe((0, 0, z), [(.05, 0), (.075, .02), (.075, .05), (.05, .07)], c, "Paint", 16)
    tube(m, [(0, 0, 4.30), (.04, 0, 4.72), (.22, 0, 4.98), (.55, 0, 5.08), (.95, 0, 5.05), (1.22, 0, 4.96), (1.3, 0, 4.86)], .030, c, "Paint", 10)
    tube(m, [(.05, 0, 3.95), (.30, 0, 4.12), (.46, 0, 4.42), (.42, 0, 4.72), (.26, 0, 4.76), (.22, 0, 4.60), (.32, 0, 4.54)], .015, c, "Paint", 8)
    m.lathe((0, 0, 4.36), [(.045, 0), (.05, .10), (.012, .22), (.001, .30)], c, "Paint", 14)
    m.lathe((1.3, 0, 4.72), [(.19, 0), (.17, .04), (.10, .10), (.04, .14), (.03, .18)], c, "Paint", 22)
    m.lathe((1.3, 0, 4.42), [(.05, 0), (.115, .03), (.155, .16), (.165, .30)], (1, .82, .54), "Lamp", 20)
    ring(m, (1.3, 0, 4.72), .185, .014, c, "Paint", seg=24, small=6)
    for k in range(6):
        a = k * TAU / 6
        tube(m, [(1.3 + math.cos(a) * q, math.sin(a) * q, z) for q, z in ((.175, 4.72), (.165, 4.58), (.122, 4.45), (.05, 4.40))], .008, c, "Paint", 5)
    m.ball((1.3, 0, 4.39), (.028, .028, .035), c, "Paint", 8)
    tube(m, [(0, 0, 3.32), (-.22, 0, 3.40), (-.44, 0, 3.34)], .014, c, "Paint", 6)
    for a in (0, 2.1, 4.2):
        m.cyl((-.44, 0, 3.34), (-.44 + math.cos(a) * .17, math.sin(a) * .17, 2.98), .005, colour=c, slot="Paint", seg=4)
    m.lathe((-.44, 0, 2.78), [(.03, 0), (.12, .04), (.17, .12), (.18, .20)], (.40, .29, .20), "Bark", 16)
    cs = [(.90, .40, .46), (.96, .92, .88), (.68, .46, .74)]
    leaves(m, r, [(Vector((-.44 + math.cos(a) * .13, math.sin(a) * .13, z)), q) for a, z, q in [(k * TAU / 7, 3.02, .13) for k in range(7)] + [(k * TAU / 6 + .4, 2.84, .11) for k in range(6)]], (-.44, 0, 2.9), (.12, .26, .10), (.42, .58, .24), 620, .075, wide=.44, accents=(cs, .34, .95), core=False)
    m.hull((0, 0, 2.4), (.16, .16, 4.8))


def planter(m, r):
    """A long wooden trough: a clipped bush at each end and flowers spilling over between them."""
    for z in (.10, .27, .44):
        for s in (-1, 1):
            m.box((s * .31, 0, z), (.045, 1.78, .155), tone((.52, .38, .26), r, .08), "Wood", .012)
            m.box((0, s * .87, z), (.62, .045, .155), tone((.52, .38, .26), r, .08), "Wood", .012)
    for x in (-.32, .32):
        for y in (-.88, .88):
            m.box((x, y, .28), (.075, .075, .56), (.42, .30, .21), "Wood", .014)
    m.box((0, 0, .46), (.58, 1.70, .06), SOIL, "Soil", .01)
    for s in (-1, 1):
        leaves(m, r, [(Vector((0, s * .58, .78)), .27), (Vector((.02, s * .60, .98)), .20)], (0, s * .58, .5), (.09, .22, .10), (.38, .54, .22), 1150, .070, droop=0, spread=.35)
    blobs = [(Vector((r.uniform(-.16, .20), -.36 + k * .09, .56 + r.uniform(0, .10))), r.uniform(.13, .19)) for k in range(9)] + [(Vector((.34, -.5 + k * .2, .44)), .10) for k in range(6)]
    leaves(m, r, blobs, (0, 0, .3), (.12, .26, .10), (.44, .58, .26), 1250, .080, wide=.45, accents=([(.93, .48, .52), (.96, .93, .88), (.95, .74, .34)], .36, 1.0), core=False)
    m.hull((0, 0, .30), (.7, 1.8, .6))


def fountain(m, r):
    """Two basins and the stone cat who thinks it is all hers. The water is flat: the jets are thin glass."""
    stone, pale, wet = (.78, .71, .60), (.84, .78, .68), (.50, .55, .48)
    m.lathe((0, 0, 0), [(3.30, 0), (3.30, .10), (3.12, .14), (3.05, .30), (3.12, .42), (3.28, .48), (3.30, .56), (3.18, .60), (2.92, .60), (2.86, .54), (2.84, .30)], stone, "Stone", 72)
    for k in range(24):
        a = k * TAU / 24
        m.box((math.cos(a) * 3.10, math.sin(a) * 3.10, .28), (.10, .34, .24), pale, "Stone", .03, yaw=math.degrees(a))
    m.cyl((0, 0, .20), (0, 0, .46), 2.90, colour=(.30, .62, .62), slot="Glass", seg=64, glow=0)
    m.lathe((0, 0, .30), [(.80, 0), (.72, .16), (.40, .30), (.34, .70), (.42, .86), (.95, 1.02), (1.28, 1.18), (1.32, 1.26), (1.24, 1.28), (1.12, 1.18)], stone, "Stone", 48)
    m.cyl((0, 0, 1.30), (0, 0, 1.50), 1.14, colour=(.32, .64, .64), slot="Glass", seg=48, glow=0)
    m.lathe((0, 0, 1.40), [(.52, 0), (.50, .12), (.36, .20), (.36, .34), (.46, .40)], pale, "Stone", 32)
    g = (.62, .58, .48)
    m.sdf(lambda p: cat_shape(p), (-.60, -.55, 1.72), (.75, .55, 3.35), .022, g, "Stone")
    for k in range(10):  # Water from the upper bowl to the lower one
        a = k * TAU / 10 + .15
        d = Vector((math.cos(a), math.sin(a), 0))
        tube(m, [d * 1.27 + Vector((0, 0, 1.55)), d * 1.42 + Vector((0, 0, 1.50)), d * 1.58 + Vector((0, 0, 1.18)), d * 1.68 + Vector((0, 0, .46))], lambda t: .022 + .016 * t, (.86, .94, .96), "Paint", 6)
        ring(m, d * 1.68 + Vector((0, 0, .465)), .12, .010, (.90, .96, .97), "Paint", seg=14, small=5)
    for k in range(26):  # Coins and leaves
        a, q = r.uniform(0, TAU), r.uniform(1.0, 2.7)
        m.cyl((math.cos(a) * q, math.sin(a) * q, .455), (math.cos(a) * q, math.sin(a) * q, .463), .030, colour=(.92, .72, .30) if k % 3 else (.52, .56, .22), slot="Metal" if k % 3 else "Leaf", seg=10)
    m.hull((0, 0, .28), (5.6, 5.6, .56))
    m.hull((0, 0, 1.6), (1.0, 1.0, 2.6))


def cat_shape(p):
    """A sitting cat, looking along +X."""
    def blob(c, s):
        q = (p - np.array(c)) / np.array(s)
        k = np.linalg.norm(q, axis=-1)
        return (k - 1) * min(s)

    def limb(a, b, r0, r1):
        a, b = np.array(a), np.array(b)
        t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
        return np.linalg.norm(p - a - t[..., None] * (b - a), axis=-1) - (r0 + (r1 - r0) * t)

    def join(a, b, k):
        h = np.clip(.5 + .5 * (b - a) / k, 0, 1)
        return b * (1 - h) + a * h - k * h * (1 - h)
    d = blob((-.10, 0, 2.08), (.36, .30, .30))
    d = join(d, limb((-.05, 0, 2.2), (.10, 0, 2.62), .25, .16), .12)
    d = join(d, blob((.20, 0, 2.92), (.26, .25, .22)), .07)
    d = join(d, blob((.40, 0, 2.86), (.10, .12, .075)), .05)
    for s in (-1, 1):
        d = join(d, limb((.16, s * .13, 3.06), (.13, s * .19, 3.28), .095, .012), .03)
        d = join(d, limb((.16, s * .12, 2.45), (.26, s * .12, 1.86), .095, .075), .05)
        d = join(d, blob((.32, s * .12, 1.84), (.12, .08, .055)), .03)
        d = join(d, blob((.0, s * .22, 1.98), (.25, .13, .20)), .06)
    tail = [(-.36, 0, 1.90), (-.42, .22, 1.84), (-.22, .42, 1.82), (.10, .44, 1.82), (.30, .34, 1.83)]
    for a, b in zip(tail, tail[1:]):
        d = join(d, limb(a, b, .070, .065), .03)
    return d


def palm(m, r):
    """A date palm: a rough trunk, a skirt of dry fronds and a full green head."""
    px = [Vector(p) for p in ((0, 0, 0), (.10, 0, 1.5), (.30, 0, 3.0), (.62, 0, 4.5), (1.0, 0, 5.9))]
    path = []
    for i in range(33):
        t = i / 32 * 4
        k = min(3, int(t))
        path.append(px[k].lerp(px[k + 1], t - k))
    tube(m, path, lambda t: .24 - .10 * t + .10 * max(0, 1 - t * 8), (.48, .38, .28), "Bark", 14)
    for i, p in enumerate(path[1:30]):  # The stumps of old fronds
        for k in range(7):
            a = k * TAU / 7 + i * .45
            d = Vector((math.cos(a), math.sin(a), 0))
            q = .22 - .10 * i / 32
            m.add([p + d * q + Vector((-d.y, d.x, 0)) * .055, p + d * q - Vector((-d.y, d.x, 0)) * .055, p + d * (q + .055) + Vector((0, 0, .11))], [(0, 1, 2), (2, 1, 0)], tone((.44, .33, .23), r, .16), "Bark")
    top = path[-1]
    for i in range(44):
        dry = i >= 34
        a = i * 2.39996 + r.uniform(-.1, .1)
        u = i / 34
        L = r.uniform(2.3, 2.8) if not dry else r.uniform(1.0, 1.4)
        lift = 1.75 - 1.95 * u if not dry else -.9
        d = Vector((math.cos(a), math.sin(a), 0))
        s = Vector((-d.y, d.x, 0))
        pts = [top + d * L * (t - .10 * t * t) + Vector((0, 0, lift * t - (1.35 if not dry else 1.0) * t * t)) for t in np.linspace(0, 1, 9)]
        g = tone(((.34, .48, .20) if i % 3 else (.42, .54, .22)) if not dry else (.60, .47, .29), r, .12)
        tube(m, pts, lambda t: .026 - .020 * t, mix(g, (.7, .68, .36), .4), "Leaf", 5)
        n = 40 if not dry else 18
        for k in range(n):
            t = .10 + .89 * k / (n - 1)
            at = min(7, int(t * 8))
            p = pts[at].lerp(pts[at + 1], t * 8 - at)
            run = (pts[at + 1] - pts[at]).normalized()
            size = (.22 + .50 * math.sin(math.pi * min(1, .14 + t * .84))) * r.uniform(.88, 1.12)
            up = s.cross(run)
            for sd in (-1, 1):
                o = (s * sd * .85 + run * .60 + up * (.30 if not dry else -.4) + Vector((0, 0, -.10 - .22 * t))).normalized()
                w = run * .021
                q = tone(g, r, .14)
                nn = (Vector((0, 0, 1)) + s * sd * .4 + d * .3).normalized()
                m.add([p - w, p + w, p + o * size * .55 + w * 1.1, p + o * size - Vector((0, 0, size * .16)), p + o * size * .55 - w * 1.1], [(0, 1, 2, 4), (4, 2, 3)], [mix(q, (.05, .12, .04), .25), q], "Leaf", smooth=True, normal=nn)
    for k in range(3):  # Dates
        a = k * 2.1 + .5
        c = top + Vector((math.cos(a) * .34, math.sin(a) * .34, -.42))
        tube(m, [top, top + Vector((math.cos(a) * .28, math.sin(a) * .28, -.05)), c], .014, (.80, .60, .28), "Leaf", 5)
        for _ in range(36):
            m.ball(c + Vector((r.gauss(0, .07), r.gauss(0, .07), r.gauss(-.06, .11))), (.022, .022, .030), tone((.80, .46, .18), r, .15), "Paint", 6)
    m.hull((.10, 0, 1.6), (.34, .34, 3.2))


def parasol(m, r):
    """A beach umbrella with a cloth that hangs from its ribs."""
    m.cyl((0, 0, 0), (.05, 0, 2.55), .026, colour=(.86, .80, .68), slot="Wood")
    m.hull((0, 0, 1.2), (.10, .10, 2.4))
    n = 10
    cs = [SAIL, r.choice([(.84, .44, .32), SEA])]

    def f(u, v):  # u from the middle outwards, v round
        a = v * TAU
        rib = abs(math.sin(v * n * math.pi))
        q = 1.38 * u * (1 - .035 * rib * u)
        return (.05 + math.cos(a) * q, math.sin(a) * q, 2.52 - .50 * u ** 1.5 - .045 * rib * u)
    sheet(m, f, 9, n * 6, lambda u, v: cs[int(v * n) % 2], t=.010)
    sheet(m, lambda u, v: Vector(f(1, v)) + Vector((0, 0, -.13 * u * (.65 + .35 * abs(math.sin(v * n * math.pi))))), 2, n * 6, lambda u, v: cs[(int(v * n) + 1) % 2], t=.008)
    for k in range(n):
        tube(m, [Vector(f(u, k / n)) - Vector((0, 0, .02)) for u in (.03, .3, .6, .98)], .007, (.80, .74, .62), "Wood", 5)
    m.ball((.05, 0, 2.58), .035, MUSTARD, "Paint", 10)


@kit
def PondWater(m, r):
    n = 40
    m.add([(2.05 * math.cos(k * TAU / n) * (1 + .06 * math.sin(k * .9)), 1.45 * math.sin(k * TAU / n), 0) for k in range(n)], [tuple(range(n))], (.16, .30, .26), "Glass", glow=0)


@kit
def Mosaic(m, r):
    """The round pavement in the middle of the market: a compass star of worn stones. Flat, because scenes are played on it."""
    m.cyl((0, 0, -.02), (0, 0, .004), 3.25, colour=(.40, .35, .29), slot="Roof", seg=64)

    def stone(q0, q1, a0, a1, c):
        g = .012  # The joints
        v = [(math.cos(a) * q, math.sin(a) * q, .012) for q, a in ((q0 + g, a0 + g / max(q0, .2)), (q1 - g, a0 + g / q1), (q1 - g, a1 - g / q1), (q0 + g, a1 - g / max(q0, .2)))]
        m.add(v, [(0, 1, 2, 3)], tone(c, r, .10), "Roof")
    cream, clay, sea, dark = (.86, .78, .62), (.70, .36, .24), (.20, .46, .46), (.36, .32, .30)
    rings = [(.30, .55), (.55, .82), (.82, 1.10), (1.10, 1.40), (1.40, 1.70), (1.70, 2.00), (2.00, 2.30), (2.30, 2.60)]
    n = 96
    for k in range(16):
        stone(0.0, .30, k * TAU / 16, (k + 1) * TAU / 16, (.87, .62, .22))
    for q0, q1 in rings:
        for k in range(n):
            a, q = (k + .5) * TAU / n, (q0 + q1) / 2
            near = lambda points, turn: abs((a - turn + math.pi / points) % (TAU / points) - math.pi / points)
            big, small = near(4, 0) < .62 * (1 - q / 2.65), near(4, TAU / 8) < .50 * (1 - q / 2.1)
            stone(q0, q1, k * TAU / n, (k + 1) * TAU / n, clay if big else sea if small else cream)
    for q0, q1, count, cs in ((2.60, 2.78, 64, (dark, dark)), (2.78, 3.04, 48, (clay, sea)), (3.04, 3.22, 72, (cream, dark))):
        for k in range(count):
            stone(q0, q1, k * TAU / count, (k + 1) * TAU / count, cs[k % 2])


@kit
def MarketCross(m, r):
    """The stone pillar every old market has. Steps to sit on, flowers, four lanterns, and on top a bronze cat who has seen all the prices."""
    stone, pale, bronze = (.76, .68, .56), (.84, .78, .68), (.50, .37, .22)
    m.lathe((0, 0, 0), [(1.50, 0), (1.50, .15), (1.46, .18), (1.16, .18)], stone, "Stone", 8)
    m.lathe((0, 0, .18), [(1.14, 0), (1.14, .15), (1.10, .18), (.40, .18)], pale, "Stone", 8)
    m.lathe((0, 0, .36), [(.72, 0), (.80, .06), (.80, .26), (.74, .30), (.66, .30), (.64, .22)], stone, "Stone", 32)
    m.cyl((0, 0, .40), (0, 0, .60), .66, colour=SOIL, slot="Soil", seg=32)
    blobs = [(Vector((math.cos(k * TAU / 11) * .56, math.sin(k * TAU / 11) * .56, .74 + .06 * (k % 2))), .17) for k in range(11)] + [(Vector((math.cos(k * TAU / 8 + .3) * .80, math.sin(k * TAU / 8 + .3) * .80, .58)), .10) for k in range(8)]
    leaves(m, r, blobs, (0, 0, .5), (.12, .26, .10), (.44, .58, .26), 2600, .080, wide=.45, accents=([(.93, .40, .42), (.96, .93, .88), (.95, .70, .28)], .36, 1.0), core=False)
    m.lathe((0, 0, .60), [(.36, 0), (.36, .30), (.28, .40), (.24, .48), (.21, 1.2), (.19, 2.05), (.26, 2.14), (.34, 2.26), (.36, 2.36), (.36, 2.46), (0, 2.46)], stone, "Stone", 28)
    for z in (1.18, 2.62):
        ring(m, (0, 0, z), .235, .028, bronze, "Metal", seg=28, small=8)
    for k in range(4):
        a = k * TAU / 4 + TAU / 8
        d = Vector((math.cos(a), math.sin(a), 0))
        z = lambda h: Vector((0, 0, h))
        tube(m, [d * .20 + z(2.30), d * .42 + z(2.46), d * .66 + z(2.48), d * .74 + z(2.38)], .016, IRON, "Paint", 8)
        m.lathe(tuple(d * .74 + z(2.02)), [(.03, 0), (.08, .03), (.105, .16), (.11, .26)], (1, .82, .54), "Lamp", 16, glow=.5)
        m.lathe(tuple(d * .74 + z(2.27)), [(.14, 0), (.12, .03), (.05, .09), (.015, .12)], IRON, "Paint", 16)
    up = 1.26  # The cat of the park's fountain, on this pillar
    m.sdf(lambda p: cat_shape(p - np.array((0, 0, up))), (-.60, -.55, 1.72 + up), (.75, .55, 3.35 + up), .024, bronze, "Metal")
    m.hull((0, 0, .09), (2.8, 2.8, .18))
    m.hull((0, 0, .27), (2.1, 2.1, .18))
    m.hull((0, 0, 1.7), (.8, .8, 2.7))
