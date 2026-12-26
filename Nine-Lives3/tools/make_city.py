"""Models the district: buildings, interiors, props, vehicles, ground and the layout file.

blender -b --python tools/make_city.py -- <art folder> <data folder> [--only Name,Name] [--preview]
Shapes are in metres, written in centimetres. Buildings face +X with the front wall at x = 0.
Layout coordinates are Unreal's (Y points south). Models are mirrored into it by the FBX import.
"""
import json
import math
import os
import random
import sys

import bmesh
import bpy
import numpy as np
import openvdb
from mathutils import Euler, Matrix, Vector

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT, DATA = ARGS[0], ARGS[1]
ONLY = ARGS[ARGS.index("--only") + 1].split(",") if "--only" in ARGS else None
SLOTS = ["Plaster", "Brick", "Concrete", "Trim", "Glass", "Metal", "Neon", "Lamp", "Asphalt", "Paving", "Wood", "Leaf", "Paint", "Pane", "Sand", "Grass", "Roof", "Rubber"]

CREAM, WHITE, DARK, STEEL = (.93, .87, .75), (.95, .94, .91), (.13, .14, .18), (.55, .58, .62)
CORAL, TEAL, PINK, GOLD = (.94, .42, .34), (.13, .62, .60), (.95, .42, .62), (.96, .70, .22)
MINT, SKY, PLUM, BRICK, SAND = (.62, .84, .72), (.52, .74, .86), (.40, .26, .46), (.62, .28, .20), (.88, .74, .54)
WOOD, NAVY, OLIVE = (.50, .32, .19), (.14, .20, .36), (.42, .46, .24)


HULLS = {}


class Model:
    """Collects coloured parts, then writes one mesh with its collision boxes."""

    def __init__(self, name):
        self.name, self.v, self.f, self.c, self.s, self.smooth, self.hulls = name, [], [], [], [], [], []

    def add(self, verts, faces, colour, slot, smooth=False, glow=1.0):
        o = len(self.v)
        self.v += [tuple(p) for p in verts]
        for i, f in enumerate(faces):
            self.f.append(tuple(j + o for j in f))
            col = colour[i] if isinstance(colour, list) else colour
            self.c.append((*col[:3], glow))
            self.s.append(SLOTS.index(slot))
            self.smooth.append(smooth)

    def hull(self, c, size, yaw=0):
        self.hulls.append((c, size, yaw))

    def box(self, c, size, colour, slot="Trim", ch=.03, yaw=0, solid=False, glow=1.0, rot=None):
        """A box with chamfered edges, which catch the light."""
        h = [s / 2 for s in size]
        ch = min(ch, *(x * .45 for x in h))
        pts, idx = [], {}
        for sx in (-1, 1):
            for sy in (-1, 1):
                for sz in (-1, 1):
                    for a in range(3):
                        p = [sx * h[0], sy * h[1], sz * h[2]]
                        for k in range(3):
                            if k != a:
                                p[k] -= (sx, sy, sz)[k] * ch
                        idx[(sx, sy, sz, a)] = len(pts)
                        pts.append(Vector(p))
        faces = []
        for a in range(3):
            u, w = (a + 1) % 3, (a + 2) % 3
            for s in (-1, 1):
                q = []
                for cu, cw in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                    k = [0, 0, 0]
                    k[a], k[u], k[w] = s, cu, cw
                    q.append(idx[(*k, a)])
                faces.append(q if s > 0 else q[::-1])
        for a in range(3):  # edges running along axis a
            u, w = (a + 1) % 3, (a + 2) % 3
            for su in (-1, 1):
                for sw in (-1, 1):
                    lo, hi = [0] * 3, [0] * 3
                    lo[a], hi[a] = -1, 1
                    lo[u] = hi[u] = su
                    lo[w] = hi[w] = sw
                    q = [idx[(*lo, u)], idx[(*hi, u)], idx[(*hi, w)], idx[(*lo, w)]]
                    faces.append(q if su * sw < 0 else q[::-1])
        for sx in (-1, 1):
            for sy in (-1, 1):
                for sz in (-1, 1):
                    q = [idx[(sx, sy, sz, a)] for a in range(3)]
                    faces.append(q if sx * sy * sz > 0 else q[::-1])
        m = Matrix.Translation(c) @ (Euler([math.radians(r) for r in rot]).to_matrix().to_4x4() if rot else Matrix.Rotation(math.radians(yaw), 4, "Z"))
        self.add([m @ p for p in pts], faces, colour, slot, glow=glow)
        if solid:
            self.hull(c, size, yaw)

    def cyl(self, a, b, r0, r1=None, colour=STEEL, slot="Metal", seg=14, solid=False, glow=1.0):
        a, b = Vector(a), Vector(b)
        r1 = r0 if r1 is None else r1
        d = (b - a).normalized()
        u = d.cross(Vector((0, 0, 1)) if abs(d.z) < .9 else Vector((1, 0, 0))).normalized()
        w = d.cross(u)
        v = []
        for p, r in ((a, r0), (b, r1)):
            v += [p + (u * math.cos(i * math.tau / seg) + w * math.sin(i * math.tau / seg)) * r for i in range(seg)]
        sides = [(i, (i + 1) % seg, seg + (i + 1) % seg, seg + i) for i in range(seg)]
        self.add(v, sides, colour, slot, smooth=True, glow=glow)
        self.add(v, [tuple(range(seg))[::-1], tuple(range(seg, 2 * seg))], colour, slot, glow=glow)
        if solid:
            c = (a + b) / 2
            r = max(r0, r1) * 1.8
            self.hull(c, (max(abs(a.x - b.x), r), max(abs(a.y - b.y), r), max(abs(a.z - b.z), r)))

    def ball(self, c, r, colour, slot="Trim", seg=16, glow=1.0):
        r = r if hasattr(r, "__len__") else (r, r, r)
        v, f, n = [], [], seg // 2
        for i in range(n + 1):
            t = math.pi * i / n
            for j in range(seg):
                p = j * math.tau / seg
                v.append((c[0] + r[0] * math.sin(t) * math.cos(p), c[1] + r[1] * math.sin(t) * math.sin(p), c[2] + r[2] * math.cos(t)))
        for i in range(n):
            for j in range(seg):
                f.append((i * seg + j, (i + 1) * seg + j, (i + 1) * seg + (j + 1) % seg, i * seg + (j + 1) % seg))
        self.add(v, f, colour, slot, smooth=True, glow=glow)

    def quad(self, pts, colour, slot, glow=1.0):
        self.add(pts, [(0, 1, 2, 3)], colour, slot, glow=glow)

    def text(self, s, c, size, colour, slot="Neon", depth=.05, yaw=90, glow=1.0):
        """Raised lettering facing +X."""
        cu = bpy.data.curves.new("t", "FONT")
        cu.body, cu.size, cu.extrude, cu.align_x, cu.align_y, cu.resolution_u = s, size, depth, "CENTER", "CENTER", 3
        cu.offset = size * .018
        ob = bpy.data.objects.new("t", cu)
        bpy.context.collection.objects.link(ob)
        me = bpy.data.meshes.new_from_object(ob)
        m = Matrix.Translation(c) @ Matrix.Rotation(math.radians(yaw), 4, "Z") @ Matrix.Rotation(math.radians(90), 4, "X")
        self.add([m @ v.co for v in me.vertices], [tuple(p.vertices) for p in me.polygons], colour, slot, glow=glow)
        w = max((v.co.x for v in me.vertices), default=0) * 2
        bpy.data.objects.remove(ob)
        return w

    def sdf(self, fn, lo, hi, voxel, colour, slot, smooth=True, glow=1.0):
        lo, hi = np.array(lo, float), np.array(hi, float)
        n = np.ceil((hi - lo) / voxel).astype(int)
        g = np.stack(np.meshgrid(*[lo[i] + np.arange(n[i]) * voxel for i in range(3)], indexing="ij"), -1)
        d = np.clip(fn(g).astype(np.float32), -3 * voxel, 3 * voxel)
        grid = openvdb.FloatGrid(3 * voxel)
        grid.copyFromArray(d)
        v, q = grid.convertToQuads(0.0)
        v = v * voxel + lo
        self.add(v.tolist(), [tuple(int(j) for j in f[::-1]) for f in q], colour, slot, smooth=smooth, glow=glow)

    def build(self):
        me = bpy.data.meshes.new(self.name)
        me.from_pydata([(x * 100, y * 100, z * 100) for x, y, z in self.v], [], self.f)
        used = sorted(set(self.s))
        for s in used:
            me.materials.append(bpy.data.materials.get(SLOTS[s]) or make_material(SLOTS[s]))
        me.polygons.foreach_set("material_index", [used.index(s) for s in self.s])
        me.polygons.foreach_set("use_smooth", self.smooth)
        me.update()
        col = me.color_attributes.new("Col", "FLOAT_COLOR", "CORNER")
        uv = me.uv_layers.new(name="UVMap")
        cs, uvs = [], []
        for p in me.polygons:
            r, g, b, a = self.c[p.index]
            n = p.normal
            ax = max(range(3), key=lambda k: abs(n[k]))
            for li in p.loop_indices:
                co = me.vertices[me.loops[li].vertex_index].co
                cs += [r ** 2.2, g ** 2.2, b ** 2.2, a]
                u = (co.y, co.z) if ax == 0 else (co.x, co.z) if ax == 1 else (co.x, co.y)
                uvs += [u[0] / 250, u[1] / 250]
        col.data.foreach_set("color", cs)
        uv.data.foreach_set("uv", uvs)
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.collection.objects.link(ob)
        # Unreal's importer drops UCX boxes, so import_city.py sets these from hulls.json. Unreal's Y is minus Blender's.
        HULLS[self.name] = [[round(q * 100, 1) for q in (c[0], -c[1], c[2])] + [round(max(q, .02) * 100, 1) for q in size] + [-yaw] for c, size, yaw in self.hulls]
        return [ob]


def make_material(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n = m.node_tree.nodes.new("ShaderNodeVertexColor")
    n.layer_name = "Col"
    b = m.node_tree.nodes["Principled BSDF"]
    m.node_tree.links.new(n.outputs[0], b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = dict(Glass=.1, Paint=.25, Metal=.4, Neon=.4).get(name, .85)
    if name in ("Neon", "Lamp"):
        m.node_tree.links.new(n.outputs[0], b.inputs["Emission Color"])
        b.inputs["Emission Strength"].default_value = 1
    return m


# ---------------------------------------------------------------- buildings
GF, FL = 3.8, 3.1  # ground floor and upper floor heights
WALL = {}


def window(m, x, y, z, w, h, trim, rng, side="x", sill=True, arch=False, shutter=None):
    """A framed window standing proud of a wall. side is the axis it faces: x, X (back), y, Y."""
    lit = rng.random()
    glow = 0 if lit < .42 else .35 + .65 * rng.random()
    glass = (.10, .16, .22) if glow == 0 else rng.choice([(1, .78, .45), (1, .70, .36), (1, .86, .62), (.70, .86, 1)])
    s = 1 if side in "xy" else -1
    flat = side in "xX"

    def put(dx, dy, dz, sx, sy, sz, c, slot, glow=1, ch=.015):
        if flat:
            m.box((x + s * dx, y + dy, z + dz), (sx, sy, sz), c, slot, ch, glow=glow)
        else:
            m.box((x + dy, y + s * dx, z + dz), (sy, sx, sz), c, slot, ch, glow=glow)
    put(.015, 0, 0, .05, w, h, glass, "Glass", glow, .004)
    t = .09
    put(.05, -w / 2, 0, .13, t, h + t, trim, "Trim")
    put(.05, w / 2, 0, .13, t, h + t, trim, "Trim")
    put(.05, 0, h / 2, .15, w + t, t * 1.3, trim, "Trim")
    put(.04, 0, 0, .06, .045, h, trim, "Trim")
    put(.04, 0, h * .14, .06, w, .045, trim, "Trim")
    if sill:
        put(.10, 0, -h / 2 - .03, .26, w + .26, .09, trim, "Trim")
    if shutter:
        for k in (-1, 1):
            put(.035, k * (w / 2 + .27), 0, .06, .42, h, shutter, "Wood")
    if arch:
        put(.08, 0, h / 2 + .20, .20, w + .30, .12, trim, "Trim")


def roof_things(m, w, d, z, rng, tank=False):
    spots = [(-d * .28, -w * .27), (-d * .72, w * .25), (-d * .70, -w * .22), (-d * .30, w * .28)]
    rng.shuffle(spots)
    x, y = spots[0]  # stair hut
    m.box((x, y, z + 1.15), (2.2, 2.4, 2.3), (.70, .68, .64), "Plaster", solid=True)
    m.box((x, y, z + 2.36), (2.5, 2.7, .14), DARK, "Metal")
    m.box((x + 1.12, y, z + .95), (.06, 1.0, 1.8), (.32, .42, .46), "Metal")
    x, y = spots[1]  # air conditioners
    for k in (-.8, .8):
        m.box((x, y + k, z + .48), (1.1, 1.2, .8), (.78, .79, .78), "Metal", solid=True)
        m.cyl((x, y + k, z + .88), (x, y + k, z + .96), .42, .42, DARK)
    x, y = spots[2]
    if tank:
        for sx in (-.7, .7):
            for sy in (-.7, .7):
                m.cyl((x + sx, y + sy, z), (x + sx, y + sy, z + 1.8), .07, colour=DARK)
        m.cyl((x, y, z + 1.8), (x, y, z + 4.0), 1.15, 1.10, WOOD, "Wood", 20)
        m.cyl((x, y, z + 4.0), (x, y, z + 4.8), 1.3, .05, (.30, .32, .34), "Metal", 20)
        m.hull((x, y, z + 2.4), (2.1, 2.1, 4.6))
    else:
        for i in range(3):
            h = .5 + .35 * i
            m.cyl((x + i * .5 - .5, y, z), (x + i * .5 - .5, y, z + h), .11, colour=STEEL)
            m.cyl((x + i * .5 - .5, y, z + h), (x + i * .5 - .5, y, z + h + .12), .17, colour=STEEL)
    x, y = spots[3]
    m.cyl((x, y, z), (x, y, z + 2.6), .035, colour=STEEL)
    for i in range(4):
        m.cyl((x, y - .55 + .09 * i, z + 1.7 + .24 * i), (x, y + .55 - .09 * i, z + 1.7 + .24 * i), .018, colour=STEEL)


def crown(m, w, d, top, trim, wall, slot, deco):
    """Parapet and cornice as one ledge a cat can swing over."""
    t, o, h = .30, .22, .62
    for c, s in (((o / 2 - t / 2, 0), (t + o, w + 2 * o)), ((-d - o / 2 + t / 2, 0), (t + o, w + 2 * o)),
                 ((-d / 2, w / 2 + o / 2 - t / 2), (d + 2 * o, t + o)), ((-d / 2, -w / 2 - o / 2 + t / 2), (d + 2 * o, t + o))):
        m.box((c[0], c[1], top + h / 2 - .1), (*s, h), trim, "Trim", .05, solid=True)
    m.box((-d / 2, 0, top - .24), (d + .24, w + .24, .12), trim, "Trim")
    if deco == "dentil":
        n = int(w / .55)
        for i in range(n):
            m.box((.13, -w / 2 + (i + .5) * w / n, top - .36), (.22, .22, .18), trim, "Trim", .01)
    if deco == "step":
        m.box((-.1, 0, top + .9), (.5, w * .45, .9), wall, slot, solid=True)
        m.box((-.1, 0, top + 1.42), (.62, w * .45 + .2, .16), trim, "Trim")


def shopfront(m, w, name, sign, awn, trim, rng, y0=0, sw=None, hole=False):
    sw = sw or w
    base = GF - .75
    if not hole:
        m.box((.05, y0 - sw * .18, 1.55), (.10, sw * .50, 2.2), (.95, .80, .55), "Glass", .01, glow=.8)
        m.box((.05, y0 + sw * .28, 1.25), (.12, 1.35, 2.5), sign, "Wood")
        m.box((.10, y0 + sw * .28, 1.55), (.06, .95, 1.5), (.95, .82, .58), "Glass", .01, glow=.7)
        m.cyl((.18, y0 + sw * .28 + .48, 1.0), (.18, y0 + sw * .28 + .48, 1.5), .025, colour=GOLD)
        for k in (-.43, .07):
            m.box((.12, y0 + sw * k, 1.55), (.14, .12, 2.4), trim, "Trim")
        m.box((.12, y0 - sw * .18, .36), (.16, sw * .52, .30), trim, "Trim")
    # Striped awning
    n = max(4, int(sw / .8))
    L, dz = 1.35, .55
    aw = sw - .5
    for i in range(n):
        ya, yb = y0 - aw / 2 + i * aw / n, y0 - aw / 2 + (i + 1) * aw / n
        c = awn if i % 2 else WHITE
        top, low = base + .30, base + .30 - dz
        pts = [(.05, ya, top), (L, ya, low), (L, yb, low), (.05, yb, top)]
        m.quad(pts, c, "Plaster")
        m.quad([(p[0], p[1], p[2] - .04) for p in pts][::-1], c, "Plaster")
        m.quad([(L, ya, low), (L, ya, low - .24), (L, yb, low - .24), (L, yb, low)], c, "Plaster")
    m.hull((.68, y0, base + .02), (1.25, aw, .42))
    m.box((.12, y0, GF - .22), (.20, sw - .3, .62), DARK if sum(sign) > 1.2 else CREAM, "Trim", solid=False)
    if name:
        m.text(name, (.25, y0, GF - .22), min(.50, (sw - 1) / max(4, len(name)) * 1.35), sign if sum(sign) > 1.2 else (.98, .75, .30), "Neon", .03)


def building(name, w, d, floors, wall, trim, slot="Plaster", shop=None, sign=GOLD, awn=CORAL, deco=None, balcony=False,
             shutter=None, neon=None, tank=False, room=None, seed=0):
    m, rng = Model(name), random.Random(seed or name)
    top = GF + FL * (floors - 1)
    if room:
        # Hollow ground floor: walls with a doorway, and the solid storeys above
        t, door = .30, room.get("door", 2.6)
        for c, s in (((-d + t / 2, 0), (t, w)), ((-d / 2, w / 2 - t / 2), (d, t)), ((-d / 2, -w / 2 + t / 2), (d, t))):
            m.box((*c, GF / 2), (*s, GF), wall, slot, solid=True)
        side = (w - door) / 2
        for k in (-1, 1):
            m.box((-t / 2, k * (door / 2 + side / 2), GF / 2), (t, side, GF), wall, slot, solid=True)
            m.box((.04, k * (door / 2 + side / 2), 1.65), (.08, side * .62, 1.9), (.98, .84, .58), "Glass", .01, glow=.9)
            m.box((.06, k * (door / 2 + .08), 1.5), (.24, .16, 3.0), trim, "Trim")
        m.box((-t / 2, 0, GF - .38), (t, door, .76), wall, slot, solid=True)
        m.box((-d / 2, 0, (GF + top) / 2), (d, w, top - GF), wall, slot, ch=.02, solid=True)
        m.box((-d / 2, 0, GF - .04), (d - .5, w - .5, .10), room.get("ceiling", CREAM), "Trim")
        m.box((-d / 2, 0, .02), (d - .3, w - .3, .10), room.get("floor", WOOD), room.get("floor_slot", "Wood"), solid=True)
        for k in (-1, 1):
            m.box((-d / 2, k * (w / 2 - t - .02), .55), (d - .6, .05, 1.0), room.get("dado", trim), "Trim")
        room["fill"](m, w, d, rng)
    else:
        m.box((-d / 2, 0, top / 2), (d, w, top), wall, slot, .04, solid=True)
    m.box((-d / 2, 0, .22), (d + .14, w + .14, .44), tuple(c * .55 for c in wall), "Concrete") if not room else None
    m.box((-d / 2, 0, GF + .02), (d + .20, w + .20, .16), trim, "Trim") if not room else m.box((.06, 0, GF + .02), (.2, w + .1, .16), trim, "Trim")
    m.box((-d / 2, 0, top - .03), (d - .4, w - .4, .10), (.45, .43, .42), "Roof")
    crown(m, w, d, top, trim, wall, slot, deco)
    cols = max(2, int((w - 1.0) / 2.5))
    for f in range(1, floors):
        z = GF + FL * (f - 1) + 1.65
        for i in range(cols):
            y = (i - (cols - 1) / 2) * (w - 1.0) / cols
            if balcony and (i + f) % 2 == 0:
                window(m, 0, y, z - .22, 1.15, 2.05, trim, rng, sill=False)
                m.box((.55, y, z - 1.33), (1.1, 1.9, .13), trim, "Concrete", solid=True)
                for q in np.linspace(-.9, .9, 9):
                    m.cyl((1.05, y + q, z - 1.27), (1.05, y + q, z - .45), .018, colour=DARK, seg=6)
                m.box((1.05, y, z - .42), (.06, 1.9, .06), DARK, "Metal")
                m.hull((1.05, y, z - .85), (.08, 1.9, .9))
                for q in (-.95, .95):
                    m.box((.55, y + q, z - .42), (1.05, .05, .05), DARK, "Metal")
                if rng.random() < .7:
                    m.box((.80, y + .5, z - 1.10), (.32, .6, .30), (.70, .36, .24), "Plaster")
                    m.ball((.80, y + .5, z - .82), (.22, .34, .22), rng.choice([(.25, .50, .20), (.85, .30, .45), (.30, .55, .28)]), "Leaf", 10)
            else:
                window(m, 0, y, z, 1.15, 1.55, trim, rng, arch=deco == "dentil", shutter=shutter)
                if rng.random() < .16:
                    m.box((.26, y, z - .55), (.46, .72, .46), (.80, .80, .78), "Metal", solid=True)
            if rng.random() < .85:
                window(m, -d, y, z, 1.0, 1.4, trim, rng, "X")
        for i in range(max(1, int(d / 4.5))):
            x = -d + (i + .5) * d / max(1, int(d / 4.5))
            window(m, x, w / 2, z, 1.0, 1.4, trim, rng, "y")
            window(m, x, -w / 2, z, 1.0, 1.4, trim, rng, "Y")
    if shop:
        shopfront(m, w, shop, sign, awn, trim, rng, hole=bool(room))
    elif not room:
        for i in range(cols):
            y = (i - (cols - 1) / 2) * (w - 1.0) / cols
            if i == cols // 2:
                m.box((.06, y, 1.30), (.16, 1.5, 2.6), trim, "Trim")
                m.box((.12, y, 1.22), (.10, 1.1, 2.3), rng.choice([TEAL, CORAL, NAVY, PLUM]), "Wood")
                m.box((.35, y, .10), (.8, 1.8, .20), (.6, .58, .55), "Concrete", solid=True)
                m.ball((.22, y, 2.85), .13, (1, .85, .6), "Lamp", 10)
            else:
                window(m, 0, y, 2.0, 1.15, 1.7, trim, rng)
    # Drainpipes and back door
    for y in (-w / 2 + .22, w / 2 - .22):
        m.cyl((.12, y, .1), (.12, y, top - .3), .06, colour=tuple(c * .7 for c in trim), seg=8)
        for z in np.arange(1.2, top - 1, 2.4):
            m.box((.10, y, z), (.12, .20, .08), DARK, "Metal", .01)
    m.box((-d - .04, 0, 1.15), (.10, 1.2, 2.3), (.36, .40, .42), "Metal")
    m.box((-d - .30, 0, 2.65), (.7, 1.8, .10), DARK, "Metal", solid=True)
    m.cyl((-d - .10, 1.1, 2.4), (-d - .28, 1.1, 2.3), .10, .14, (1, .82, .55), "Lamp", 10)
    if neon:
        txt, col, upright = neon
        z = GF + FL * .9
        h = .62 * len(txt) + .5
        z = min(z, max(GF + .4, top - h - .4))
        m.box((.85, w / 2 - .7, z + h / 2), (1.0, .16, h), DARK, "Metal", solid=True)
        m.box((.85, w / 2 - .7, z + h / 2), (1.08, .10, h + .10), col, "Neon", glow=1)
        for i, ch in enumerate(txt):
            for yy, yaw in ((.10, 180), (-.10, 0)):
                m.text(ch, (.85, w / 2 - .7 + yy, z + h - .55 - .62 * i), .62, WHITE if sum(col) < 1.9 else CORAL, "Neon", .02, yaw)
        m.box((.2, w / 2 - .7, z + .3), (.4, .08, .08), DARK, "Metal")
    roof_things(m, w, d, top, rng, tank)
    return m


# ---------------------------------------------------------------- interiors
def table(m, x, y, z=.07, r=.45, c=WOOD):
    m.cyl((x, y, z), (x, y, z + .70), .05, colour=DARK)
    m.cyl((x, y, z + .70), (x, y, z + .76), r, colour=c, slot="Wood", seg=20)
    m.hull((x, y, z + .38), (r * 1.6, r * 1.6, .76))


def picture(m, x, y, z, w, h, rng):
    m.box((x, y, z), (.05, w, h), GOLD, "Trim")
    m.box((x + .02, y, z), (.04, w - .12, h - .12), rng.choice([CORAL, TEAL, SKY, PLUM, MINT]), "Trim")
    m.ball((x + .045, y, z - .03), (.01, w * .20, h * .22), rng.choice([CREAM, GOLD, DARK]), "Trim", 10)
    for k in (-1, 1):
        m.cyl((x + .045, y + k * w * .12, z + h * .12), (x + .045, y + k * w * .15, z + h * .28), w * .06, .005, DARK, "Trim", 6)


def ceiling_lamp(m, x, y, z=GF - .1, c=(1, .84, .58)):
    m.cyl((x, y, z), (x, y, z - .55), .015, colour=DARK)
    m.cyl((x, y, z - .55), (x, y, z - .80), .08, .32, CORAL, "Paint", 16)
    m.ball((x, y, z - .80), .13, c, "Lamp", 10)


def fill_home(m, w, d, rng):
    m.box((-d + 1.0, -w / 2 + 1.5, .45), (1.4, 2.2, .5), PLUM, "Plaster", .12, solid=True)
    m.box((-d + .55, -w / 2 + 1.5, .80), (.45, 2.2, .8), PLUM, "Plaster", .12, solid=True)
    for k in (-.55, .55):
        m.box((-d + .85, -w / 2 + 1.5 + k, .82), (.2, .6, .5), GOLD, "Plaster", .1)
    m.cyl((-d / 2, 0, .075), (-d / 2, 0, .09), 1.9, colour=CORAL, slot="Plaster", seg=32)
    m.cyl((-d / 2, 0, .085), (-d / 2, 0, .10), 1.5, colour=CREAM, slot="Plaster", seg=32)
    table(m, -d / 2, 0)
    m.box((-d + .5, w / 2 - 1.8, .6), (.6, 2.4, 1.1), WOOD, "Wood", solid=True)
    m.box((-d + .62, w / 2 - 1.8, 1.55), (.12, 1.1, .7), DARK, "Metal")
    m.box((-d + .69, w / 2 - 1.8, 1.55), (.02, .95, .56), (.45, .80, 1), "Neon", .004)
    m.box((-1.4, w / 2 - .65, 1.1), (1.8, .5, 2.1), WOOD, "Wood", solid=True)
    for s in range(3):
        for i in range(11):
            m.box((-2.15 + i * .15, w / 2 - .85, .55 + s * .62), (.10, .20, .38 + .08 * rng.random()), rng.choice([CORAL, TEAL, GOLD, PLUM, CREAM, NAVY]), "Trim", .01)
    for i in range(3):
        picture(m, -d + .33, -w / 2 + 1.0 + i * 1.1, 2.4, .7, .8, rng)
    m.box((-d / 2 + 1, -w / 2 + .8, .28), (1.0, .9, .42), (.72, .55, .36), "Wood", solid=True)
    ceiling_lamp(m, -d / 2, 0)


def fill_diner(m, w, d, rng):
    for i in range(int(d)):
        for j in range(int(w)):
            if (i + j) % 2:
                m.box((-d + .5 + i * .98, -w / 2 + .5 + j * .98, .072), (.98, .98, .012), DARK, "Trim", .002)
    m.box((-d + 2.0, 0, .58), (.8, w - 2.4, 1.0), PINK, "Paint", .06, solid=True)
    m.box((-d + 2.0, 0, 1.12), (1.0, w - 2.2, .09), WHITE, "Paint", .03)
    m.box((-d + .5, 0, 1.6), (.5, w - 2.4, .08), STEEL, "Metal")
    for i in range(14):
        y = -w / 2 + 1.6 + i * (w - 3.2) / 13
        m.cyl((-d + .5, y, 1.65), (-d + .5, y, 1.98), .07, .05, rng.choice([PINK, MINT, CREAM, CORAL, SKY]), "Paint", 10)
    for i in range(int((w - 3) / 1.1)):
        y = -w / 2 + 2 + i * 1.1
        m.cyl((-d + 3.0, y, .07), (-d + 3.0, y, .62), .05, colour=STEEL)
        m.cyl((-d + 3.0, y, .62), (-d + 3.0, y, .74), .24, colour=CORAL, slot="Paint", seg=18)
    for k in (-1, 1):
        for x in (-1.6, -3.6):
            table(m, x, k * (w / 2 - 1.3), c=WHITE)
    m.text("MILK BAR", (-d + .36, 0, 2.75), .75, (.40, 1, .92), "Neon")
    for y in (-w / 4, w / 4):
        ceiling_lamp(m, -d / 2, y)


def fill_garage(m, w, d, rng):
    m.box((-d + .7, 0, .5), (.8, w * .6, .9), CORAL, "Paint", solid=True)
    m.box((-d + .7, 0, .98), (.9, w * .6 + .1, .08), STEEL, "Metal")
    m.box((-d + .34, 0, 2.1), (.05, w * .5, 1.1), (.72, .62, .44), "Wood")
    for i in range(12):
        m.cyl((-d + .39, -w * .22 + i * w * .04, 2.4), (-d + .39, -w * .22 + i * w * .04, 1.8 + .3 * rng.random()), .025, colour=STEEL, seg=6)
    for k in (-1, 1):
        for i in range(4):
            m.cyl((-d + 2.5 + i * .02, k * (w / 2 - .8), .07 + i * .24), (-d + 2.5, k * (w / 2 - .8), .30 + i * .24), .38, colour=DARK, slot="Rubber", seg=20)
        m.hull((-d + 2.5, k * (w / 2 - .8), .55), (.7, .7, 1.0))
    m.box((-3.0, 0, .078), (3.8, 2.6, .012), GOLD, "Trim", .002)
    m.box((-3.0, 0, .084), (3.6, 2.4, .012), (.34, .35, .38), "Concrete", .002)
    for y in (-w / 4, w / 4):
        ceiling_lamp(m, -d / 2, y, c=(.85, .95, 1))


def fill_arcade(m, w, d, rng):
    for k in (-1, 1):
        for i in range(int(d / 1.4) - 1):
            x, y = -d + 1.3 + i * 1.4, k * (w / 2 - .75)
            c = rng.choice([PLUM, CORAL, TEAL, NAVY, PINK])
            m.box((x, y, 1.0), (.8, .8, 1.9), c, "Paint", .05, solid=True)
            m.box((x, y - k * .39, 1.35), (.62, .06, .5), rng.choice([(.3, 1, .9), (1, .4, .8), (.5, .7, 1), (1, .85, .3)]), "Neon", .01)
            m.box((x, y - k * .48, .98), (.7, .22, .10), DARK, "Trim")
            m.box((x, y - k * .40, 1.82), (.7, .06, .22), GOLD, "Neon", .01)
    m.box((-d + .9, 0, .58), (.7, 2.6, 1.0), NAVY, "Paint", .05, solid=True)
    m.text("NINE BIT", (-d + .36, 0, 2.7), .7, (1, .35, .80), "Neon")
    for x in (-d * .3, -d * .65):
        ceiling_lamp(m, x, 0, c=(.80, .55, 1))


def bank():
    """First Fidelity Fur: a columned hall with a lobby and a vault, under a stepped tower."""
    m, rng = Model("Bank"), random.Random(5)
    w, d, t, H = 24.0, 24.0, .5, 7.0
    stone, trim = (.86, .81, .70), (.95, .91, .82)
    for i in range(4):  # steps
        m.box((2.2 - i * .55, 0, .14 + i * .28), (1.1 + i * .6, w * .62, .30), stone, "Concrete", solid=True)
    base = 1.12
    m.box((-d / 2, 0, base / 2), (d, w, base), tuple(c * .8 for c in stone), "Concrete", solid=True)
    door = 4.0
    for c, s in (((-d + t / 2, 0), (t, w)), ((-d / 2, w / 2 - t / 2), (d, t)), ((-d / 2, -w / 2 + t / 2), (d, t))):
        m.box((*c, base + H / 2), (*s, H), stone, "Concrete", solid=True)
    side = (w - door) / 2
    for k in (-1, 1):
        m.box((-1.5, k * (door + side) / 2, base + H / 2), (t, side, H), stone, "Concrete", solid=True)
        for i in range(2):
            window(m, -1.25, k * (4.4 + i * 3.4), base + 3.0, 1.7, 3.4, trim, rng)
        for i in range(3):  # columns
            y = k * (2.9 + i * 3.6)
            m.box((-.35, y, base + .22), (1.15, 1.15, .44), trim, "Concrete", solid=True)
            m.cyl((-.35, y, base + .44), (-.35, y, base + H - .5), .44, .38, trim, "Concrete", 22, solid=True)
            m.box((-.35, y, base + H - .28), (1.1, 1.1, .5), trim, "Concrete")
    m.box((-1.5, 0, base + H - 1.2), (t, door, 2.4), stone, "Concrete", solid=True)
    m.box((-d / 2, 0, base + H - .08), (d - 1.0, w - 1.0, .16), trim, "Trim")
    m.box((-d / 2, 0, base + .03), (d - .8, w - .8, .08), (.90, .87, .80), "Trim", solid=True)
    for i in range(15):  # marble chequers
        for j in range(15):
            if (i + j) % 2:
                m.box((-d + 1.2 + i * 1.54, -w / 2 + 1.2 + j * 1.54, base + .072), (1.54, 1.54, .012), (.30, .40, .40), "Trim", .003)
    m.box((-7.5, 0, base + .08), (9, 3.0, .03), (.60, .12, .16), "Plaster", .005)
    top = base + H
    m.box((-d / 2 + .3, 0, top + .7), (d + 1.4, w + 1.0, 1.4), stone, "Concrete", .08, solid=True)
    m.text("FIRST FIDELITY FUR", (1.06, 0, top + .72), 1.0, GOLD, "Neon", .05)
    # Vault wall and door frame
    vx = -d + 6.5
    for k in (-1, 1):
        m.box((vx, k * (w / 4 + .75), base + H / 2), (t, w / 2 - 1.5, H), (.52, .54, .58), "Metal", solid=True)
    m.box((vx, 0, base + 4.9), (t, 3.0, H - 2.8), (.52, .54, .58), "Metal", solid=True)
    for a in range(16):
        q = a * math.tau / 16
        if math.sin(q) > -.35:
            m.box((vx + .30, 1.75 * math.cos(q), base + 1.75 + 1.75 * math.sin(q)), (.16, .38, .38), GOLD, "Metal", .03, rot=(math.degrees(q), 0, 0))
    for k in (-1, 1):  # deposit boxes
        for i in range(8):
            for j in range(5):
                m.box((-d + 1.2 + i * .62, k * (w / 2 - .62), base + .7 + j * .56), (.58, .16, .52), (.66, .62, .50) if (i * j) % 7 else GOLD, "Metal", .02)
    for x, y in ((-d + 3.2, 0), (-d + 2.0, 4.0), (-d + 2.0, -4.0)):
        m.box((x, y, base + .45), (1.2, 1.8, .8), DARK, "Metal", solid=True)
    # Lobby counters, desks, ropes and lamps
    for k in (-1, 1):
        m.box((-11.5, k * 6.8, base + .62), (.9, 7.5, 1.1), (.40, .22, .14), "Wood", .05, solid=True)
        m.box((-11.5, k * 6.8, base + 1.20), (1.1, 7.7, .08), (.92, .90, .86), "Trim")
        for i in range(4):
            m.box((-11.4, k * (4.2 + i * 1.8), base + 1.75), (.05, 1.5, .95), GOLD, "Metal", .01) if i % 2 else None
        for x in (-4.5, -8.0):
            m.cyl((x, k * 2.0, base + .07), (x, k * 2.0, base + .95), .04, colour=GOLD)
            m.ball((x, k * 2.0, base + 1.0), .07, GOLD, "Metal", 10)
        m.cyl((-4.5, k * 2.0, base + .85), (-8.0, k * 2.0, base + .85), .035, colour=(.60, .10, .16), slot="Plaster")
        m.box((-5.5, k * 8.0, base + .5), (1.5, 2.0, .85), (.40, .22, .14), "Wood", .04, solid=True)
        m.box((-3.2, k * (w / 2 - 1.2), base + .55), (.8, .8, .9), GOLD, "Paint", solid=True)
        for i in range(9):
            a = i * math.tau / 9
            m.cyl((-3.2, k * (w / 2 - 1.2), base + 1.0), (-3.2 + .6 * math.cos(a), k * (w / 2 - 1.2) + .6 * math.sin(a), base + 2.0), .05, .005, (.20, .48, .22), "Leaf", 6)
        for x in (-5, -10, -15, -21):
            m.cyl((x, k * 5, base + H - .2), (x, k * 5, base + H - 1.4), .02, colour=GOLD)
            m.ball((x, k * 5, base + H - 1.6), .32, (1, .86, .62), "Lamp", 14)
    # Tower
    z = top + 1.4
    m.box((-d / 2 + .3, 0, z + .02), (d + .6, w + .2, .10), (.45, .43, .42), "Roof")
    for tw, fl in ((15.0, 5), (11.0, 2)):
        h = fl * FL
        m.box((-d / 2, 0, z + h / 2), (tw, tw, h), stone, "Concrete", .06, solid=True)
        for f in range(fl):
            for i in range(int(tw / 2.4)):
                q = (i - (int(tw / 2.4) - 1) / 2) * 2.3
                zz = z + f * FL + 1.6
                window(m, -d / 2 + tw / 2, q, zz, 1.1, 1.8, trim, rng)
                window(m, -d / 2 - tw / 2, q, zz, 1.1, 1.8, trim, rng, "X")
                window(m, -d / 2 + q, tw / 2, zz, 1.1, 1.8, trim, rng, "y")
                window(m, -d / 2 + q, -tw / 2, zz, 1.1, 1.8, trim, rng, "Y")
        z += h
        m.box((-d / 2, 0, z + .15), (tw + .7, tw + .7, .5), trim, "Trim", .06, solid=True)
        z += .4
    m.box((-d / 2, 0, z + 1.0), (4.4, 4.4, 2.0), stone, "Concrete", .06, solid=True)
    m.cyl((-d / 2, 0, z + 2.0), (-d / 2, 0, z + 5.0), 1.9, .15, (.20, .55, .50), "Metal", 24)
    m.ball((-d / 2, 0, z + 5.3), .55, GOLD, "Neon", 18)
    for k in (-1, 1):  # a cat's ears on the finial
        m.cyl((-d / 2, k * .28, z + 5.7), (-d / 2, k * .36, z + 6.25), .20, .01, GOLD, "Neon", 10)
    return m


def vault_door():
    m = Model("VaultDoor")
    m.cyl((0, 0, 1.75), (.35, 0, 1.75), 1.62, colour=(.70, .72, .76), seg=44)
    m.cyl((.35, 0, 1.75), (.42, 0, 1.75), 1.35, colour=(.55, .57, .62), seg=44)
    m.cyl((.42, 0, 1.75), (.60, 0, 1.75), .18, colour=GOLD, seg=20)
    for a in range(5):
        q = a * math.tau / 5
        m.cyl((.55, 0, 1.75), (.55, .75 * math.cos(q), 1.75 + .75 * math.sin(q)), .05, colour=GOLD, seg=8)
        m.ball((.55, .75 * math.cos(q), 1.75 + .75 * math.sin(q)), .10, GOLD, "Metal", 10)
    for a in range(12):
        q = a * math.tau / 12
        m.cyl((.35, 1.48 * math.cos(q), 1.75 + 1.48 * math.sin(q)), (.45, 1.48 * math.cos(q), 1.75 + 1.48 * math.sin(q)), .07, colour=GOLD, seg=8)
    m.hull((.15, 0, 1.75), (.4, 3.1, 3.5))
    return m


BUILDINGS = {
    "HouseCoral": lambda: building("HouseCoral", 10, 11, 3, CORAL, CREAM, balcony=True, deco="step"),
    "HouseMint": lambda: building("HouseMint", 10, 11, 4, MINT, WHITE, shutter=TEAL, shop="YARN BARN", awn=TEAL, sign=GOLD),
    "HouseSky": lambda: building("HouseSky", 8, 11, 3, SKY, WHITE, shutter=NAVY, shop="FISH & CO", awn=NAVY, sign=WHITE),
    "HouseSand": lambda: building("HouseSand", 12, 11, 3, SAND, CREAM, balcony=True, shop="CAFE PAWS", awn=CORAL, sign=CORAL),
    "BrickLow": lambda: building("BrickLow", 10, 11, 2, BRICK, CREAM, "Brick", shop="LITTER & SONS", awn=OLIVE, sign=GOLD, deco="dentil"),
    "BrickMid": lambda: building("BrickMid", 12, 12, 4, (.55, .25, .19), CREAM, "Brick", deco="dentil", tank=True),
    "BrickTall": lambda: building("BrickTall", 14, 12, 6, (.48, .30, .26), SAND, "Brick", deco="dentil", tank=True, shop="NINE LIVES INSURANCE", awn=NAVY, sign=GOLD),
    "DecoPink": lambda: building("DecoPink", 14, 12, 4, (.95, .66, .70), WHITE, deco="step", neon=("MEOWTEL", (.20, .95, .90), True), shop="LOBBY", awn=PINK, sign=PINK),
    "DecoTeal": lambda: building("DecoTeal", 12, 12, 5, (.30, .66, .66), CREAM, deco="step", neon=("PURR", (1, .30, .62), True), shop="THE SCRATCH CLUB", awn=PLUM, sign=PINK),
    "DecoGold": lambda: building("DecoGold", 10, 12, 4, (.95, .78, .50), WHITE, deco="step", balcony=True, neon=("SUSHI", (1, .42, .22), True), shop="RAW DEAL", awn=CORAL, sign=CORAL),
    "OfficeA": lambda: building("OfficeA", 14, 14, 7, (.62, .66, .72), WHITE, "Concrete", shop="CLAW & ORDER LLP", awn=DARK, sign=WHITE),
    "OfficeB": lambda: building("OfficeB", 12, 14, 9, (.74, .68, .60), CREAM, "Concrete", deco="dentil", tank=True),
    "Home": lambda: building("Home", 12, 11, 3, (.78, .56, .66), CREAM, deco="step", shutter=PLUM, shop="OLIVE'S ROOMS", awn=PLUM, sign=GOLD, room=dict(fill=fill_home, dado=PLUM, ceiling=CREAM)),
    "MilkBar": lambda: building("MilkBar", 14, 12, 2, (.97, .82, .84), WHITE, deco="step", shop="MABEL'S MILK BAR", awn=PINK, sign=(.40, 1, .92), neon=("MILK", (1, .50, .72), True), room=dict(fill=fill_diner, floor=WHITE, floor_slot="Trim", dado=MINT)),
    "Garage": lambda: building("Garage", 16, 13, 2, (.42, .52, .56), CREAM, "Brick", shop="WRENCH AUTO BODY", awn=GOLD, sign=GOLD, room=dict(fill=fill_garage, door=6.0, floor=(.45, .45, .47), floor_slot="Concrete", dado=NAVY)),
    "Arcade": lambda: building("Arcade", 14, 12, 3, (.30, .22, .42), (.90, .80, .95), deco="step", neon=("ARCADE", (.30, .90, 1), True), shop="NINE BIT ARCADE", awn=NAVY, sign=(1, .35, .80), room=dict(fill=fill_arcade, floor=(.22, .16, .32), floor_slot="Trim", dado=NAVY, ceiling=(.18, .14, .26))),
    "Bank": bank, "VaultDoor": vault_door,
}


# ---------------------------------------------------------------- props
def props():
    out = {}

    def new(n):
        out[n] = Model(n)
        return out[n]
    rng = random.Random(3)
    m = new("Lamp")
    m.cyl((0, 0, 0), (0, 0, .5), .16, .10, DARK, solid=True)
    m.cyl((0, 0, .5), (0, 0, 4.7), .055, .045, DARK)
    m.cyl((0, 0, 4.6), (1.3, 0, 4.95), .04, colour=DARK)
    m.cyl((1.3, 0, 4.98), (1.3, 0, 4.76), .10, .30, TEAL, "Paint", 18)
    m.ball((1.3, 0, 4.74), (.21, .21, .11), (1, .82, .56), "Lamp", 14)
    m.hull((0, 0, 2.4), (.14, .14, 4.8))
    m = new("Signal")
    m.cyl((0, 0, 0), (0, 0, 4.4), .07, colour=DARK)
    m.cyl((0, 0, 4.3), (3.4, 0, 4.5), .05, colour=DARK)
    m.box((3.2, 0, 4.1), (.32, .30, .95), (.95, .72, .15), "Paint")
    m.hull((0, 0, 2.2), (.16, .16, 4.4))
    m = new("Bulb")
    m.ball((0, 0, 0), .11, WHITE, "Neon", 12)
    m = new("Bench")
    for i in range(3):
        m.box((-.16 + i * .17, 0, .46), (.14, 1.7, .05), WOOD, "Wood", .01)
    for i in range(2):
        m.box((-.30, 0, .68 + i * .18), (.05, 1.7, .14), WOOD, "Wood", .01)
    for y in (-.7, .7):
        m.box((-.05, y, .23), (.5, .07, .44), DARK, "Metal")
        m.box((-.32, y, .62), (.06, .07, .55), DARK, "Metal")
    m.hull((-.05, 0, .25), (.55, 1.7, .5))
    m = new("Bin")
    m.cyl((0, 0, 0), (0, 0, .78), .24, .28, (.20, .42, .38), "Paint", 18)
    m.cyl((0, 0, .78), (0, 0, .92), .30, .12, DARK, "Metal", 18)
    m.hull((0, 0, .45), (.46, .46, .9))
    m = new("Dumpster")
    m.box((0, 0, .72), (1.15, 2.1, 1.05), (.16, .42, .36), "Paint", .04, solid=True)
    m.box((-.05, 0, 1.30), (1.2, 2.15, .09), DARK, "Metal", rot=(0, 6, 0))
    for y in (-.8, 0, .8):
        m.box((.59, y, .72), (.05, .08, 1.0), (.12, .34, .30), "Paint")
    for x in (-.4, .4):
        for y in (-.8, .8):
            m.cyl((x, y - .05, .10), (x, y + .05, .10), .10, colour=DARK, slot="Rubber")
    m = new("Crate")
    m.box((0, 0, .45), (.86, .86, .86), (.62, .42, .24), "Wood", .02, solid=True)
    for s in (-1, 1):
        for k in (-.38, .38):
            m.box((s * .44, k, .45), (.05, .12, .90), WOOD, "Wood", .01)
            m.box((k, s * .44, .45), (.12, .05, .90), WOOD, "Wood", .01)
            m.box((s * .44, 0, .45 + k), (.05, .9, .12), WOOD, "Wood", .01)
            m.box((0, s * .44, .45 + k), (.9, .05, .12), WOOD, "Wood", .01)
    m = new("CardBox")
    card = (.72, .54, .35)
    for s in (-1, 1):
        m.box((s * .42, 0, .34), (.03, .84, .66), card, "Wood", .004)
        m.box((0, s * .42, .34), (.84, .03, .66), card, "Wood", .004)
        m.box((s * .62, 0, .72), (.42, .84, .02), card, "Wood", .004, rot=(0, s * 24, 0))
    m.box((0, 0, .02), (.84, .84, .03), card, "Wood", .004)
    m = new("Hydrant")
    m.cyl((0, 0, 0), (0, 0, .62), .13, .12, CORAL, "Paint", 14)
    m.ball((0, 0, .64), .13, CORAL, "Paint", 12)
    m.cyl((0, -.20, .44), (0, .20, .44), .06, colour=GOLD)
    m.hull((0, 0, .38), (.3, .36, .76))
    m = new("Mailbox")
    m.box((0, 0, .72), (.5, .5, .85), NAVY, "Paint", .08, solid=True)
    m.box((.26, 0, .95), (.02, .34, .07), DARK, "Trim")
    for x in (-.18, .18):
        for y in (-.18, .18):
            m.box((x, y, .15), (.06, .06, .3), DARK, "Metal")
    m = new("Vending")
    m.box((0, 0, 1.0), (.8, 1.0, 2.0), CORAL, "Paint", .05, solid=True)
    m.box((.41, -.12, 1.15), (.04, .62, 1.3), (.65, .92, 1), "Neon", .01)
    for i in range(4):
        for j in range(3):
            m.cyl((.45, -.32 + j * .2, .70 + i * .30), (.45, -.32 + j * .2, .88 + i * .30), .05, colour=rng.choice([PINK, GOLD, TEAL, WHITE]), slot="Paint", seg=8)
    m = new("Planter")
    m.box((0, 0, .30), (.7, 1.8, .6), (.72, .68, .62), "Concrete", .05, solid=True)
    for i in range(7):
        m.ball((rng.uniform(-.15, .15), -.7 + i * .23, .68), (.24, .22, .22), rng.choice([(.24, .46, .18), (.32, .54, .22)]), "Leaf", 10)
    for i in range(12):
        m.ball((rng.uniform(-.25, .25), rng.uniform(-.8, .8), .86), .055, rng.choice([PINK, CORAL, GOLD, WHITE]), "Leaf", 8)
    m = new("Stall")
    for x in (-.8, .8):
        for y in (-1.3, 1.3):
            m.cyl((x, y, 0), (x, y, 2.35 + (.3 if x < 0 else 0)), .04, colour=WOOD, slot="Wood", seg=8)
    m.box((.1, 0, .45), (1.5, 2.6, .85), (.58, .38, .22), "Wood", solid=True)
    for i in range(8):
        c = CORAL if i % 2 else CREAM
        y = -1.4 + i * .35
        m.quad([(-1.0, y, 2.75), (1.25, y, 2.20), (1.25, y + .35, 2.20), (-1.0, y + .35, 2.75)], c, "Plaster")
        m.quad([(-1.0, y + .35, 2.71), (1.25, y + .35, 2.16), (1.25, y, 2.16), (-1.0, y, 2.71)], c, "Plaster")
    m.hull((.1, 0, 2.45), (2.2, 2.8, .16))
    for i in range(3):
        c = [(.75, .82, .88), (.95, .55, .30), (.55, .75, .30)][i]
        m.box((.1, -.85 + i * .85, .93), (1.2, .75, .14), CREAM, "Wood")
        for q in range(14):
            m.ball((.1 + rng.uniform(-.5, .5), -.85 + i * .85 + rng.uniform(-.28, .28), 1.04), (.13, .07, .05), c, "Paint", 8)
    m = new("Vase")
    prof = [(.07, 0), (.10, .03), (.16, .16), (.17, .26), (.10, .38), (.06, .44), (.09, .50)]
    for (r0, z0), (r1, z1) in zip(prof, prof[1:]):
        m.cyl((0, 0, z0), (0, 0, z1), r0, r1, SKY, "Paint", 18)
    m.hull((0, 0, .25), (.28, .28, .5))
    m = new("Parasol")
    m.cyl((0, 0, 0), (0, 0, 2.4), .035, colour=WHITE)
    for i in range(10):
        a, b = i * math.tau / 10, (i + 1) * math.tau / 10
        tri = [(0, 0, 2.55), (1.35 * math.cos(a), 1.35 * math.sin(a), 2.05), (1.35 * math.cos(b), 1.35 * math.sin(b), 2.05)]
        m.add(tri, [(0, 1, 2)], CORAL if i % 2 else WHITE, "Plaster")
        m.add([(p[0], p[1], p[2] - .03) for p in tri], [(2, 1, 0)], CORAL if i % 2 else WHITE, "Plaster")
    table(m, 0, 0, 0, .5, WHITE)
    m = new("Fence")
    for i in range(13):
        m.cyl((0, -1.5 + i * .25, .1), (0, -1.5 + i * .25, 1.7), .014, colour=STEEL, seg=6)
    for z in (.12, .9, 1.7):
        m.cyl((0, -1.55, z), (0, 1.55, z), .03, colour=STEEL, seg=8)
    m.hull((0, 0, .9), (.10, 3.1, 1.75))
    m = new("Bollard")
    m.cyl((0, 0, 0), (0, 0, .72), .09, .08, DARK, "Metal", 14, solid=True)
    m.cyl((0, 0, .52), (0, 0, .62), .095, colour=GOLD)
    m = new("Barrier")
    m.box((0, 0, .75), (.08, 2.4, .32), CORAL, "Paint")
    for i in range(4):
        m.box((.005, -.9 + i * .6, .75), (.085, .28, .32), WHITE, "Paint", .01)
    for y in (-.95, .95):
        m.box((0, y, .4), (.5, .07, .8), DARK, "Metal")
    m.hull((0, 0, .5), (.3, 2.4, 1.0))
    m = new("Cone")
    m.box((0, 0, .03), (.42, .42, .05), DARK, "Rubber")
    m.cyl((0, 0, .05), (0, 0, .66), .15, .03, CORAL, "Paint", 14)
    m.cyl((0, 0, .30), (0, 0, .42), .108, .083, WHITE, "Paint", 14)
    m.hull((0, 0, .3), (.3, .3, .6))
    m = new("Beam")  # A walkable cable bridge between roofs, 18 m
    m.box((0, 0, 0), (18.4, .42, .10), WOOD, "Wood", solid=True)
    for i in range(37):
        m.box((-9 + i * .5, 0, .06), (.36, .62, .05), (.60, .42, .26), "Wood", .01)
    for k in (-.3, .3):
        m.cyl((-9.1, k, .04), (9.1, k, .04), .03, colour=DARK)
        for i in range(12):
            m.ball((-8.6 + i * 1.56, k, -.12), .07, [CORAL, GOLD, TEAL, PINK][i % 4], "Lamp", 8)
    m = new("Billboard")
    for y in (-2.4, 2.4):
        m.box((-.2, y, 1.2), (.18, .18, 2.4), DARK, "Metal", solid=True)
    m.box((0, 0, 3.6), (.25, 7.0, 3.2), DARK, "Metal", solid=True)
    m.box((.13, 0, 3.6), (.04, 6.7, 2.9), (.98, .55, .42), "Trim", .01)
    m.ball((.16, -2.0, 3.55), (.03, 1.1, 1.1), GOLD, "Trim", 28)
    m.text("ELECT\nBARKS", (.18, 1.0, 3.95), .95, WHITE, "Neon", .02)
    m.text("A FIRM PAW", (.18, 1.0, 2.55), .46, DARK, "Trim", .02)
    m = new("Fountain")
    m.cyl((0, 0, 0), (0, 0, .55), 3.2, 3.2, (.82, .78, .70), "Concrete", 40)
    m.cyl((0, 0, .50), (0, 0, .57), 2.85, 2.85, (.20, .52, .60), "Glass", 40, glow=0)
    m.cyl((0, 0, .55), (0, 0, 1.6), .65, .45, (.82, .78, .70), "Concrete", 24)
    m.hull((0, 0, .28), (5.6, 5.6, .56))
    m.hull((0, 0, 1.6), (1.0, 1.0, 2.6))
    for c, r in (((0, 0, 2.05), (.42, .34, .55)), ((.18, 0, 2.72), (.30, .30, .28))):  # seated stone cat
        m.ball(c, r, GOLD, "Metal", 18)
    for k in (-1, 1):
        m.cyl((.16, k * .17, 2.92), (.16, k * .21, 3.20), .10, .01, GOLD, "Metal", 10)
        m.cyl((.30, k * .14, 1.6), (.26, k * .14, 2.1), .09, .10, GOLD, "Metal", 10)
    m = new("Sardine")
    m.ball((0, 0, 0), (.26, .06, .10), GOLD, "Metal", 18)
    m.cyl((-.22, 0, 0), (-.40, 0, 0), .03, .13, GOLD, "Metal", 4)
    m.ball((.17, .045, .025), .02, DARK, "Metal", 8)
    m.ball((.17, -.045, .025), .02, DARK, "Metal", 8)
    m = new("Crown")
    m.cyl((0, 0, 0), (0, 0, .10), .18, .18, GOLD, "Metal", 20)
    for i in range(6):
        a = i * math.tau / 6
        m.cyl((.15 * math.cos(a), .15 * math.sin(a), .10), (.18 * math.cos(a), .18 * math.sin(a), .26), .05, .005, GOLD, "Metal", 6)
        m.ball((.18 * math.cos(a), .18 * math.sin(a), .27), .025, CORAL, "Paint", 8)
    m = new("Goldbar")
    m.box((0, 0, .06), (.30, .14, .11), GOLD, "Metal", .02)
    m = new("Yarn")
    m.ball((0, 0, 0), .16, PINK, "Plaster", 18)
    for i in range(7):
        a = i * math.pi / 7
        n = 22
        ring = [(.165 * math.cos(q * math.tau / n), .165 * math.sin(q * math.tau / n) * math.cos(a), .165 * math.sin(q * math.tau / n) * math.sin(a)) for q in range(n)]
        for q in range(n):
            m.cyl(ring[q], ring[(q + 1) % n], .012, colour=(1, .62, .78), slot="Plaster", seg=5)
    m = new("Marker")
    m.cyl((0, 0, 0), (0, 0, 1), 1, 1, WHITE, "Neon", 40)
    # Trees
    m = new("Palm")
    px = [(0, 0, 0), (.12, 0, 1.6), (.34, 0, 3.2), (.68, 0, 4.7), (1.1, 0, 6.0)]
    for i in range(4):
        m.cyl(px[i], px[i + 1], .20 - i * .025, .175 - i * .025, (.56, .42, .28), "Wood", 12)
        for k in range(5):
            p = Vector(px[i]).lerp(Vector(px[i + 1]), k / 5)
            m.cyl(p, p + Vector((.01, 0, .06)), .215 - i * .025 - k * .004, .19 - i * .025, (.46, .33, .21), "Wood", 10)
    m.hull((.10, 0, 1.6), (.34, .34, 3.2))
    for i in range(13):
        a = i * math.tau / 13 + rng.uniform(-.12, .12)
        L, lift = rng.uniform(2.3, 2.9), rng.uniform(.25, .95)
        pts = []
        for k in range(8):
            t = k / 7
            pts.append(Vector((1.1 + math.cos(a) * L * t, math.sin(a) * L * t, 6.0 + lift * t * 1.9 - 2.3 * t * t)))
        s = Vector((-math.sin(a), math.cos(a), 0))
        g = rng.choice([(.24, .48, .20), (.30, .56, .24), (.20, .42, .18)])
        for k in range(7):
            w0, w1 = .34 * math.sin(math.pi * min(1, .15 + k / 7.6)), .34 * math.sin(math.pi * min(1, .15 + (k + 1) / 7.6))
            for sd in (-1, 1):
                p, q = pts[k], pts[k + 1]
                m.quad([p, q, q + s * sd * w1 - Vector((0, 0, w1 * .55)), p + s * sd * w0 - Vector((0, 0, w0 * .55))], g, "Leaf")
    for k in range(4):
        m.ball((1.1 + .2 * math.cos(k * 1.6), .2 * math.sin(k * 1.6), 5.82), .13, (.42, .28, .16), "Wood", 10)

    def tree(n, cols, H, R, seed):
        m = new(n)
        r = random.Random(seed)
        m.cyl((0, 0, 0), (.05, .03, H), .17, .10, (.36, .26, .19), "Wood", 12)
        m.hull((0, 0, H / 2), (.34, .34, H))
        blobs = [(np.array((r.uniform(-.6, .6), r.uniform(-.6, .6), r.uniform(-.25, .75))) * R + (0, 0, H + R * .55), r.uniform(.45, .68) * R) for _ in range(9)]
        ns = [(np.array([r.gauss(0, 1) for _ in range(3)]) * 4.6 / R, r.uniform(0, 6)) for _ in range(6)]

        def f(P):
            d = np.full(P.shape[:-1], 9.0)
            for c, q in blobs:
                e = np.linalg.norm(P - c, axis=-1) - q
                h = np.clip(.5 + .5 * (e - d) / .18, 0, 1)
                d = e * (1 - h) + d * h - .18 * h * (1 - h)
            return d + sum(np.sin(P @ v + p) for v, p in ns) * .035 * R
        a = len(m.f)
        m.sdf(f, (-1.6 * R, -1.6 * R, H - R * .6), (1.6 * R, 1.6 * R, H + 2.0 * R), .075, cols[0], "Leaf")
        for i in range(a, len(m.f)):
            z = m.v[m.f[i][0]][2]
            t = max(0, min(1, (z - H + .2) / (R * 1.9)))
            m.c[i] = (*[cols[0][k] * (1 - t) + cols[1][k] * t for k in range(3)], 1)
    tree("TreeGreen", ((.16, .34, .16), (.46, .62, .24)), 2.4, 1.5, 1)
    tree("TreePink", ((.70, .30, .44), (.98, .70, .78)), 2.2, 1.35, 7)
    tree("Bush", ((.18, .36, .18), (.42, .58, .26)), .2, .62, 4)
    return out


# ---------------------------------------------------------------- vehicles
def rbox(P, c, h, r):
    q = np.abs(P - np.array(c)) - (np.array(h) - r)
    return np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - r


def smax(a, b, k):
    h = np.clip(.5 + .5 * (a - b) / k, 0, 1)
    return b * (1 - h) + a * h + k * h * (1 - h)


def smin(a, b, k):
    return -smax(-a, -b, k)


def car(name, L, W, belt, roof, cab, wheelbase, wr, colour, low=.24, open_top=False, box=False, light=None, trim=STEEL, stripe=None):
    """cab = (windscreen base, roof front, roof back, rear base) along x."""
    m = Model(name)
    a, b, c, e = cab
    h2 = W / 2
    wheels = [(wheelbase / 2, h2 - .16), (-wheelbase / 2, h2 - .16)]

    def body(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]
        nose = np.clip((np.abs(x) - L * .30) / (L * .2), 0, 1)
        d = rbox(P, (0, 0, (low + belt) / 2), (L / 2, h2, (belt - low) / 2), .16)
        d = smax(d, (z - (belt - .10 * nose ** 2)) * .95, .08)
        d = smax(d, (np.abs(y) - (h2 - .10 * nose ** 2)) * .95, .08)
        for wx, _ in wheels:
            d = smax(d, (wr * 1.24) - np.hypot(x - wx, z - wr), .035)
            fender = np.maximum(np.hypot(x - wx, z - wr) - wr * 1.42, np.abs(np.abs(y) - h2 + .10) - .11)
            fender = np.maximum(fender, wr * 1.22 - np.hypot(x - wx, z - wr))
            d = smin(d, fender, .05)
        if open_top:
            d = smax(d, -rbox(P, ((a + e) / 2 - .02, 0, belt + .10), ((a - e) / 2 - .10, h2 - .17, .50), .12), .04)
        # Door and bonnet seams
        for sx in ((a + b) / 2 + .10, (c + e) / 2 + .25):
            d = np.maximum(d, .012 - np.maximum(np.abs(x - sx), np.abs(z - (low + belt) / 2) - .24)) if not box else d
        return d

    def cabin(P, g=0.0):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]
        t = np.clip((z - belt) / (roof - belt), 0, 1)
        fr = a + (b - a) * t
        bk = e + (c - e) * t
        side = h2 - .07 - .17 * t
        d = np.maximum(np.maximum((x - fr) * .86, (bk - x) * .86), np.maximum(np.abs(y) - side, np.maximum(z - roof, belt - .15 - z)))
        return smax(d, (z - roof) + .05 * (np.abs(y) / h2) ** 2, .10) - g
    lo, hi = (-L / 2 - .1, -h2 - .1, low - .1), (L / 2 + .1, h2 + .1, belt + .15)
    m.sdf(body, lo, hi, .026, colour, "Paint")
    if stripe:
        for y in (-.22, .22):
            m.box(((a + L / 2) / 2 - .05, y, belt - .025), (L / 2 - a - .35, .20, .03), stripe, "Paint", .01)
    if not open_top:
        m.sdf(lambda P: cabin(P) + .012, (e - .2, -h2, belt - .2), (a + .2, h2, roof + .15), .026, colour if light != "roof" else WHITE, "Paint")

        def glass(P):
            x, y, z = P[..., 0], P[..., 1], P[..., 2]
            zone = np.maximum(belt + .07 - z, z - (roof - .11))
            t = np.clip((z - belt) / (roof - belt), 0, 1)
            fr, bk = a + (b - a) * t, e + (c - e) * t
            pillar = np.full(x.shape, -9.0)
            mids = [(b + c) / 2 + .08] if not box else []
            for q in mids + [None, None]:
                if q is not None:
                    pillar = np.maximum(pillar, .05 - np.abs(x - q))
            corner = np.minimum(np.abs(np.abs(y) - (h2 - .10 - .17 * t)), 9)
            edge = .085 - np.maximum(np.minimum(np.abs(x - fr), np.abs(x - bk)), corner)
            zone = np.maximum(zone, edge)
            zone = np.maximum(zone, np.where(np.abs(y) > h2 - .32, pillar, -9))
            if box:
                zone = np.maximum(zone, (b - .55) - x)
            return smax(cabin(P, .010), zone, .02)
        m.sdf(glass, (e - .2, -h2, belt - .1), (a + .2, h2, roof + .1), .026, (.07, .10, .14), "Glass", glow=0)
    else:
        for y in (-h2 + .24, h2 - .24):
            m.cyl((a, y * 1.04, belt - .02), (b + .12, y * .94, roof - .06), .028, colour=trim)
        m.cyl((b + .12, (-h2 + .24) * .94, roof - .06), (b + .12, (h2 - .24) * .94, roof - .06), .028, colour=trim)
        m.quad([(a, -h2 + .25, belt), (a, h2 - .25, belt), (b + .12, (h2 - .25) * .94, roof - .07), (b + .12, (-h2 + .25) * .94, roof - .07)], (.75, .88, .92), "Pane")
        for y in (-.40, .40):
            m.box(((a + e) / 2 + .02, y, belt - .36), (.62, .56, .20), CREAM, "Plaster", .07)
            m.box(((a + e) / 2 - .34, y, belt - .08), (.18, .56, .62), CREAM, "Plaster", .07, rot=(0, -10, 0))
        m.cyl((a - .32, .40, belt - .02), (a - .37, .40, belt + .02), .20, colour=DARK, slot="Rubber", seg=22)
        m.box((a - .16, 0, belt - .10), (.22, W - .5, .20), DARK, "Rubber", .05)
    # Lights, bumpers, grille, plate, mirrors
    f, zl = L / 2, belt - .22
    for y in (-h2 + .32, h2 - .32):
        m.ball((f - .07, y, zl), (.08, .15, .12), (1, .95, .80), "Lamp", 14)
        m.box((-f + .04, y, zl), (.08, .30, .13), (1, .10, .08), "Neon", .02, glow=.5)
        m.ball((a - .12, y * 1.42, belt + .10), (.07, .10, .07), colour, "Paint", 10)
    m.box((f - .03, 0, zl - .02), (.07, W * .42, .15), DARK, "Metal")
    for i in range(3):
        m.box((f, 0, zl - .07 + i * .05), (.05, W * .42, .018), trim, "Metal", .004)
    for s in (-1, 1):
        m.box((s * (f + .02), 0, low + .13), (.14, W - .16, .15), trim, "Metal", .05)
        m.box((s * (f + .07), 0, low + .27), (.02, .42, .13), CREAM, "Trim", .004)
    m.box(((a + e) / 2 * .2, 0, low + .02), (wheelbase - wr * 2.6, W - .20, .10), DARK, "Rubber")
    if light == "police":
        m.box(((b + c) / 2, 0, roof + .02), (.26, 1.1, .06), DARK, "Metal")
        m.box(((b + c) / 2, -.30, roof + .10), (.22, .46, .12), (1, .12, .12), "Neon", .03)
        m.box(((b + c) / 2, .30, roof + .10), (.22, .46, .12), (.15, .35, 1), "Neon", .03)
        for s in (-1, 1):
            m.box(((a + e) / 2, s * (h2 + .004), (low + belt) / 2 + .02), (1.6, .012, .40), WHITE, "Paint", .004)
            m.text("K-9", ((a + e) / 2, s * (h2 + .016), (low + belt) / 2 + .03), .34, NAVY, "Trim", .004, 180 if s > 0 else 0)
    if light == "taxi":
        m.box(((b + c) / 2, 0, roof + .09), (.24, .60, .20), (1, .90, .55), "Neon", .05)
        for s in (-1, 1):
            for i in range(14):
                m.box(((a + e) / 2 - .9 + i * .14, s * (h2 + .004), belt - .24 + (i % 2) * .07), (.14, .012, .07), DARK, "Trim", .002)
    if box:
        for s in (-1, 1):
            m.text("MEOW MOVERS", (-.75, s * (h2 - .045), (belt + roof) / 2 + .05), .36, CORAL, "Trim", .012, 180 if s > 0 else 0)
    m.hull((0, 0, (low + belt) / 2 + .02), (L, W, belt - low))
    if not open_top:
        m.hull(((a + e) / 2, 0, (belt + roof) / 2), ((a - e) * .82, W - .35, roof - belt))
    INFO[name] = dict(length=L * 100, width=W * 100, height=roof * 100, wheel=wr * 100, base=wheelbase * 100, track=(h2 - .16) * 200,
                      seat=[((a + e) / 2 + .02) * 100, -40, (belt - .27) * 100] if open_top else None)
    return m


INFO = {}
VEHICLES = {
    "Compact": lambda: car("Compact", 3.7, 1.75, .86, 1.36, (.70, .30, -.85, -1.10), 2.3, .32, (.96, .96, .96), open_top=True),
    "Muscle": lambda: car("Muscle", 4.75, 1.95, .86, 1.36, (.55, .02, -1.0, -1.40), 2.85, .37, (.96, .96, .96), open_top=True, stripe=DARK),
    "Taxi": lambda: car("Taxi", 4.4, 1.85, .90, 1.50, (.95, .35, -1.1, -1.65), 2.7, .34, (.99, .72, .12), light="taxi"),
    "Van": lambda: car("Van", 4.9, 2.0, 1.15, 2.20, (2.0, 1.45, -2.25, -2.34), 3.1, .37, (.96, .96, .96), low=.30, box=True),
    "Police": lambda: car("Police", 4.6, 1.9, .90, 1.50, (.95, .35, -1.1, -1.65), 2.8, .35, (.10, .14, .28), light="police"),
}


def wheel():
    m = Model("Wheel")
    n = 32
    prof = [(.60, -.42), (.92, -.50), (1.0, -.36), (1.0, .36), (.92, .50), (.60, .42)]
    for (r0, y0), (r1, y1) in zip(prof, prof[1:]):
        v = [(r * math.cos(i * math.tau / n), y * .50, r * math.sin(i * math.tau / n)) for r, y in ((r0, y0), (r1, y1)) for i in range(n)]
        m.add(v, [(i, n + i, n + (i + 1) % n, (i + 1) % n) for i in range(n)], (.07, .07, .08), "Rubber", True)
    for s in (-1, 1):
        m.cyl((0, s * .10, 0), (0, s * .19, 0), .62, .58, (.80, .81, .84), "Metal", 28)
        m.cyl((0, s * .19, 0), (0, s * .26, 0), .16, .12, GOLD, "Metal", 14)
        for i in range(5):
            a = i * math.tau / 5
            m.box((.36 * math.cos(a), s * .205, .36 * math.sin(a)), (.46, .05, .13), (.92, .92, .94), "Metal", .02, rot=(0, -math.degrees(a), 0))
    return m


# ---------------------------------------------------------------- layout
PX, PY, BX, BY, ROAD, WALK = 60, 52, 44, 36, 10, 3
NX, NY = 5, 4
X0, X1 = -PX * NX / 2, PX * NX / 2
Y0, Y1 = -PY * NY / 2, PY * NY / 2


def centre(i, j):
    return (i - (NX - 1) / 2) * PX, (j - (NY - 1) / 2) * PY


def layout():
    rng = random.Random(11)
    P, places, roofs = [], {}, []
    width = {k: v for k, v in dict(HouseCoral=10, HouseMint=10, HouseSky=8, HouseSand=12, BrickLow=10, BrickMid=12, BrickTall=14, DecoPink=14, DecoTeal=12,
                                   DecoGold=10, OfficeA=14, OfficeB=12, Home=12, MilkBar=14, Garage=16, Arcade=14).items()}
    floors = dict(HouseCoral=3, HouseMint=4, HouseSky=3, HouseSand=3, BrickLow=2, BrickMid=4, BrickTall=6, DecoPink=4, DecoTeal=5, DecoGold=4, OfficeA=7, OfficeB=9, Home=3, MilkBar=2, Garage=2, Arcade=3)
    depth = dict(HouseCoral=11, HouseMint=11, HouseSky=11, HouseSand=11, BrickLow=11, BrickMid=12, BrickTall=12, DecoPink=12, DecoTeal=12, DecoGold=12, OfficeA=14, OfficeB=14, Home=11, MilkBar=12, Garage=13, Arcade=12)

    def put(mesh, x, y, yaw=0, z=.15, s=1.0):
        P.append([mesh, round(x * 100, 1), round(y * 100, 1), round(z * 100, 1), round(yaw, 1), s])

    def row(cx, cy, south, names, gap=2.6):
        """A terrace along the north or south edge of a block. Front doors face the street."""
        total = sum(width[n] for n in names) + gap * (len(names) - 1)
        x = cx - total / 2
        fy = cy + (BY / 2 if south else -BY / 2)
        yaw = 90 if south else -90
        for n in names:
            w = width[n]
            bx = x + w / 2
            put(n, bx, fy, yaw)
            top = GF + FL * (floors[n] - 1) + .15
            roofs.append(dict(x=bx * 100, y=(fy + (-1 if south else 1) * depth[n] / 2) * 100, z=top * 100, w=w * 100, d=depth[n] * 100, mesh=n))
            if n not in places:
                places[n] = dict(x=bx * 100, y=(fy + (1.6 if south else -1.6)) * 100, z=15, yaw=yaw)
            x += w + gap
        x = cx - total / 2
        for n in names[:-1]:  # clutter in the gaps
            x += width[n] + gap
            put(rng.choice(["Bin", "Crate", "CardBox", "Crate"]), x - gap / 2 + rng.uniform(-.5, .5), fy + (-1 if south else 1) * rng.uniform(4, 9), rng.uniform(0, 90))

    def alley(cx, cy):
        for k in range(9):
            x = cx - 19 + k * 4.75 + rng.uniform(-1, 1)
            put(rng.choice(["Dumpster", "Crate", "CardBox", "Crate", "Bin", "Vase", "Dumpster", "CardBox"]), x, cy + rng.choice([-3.6, 3.6]) + rng.uniform(-.5, .5), rng.choice([0, 90, 180]) + rng.uniform(-8, 8))
        for k in (-1, 1):
            x = cx + k * rng.uniform(7, 12)
            put("Crate", x, cy + 3.4, 12)
            put("Crate", x + .95, cy + 3.5, -8)
            put("Crate", x + .45, cy + 3.45, 30, 1.03)
        for q in range(2):
            put("Fence", cx + rng.uniform(-6, 6), cy + (-1.8 if q else 1.8), 0)

    B = {
        (0, 0): (["BrickMid", "HouseSky", "BrickTall"], ["HouseMint", "BrickLow", "HouseCoral"]),
        (1, 0): (["OfficeB", "BrickMid", "HouseSand"], ["HouseSky", "BrickLow", "HouseSand"]),
        (2, 0): (["OfficeA", "OfficeB", "OfficeA"], ["BrickTall", "OfficeB", "HouseCoral"]),
        (3, 0): (["OfficeB", "OfficeA", "OfficeB"], ["OfficeA", "BrickMid", "OfficeB"]),
        (4, 0): (["BrickTall", "OfficeA", "BrickLow"], ["BrickMid", "BrickTall", "HouseCoral"]),
        (0, 1): (["HouseSand", "BrickLow", "HouseCoral"], ["HouseSky", "Home", "BrickMid"]),
        (1, 1): None,
        (2, 1): (["BrickMid", "OfficeA", "HouseCoral"], ["Garage", "BrickMid", "HouseSky"]),
        (3, 1): None,
        (4, 1): (["OfficeB", "BrickTall", "HouseMint"], ["BrickTall", "BrickMid", "HouseCoral"]),
        (0, 2): (["HouseCoral", "HouseMint", "BrickLow"], ["BrickMid", "HouseSky", "HouseSand"]),
        (1, 2): (["HouseSky", "MilkBar", "HouseMint"], ["HouseCoral", "BrickLow", "BrickMid"]),
        (2, 2): None,
        (3, 2): (["HouseSand", "BrickMid", "HouseCoral"], ["BrickTall", "HouseMint", "HouseSand"]),
        (4, 2): (["BrickMid", "BrickLow", "HouseSand"], ["HouseMint", "BrickTall", "HouseSky"]),
        (0, 3): (["BrickLow", "HouseSand", "HouseMint"], ["DecoGold", "DecoPink", "DecoTeal"]),
        (1, 3): (["HouseSky", "BrickMid", "HouseSand"], ["DecoTeal", "Arcade", "DecoGold"]),
        (2, 3): (["HouseMint", "BrickLow", "HouseCoral"], ["DecoPink", "DecoGold", "DecoPink"]),
        (3, 3): (["BrickMid", "HouseSand", "HouseSky"], ["DecoTeal", "DecoPink", "DecoGold"]),
        (4, 3): (["HouseCoral", "BrickTall", "HouseMint"], ["DecoGold", "DecoTeal", "DecoPink"]),
    }
    for (i, j), rows in B.items():
        cx, cy = centre(i, j)
        if rows:
            row(cx, cy, False, rows[0])
            row(cx, cy, True, rows[1])
            alley(cx, cy)
    # The Litterbox market
    cx, cy = centre(1, 1)
    places["Market"] = dict(x=cx * 100, y=cy * 100, z=15, yaw=0)
    for a in range(4):
        for b in range(3):
            put("Stall", cx - 15 + a * 10, cy - 11 + b * 11, 90 if (a + b) % 2 else -90)
            for q in range(3):
                put(rng.choice(["Vase", "Crate", "Vase", "CardBox"]), cx - 15 + a * 10 + rng.uniform(1.7, 3.6) * rng.choice([-1, 1]), cy - 11 + b * 11 + rng.uniform(-2, 2), rng.uniform(0, 90))
    for x, y in ((-20, -16), (20, -16), (-20, 16), (20, 16), (0, -16.5), (0, 16.5)):
        put("TreeGreen", cx + x, cy + y, rng.uniform(0, 360), s=rng.uniform(1, 1.3))
    # Bank square
    cx, cy = centre(3, 1)
    put("Bank", cx, cy - 6 + 12, 90)
    put("VaultDoor", cx, cy + 6 - 24 + 6.5 + .28, 90, .15 + 1.12)
    places["Bank"] = dict(x=cx * 100, y=(cy + 12) * 100, z=15, yaw=90)
    places["BankLobby"] = dict(x=cx * 100, y=(cy + 6 - 7) * 100, z=135, yaw=90)
    places["Vault"] = dict(x=cx * 100, y=(cy + 6 - 20.5) * 100, z=135, yaw=90)
    for k in (-1, 1):
        for q in range(3):
            put("Planter", cx + k * (15 + q * 2.6), cy + 14, 90)
        put("TreePink", cx + k * 17, cy + 9, 0, s=1.3)
        put("TreePink", cx + k * 17, cy - 4, 90, s=1.2)
        put("Bench", cx + k * 9, cy + 15.6, 90)
    # Park
    cx, cy = centre(2, 2)
    places["Park"] = dict(x=(cx + 6) * 100, y=cy * 100, z=15, yaw=180)
    put("Fountain", cx, cy, 0)
    for k in range(16):
        a = k * math.tau / 16 + rng.uniform(-.1, .1)
        put(rng.choice(["TreeGreen", "TreeGreen", "TreePink"]), cx + 17.5 * math.cos(a), cy + 13.5 * math.sin(a), rng.uniform(0, 360), s=rng.uniform(.95, 1.5))
    for k in range(10):
        a = k * math.tau / 10 + .2
        put("Bush", cx + 9.5 * math.cos(a), cy + 7.6 * math.sin(a), rng.uniform(0, 360), s=rng.uniform(.8, 1.3))
    for a in range(4):
        put("Bench", cx + 5.4 * math.cos(a * math.pi / 2), cy + 5.4 * math.sin(a * math.pi / 2), a * 90 + 180)
    lamps, nodes = [], {}
    for a in range(6):  # a ring of lamps, leaning in over the path round the fountain
        t = a * math.tau / 6 + math.pi / 6
        x, y = cx + 12.4 * math.cos(t), cy + 9.6 * math.sin(t)
        put("Lamp", x, y, math.degrees(t) + 180)
        lamps.append([round((x - 1.3 * math.cos(t)) * 100), round((y - 1.3 * math.sin(t)) * 100), 480])
    # Street furniture along every pavement
    for i in range(NX):
        for j in range(NY):
            cx, cy = centre(i, j)
            ex, ey = BX / 2 + WALK - .55, BY / 2 + WALK - .55
            for k in (-1, 1):
                for x in (-16, 0, 16):
                    put("Lamp", cx + x, cy + k * ey, 90 * k)
                    lamps.append([round((cx + x) * 100), round((cy + k * (ey + 1.3)) * 100), 480])
                put("Lamp", cx + k * ex, cy, 0 if k > 0 else 180)
                lamps.append([round((cx + k * (ex + 1.3)) * 100), round(cy * 100), 480])
                for x in (-22, -11, -5, 6, 11, 21):
                    n = rng.choice(["TreeGreen", "Bench", "Bin", "Hydrant", "Mailbox", "Planter", None, None, "TreeGreen", "Vase", None])
                    if j == NY - 1 and k > 0:
                        n = "Palm" if x in (-22, -5, 11) else n
                    if n:
                        yaw = -90 * k if n == "Bench" else 90 if n == "Planter" else rng.uniform(0, 360) if "Tree" in n or n == "Palm" else 90 * k
                        put(n, cx + x + rng.uniform(-.8, .8), cy + k * ey, yaw, s=rng.uniform(.9, 1.1) if "Tree" in n or n == "Palm" else 1.0)
                for y in (-10, 10):
                    if rng.random() < .6:
                        put(rng.choice(["TreeGreen", "Bin", "Vending", "Planter"]), cx + k * ex, cy + y, 0 if k > 0 else 180)
    # Seafront
    sea = Y1 + ROAD / 2 + 4
    for k in range(20):
        x = X0 + 8 + k * 15
        put("Palm", x, sea - 1.2, rng.uniform(0, 360), s=rng.uniform(.95, 1.2))
        if k % 2:
            put("Bench", x + 5, sea - 1.4, -90 + 180)
        else:
            put("Lamp", x + 6, sea - 3.4, -90)
            lamps.append([round((x + 6) * 100), round((sea - 4.7) * 100), 480])
        put("Parasol", x + rng.uniform(-4, 4), sea + 8 + rng.uniform(-2, 7), rng.uniform(0, 90), -.45)
    places["Pier"] = dict(x=0, y=(sea + 50) * 100, z=35, yaw=90)
    places["Beach"] = dict(x=-4000, y=(sea + 9) * 100, z=-40, yaw=90)
    for k in range(6):
        for s in (-1, 1):
            put("Lamp", s * 3.6, sea + 8 + k * 8, 180 if s > 0 else 0, .30, .8)
            if k % 2:
                lamps.append([s * 250, round((sea + 8 + k * 8) * 100), 420])
    put("Stall", -2.4, sea + 40, 0, .30)
    put("Stall", 2.4, sea + 32, 180, .30)
    # Rooftop walkways, each joining two roofs of similar height
    beams = []
    for a in range(len(roofs)):
        for b in range(a + 1, len(roofs)):
            p, q = roofs[a], roofs[b]
            if abs(p["z"] - q["z"]) > 40:
                continue
            for ax, o in (("x", "y"), ("y", "x")):
                ea = p["w"] / 2 if ax == "x" else p["d"] / 2
                eb = q["w"] / 2 if ax == "x" else q["d"] / 2
                gap = abs(p[ax] - q[ax]) - ea - eb
                if 1500 < gap < 1720 and abs(p[o] - q[o]) < 350:
                    beams.append((p, q, ax, o, gap))
    rng.shuffle(beams)
    for p, q, ax, o, gap in beams[:9]:
        c = (p[ax] + q[ax]) / 2 + ((p["w" if ax == "x" else "d"] - q["w" if ax == "x" else "d"]) / 4) * (1 if q[ax] > p[ax] else -1)
        mid = dict(x=0, y=0)
        mid[ax], mid[o] = c, (p[o] + q[o]) / 2
        put("Beam", mid["x"] / 100, mid["y"] / 100, 0 if ax == "x" else 90, max(p["z"], q["z"]) / 100 + .62)
    for r in rng.sample([r for r in roofs if r["w"] >= 1200], 6):
        put("Billboard", r["x"] / 100, r["y"] / 100, rng.choice([90, -90]), r["z"] / 100)
    # Skyline beyond the outer road
    tall = ["OfficeA", "OfficeB", "BrickTall", "OfficeA", "BrickMid", "OfficeB"]
    x = X0 - 8
    while x < X1 + 10:
        n = rng.choice(tall)
        put(n, x + width[n] / 2, Y0 - ROAD / 2 - WALK, 90, s=1.0)
        x += width[n] + .4
    for sd in (-1, 1):
        y = Y0
        while y < Y1 - 6:
            n = rng.choice(tall)
            put(n, sd * (X1 + ROAD / 2 + WALK), y + width[n] / 2, 180 if sd > 0 else 0)
            y += width[n] + .4
    # Road junctions, used for traffic and directions
    for i in range(NX + 1):
        for j in range(NY + 1):
            nodes[f"{i},{j}"] = [round((X0 + i * PX) * 100), round((Y0 + j * PY) * 100)]
    # Hidden sardines: roofs, alleys and landmarks
    fish = [[r["x"] + 150, r["y"], r["z"] + 90] for r in rng.sample(roofs, 12)]
    fish += [[centre(i, j)[0] * 100 + rng.uniform(-1500, 1500), centre(i, j)[1] * 100, 95] for i, j in ((0, 0), (2, 1), (0, 2), (4, 1), (3, 3))]
    bx, by = centre(3, 1)
    fish += [[bx * 100, (by - 6) * 100, 3600], [0, (sea + 53) * 100, 130], [centre(2, 2)[0] * 100, centre(2, 2)[1] * 100, 390]]
    return dict(placements=P, places=places, roofs=roofs, lamps=lamps, nodes=nodes, grid=[NX, NY], sardines=[[round(v) for v in f] for f in fish],
                road=ROAD * 100, walk=WALK * 100, bounds=[X0 * 100, Y0 * 100, X1 * 100, Y1 * 100], sea=sea * 100, vehicles=INFO)


def ground():
    """Roads, pavements, markings, beach and pier. Model Y is minus layout Y."""
    m = Model("Ground")
    H, R = .15, ROAD / 2
    ox0, ox1, oy0, oy1 = X0 - R, X1 + R, Y0 - R, Y1 + R

    def slab(x0, y0, x1, y1, z, t, colour, slot, solid=True, ch=.0):
        m.box(((x0 + x1) / 2, -(y0 + y1) / 2, z - t / 2), (x1 - x0, y1 - y0, t), colour, slot, ch or .002, solid=solid)
    slab(ox0, oy0, ox1, oy1, 0, .6, (.30, .30, .33), "Asphalt")
    for i in range(NX):
        for j in range(NY):
            cx, cy = centre(i, j)
            hx, hy = BX / 2 + WALK, BY / 2 + WALK
            slab(cx - hx, cy - hy, cx + hx, cy + hy, H - .012, .30, (.72, .70, .66), "Concrete", ch=.05)
            slab(cx - hx + .22, cy - hy + .22, cx + hx - .22, cy + hy - .22, H, .30, (.74, .68, .62), "Paving", solid=False)
            m.hull((cx, -cy, H - .15), (2 * hx, 2 * hy, .30))
            inner = {(2, 2): ((.36, .52, .22), "Grass"), (1, 1): ((.70, .58, .46), "Paving"), (3, 1): ((.86, .80, .72), "Paving")}.get((i, j), ((.42, .41, .42), "Asphalt"))
            slab(cx - BX / 2, cy - BY / 2, cx + BX / 2, cy + BY / 2, H + .010, .2, *inner, solid=False)
    # Park paths
    cx, cy = centre(2, 2)
    for a, b in ((BX, 2.6), (2.6, BY)):
        slab(cx - a / 2, cy - b / 2, cx + a / 2, cy + b / 2, H + .022, .1, (.80, .72, .60), "Paving", solid=False)
    m.cyl((cx, -cy, H - .05), (cx, -cy, H + .024), 6.4, colour=(.80, .72, .60), slot="Paving", seg=48)
    paint = (.92, .91, .86)
    for i in range(NX + 1):
        x = X0 + i * PX
        for j in range(NY):
            y0 = Y0 + j * PY + R + 3.4
            y1 = Y0 + (j + 1) * PY - R - 3.4
            y = y0 + 1
            while y < y1 - 1:
                slab(x - .07, y, x + .07, y + 1.6, .012, .012, GOLD, "Trim", solid=False)
                y += 3.2
            for e in (y0 - .3, y1 + .3):
                slab(x - R + .4, e - .15, x + R - .4, e + .15, .012, .012, paint, "Trim", solid=False)
        for j in range(NY + 1):  # zebra crossings
            for sy in (-1, 1):
                if (j == 0 and sy < 0) or (j == NY and sy > 0):
                    continue
                yy = Y0 + j * PY + sy * (R + 1.5)
                for k in range(8):
                    slab(x - R + .75 + k * 1.15, yy - 1.1, x - R + 1.30 + k * 1.15, yy + 1.1, .013, .013, paint, "Trim", solid=False)
    for j in range(NY + 1):
        y = Y0 + j * PY
        for i in range(NX):
            x0, x1 = X0 + i * PX + R + 3.4, X0 + (i + 1) * PX - R - 3.4
            x = x0 + 1
            while x < x1 - 1:
                slab(x, y - .07, x + 1.6, y + .07, .012, .012, GOLD, "Trim", solid=False)
                x += 3.2
        for i in range(NX + 1):
            for sx in (-1, 1):
                if (i == 0 and sx < 0) or (i == NX and sx > 0):
                    continue
                xx = X0 + i * PX + sx * (R + 1.5)
                for k in range(8):
                    slab(xx - 1.1, y - R + .75 + k * 1.15, xx + 1.1, y - R + 1.30 + k * 1.15, .013, .013, paint, "Trim", solid=False)
    # Drains and manhole covers
    rng = random.Random(2)
    for _ in range(46):
        i, j = rng.randrange(NX + 1), rng.randrange(NY)
        x, y = X0 + i * PX + rng.choice([-2.2, 2.2]), Y0 + j * PY + rng.uniform(10, 42)
        m.cyl((x, -y, -.02), (x, -y, .010), .42, colour=(.22, .22, .24), slot="Metal", seg=24)
    # Outer pavement, promenade, sand and pier
    E = 34
    slab(ox0 - E, oy0 - E, ox1 + E, oy0, H, .6, (.70, .66, .61), "Paving", ch=.04)
    for s in (-1, 1):
        a, b = (ox1, ox1 + E) if s > 0 else (ox0 - E, ox0)
        slab(a, oy0, b, oy1, H, .6, (.70, .66, .61), "Paving", ch=.04)
    sea = Y1 + R + 4
    slab(ox0 - E, oy1, ox1 + E, sea, H, 1.6, (.90, .74, .66), "Paving", ch=.05)
    slab(ox0 - E, sea - .35, ox1 + E, sea, H + .42, .5, (.92, .88, .80), "Concrete", ch=.05)
    for k in range(12):
        w = (ox1 - ox0 + 2 * E) / 12
        x = ox0 - E + (k + .5) * w
        z0, z1, y0, y1 = -.42, -2.6, sea, sea + 46
        m.quad([(x - w / 2, -y0, z0), (x - w / 2, -y1, z1), (x + w / 2, -y1, z1), (x + w / 2, -y0, z0)], (.93, .82, .62), "Sand")
    for k in range(23):  # collision steps under the sloping sand
        m.hull((0, -(sea + 1 + k * 2), -.42 - (k + .5) * 2.18 / 23 - .5), (ox1 - ox0 + 2 * E, 2.0, 1.0))
    slab(-4, sea - .2, 4, sea + 56, H + .15, .22, WOOD, "Wood", ch=.02)
    for k in range(75):
        slab(-4.05, sea + k * .75, 4.05, sea + k * .75 + .70, H + .175, .04, (.62 + .05 * (k % 3), .46, .30), "Wood", solid=False, ch=.012)
    for k in range(9):
        for s in (-1, 1):
            y = sea + 2 + k * 6.5
            m.cyl((s * 3.6, -y, -5), (s * 3.6, -y, H + .1), .20, colour=(.40, .28, .19), slot="Wood")
    for s in (-1, 1):
        slab(s * 3.95 - .05, sea + 1, s * 3.95 + .05, sea + 56, H + 1.0, .09, CREAM, "Wood", solid=False, ch=.01)
        m.hull((s * 3.95, -(sea + 28.5), H + .6), (.12, 55, .9))
        for k in range(28):
            slab(s * 3.95 - .05, sea + 1 + k * 2, s * 3.95 + .05, sea + 1.1 + k * 2, H + 1.0, .85, CREAM, "Wood", solid=False, ch=.01)
    m.hull((0, -(sea + 56), H + .6), (8, .12, .9))
    slab(-4, sea + 55.9, 4, sea + 56, H + 1.0, .09, CREAM, "Wood", solid=False, ch=.01)
    return m


def export(obs, path):
    bpy.ops.object.select_all(action="DESELECT")
    for o in obs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, apply_scale_options="FBX_SCALE_NONE", axis_forward="-Y", axis_up="Z",
                             mesh_smooth_type="FACE", colors_type="LINEAR", bake_anim=False)


def shoot(groups, path, cols, cell, elev=62):
    """One picture of many models, seen from the front corner."""
    for o in bpy.data.objects:
        o.hide_render = True
    for i, obs in enumerate(groups):
        o = obs[0]
        o.hide_render = False
        o.scale = (.01, .01, .01)
        o.rotation_euler = (0, 0, math.radians(-58))
        o.location = ((i % cols) * cell, (i // cols) * -cell * 1.5, 0)
    rows = (len(groups) - 1) // cols + 1
    sc = bpy.context.scene
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    sc.collection.objects.link(cam)
    cam.data.type, cam.data.clip_end = "ORTHO", 2000
    cam.data.ortho_scale = cols * cell * 1.08
    a = math.radians(elev)
    t = Vector(((cols - 1) * cell / 2, -(rows - 1) * cell * .75, cell * .25))
    cam.location = t + Vector((0, -math.sin(a), math.cos(a))) * 400
    cam.rotation_euler = (a, 0, 0)
    sc.camera = cam
    if not bpy.data.lights:
        for e, r in ((3.4, (48, 0, 40)), (1.0, (60, 0, -70))):
            l = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
            l.data.energy, l.rotation_euler = e, [math.radians(q) for q in r]
            sc.collection.objects.link(l)
        sc.world = bpy.data.worlds.new("W")
        sc.world.use_nodes = True
        sc.world.node_tree.nodes["Background"].inputs[0].default_value = (.45, .52, .62, 1)
        sc.view_settings.view_transform = "Standard"
        sc.render.engine = "BLENDER_EEVEE_NEXT"
    sc.render.resolution_x = 1700
    sc.render.resolution_y = int(min(1700, 1700 * (rows * 1.5 * math.cos(a) + .95) / cols))
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = .01
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(DATA, exist_ok=True)
    kit = {"B": {}, "P": {}, "V": {}, "G": {}}
    want = lambda n: not ONLY or n in ONLY
    for n, f in BUILDINGS.items():
        if want(n):
            kit["B"][n] = f().build()
    for n, m in props().items():
        if want(n):
            kit["P"][n] = m.build()
    for n, f in VEHICLES.items():
        if want(n) or not ONLY:
            kit["V"][n] = f().build()
    if want("Wheel"):
        kit["V"]["Wheel"] = wheel().build()
    if want("Ground"):
        kit["G"]["Ground"] = ground().build()
    path = os.path.join(OUT, "hulls.json")
    old = json.load(open(path)) if ONLY and os.path.exists(path) else {}
    json.dump({**old, **HULLS}, open(path, "w"))
    for g in kit.values():
        if "--data" in ARGS:  # only the layout and collision
            break
        for n, obs in g.items():
            export(obs, os.path.join(OUT, f"SM_{n}.fbx"))
    if not ONLY:
        json.dump(layout(), open(os.path.join(DATA, "district.json"), "w"), separators=(",", ":"))
    print("CITY", {k: len(v) for k, v in kit.items()}, "faces", sum(len(o[0].data.polygons) for g in kit.values() for o in g.values()))
    if "--preview" in ARGS:
        for k, cols, cell, elev in (("B", 6, 19, 66), ("P", 8, 4.6, 66), ("V", 3, 5.6, 64)):
            if kit[k]:
                shoot(list(kit[k].values()), os.path.join(OUT, f"kit_{k}.png"), cols, cell, elev)


main()
