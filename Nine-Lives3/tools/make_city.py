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
from mathutils import Euler, Matrix, Vector, noise

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import car_body
import house_bank
import house_kit
import life_kit
import town_kit
import make_street as street

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT, DATA = ARGS[0], ARGS[1]
ONLY = ARGS[ARGS.index("--only") + 1].split(",") if "--only" in ARGS else None
SLOTS = ["Plaster", "Brick", "Concrete", "Trim", "Glass", "Metal", "Neon", "Lamp", "Asphalt", "Paving", "Wood", "Leaf", "Paint", "Pane", "Sand", "Grass", "Roof", "Rubber", "Cloth",
         "RoofTile", "Slate", "Cobble", "Stone", "PlasterWorn", "Hedge", "Bark", "Soil", "Corrugated", "Tile", "Marble"]

CREAM, WHITE, DARK, STEEL = (.93, .87, .75), (.95, .94, .91), (.13, .14, .18), (.55, .58, .62)
CORAL, TEAL, PINK, GOLD = (.94, .42, .34), (.13, .62, .60), (.95, .42, .62), (.96, .70, .22)
MINT, SKY, PLUM, BRICK, SAND = (.62, .84, .72), (.52, .74, .86), (.40, .26, .46), (.62, .28, .20), (.88, .74, .54)
WOOD, NAVY, OLIVE = (.50, .32, .19), (.14, .20, .36), (.42, .46, .24)


HULLS = {}
# Street things without boxes of their own get one round the whole model: how much of its width counts, and the least height.
# Too low, and a cat would step up on it instead of walking round it.
FIT = {"Bike": (.80, .7), "Churn": (.95, .5), "Chalkboard": (.95, .5), "Pallet": (1, .1), "Hedge": (.92, .5), "Lemon": (.45, .8), "PotPlant": (.55, .55), "Sacks": (.85, .5), "Bags": (.8, .5), "Box": (1, .45), "Shrub": (.55, .6),
       "BirdHouse": (.6, .8), "Deckchair": (.9, .5), "Driftwood": (.8, .4), "LobsterPot": (1, .45), "Mooring": (1, .45), "NetPile": (.8, .45), "NetRack": (.9, .5), "Rock": (.75, .1), "RowBoat": (.85, .1), "Basket": (.9, .45), "Hay": (1, .5)}


class Model:
    """Collects coloured parts, then writes one mesh with its collision boxes."""

    def __init__(self, name):
        self.name, self.v, self.f, self.c, self.s, self.smooth, self.hulls = name, [], [], [], [], [], []
        self.normals = {}  # Vertices whose shading is set by hand
        self.corners = {}  # Faces whose corners each have a colour of their own

    def add(self, verts, faces, colour, slot, smooth=False, glow=1.0, normal=None):
        o = len(self.v)
        if normal is not None:
            for i in range(len(verts)):
                self.normals[o + i] = tuple(normal)
        self.v += [tuple(p) for p in verts]
        for i, f in enumerate(faces):
            self.f.append(tuple(j + o for j in f))
            if callable(colour):  # A colour for every point, blended across the face
                self.corners[len(self.f) - 1] = [(*colour(verts[j])[:3], glow) for j in f]
                col = self.corners[len(self.f) - 1][0]
            else:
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
        seg = max(seg, 28) if seg >= 14 else seg  # Few sides only where the shape wants them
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
        seg = max(seg, 28 if max(r) > .1 else 16)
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

    def lathe(self, c, prof, colour, slot="Paint", seg=32, glow=1.0):
        """Turns a profile of (radius, height) points into one smooth shape."""
        pts = []
        for i in range(len(prof) - 1):  # A curve through the points
            p = [Vector(prof[min(max(k, 0), len(prof) - 1)]) for k in (i - 1, i, i + 1, i + 2)]
            for q in range(5):
                t = q / 5
                pts.append(.5 * (2 * p[1] + (p[2] - p[0]) * t + (2 * p[0] - 5 * p[1] + 4 * p[2] - p[3]) * t * t + (3 * p[1] - p[0] - 3 * p[2] + p[3]) * t ** 3))
        pts.append(Vector(prof[-1]))
        v = [(c[0] + max(r, .001) * math.cos(j * math.tau / seg), c[1] + max(r, .001) * math.sin(j * math.tau / seg), c[2] + z) for r, z in pts for j in range(seg)]
        f = [(i * seg + j, i * seg + (j + 1) % seg, (i + 1) * seg + (j + 1) % seg, (i + 1) * seg + j) for i in range(len(pts) - 1) for j in range(seg)]
        self.add(v, f, colour, slot, smooth=True, glow=glow)

    def quad(self, pts, colour, slot, glow=1.0):
        self.add(pts, [(0, 1, 2, 3)], colour, slot, glow=glow)

    def text(self, s, c, size, colour, slot="Neon", depth=.05, yaw=90, glow=1.0):
        """Raised lettering facing +X."""
        cu = bpy.data.curves.new("t", "FONT")
        cu.body, cu.size, cu.extrude, cu.align_x, cu.align_y, cu.resolution_u = s, size, depth, "CENTER", "CENTER", 3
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
        a, b, c, e = (v[q[:, i]] for i in range(4))
        volume = np.einsum("ij,ij->", a, np.cross(b, c)) + np.einsum("ij,ij->", a, np.cross(c, e))
        if volume < 0:  # Inside out, which the game shows as holes
            q = q[:, ::-1]
        self.add(v.tolist(), [tuple(int(j) for j in f) for f in q], colour, slot, smooth=smooth, glow=glow)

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
            each = self.corners.get(p.index)
            for k, li in enumerate(p.loop_indices):
                if each:
                    r, g, b, a = each[k]
                co = me.vertices[me.loops[li].vertex_index].co
                cs += [r ** 2.2, g ** 2.2, b ** 2.2, a]
                u = (co.y, co.z) if ax == 0 else (co.x, co.z) if ax == 1 else (co.x, co.y)
                uvs += [u[0] / 250, u[1] / 250]
        col.data.foreach_set("color", cs)
        uv.data.foreach_set("uv", uvs)
        if self.normals:
            me.normals_split_custom_set([self.normals.get(l.vertex_index, tuple(l.normal)) for l in me.loops])
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.collection.objects.link(ob)
        # Unreal's importer drops UCX boxes, so import_city.py sets these from hulls.json. Unreal's Y is minus Blender's.
        fit = FIT.get(self.name.rstrip("0123456789")) or (FIT["Box"] if self.name.startswith("Box") else None)
        if fit and not self.hulls:
            lo, hi = [min(p[k] for p in self.v) for k in range(3)], [max(p[k] for p in self.v) for k in range(3)]
            top = max(hi[2], fit[1])
            self.hull(((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (max(lo[2], 0) + top) / 2), ((hi[0] - lo[0]) * fit[0], (hi[1] - lo[1]) * fit[0], top - max(lo[2], 0)))
        HULLS[self.name] = [[round(q * 100, 1) for q in (c[0], -c[1], c[2])] + [round(max(q, .02) * 100, 1) for q in size] + [-yaw, *tilt] for c, size, yaw, *tilt in self.hulls]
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
BARE = False  # Leaves the fronts off, see building()
WALL = {}


CURTAINS = [(.96, .93, .86), (.93, .62, .58), (.55, .74, .78), (.95, .80, .52), (.74, .66, .84), (.66, .80, .62)]


def window(m, x, y, z, w, h, trim, rng, side="x", sill=True, arch=False, shutter=None, box=0.0):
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
    dress = random.Random(f"{x:.2f} {y:.2f} {z:.2f} {side}")  # Apart from rng, so the rest of the building stays as it was
    if dress.random() < .72:  # Curtains gathered to the sides, or a blind
        cloth = dress.choice(CURTAINS)
        if dress.random() < .75:
            for k in (-1, 1):
                for q in range(4):
                    put(.046, k * (w / 2 - .06 - q * .062), 0, .022, .056, h - .04, tuple(c * (.86 + .14 * (q % 2)) for c in cloth), "Trim", ch=.010)
            put(.055, 0, h / 2 - .10, .03, w - .06, .16, tuple(c * .94 for c in cloth), "Trim")
        else:
            drop = h * dress.uniform(.25, .5)
            for q in range(int(drop / .09)):
                put(.046, 0, h / 2 - .06 - q * .09, .024, w - .10, .080, tuple(c * (.90 + .10 * (q % 2)) for c in cloth), "Trim", ch=.012)
    if box and flat and dress.random() < box:
        put(.27, 0, -h / 2 - .16, .30, w + .10, .24, dress.choice([(.62, .40, .25), trim, (.72, .38, .28)]), "Wood", ch=.03)
        bouquet(m, x + s * .28, y, z - h / 2 + .02, w, dress)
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
        # An open display: a warm back panel, two shelves of goods and slim bars across the front
        dress, cy, wide = random.Random("window" + (name or "")), y0 - sw * .18, sw * .50
        m.box((.03, cy, 1.55), (.06, wide, 2.2), (.98, .86, .66), "Lamp", .01, glow=.10)
        goods = [CORAL, TEAL, GOLD, PINK, MINT, SKY, CREAM, PLUM]
        for z in (.56, 1.42):
            m.box((.17, cy, z), (.28, wide - .08, .06), WOOD, "Wood", .01)
            q = -wide / 2 + .30
            while q < wide / 2 - .25:
                c, kind_, s = dress.choice(goods), dress.randrange(4), dress.uniform(.8, 1.2)
                if kind_ == 0:
                    m.box((.18, cy + q, z + .03 + .17 * s), (.18, .30 * s, .34 * s), c, "Paint", .04)
                elif kind_ == 1:
                    m.cyl((.18, cy + q, z + .03), (.18, cy + q, z + .30 * s), .10, .06, c, "Paint", 14)
                    m.ball((.18, cy + q, z + .36 * s), .07, WHITE, "Paint", 12)
                elif kind_ == 2:
                    m.ball((.18, cy + q, z + .03 + .14 * s), .14 * s, c, "Cloth", 16)
                else:
                    for t in range(3):
                        m.cyl((.18, cy + q, z + .03 + t * .09), (.18, cy + q, z + .11 + t * .09), .13 - t * .025, colour=dress.choice(goods), slot="Paint", seg=14)
                q += dress.uniform(.38, .60)
        for k in range(int(wide / 1.3) + 1):
            m.box((.32, cy - wide / 2 + k * wide / int(wide / 1.3), 1.55), (.05, .05, 2.2), trim, "Trim", .01)
        m.box((.32, cy, 2.12), (.05, wide, .05), trim, "Trim", .01)
        m.box((.20, cy, 2.66), (.34, wide + .1, .10), trim, "Trim", .02)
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
        arc = [(L, yb + (ya - yb) * k / 8, low - .16 - .13 * math.sin(math.pi * k / 8)) for k in range(9)]
        m.add([(L, ya, low), *arc[::-1], (L, yb, low)], [tuple(range(11))], c, "Plaster")
    m.hull((.68, y0, base + .02), (1.25, aw, .42))
    m.box((.12, y0, GF - .22), (.20, sw - .3, .62), DARK if sum(sign) > 1.2 else CREAM, "Trim", solid=False)
    if name:
        m.text(name, (.25, y0, GF - .22), min(.50, (sw - 1) / max(4, len(name)) * 1.35), sign if sum(sign) > 1.2 else (.98, .75, .30), "Neon", .03)


DEEP = 1.1  # How far a bare front is set back
CORE = .30  # How far the body of a bare building stays inside its walls. Those come from house_kit.py


def ware(m, x, y, z, kind, r):
    """One thing on a shop shelf, standing at y and running to the right. Returns how much of the shelf it takes."""
    c = r.choice((CORAL, TEAL, GOLD, PINK, MINT, CREAM, PLUM, NAVY))
    paper, s = (.95, .90, .78), r.uniform(.92, 1.08)

    def turn(at, prof, colour, slot="Paint"):
        m.lathe((x, at, z), [(a * s, b * s) for a, b in prof], colour, slot, 20)
    if kind in ("bottle", "wine"):
        glass = r.choice(((.10, .24, .14), (.30, .13, .06), (.12, .22, .34))) if kind == "wine" else r.choice(((.62, .82, .78), (.90, .62, .38), (.92, .74, .80)))
        turn(y + .06, [(.001, 0), (.044, .002), (.048, .02), (.048, .19), (.040, .225), (.017, .265), (.016, .33), (.020, .335), (.018, .345), (.001, .346)], glass)
        turn(y + .06, [(.0495, .06), (.0497, .10), (.0495, .15)], paper)
        turn(y + .06, [(.021, .30), (.022, .32), (.021, .35), (.001, .352)], c)
        return .135
    if kind == "jar":
        turn(y + .08, [(.001, 0), (.058, .002), (.066, .02), (.066, .13), (.052, .155), (.052, .165)], r.choice(((.86, .30, .20), (.92, .66, .20), (.52, .62, .24), (.52, .20, .34))))
        turn(y + .08, [(.0675, .045), (.0677, .07), (.0675, .105)], paper)
        turn(y + .08, [(.060, .160), (.066, .168), (.064, .198), (.050, .206), (.001, .208)], c, "Cloth")
        return .165
    if kind == "tin":
        turn(y + .075, [(.001, 0), (.060, .001), (.064, .006), (.061, .012), (.061, .148), (.064, .154), (.060, .160), (.001, .157)], (.80, .80, .82), "Metal")
        turn(y + .075, [(.0625, .018), (.0626, .08), (.0625, .142)], c)
        turn(y + .075, [(.0632, .055), (.0634, .08), (.0632, .105)], paper)
        return .15
    if kind == "teapot":
        turn(y + .15, [(.001, 0), (.055, .002), (.060, .012), (.098, .055), (.106, .095), (.088, .140), (.050, .158), (.046, .166), (.030, .180), (.010, .186), (.016, .200), (.012, .214), (.001, .217)], c)
        for k in range(6):  # Spout and handle
            a, b = k / 6, (k + 1) / 6
            m.cyl((x, y + .24 + .075 * a, z + .06 + .10 * a * a), (x, y + .24 + .075 * b, z + .06 + .10 * b * b), .022 - .010 * a, .022 - .010 * b, c, "Paint", 12)
            p, q = math.pi * (.5 + a), math.pi * (.5 + b)
            m.cyl((x, y + .06 + .055 * math.cos(p), z + .095 + .055 * math.sin(p)), (x, y + .06 + .055 * math.cos(q), z + .095 + .055 * math.sin(q)), .010, colour=c, slot="Paint", seg=10)
        return .34
    if kind == "cup":
        for k in range(r.choice((1, 2, 3))):
            m.lathe((x, y + .065, z + k * .052), [(.001, .004), (.026, 0), (.028, .010), (.048, .050), (.052, .075), (.047, .074), (.040, .045), (.001, .018)], c if k % 2 else CREAM, "Paint", 20)
        return .14
    if kind == "book":
        n = r.randint(3, 6)
        if r.random() < .3:  # A pile of them
            up = 0
            for k in range(n):
                t = r.uniform(.022, .042)
                b = r.choice((CORAL, TEAL, GOLD, PLUM, NAVY, MINT))
                yaw = r.uniform(-9, 9)
                m.box((x, y + .12, z + up + t / 2), (.15, .22, t), b, "Paint", .004, yaw=yaw)
                m.box((x + .003, y + .12, z + up + t / 2), (.152, .205, t * .72), paper, "Trim", .001, yaw=yaw)
                up += t
            return .26
        at = y
        for k in range(n):
            t, h = r.uniform(.024, .050), r.uniform(.19, .27)
            b = r.choice((CORAL, TEAL, GOLD, PLUM, NAVY, MINT, CREAM))
            m.box((x + .02, at + t / 2, z + h / 2), (.15, t - .002, h), b, "Paint", .006)
            for q in (.18, .80):
                m.box((x + .0955, at + t / 2, z + h * q), (.004, t - .004, .010), GOLD, "Metal", .001)
            at += t
        return at - y + .02
    if kind == "bread":
        crust = r.choice(((.80, .50, .22), (.70, .40, .16), (.88, .62, .32)))
        m.ball((x, y + .13, z + .055), (.085, .13, .062), crust, "Cloth", 20)
        for k in (-1, 0, 1):
            m.ball((x + .012, y + .13 + k * .062, z + .098), (.055, .010, .018), (.95, .82, .58), "Cloth", 12)
        return .28
    if kind == "cake":
        turn(y + .13, [(.001, 0), (.055, .002), (.030, .012), (.018, .06), (.030, .10), (.115, .112), (.118, .120), (.001, .120)], CREAM)
        turn(y + .13, [(.001, .121), (.092, .121), (.096, .130), (.094, .195), (.080, .210), (.001, .212)], c)
        for k in range(8):
            m.ball((x + .075 * math.cos(k * math.tau / 8), y + .13 + .075 * math.sin(k * math.tau / 8), z + .212 * s), .017, CREAM, "Cloth", 12)
        m.ball((x, y + .13, z + .222 * s), .020, (.80, .06, .08), "Paint", 12)
        return .27
    if kind == "vase":
        turn(y + .09, [(.001, 0), (.040, .002), (.044, .012), (.074, .080), (.070, .150), (.034, .215), (.030, .250), (.044, .280), (.040, .281), (.026, .250), (.001, .22)], c)
        turn(y + .09, [(.0755, .095), (.0765, .105), (.0750, .118)], GOLD, "Metal")
        return .19
    if kind == "candle":
        turn(y + .06, [(.001, 0), (.048, .002), (.050, .012), (.016, .026), (.012, .06), (.020, .075), (.010, .09), (.012, .13), (.026, .140), (.001, .141)], (.86, .66, .28), "Metal")
        turn(y + .06, [(.013, .138), (.013, .20), (.012, .285), (.001, .288)], paper)
        return .14
    if kind == "crate":
        for k in range(3):
            m.box((x + .075, y + .15, z + .028 + k * .050), (.012, .28, .040), WOOD, "Wood", .003)
        for k in (-.135, .135):
            m.box((x, y + .15 + k, z + .075), (.15, .012, .15), WOOD, "Wood", .003)
        for k in range(3):
            for q in range(2):
                m.ball((x - .03 + q * .06, y + .07 + k * .08, z + .150), .040, r.choice(((.86, .16, .10), (.92, .52, .12), (.55, .66, .16))), "Paint", 16)
        return .32
    if kind == "yarn":
        up = r.uniform(.062, .078)
        m.ball((x, y + .08, z + up), up, c, "Cloth", 20)
        for k in range(5):  # Strands
            a = Vector((math.cos(k * 1.3), math.sin(k * 1.3), .5 * math.sin(k * 2.1))).normalized()
            u = a.cross(Vector((0, 0, 1))).normalized()
            q = a.cross(u)
            ring = [Vector((x, y + .08, z + up)) + (u * math.cos(t * math.tau / 18) + q * math.sin(t * math.tau / 18)) * up * 1.01 for t in range(18)]
            for t in range(18):
                m.cyl(ring[t], ring[(t + 1) % 18], .005, colour=tuple(v * .82 for v in c), slot="Cloth", seg=6)
        return .17
    if kind == "hat":
        turn(y + .06 + .09, [(.001, .001), (.030, 0), (.030, .10), (.050, .115)], WOOD, "Wood")
        turn(y + .06 + .09, [(.135, .118), (.140, .124), (.076, .130), (.070, .150), (.064, .205), (.040, .222), (.001, .224)], c, "Cloth")
        turn(y + .06 + .09, [(.0775, .134), (.0765, .148), (.0735, .162)], CREAM, "Cloth")
        return .30
    turn(y + .08, [(.001, 0), (.044, .002), (.060, .085), (.066, .088), (.066, .102), (.056, .102), (.054, .088), (.001, .088)], (.74, .36, .20), "Plaster")  # A potted plant
    for k in range(9):
        a, h = k * 2.4, .10 + .012 * k
        d = Vector((math.cos(a), math.sin(a), 0)) * (.085 - .006 * k)
        o, p = Vector((x, y + .08, z + .085)), Vector((x, y + .08, z + .085 + h)) + d
        n = Vector((-math.sin(a), math.cos(a), 0)) * .017
        mid = (o + p) / 2 + Vector((0, 0, .025))
        m.add([o, mid + n, p, mid - n], [(0, 1, 2, 3), (3, 2, 1, 0)], (.24, .48 + .02 * k, .20), "Cloth")
    return .19


def behind(m, w, floors, shop, r):
    """What can be seen through the finer windows: shelves of goods below, and rooms with the lights on or off above."""
    x = -DEEP
    if shop:
        m.box((x + .02, 0, GF / 2), (.04, w - .3, GF - .2), (1, .82, .56), "Glass", .004, glow=.55)
        m.box((x + .5, 0, .06), (1.0, w - .3, .12), WOOD, "Wood", .01)
        trade = r.choice((("bottle", "wine", "crate", "jar"), ("book", "book", "vase", "candle"), ("teapot", "cup", "jar", "tin"), ("bread", "cake", "jar", "tin"), ("vase", "candle", "teapot", "plant"), ("yarn", "yarn", "hat", "plant")))
        for z in (.75, 1.45, 2.15):
            m.box((x + .20, 0, z), (.34, w - .5, .05), WOOD, "Wood", .008)
            y = -w / 2 + .5
            while y < w / 2 - .5:
                kind, room = r.choice(trade), w / 2 - .4 - y
                for _ in range(r.choice((1, 2, 3))):  # The same thing a few times over, as shops do
                    if room < .48:
                        break
                    o, big = len(m.v), 1.45
                    wide = ware(m, x + .20, y, z + .025, kind, r) * big
                    m.v[o:] = [(x + .20 + (a - x - .20) * big, y + (b - y) * big, z + .025 + (c - z - .025) * big) for a, b, c in m.v[o:]]
                    y, room = y + wide, room - wide
                y += r.uniform(.05, .16)
    for f in range(1, floors):
        z, n = GF + FL * (f - .5), max(2, round(w / 2.4))
        m.box((x + .5, 0, z - FL / 2 + .10), (1.0, w - .3, .08), (.42, .30, .22), "Wood", .004) if f > 1 else None
        for i in range(n):
            y, wide = (i + .5) * (w - .3) / n - (w - .3) / 2, (w - .3) / n
            lit = r.random() < .55
            m.box((x + .02, y, z), (.04, wide, FL - .1), r.choice([(1, .78, .45), (1, .70, .36), (1, .86, .62)]) if lit else (.16, .18, .22), "Glass" if lit else "Trim", .004, glow=r.uniform(.35, .8))
            if r.random() < .6:  # Curtains, close to the window
                cloth = r.choice(CURTAINS)
                for k in (-1, 1):
                    for q in range(5):
                        m.box((x + .48, y + k * (wide / 2 - .10 - q * .11), z), (.05, .10, FL - .5), tuple(c * (.86 + .14 * (q % 2)) for c in cloth), "Cloth", .02)
            elif r.random() < .5:  # A picture and a plant
                m.box((x + .06, y, z + .1), (.05, .6, .45), r.choice((CORAL, TEAL, GOLD, PINK)), "Trim", .01)


def building(name, w, d, floors, wall, trim, slot="Plaster", shop=None, sign=GOLD, awn=CORAL, deco=None, balcony=False,
             shutter=None, neon=None, tank=False, room=None, seed=0, siding=False, ivy=False, boxes=.38, bare=False):
    """A bare building has no front, only a recess with lit rooms. The game puts a finer shopfront there when it has one."""
    bare = bare or BARE
    m, rng = Model(name + ("_Bare" if bare else "")), random.Random(seed or name)
    if bare:
        shop, balcony = shop if room else None, False
    top = GF + FL * (floors - 1)
    if room:
        # Hollow ground floor: walls with a doorway, and the solid storeys above
        t, door = .30, room.get("door", 2.6)
        for c, s in (((-d + t / 2, 0), (t, w)), ((-d / 2, w / 2 - t / 2), (d, t)), ((-d / 2, -w / 2 + t / 2), (d, t))):
            m.hull((*c, GF / 2), (*s, GF))
            if bare:  # Leaves room for the outer wall
                c, s = [v + (.02 if i == 0 and v < -d * .9 else -.02 if i and v > 0 else .02 if i and v < 0 else 0) for i, v in enumerate(c)], [v - (.04 if v == t else .08) for v in s]
            m.box((*c, GF / 2), (*s, GF), wall, slot)
        side = (w - door) / 2
        for k in (-1, 1):
            m.hull((-t / 2, k * (door / 2 + side / 2), GF / 2), (t, side, GF))
            m.box((-t / 2, k * (door / 2 + side / 2 - (.02 if bare else 0)), GF / 2), (t, side - (.04 if bare else 0), GF), wall, slot)
            m.box((.04, k * (door / 2 + side / 2), 1.65), (.08, side * .62, 1.9), (.98, .84, .58), "Glass", .01, glow=.9)
            for q in (-.5, -.17, .17, .5):
                m.box((.10, k * (door / 2 + side / 2) + q * side * .62, 1.65), (.08, .06, 1.96), trim, "Trim", .01)
            for q in (.70, 2.0, 2.60):
                m.box((.10, k * (door / 2 + side / 2), q), (.10, side * .62 + .06, .06), trim, "Trim", .01)
            for q in range(5):  # Cafe curtains across the lower half
                for e in range(2):
                    m.box((.085, k * (door / 2 + side / 2) + (q - 2 + (e - .5) / 2) * side * .118, 1.32), (.03, side * .056, 1.2), tuple(c * (1 - .1 * e) for c in (.97, .92, .84)), "Cloth", .012)
            bouquet(m, .30, k * (door / 2 + side / 2), .62, side * .6, random.Random(f"{name}{k}"))
            m.box((.28, k * (door / 2 + side / 2), .46), (.32, side * .62, .26), WOOD, "Wood", .03)
            m.box((.06, k * (door / 2 + .08), 1.5), (.24, .16, 3.0), trim, "Trim")
        m.box((-t / 2, 0, GF - .38), (t, door, .76), wall, slot, solid=True)
        if bare:
            m.box(((CORE - d - DEEP) / 2, 0, (GF + top) / 2), (d - DEEP - CORE, w - 2 * CORE, top - GF), DARK, "Rubber", ch=.02)
            m.box((-DEEP / 2, 0, GF + .06), (DEEP, w - .1, .12), trim, "Trim", .02)
            behind(m, w, floors, False, random.Random("behind" + name))
            m.hull((-d / 2, 0, (GF + top) / 2), (d, w, top - GF))
        else:
            m.box((-d / 2, 0, (GF + top) / 2), (d, w, top - GF), wall, slot, ch=.02, solid=True)
        m.box((-d / 2, 0, GF - .04), (d - .5, w - .5, .10), room.get("ceiling", CREAM), "Trim")
        m.box((-d / 2, 0, .02), (d - .3, w - .3, .10), room.get("floor", WOOD), room.get("floor_slot", "Wood"), solid=True)
        for k in (-1, 1):
            m.box((-d / 2, k * (w / 2 - t - .02), .55), (d - .6, .05, 1.0), room.get("dado", trim), "Trim")
        room["fill"](Model("Fit"), w, d, rng)  # Thrown away: FitHome and the like hold the furniture. The call keeps the roof's random numbers as they were.
    elif bare:
        m.box(((CORE - d - DEEP) / 2, 0, top / 2), (d - DEEP - CORE, w - 2 * CORE, top), DARK, "Rubber", .04)
        behind(m, w, floors, True, random.Random("behind" + name))
        m.hull((-d / 2, 0, top / 2), (d, w, top))
    else:
        m.box((-d / 2, 0, top / 2), (d, w, top), wall, slot, .04, solid=True)
    m.box((-d / 2, 0, .22), (d + .14, w + .14, .44), tuple(c * .55 for c in wall), "Concrete") if not room and not bare else None
    if bare:
        pass
    elif not room:
        m.box((-d / 2, 0, GF + .02), (d + .20, w + .20, .16), trim, "Trim")
    else:
        m.box((.06, 0, GF + .02), (.2, w + .1, .16), trim, "Trim")
    m.box((-d / 2, 0, top - .03), (d - .4, w - .4, .10), (.45, .43, .42), "Roof")
    dress = random.Random("dress" + name)
    if bare:
        pass
    elif siding:  # Overlapping boards on the upper floors
        for i in range(int((top - GF - .5) / .24)):
            z = GF + .24 + i * .24
            tone = tuple(min(1, c * dress.uniform(.96, 1.03)) for c in wall)
            m.box((-d / 2, 0, z), (d + .07, w + .07, .235), tone, "Trim", .03)
    elif slot != "Concrete":  # Dressed stones up the corners
        for i in range(int(GF / .46) if room else 0, int((top - .9) / .46)):  # A hollow ground floor would show them inside
            a, b = (.62, .40) if i % 2 else (.40, .62)
            for sy in (-1, 1):
                for px in (0, -d):
                    m.box((px + (-a / 2 + .045 if px == 0 else a / 2 - .045), sy * (w / 2 - b / 2 + .045), .72 + i * .46), (a, b, .42), tuple(c * dress.uniform(.94, 1.0) for c in trim), "Trim", .03)
    for f in range(1, 1 if bare else floors - 1):
        m.box((-d / 2, 0, GF + FL * f), (d + .16, w + .16, .13), trim, "Trim")
    if ivy and (room or not bare):  # Climbs a front corner and spreads under the roof
        side, blobs = dress.choice((-1, 1)), []
        for i in range(int(top / .42)):
            z = .3 + i * .42
            for _ in range(2 if i % 3 else 3):
                blobs.append((Vector((.05, side * (w / 2 - dress.uniform(0, .5 + 1.1 * (z / top) ** 2)), z)), dress.uniform(.22, .40)))
                blobs.append((Vector((-dress.uniform(.1, .8 + 1.4 * z / top), side * (w / 2 + .05), z)), dress.uniform(.22, .38)))
        foliage(m, blobs, Vector((-d / 2, 0, top / 2)), ((.14, .32, .13), (.38, .56, .22)), int(len(blobs) * 95), .13, dress)
    if bare and room:  # Flowers over the door
        n = max(2, int(w / 3.2))
        for i in range(n):
            if dress.random() < boxes + .3:
                y = (i + .5) * (w - 1) / n - (w - 1) / 2
                m.box((.26, y, GF + .47), (.34, 1.7, .24), (.55, .36, .24), "Wood", .03)
                bouquet(m, .28, y, GF + .62, 1.6, dress)
    if bare:  # The rest comes from house_kit.py, as make_dress.py says
        if room:
            shopfront(m, w, shop, sign, awn, trim, rng, hole=True)
        return m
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
                    bouquet(m, .80, y + .5, z - .88, .6, rng)
            else:
                window(m, 0, y, z, 1.15, 1.55, trim, rng, arch=deco == "dentil", shutter=shutter, box=boxes)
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


def soft(m, c, h, r, colour, slot="Cloth"):
    """An upholstered block: rounded, and slightly puffed in the middle."""
    def f(P):
        q = (P - np.array(c)) / np.array(h)
        puff = .035 * np.clip(1 - (q ** 2).sum(-1) / 2, 0, 1)
        return rbox(P, c, h, r) - puff
    lo, hi = [c[i] - h[i] - .08 for i in range(3)], [c[i] + h[i] + .08 for i in range(3)]
    m.sdf(f, lo, hi, .022, colour, slot)


def ceiling_lamp(m, x, y, z=GF - .1, c=(1, .84, .58)):
    m.cyl((x, y, z), (x, y, z - .55), .015, colour=DARK)
    m.cyl((x, y, z - .55), (x, y, z - .80), .08, .32, CORAL, "Paint", 16)
    m.ball((x, y, z - .80), .13, c, "Lamp", 10)


def fill_home(m, w, d, rng):
    # A plump sofa
    sx, sy = -d + 1.0, -w / 2 + 1.5
    m.hull((sx, sy, .45), (1.4, 2.2, .5))
    m.hull((-d + .55, sy, .80), (.45, 2.2, .8))
    plum = (.52, .34, .60)
    m.box((sx, sy, .20), (1.3, 2.1, .22), WOOD, "Wood", .04)
    soft(m, (sx - .02, sy, .42), (.70, 1.08, .17), .12, plum)
    for k in (-1, 1):
        soft(m, (sx + .06, sy + k * .47, .64), (.60, .45, .12), .11, tuple(c * 1.10 for c in plum))
        soft(m, (sx - .42, sy + k * .47, .98), (.17, .45, .32), .15, tuple(c * 1.06 for c in plum))
        soft(m, (sx, sy + k * 1.02, .62), (.68, .13, .26), .12, plum)
    for k, c in ((-.62, GOLD), (.60, CORAL), (.22, CREAM)):
        soft(m, (sx - .12, sy + k, .92), (.09, .22, .21), .08, c)
    # Striped wallpaper above the panelling, with a rail between
    for i in range(int((w - .8) / .3)):
        if i % 2:
            m.box((-d + .305, -w / 2 + .55 + i * .3, 2.35), (.012, .30, 2.5), (.90, .70, .74), "Trim", .001)
    for k in (-1, 1):
        for i in range(1, int((d - .6) / .3), 2):
            m.box((-d + .45 + i * .3, k * (w / 2 - .305), 2.35), (.30, .012, 2.5), (.90, .70, .74), "Trim", .001)
        m.box((-d / 2, k * (w / 2 - .33), 1.08), (d - .6, .07, .08), CREAM, "Trim")
        m.box((-d / 2, k * (w / 2 - .33), GF - .16), (d - .6, .12, .16), CREAM, "Trim", .04)
        for i in range(3):  # Shelves of odds and ends
            m.box((-d * .42 + i * 1.5, -w / 2 + .45, 1.75 + .35 * (i % 2)), (1.0, .26, .05), WOOD, "Wood", .01) if k < 0 else None
            for q in range(5 if k < 0 else 0):
                h = rng.uniform(.14, .30)
                m.cyl((-d * .42 + i * 1.5 - .36 + q * .18, -w / 2 + .45, 1.78 + .35 * (i % 2)), (-d * .42 + i * 1.5 - .36 + q * .18, -w / 2 + .45, 1.78 + .35 * (i % 2) + h), .06, .045, rng.choice([CORAL, TEAL, GOLD, MINT, SKY, CREAM]), "Paint", 14)
    m.cyl((-d + .75, .55, .07), (-d + .75, .55, 1.75), .025, colour=GOLD)  # Standard lamp by the sofa
    m.cyl((-d + .75, .55, .07), (-d + .75, .55, .11), .20, colour=GOLD, seg=20)
    m.cyl((-d + .75, .55, 1.62), (-d + .75, .55, 2.00), .28, .17, (1, .82, .56), "Lamp", 24, glow=.35)
    m.box((-d + .33, 0, 1.08), (.07, w - .6, .08), CREAM, "Trim")
    m.box((-d + .33, 0, GF - .16), (.12, w - .6, .16), CREAM, "Trim", .04)
    # House plants
    for px, py, tall in ((-d + .8, w / 2 - .75, 1.0), (-.85, -w / 2 + .75, .7)):
        m.cyl((px, py, .07), (px, py, .48), .20, .27, (.80, .46, .32), "Plaster", 20)
        m.cyl((px, py, .46), (px, py, .49), .24, .24, (.25, .17, .12), "Wood", 18)
        for q in range(9):
            a, u = q * math.tau / 9 + rng.random(), tall * rng.uniform(.6, 1)
            tip = Vector((px + math.cos(a) * .42 * u, py + math.sin(a) * .42 * u, .5 + u * .75))
            m.cyl((px, py, .48), tip, .010, colour=(.30, .48, .20), slot="Leaf", seg=5)
            o, sd = Vector((math.cos(a), math.sin(a), -.25)).normalized(), Vector((-math.sin(a), math.cos(a), 0))
            L = .34 * u + .10
            rim = [tip - o * L * .2 + (o * t + sd * v) * L for t, v in ((0, 0), (.15, .30), (.45, .40), (.8, .22), (1.1, 0), (.8, -.22), (.45, -.40), (.15, -.30))]
            m.add(rim, [(0, 1, 2, 3, 4), (4, 5, 6, 7, 0)], (.24, .52 + .1 * rng.random(), .24), "Leaf", smooth=True, normal=(o + Vector((0, 0, 1.4))).normalized())
    m.cyl((-d / 2, 0, .075), (-d / 2, 0, .09), 1.9, colour=CORAL, slot="Cloth", seg=64)
    m.cyl((-d / 2, 0, .085), (-d / 2, 0, .10), 1.5, colour=CREAM, slot="Cloth", seg=64)
    m.cyl((-d / 2, 0, .095), (-d / 2, 0, .105), .95, colour=TEAL, slot="Cloth", seg=64)
    m.cyl((-d / 2, 0, .10), (-d / 2, 0, .11), .75, colour=CREAM, slot="Cloth", seg=64)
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
            m.cyl((x, k * (w / 2 - 1.3), .83), (x, k * (w / 2 - 1.3), 1.02), .045, .075, (.98, .72, .80), "Paint", 14)  # Milkshake
            m.ball((x, k * (w / 2 - 1.3), 1.04), (.075, .075, .05), WHITE, "Paint", 12)
            m.ball((x, k * (w / 2 - 1.3), 1.10), .022, CORAL, "Paint", 8)
        # A padded bench along each side wall
        soft(m, (-2.7, k * (w / 2 - .62), .42), (1.75, .26, .13), .11, CORAL)
        soft(m, (-2.7, k * (w / 2 - .42), .88), (1.75, .11, .34), .10, CORAL)
        m.box((-2.7, k * (w / 2 - .60), .19), (3.4, .42, .24), WHITE, "Paint", .03)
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
        for i in range(3):  # Oil drums and a tool chest
            m.lathe((-1.2, k * (w / 2 - .8 - i * .02), .07), [(.0, 0), (.27, 0), (.28, .02), (.27, .28), (.29, .30), (.27, .32), (.27, .58), (.29, .60), (.27, .62), (.28, .86), (.26, .88), (.0, .88)], TEAL if k > 0 else CORAL) if not i else None
        m.hull((-1.2, k * (w / 2 - .8), .5), (.5, .5, .88))
        m.box((-d / 2, k * (w / 2 - .33), 1.32), (d - .6, .05, .12), GOLD, "Trim", .01)
        for i, c in enumerate((CORAL, CREAM, TEAL)):  # Framed adverts
            x = -d * .34 - i * 1.7
            m.box((x, k * (w / 2 - .33), 2.15), (1.1, .05, 1.2), DARK, "Trim", .02)
            m.box((x, k * (w / 2 - .355), 2.15), (.98, .05, 1.08), c, "Trim", .01)
            m.cyl((x, k * (w / 2 - .37), 2.22), (x, k * (w / 2 - .40), 2.22), .32, colour=DARK, slot="Trim")
            m.cyl((x, k * (w / 2 - .39), 2.22), (x, k * (w / 2 - .41), 2.22), .19, colour=STEEL, slot="Trim")
    for i in range(5):
        m.box((-d + .7, -w * .24 + i * w * .12, .52), (.84, w * .11, .62), (.78, .26, .18), "Paint", .03)
        for q in range(2):
            m.box((-d + 1.14, -w * .24 + i * w * .12, .42 + q * .24), (.05, w * .06, .035), STEEL, "Metal", .01)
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
    for i in range(150):  # A carpet from the golden age of carpets
        x, y, a, s = rng.uniform(-d + .6, -.6), rng.uniform(-w / 2 + .6, w / 2 - .6), rng.uniform(0, 180), rng.uniform(.10, .24)
        c = rng.choice([(.20, .75, .80), (.90, .35, .60), (.92, .72, .25), (.50, .35, .85)])
        if i % 3:
            m.box((x, y, .073), (s * 1.6, s * .28, .006), c, "Cloth", .001, yaw=a)
        else:
            m.cyl((x, y, .070), (x, y, .076), s * .5, colour=c, slot="Cloth", seg=24 if i % 2 else 3)
    for k in (-1, 1):  # Neon along the tops of the walls
        for z, c in ((GF - .42, (1, .35, .80)), (GF - .56, (.30, .95, .95))):
            m.cyl((-d + .5, k * (w / 2 - .36), z), (-.5, k * (w / 2 - .36), z), .025, colour=c, slot="Neon", seg=10)
    for z, c in ((GF - .42, (1, .35, .80)), (GF - .56, (.30, .95, .95))):
        m.cyl((-d + .36, -w / 2 + .4, z), (-d + .36, w / 2 - .4, z), .025, colour=c, slot="Neon", seg=10)
    m.box((-d + .9, 0, .58), (.7, 2.6, 1.0), NAVY, "Paint", .05, solid=True)
    m.box((-d + .9, 0, 1.11), (.8, 2.7, .07), (1, .35, .80), "Neon", .02, glow=.35)
    m.box((-d + .40, 0, 1.75), (.22, 2.4, .05), WOOD, "Wood", .01)
    for i in range(9):  # Prizes
        c = rng.choice([CORAL, TEAL, GOLD, PINK, MINT, SKY, CREAM])
        y = -1.0 + i * .25
        m.ball((-d + .42, y, 1.87), (.08, .09, .10), c, "Cloth", 16)
        m.ball((-d + .44, y, 2.00), .07, c, "Cloth", 16)
        for e in (-1, 1):
            m.cyl((-d + .44, y + e * .035, 2.04), (-d + .44, y + e * .05, 2.12), .025, .003, c, "Cloth", 8)
    m.text("NINE BIT", (-d + .36, 0, 2.7), .7, (1, .35, .80), "Neon")
    for x in (-d * .3, -d * .65):
        ceiling_lamp(m, x, 0, c=(.80, .55, 1))


def bank():
    """First Fidelity Fur: a columned hall with a lobby and a vault, under a stepped tower."""
    m = Model("Bank")
    w, d, t, H = 24.0, 24.0, .5, 7.0
    stone, trim = (.86, .81, .70), (.95, .91, .82)
    for i in range(4):  # steps
        m.box((2.2 - i * .55, 0, .14 + i * .28), (1.1 + i * .6, w * .62, .30), stone, "Stone", solid=True)
    base = 1.12
    m.box((-d / 2, 0, base / 2), (d, w, base), tuple(c * .8 for c in stone), "Stone", solid=True)
    door = 4.0
    for c, s in (((-d + t / 2, 0), (t, w)), ((-d / 2, w / 2 - t / 2), (d, t)), ((-d / 2, -w / 2 + t / 2), (d, t))):
        m.box((*c, base + H / 2), (*s, H), stone, "Stone", solid=True)
    side = (w - door) / 2
    for k in (-1, 1):
        m.box((-1.5, k * (door + side) / 2, base + H / 2), (t, side, H), stone, "Stone", solid=True)
    m.box((-1.5, 0, base + H - 1.2), (t, door, 2.4), stone, "Stone", solid=True)
    m.box((-d / 2, 0, base + H - .08), (d - 1.0, w - 1.0, .16), trim, "Trim")
    m.box((-d / 2, 0, base + .03), (d - .8, w - .8, .08), (.90, .87, .80), "Trim", solid=True)
    house_bank.outside(m, w, d, base, H)
    for k in (-1, 1):  # The wall of the vault, with the hole for its door
        m.box((-d + 6.5, k * (w / 4 + .75), base + H / 2), (t, w / 2 - 1.5, H), (.52, .54, .58), "Metal", solid=True)
    m.box((-d + 6.5, 0, base + 5.2), (t, 3.0, H - 3.4), (.52, .54, .58), "Metal", solid=True)
    return m


def fit_bank():
    """The plain furniture of the bank, for when the finer rooms are missing."""
    m, rng = Model("FitBank"), random.Random(5)
    w, d, t, H, base = 24.0, 24.0, .5, 7.0, 1.12
    trim = (.95, .91, .82)
    for i in range(15):  # marble chequers
        for j in range(15):
            if (i + j) % 2:
                m.box((-d + 1.2 + i * 1.54, -w / 2 + 1.2 + j * 1.54, base + .072), (1.54, 1.54, .012), (.30, .40, .40), "Trim", .003)
    m.box((-7.5, 0, base + .080), (9.0, 3.0, .03), GOLD, "Cloth", .005)
    m.box((-7.5, 0, base + .084), (8.8, 2.8, .03), (.60, .12, .16), "Cloth", .005)
    # Panelling, pilasters and a coffered ceiling
    wood, green, brass = (.36, .20, .13), (.16, .34, .30), (.93, .70, .28)
    vx, ceil = -d + 6.5, base + H - .16
    for k in (-1, 1):
        y = k * (w / 2 - t)
        m.box((-9.5, y - k * .03, base + .75), (15.6, .10, 1.42), wood, "Wood", .02)
        m.box((-9.5, y - k * .06, base + 1.50), (15.6, .18, .10), wood, "Wood", .03)
        m.box((-9.5, y - k * .05, base + .17), (15.6, .16, .20), wood, "Wood", .03)
        m.box((-9.5, y - k * .02, base + 3.60), (15.6, .06, 4.0), green, "Trim", .005)
        m.box((-9.5, y - k * .12, ceil - .22), (15.6, .34, .40), trim, "Trim", .10)
        for i in range(5):
            x = -2.2 - i * 3.65
            m.box((x, y - k * .10, base + 3.55), (.62, .22, 4.1), trim, "Trim", .04)
            m.box((x, y - k * .12, base + 5.55), (.86, .32, .30), brass, "Metal", .05)
            if i < 4:
                m.box((x - 1.82, y - k * .08, base + .78), (2.5, .10, .92), tuple(c * 1.25 for c in wood), "Wood", .04)
                m.box((x - 1.82, y - k * .07, base + 3.5), (1.7, .10, 2.1), brass, "Metal", .04)  # Past chairmen
                m.box((x - 1.82, y - k * .10, base + 3.5), (1.48, .10, 1.88), [CORAL, TEAL, SKY, PLUM][i], "Trim", .01)
                fur = [(.50, .30, .18), (.82, .78, .70), (.24, .22, .24), (.80, .50, .24)][(i + (k > 0) * 2) % 4]
                q = y - k * .16
                m.ball((x - 1.82, q, base + 2.80), (.52, .03, .42), DARK, "Trim", 28)
                m.ball((x - 1.82, q - k * .01, base + 3.45), (.36, .04, .38), fur, "Trim", 28)
                for e in (-1, 1):
                    m.ball((x - 1.82 + e * .36, q - k * .012, base + 3.48), (.11, .035, .26), tuple(c * .7 for c in fur), "Trim", 20)
                    m.ball((x - 1.82 + e * .13, q - k * .045, base + 3.53), (.045, .015, .055), DARK, "Trim", 16)
                m.ball((x - 1.82, q - k * .035, base + 3.33), (.15, .025, .11), CREAM, "Trim", 20)
                m.ball((x - 1.82, q - k * .055, base + 3.38), (.05, .02, .035), DARK, "Trim", 16)
    for i in range(5):
        m.box((-2.2 - i * 3.65, 0, ceil - .16), (.34, w - 1.2, .30), trim, "Trim", .06)
    for i in range(5):
        m.box((-9.5, -7.6 + i * 3.8, ceil - .13), (15.6, .30, .24), trim, "Trim", .06)
    # Vault wall: riveted steel plates, a gold frame and a sign
    plate = (.52, .54, .58)
    for k in (-1, 1):
        for i in range(3):
            for j in range(3):
                y, z = k * (3.35 + i * 3.0), base + 1.18 + j * 2.12
                m.box((vx + .27, y, z), (.09, 2.84, 1.98), tuple(c * (1.06 if (i + j) % 2 else .92) for c in plate), "Metal", .03)
                for e in (-1, 1):
                    for g in (-1, 0, 1):
                        m.ball((vx + .32, y + e * 1.30, z + g * .84), .045, (.72, .73, .76), "Metal", 12)
    m.box((vx + .29, 0, base + 5.05), (.12, 3.6, .95), (.10, .16, .16), "Paint", .05)
    m.text("VAULT", (vx + .36, 0, base + 5.05), .72, GOLD, "Neon", .03)
    for q in range(16):
        a = q * math.tau / 16
        if math.sin(a) > -.35:
            m.box((vx + .33, 1.75 * math.cos(a), base + 1.75 + 1.75 * math.sin(a)), (.16, .38, .38), brass, "Metal", .05, rot=(math.degrees(a), 0, 0))
    for k in (-1, 1):  # Deposit boxes, floor to ceiling
        y = k * (w / 2 - .58)
        m.box((-d + 3.3, y + k * .06, base + 2.62), (5.3, .10, 4.7), (.20, .19, .18), "Metal", .02)
        for i in range(8):
            for j in range(8):
                x, z = -d + 1.05 + i * .645, base + .60 + j * .575
                m.box((x, y, z), (.60, .14, .53), (.70, .55, .32) if (i * 3 + j * 5) % 11 else brass, "Metal", .03)
                m.box((x, y - k * .07, z), (.46, .03, .39), (.78, .63, .39), "Metal", .01)
                m.cyl((x + .13, y - k * .07, z), (x + .13, y - k * .13, z), .045, colour=brass)
                m.box((x - .10, y - k * .09, z + .06), (.18, .02, .09), CREAM, "Trim", .004)
    for i in range(9):  # Panels behind the prize
        m.box((-d + t + .04, -9.2 + i * 2.3, base + 2.9), (.10, 2.1, 5.3), (.44, .46, .50), "Metal", .04)
        for z in (.55, 2.9, 5.25):
            for e in (-1, 1):
                m.ball((-d + t + .10, -9.2 + i * 2.3 + e * .92, base + z), .045, (.72, .73, .76), "Metal", 12)
    for n, (x, y) in enumerate(((-d + 3.2, 0), (-d + 2.0, 4.0), (-d + 2.0, -4.0))):
        m.hull((x, y, base + .45), (1.2, 1.8, .8))
        m.box((x, y, base + .42), (1.06, 1.66, .70), green, "Paint", .05)
        m.box((x, y, base + .11), (1.18, 1.78, .12), brass, "Metal", .03)
        m.box((x, y, base + .81), (1.20, 1.80, .08), (.93, .90, .84), "Paint", .03)
        for e in (-1, 1):
            m.box((x + e * .54, y, base + .45), (.03, 1.2, .40), brass, "Metal", .01)
        if n:  # Stacked gold, and a sack of coins beside it
            for j in range(4):
                for i in range(4 - j):
                    for g in range(3):
                        m.box((x - .32 + g * .32, y - .30 + i * .17 + j * .085, base + .90 + j * .10), (.29, .15, .095), brass, "Metal", .02)
            m.lathe((x, y + .55, base + .85), [(.0, 0), (.20, .0), (.26, .10), (.22, .26), (.09, .36), (.13, .44), (.0, .42)], (.80, .70, .50), "Cloth")
    for k in (-1, 1):  # Coins that nobody has counted
        for i in range(70):
            a, r = rng.random() * math.tau, rng.random() ** .7 * .95
            x, y, z = -d + 1.7 + r * math.cos(a), k * (w / 2 - 1.7) + r * math.sin(a), base + .08 + (1 - r / .95) * .42
            m.cyl((x, y, z), (x + rng.uniform(-.02, .02), y + rng.uniform(-.02, .02), z + .03), .085, colour=brass, seg=16)
        m.lathe((-d + 1.7, k * (w / 2 - 1.7), base + .06), [(1.0, 0), (.62, .16), (.30, .34), (.0, .43)], brass, "Metal")
        m.hull((-d + 1.7, k * (w / 2 - 1.7), base + .22), (1.3, 1.3, .36))
    # Lobby counters with brass grilles, desks, ropes and lamps
    for k in (-1, 1):
        m.box((-11.5, k * 6.8, base + .62), (.9, 7.5, 1.1), wood, "Wood", .05, solid=True)
        m.box((-11.5, k * 6.8, base + 1.20), (1.1, 7.7, .08), (.92, .90, .86), "Paint", .03)
        m.box((-11.03, k * 6.8, base + .17), (.08, 7.5, .16), brass, "Metal", .02)
        for i in range(4):
            y = k * (4.2 + i * 1.75)
            m.box((-11.04, y, base + .70), (.06, 1.45, .72), tuple(c * 1.3 for c in wood), "Wood", .04)
            for e in (-1, 1):
                m.cyl((-11.4, y + e * .74, base + 1.24), (-11.4, y + e * .74, base + 2.45), .035, colour=brass)
                m.ball((-11.4, y + e * .74, base + 2.50), .06, brass, "Metal", 16)
            m.box((-11.4, y, base + 2.34), (.05, 1.48, .07), brass, "Metal", .02)
            m.box((-11.4, y, base + 1.62), (.04, 1.48, .04), brass, "Metal", .01)
            for q in range(9):
                m.cyl((-11.4, y - .60 + q * .15, base + 1.62), (-11.4, y - .60 + q * .15, base + 2.32), .012, colour=brass, seg=8)
            if i % 2:  # Green reading lamps
                m.cyl((-11.65, y, base + 1.24), (-11.65, y, base + 1.27), .10, colour=brass)
                m.cyl((-11.65, y, base + 1.24), (-11.65, y, base + 1.56), .015, colour=brass)
                m.cyl((-11.65, y - .16, base + 1.58), (-11.65, y + .16, base + 1.58), .075, colour=(.10, .62, .40), slot="Neon", glow=.4)
        for x in (-4.5, -8.0):
            m.cyl((x, k * 2.0, base + .07), (x, k * 2.0, base + .10), .15, colour=brass)
            m.cyl((x, k * 2.0, base + .07), (x, k * 2.0, base + .95), .035, colour=brass)
            m.ball((x, k * 2.0, base + 1.0), .07, brass, "Metal", 20)
        rope = [Vector((-4.5 - 3.5 * q / 12, k * 2.0, base + .90 - .22 * math.sin(math.pi * q / 12))) for q in range(13)]
        for p, q in zip(rope, rope[1:]):
            m.cyl(p, q, .035, colour=(.60, .10, .16), slot="Cloth", seg=12)
        m.box((-5.5, k * 8.0, base + .46), (1.4, 1.9, .77), wood, "Wood", .04, solid=True)
        m.box((-5.5, k * 8.0, base + .90), (1.6, 2.1, .09), tuple(c * 1.3 for c in wood), "Wood", .03)
        m.box((-5.4, k * 8.0, base + .953), (.8, 1.1, .015), green, "Cloth", .003)
        m.box((-5.4, k * 7.8, base + .97), (.30, .42, .02), CREAM, "Trim", .003, yaw=12)
        m.lathe((-5.7, k * 8.7, base + .945), [(.0, 0), (.10, .0), (.11, .02), (.02, .04), (.015, .30), (.0, .31)], brass, "Metal")
        m.lathe((-5.7, k * 8.7, base + 1.20), [(.19, .0), (.15, .10), (.06, .17), (.0, .18)], (.10, .62, .40), "Neon", glow=.4)
        px, py = -3.2, k * (w / 2 - 1.35)
        m.hull((px, py, base + .5), (.8, .8, .9))
        m.lathe((px, py, base + .07), [(.0, 0), (.24, .0), (.30, .06), (.40, .55), (.44, .80), (.38, .80), (.34, .74), (.0, .74)], brass, "Metal")
        for i in range(15):  # Potted palms
            a, L = i * 2.4, .75 + .35 * (i % 3) / 2
            o, sd = Vector((math.cos(a), math.sin(a), 0)), Vector((-math.sin(a), math.cos(a), 0))
            mid = [Vector((px, py, base + .78)) + o * L * u + Vector((0, 0, 1.45 * L * math.sin(u * 2.3))) for u in (0, .25, .5, .75, 1)]
            wide = (.03, .10, .13, .09, .005)
            v = [p + sd * e * g for p, g in zip(mid, wide) for e in (-1, 1)]
            m.add(v, [(2 * q, 2 * q + 1, 2 * q + 3, 2 * q + 2) for q in range(4)], (.18, .46 + .02 * (i % 4), .22), "Leaf", smooth=True, normal=(o + Vector((0, 0, 1.5))).normalized())
        for x in (-5, -10, -15, -21):
            y, z = k * 5, base + H - 1.6
            m.cyl((x, y, base + H - .2), (x, y, z + .42), .02, colour=brass)
            m.lathe((x, y, z + .28), [(.0, .18), (.07, .16), (.10, .08), (.20, .02), (.19, .0)], brass, "Metal")
            m.ball((x, y, z), .32, (1, .86, .62), "Lamp", 32)
            m.cyl((x, y, z - .02), (x, y, z + .02), .335, colour=brass, seg=32)
            m.ball((x, y, z - .36), .05, brass, "Metal", 16)
    return m


def fit(name, fill, w, d):
    m = Model("Fit" + name)
    fill(m, w, d, random.Random(name))
    return m


def vault_door():
    m = Model("VaultDoor")
    m.cyl((0, 0, 1.75), (.35, 0, 1.75), 1.62, colour=(.70, .72, .76), seg=72)
    m.cyl((.30, 0, 1.75), (.40, 0, 1.75), 1.62, 1.56, colour=(.70, .72, .76), seg=72)
    m.cyl((.38, 0, 1.75), (.43, 0, 1.75), 1.36, colour=GOLD, seg=72)
    m.cyl((.38, 0, 1.75), (.46, 0, 1.75), 1.28, 1.24, colour=(.50, .52, .57), seg=72)
    m.cyl((.40, 0, 1.75), (.50, 0, 1.75), .62, .56, colour=(.62, .64, .69), seg=56)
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
    "HouseCoral": lambda: building("HouseCoral", 10, 11, 3, CORAL, CREAM, balcony=True, deco="step", ivy=True),
    "HouseMint": lambda: building("HouseMint", 10, 11, 4, MINT, WHITE, shutter=TEAL, shop="YARN BARN", awn=TEAL, sign=GOLD, siding=True),
    "HouseSky": lambda: building("HouseSky", 8, 11, 3, SKY, WHITE, shutter=NAVY, shop="FISH & CO", awn=NAVY, sign=WHITE, siding=True),
    "HouseSand": lambda: building("HouseSand", 12, 11, 3, SAND, CREAM, balcony=True, shop="CAFE PAWS", awn=CORAL, sign=CORAL),
    "BrickLow": lambda: building("BrickLow", 10, 11, 2, BRICK, CREAM, "Brick", shop="LITTER & SONS", awn=OLIVE, sign=GOLD, deco="dentil", ivy=True),
    "BrickMid": lambda: building("BrickMid", 12, 12, 4, (.55, .25, .19), CREAM, "Brick", deco="dentil", tank=True),
    "BrickTall": lambda: building("BrickTall", 14, 12, 6, (.48, .30, .26), SAND, "Brick", deco="dentil", tank=True, shop="NINE LIVES INSURANCE", awn=NAVY, sign=GOLD),
    "DecoPink": lambda: building("DecoPink", 14, 12, 4, (.95, .66, .70), WHITE, deco="step", neon=("MEOWTEL", (.20, .95, .90), True), shop="LOBBY", awn=PINK, sign=PINK),
    "DecoTeal": lambda: building("DecoTeal", 12, 12, 5, (.30, .66, .66), CREAM, deco="step", neon=("PURR", (1, .30, .62), True), shop="THE SCRATCH CLUB", awn=PLUM, sign=PINK),
    "DecoGold": lambda: building("DecoGold", 10, 12, 4, (.95, .78, .50), WHITE, deco="step", balcony=True, neon=("SUSHI", (1, .42, .22), True), shop="RAW DEAL", awn=CORAL, sign=CORAL),
    "OfficeA": lambda: building("OfficeA", 14, 14, 7, (.62, .66, .72), WHITE, "Concrete", shop="CLAW & ORDER LLP", awn=DARK, sign=WHITE),
    "OfficeB": lambda: building("OfficeB", 12, 14, 9, (.74, .68, .60), CREAM, "Concrete", deco="dentil", tank=True),
    "Home": lambda: building("Home", 12, 11, 3, (.78, .56, .66), CREAM, deco="step", shutter=PLUM, shop="OLIVE'S ROOMS", awn=PLUM, sign=GOLD, ivy=True, boxes=.9, room=dict(fill=fill_home, dado=PLUM, ceiling=CREAM)),
    "MilkBar": lambda: building("MilkBar", 14, 12, 2, (.97, .82, .84), WHITE, deco="step", shop="MABEL'S MILK BAR", awn=PINK, sign=(.40, 1, .92), neon=("MILK", (1, .50, .72), True), room=dict(fill=fill_diner, floor=WHITE, floor_slot="Trim", dado=MINT)),
    "Garage": lambda: building("Garage", 16, 13, 2, (.42, .52, .56), CREAM, "Brick", shop="WRENCH AUTO BODY", awn=GOLD, sign=GOLD, room=dict(fill=fill_garage, door=6.0, floor=(.45, .45, .47), floor_slot="Concrete", dado=NAVY)),
    "Arcade": lambda: building("Arcade", 14, 12, 3, (.30, .22, .42), (.90, .80, .95), deco="step", neon=("ARCADE", (.30, .90, 1), True), shop="NINE BIT ARCADE", awn=NAVY, sign=(1, .35, .80), room=dict(fill=fill_arcade, floor=(.22, .16, .32), floor_slot="Trim", dado=NAVY, ceiling=(.18, .14, .26))),
    "Bank": bank, "VaultDoor": vault_door,
}


def without_front(name):
    global BARE
    BARE = True
    m = BUILDINGS[name]()
    BARE = False
    return m


for _n in [n for n in BUILDINGS if n not in ("Bank", "VaultDoor")]:
    BUILDINGS[_n + "_Bare"] = lambda n=_n: without_front(n)
BUILDINGS.update(FitHome=lambda: fit("Home", fill_home, 12, 11), FitMilkBar=lambda: fit("MilkBar", fill_diner, 14, 12),
                 FitGarage=lambda: fit("Garage", fill_garage, 16, 13), FitArcade=lambda: fit("Arcade", fill_arcade, 14, 12), FitBank=fit_bank)


# ---------------------------------------------------------------- props
def foliage(m, blobs, mid, cols, count, leaf, r, flowers=None):
    """Scatters folded leaves over a cluster of balls. Their normals point away from the middle, which keeps the shading soft."""
    total = sum(q * q for _, q in blobs)
    lo, hi = min(c.z - q for c, q in blobs), max(c.z + q for c, q in blobs)
    for c, q in blobs:
        for _ in range(int(count * q * q / total)):
            d = Vector((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 1))).normalized()
            p = c + d * q * r.uniform(.72, 1.06)
            if any((p - c2).length < q2 * .66 for c2, q2 in blobs):
                continue
            n = ((p - mid).normalized() * .65 + d * .55).normalized()
            out = (d + Vector((r.uniform(-.6, .6), r.uniform(-.6, .6), r.uniform(-.9, .1)))).normalized()
            side = out.cross(Vector((r.uniform(-1, 1), r.uniform(-1, 1), r.uniform(-1, 1)))).normalized()
            up = side.cross(out)
            size = leaf * r.uniform(.75, 1.25)
            t = max(0, min(1, (p.z - lo) / (hi - lo))) ** 1.2
            shade = r.uniform(.86, 1.12) * (.72 + .28 * min(1, (p - c).length / q))
            col = [min(1, (cols[0][i] * (1 - t) + cols[1][i] * t) * shade) for i in range(3)]
            if flowers and r.random() < flowers[1]:
                col, size = [min(1, x * r.uniform(.9, 1.08)) for x in r.choice(flowers[0])], size * 1.1
            w = size * .34
            pts = [p] + [p + out * size * a + side * w * b + up * w * .35 * abs(b) for a, b in ((.22, .75), (.55, 1), (.85, .55))] + [p + out * size]
            pts += [p + out * size * a - side * w * b + up * w * .35 * b for a, b in ((.85, .55), (.55, 1), (.22, .75))]
            m.add(pts, [(0, 1, 2, 3, 4), (4, 5, 6, 7, 0)], tuple(col), "Leaf", smooth=True, normal=n)


def grass(m, x0, x1, y0, y1, z, count, r, tall=.16, flowers=0):
    """Tufts of blades, with the odd daisy."""
    for _ in range(count):
        p = Vector((r.uniform(x0, x1), r.uniform(y0, y1), z))
        for _ in range(r.randint(4, 7)):
            a, h = r.uniform(0, math.tau), tall * r.uniform(.55, 1.2)
            lean = Vector((math.cos(a), math.sin(a), 0)) * h * r.uniform(.15, .6)
            s = Vector((-math.sin(a), math.cos(a), 0)) * .010
            b = p + Vector((r.uniform(-.05, .05), r.uniform(-.05, .05), 0))
            g = r.choice([(.36, .58, .20), (.44, .66, .26), (.30, .52, .18)])
            m.add([b - s, b + s, b + lean * .4 + s * .7 + Vector((0, 0, h * .6)), b + lean + Vector((0, 0, h)), b + lean * .4 - s * .7 + Vector((0, 0, h * .6))],
                  [(0, 1, 2, 4), (4, 2, 3)], g, "Leaf", smooth=True, normal=Vector((lean.x, lean.y, 1)).normalized())
        if r.random() < flowers:
            q = p + Vector((0, 0, tall * r.uniform(1.0, 1.4)))
            m.cyl(p, q, .004, colour=(.35, .55, .20), slot="Leaf", seg=4)
            c = r.choice([WHITE, GOLD, PINK, (.72, .60, .95)])
            for k in range(6):
                a = k * math.tau / 6
                e, s = Vector((math.cos(a), math.sin(a), .25)) * .045, Vector((-math.sin(a), math.cos(a), 0)) * .016
                m.add([q, q + e * .6 + s, q + e, q + e * .6 - s], [(0, 1, 2, 3)], c, "Leaf", smooth=True, normal=Vector((0, 0, 1)))
            m.ball(q + Vector((0, 0, .006)), .013, GOLD if c != GOLD else WOOD, "Leaf", 6)


def bouquet(m, x, y, z, L, r, along="y", colours=None):
    """A window box or planter's worth of leaves and flowers."""
    n = max(2, int(L / .22))
    blobs = []
    for i in range(n):
        q = -L / 2 + (i + .5) * L / n
        blobs.append((Vector((x, y + q, z)) if along == "y" else Vector((x + q, y, z)), r.uniform(.12, .17)))
    c = colours or r.choice([(PINK, WHITE), (CORAL, GOLD), ((.70, .55, .95), WHITE), (GOLD, WHITE), (CORAL, PINK)])
    foliage(m, blobs, Vector((x, y, z - .15)), ((.20, .42, .16), (.40, .62, .24)), int(n * 60), .10, r, (c, .34))


def clothes(new):
    """Things a cat can wear. Hats and glasses are drawn around the middle of the head, facing +X, and neck pieces around the
    neck with X running along it. All in Biscuit's size: the game scales them for the others."""
    def loop(m, pts, r, colour, slot):
        for i, p in enumerate(pts):
            m.cyl(p, pts[(i + 1) % len(pts)], r, colour=colour, slot=slot, seg=10)
            m.ball(p, r, colour, slot, 10)
    red, straw = (.78, .13, .12), (.90, .74, .42)
    m = new("HatStraw")
    m.lathe((-.01, 0, 0), [(0, .134), (.10, .138), (.17, .146), (.215, .134), (.212, .146), (.17, .156), (.088, .152)], straw, "Cloth")
    m.lathe((-.01, 0, 0), [(.088, .150), (.086, .20), (.076, .238), (.045, .252), (0, .254)], straw, "Cloth")
    m.lathe((-.01, 0, 0), [(.0905, .154), (.0915, .168), (.0895, .184)], CORAL, "Cloth")
    m = new("HatBeret")
    m.ball((-.012, .012, .180), (.128, .140, .040), red, "Cloth", 28)
    m.lathe((-.005, 0, 0), [(.092, .150), (.098, .158), (.094, .170)], (.45, .07, .07), "Cloth")
    m.cyl((-.012, .012, .215), (-.016, .012, .236), .006, .004, (.45, .07, .07), "Cloth", 8)
    m = new("HatTop")
    m.lathe((0, 0, 0), [(0, .152), (.105, .154), (.122, .164), (.105, .162), (.070, .162)], (.07, .06, .09), "Cloth")
    m.lathe((0, 0, 0), [(.068, .160), (.064, .23), (.074, .315), (.068, .322), (0, .322)], (.07, .06, .09), "Cloth")
    m.lathe((0, 0, 0), [(.0700, .164), (.0695, .178), (.0680, .194)], (.62, .16, .55), "Cloth")
    m = new("HatParty")
    for i in range(6):
        z0, z1 = .150 + i * .030, .150 + (i + 1) * .030
        m.cyl((0, 0, z0), (0, 0, z1), .072 * (1 - i / 6), max(.002, .072 * (1 - (i + 1) / 6)), (PINK, (1, .92, .55), TEAL)[i % 3], "Paint", 28)
    m.ball((0, 0, .335), .024, WHITE, "Cloth", 16)
    m = new("HatCrown")
    m.cyl((0, 0, .148), (0, 0, .186), .076, .080, GOLD, "Metal", 28)
    for i in range(6):
        a = i * math.tau / 6
        c, q = math.cos(a), math.sin(a)
        m.cyl((.074 * c, .074 * q, .182), (.086 * c, .086 * q, .238), .020, .002, GOLD, "Metal", 8)
        m.ball((.086 * c, .086 * q, .242), .010, (CORAL, TEAL)[i % 2], "Paint", 10)
        m.ball((.080 * c, .080 * q, .168), .008, (TEAL, CORAL)[i % 2], "Paint", 10)
    m = new("HatFlowers")
    for i in range(14):
        a = i * math.tau / 14
        c, q = math.cos(a), math.sin(a)
        p = Vector((.126 * c - .005, .132 * q, .138 + .012 * (i % 2)))
        if -.35 < c < .12:  # The ears are here
            continue
        n = Vector((c * .8, q * .8, .6)).normalized()
        u = n.cross(Vector((0, 0, 1))).normalized()
        w = n.cross(u)
        tone = (PINK, (1, .95, .92), (1, .80, .30), (.70, .55, .95))[i % 4]
        for k in range(5):
            b = k * math.tau / 5
            m.ball(p + (u * math.cos(b) + w * math.sin(b)) * .015 + n * .004, .0115, tone, "Cloth", 10)
        m.ball(p + n * .012, .008, (1, .72, .12) if i % 4 != 2 else (.55, .30, .12), "Cloth", 10)
        m.ball(p - n * .004 + u * .022, (.014, .014, .006), (.25, .48, .20), "Cloth", 10)
    m = new("HatFish")  # The height of fashion in a fishing town
    m.ball((0, 0, .190), (.125, .030, .042), (.62, .72, .80), "Metal", 24)
    m.cyl((-.105, 0, .190), (-.165, 0, .205), .010, .045, (.45, .56, .66), "Metal", 4)
    for k in (-1, 1):
        m.ball((.085, k * .024, .200), .009, WHITE, "Paint", 10)
        m.ball((.088, k * .030, .200), .005, DARK, "Paint", 10)
    for name, rim, lens in (("GlassRound", (.80, .58, .20), None), ("GlassShade", (.05, .05, .06), (.03, .03, .05))):
        m = new(name)
        for k in (-1, 1):
            c = Vector((.194, k * .078, .024))
            out = Vector((1, k * .22, 0)).normalized()  # Turned a little to follow the face
            u, w = Vector((-out.y, out.x, 0)), Vector((0, 0, 1))
            loop(m, [c + (u * math.cos(j * math.tau / 26) + w * math.sin(j * math.tau / 26)) * .064 for j in range(26)], .0055 if lens is None else .007, rim, "Metal" if lens is None else "Paint")
            if lens:
                m.cyl(c - out * .003, c + out * .003, .062, colour=lens, slot="Paint", seg=28)
            side = [c + u * k * .064, Vector((.15, k * .186, .034)), Vector((.02, k * .208, .040))]
            for q in range(2):
                m.cyl(side[q], side[q + 1], .005, colour=rim, slot="Metal" if lens is None else "Paint", seg=8)
        m.cyl((.200, -.016, .030), (.200, .016, .030), .005, colour=rim, slot="Metal" if lens is None else "Paint", seg=8)
    ring = lambda r, n=30: [(0, r * math.cos(j * math.tau / n), .014 + r * math.sin(j * math.tau / n)) for j in range(n)]
    m = new("NeckScarf")
    for x, r in ((-.014, .118), (.016, .114)):
        for j, p in enumerate(ring(r)):
            q = ring(r)[(j + 1) % 30]
            tone = red if j % 6 < 3 else (.95, .90, .80)
            m.cyl((x, p[1], p[2]), (x, q[1], q[2]), .024, colour=tone, slot="Cloth", seg=12)
            m.ball((x, p[1], p[2]), .024, tone, "Cloth", 12)
    m.ball((.010, .030, -.112), (.030, .030, .026), red, "Cloth", 14)
    for q in range(5):
        m.box((-.012 - q * .004, .040 + q * .003, -.136 - q * .024), (.012, .046, .025), red if q % 2 == 0 else (.95, .90, .80), "Cloth", .004)
    m = new("NeckBow")
    loop(m, ring(.112), .006, (.12, .10, .16), "Cloth")
    for k in (-1, 1):
        m.cyl((.012, 0, -.104), (.014, k * .066, -.106), .010, .036, (.16, .32, .72), "Cloth", 18)
        for q in (-1, 0, 1):
            m.ball((.032 if q == 0 else .016, k * .044, -.105 + q * .020), .005, WHITE, "Cloth", 8)
    m.ball((.018, 0, -.104), (.016, .014, .016), (.10, .20, .50), "Cloth", 14)
    m = new("NeckBell")
    loop(m, ring(.113), .011, red, "Cloth")
    m.ball((.012, 0, -.126), .032, GOLD, "Metal", 24)
    m.box((.040, 0, -.134), (.012, .004, .026), DARK, "Metal", .001)
    m.ball((.040, 0, -.122), .006, DARK, "Metal", 10)
    m = new("ClothesRack")
    for k in (-1, 1):
        m.cyl((0, k * .75, 0), (0, k * .75, 1.45), .022, colour=(.80, .58, .20))
        m.cyl((-.28, k * .75, .03), (.28, k * .75, .03), .022, colour=(.80, .58, .20))
        m.ball((0, k * .75, 1.46), .035, GOLD, "Metal", 14)
    m.cyl((0, -.75, 1.38), (0, .75, 1.38), .018, colour=(.80, .58, .20))
    for i, tone in enumerate((CORAL, (1, .92, .55), TEAL, PINK, (.70, .55, .95), WHITE, red)):
        y = -.60 + i * .20
        m.cyl((0, y, 1.38), (0, y, 1.30), .006, colour=STEEL, seg=8)
        m.lathe((0, y, 0), [(.012, 1.30), (.075, 1.24), (.085, 1.05), (.105, .82 - .05 * (i % 3)), (.100, .81 - .05 * (i % 3)), (0, .84 - .05 * (i % 3))], tone, "Cloth", 20)
    m.box((0, 0, .10), (.50, 1.34, .05), WOOD, "Wood", .01)
    for y, tone in ((-.40, straw), (.05, PINK), (.45, (.07, .06, .09))):
        m.lathe((0, y, .125), [(0, 0), (.17, .004), (.18, .012), (.10, .018), (.09, .09), (.05, .105), (0, .107)], tone, "Cloth")
    m.hull((0, 0, .72), (.60, 1.56, 1.44))


def roof_signs(new):
    """What makes a car from the vehicle pack a taxi or a police car. The front faces +X."""
    m = new("TaxiSign")
    m.box((0, 0, .02), (.24, .92, .04), DARK, "Rubber", .01)
    m.box((0, 0, .165), (.15, .84, .25), (1, .93, .74), "Lamp", .03, glow=.22)
    for s in (-1, 1):
        m.box((0, s * .43, .165), (.18, .05, .28), DARK, "Rubber", .015)
        for k in (-.004, .004):  # Twice, a little apart, for thicker letters
            m.text("TAXI", (s * .078, k, .168), .27, (.02, .02, .025), "Rubber", .006, 90 * s)
    m = new("LightBar")
    for y in (-.42, .42):
        m.box((0, y, .02), (.16, .07, .06), DARK, "Rubber", .01)
    m.box((0, 0, .06), (.30, 1.20, .05), (.80, .82, .86), "Metal", .015)
    m.box((0, 0, .135), (.20, .24, .10), (.80, .82, .86), "Metal", .02)
    m.box((0, -.36, .135), (.26, .46, .11), (1, .08, .06), "Lamp", .04)
    m.box((0, .36, .135), (.26, .46, .11), (.08, .25, 1), "Lamp", .04)


def pastimes(new):
    """What the player can put on Olive's roof, and the fishing tackle. The fronts face +X, which is the street side of the roof."""
    m = new("RoofDeck")  # A low wooden platform to lie about on
    for i in range(12):
        m.box((-1.10 + i * .20, 0, .37), (.18, 2.3, .05), (.62 + .05 * (i % 3), .44, .28), "Wood", .008)
    for x in (-1.05, 0, 1.05):
        m.box((x, 0, .30), (.10, 2.2, .10), WOOD, "Wood", .01)
        for y in (-1.0, 1.0):
            m.box((x, y, .14), (.11, .11, .28), WOOD, "Wood", .01)
    m.hull((0, 0, .195), (2.38, 2.3, .39))
    m.box((-.35, -.2, .405), (1.5, 1.7, .025), (.88, .80, .60), "Cloth", .01)
    for y, c in ((-.75, CORAL), (.25, MINT)):
        soft(m, (-.88, y, .50), (.18, .32, .09), .07, c)
    m.box((.55, .55, .56), (.62, .62, .05), WOOD, "Wood", .02)  # A little table, with melon on it
    for x in (.32, .78):
        for y in (.32, .78):
            m.box((x, y, .47), (.05, .05, .15), WOOD, "Wood", .005)
    m.cyl((.55, .55, .585), (.55, .55, .60), .20, .22, WHITE, "Paint", 24)
    for i in range(4):
        m.box((.42 + i * .085, .55, .65), (.035, .22, .10), (.92, .22, .20), "Paint", .015)
        m.box((.42 + i * .085, .55, .60), (.037, .23, .025), (.18, .50, .22), "Paint", .008)
    m = new("RoofLights")
    posts = [(-1.5, -1.45), (1.5, -1.45), (1.5, 1.45), (-1.5, 1.45)]
    for x, y in posts:
        m.cyl((x, y, 0), (x, y, 2.55), .035, colour=WOOD, slot="Wood", seg=10)
        m.cyl((x, y, 0), (x, y, .16), .16, .13, (.80, .46, .32), "Plaster", 18)
    warm = [(1, .74, .34), (1, .62, .42), (1, .84, .50)]
    for a, b in ((0, 1), (1, 2), (2, 3), (3, 0), (0, 2), (1, 3)):
        A, B, was = Vector((*posts[a], 2.5)), Vector((*posts[b], 2.5)), None
        n = 9 if abs(a - b) == 2 else 7
        for i in range(n + 1):
            t = i / n
            q = A.lerp(B, t) - Vector((0, 0, .34 * 4 * t * (1 - t)))
            if was is not None:
                m.cyl(was, q, .008, colour=DARK, slot="Rubber", seg=5)
            if 0 < i < n:
                m.cyl(q, q - Vector((0, 0, .05)), .018, colour=DARK, slot="Rubber", seg=8)
                m.ball(q - Vector((0, 0, .09)), .045, warm[i % 3], "Lamp", 12)
            was = q
    m = new("RoofGrill")
    m.lathe((0, 0, 0), [(.10, .50), (.26, .56), (.33, .70), (.34, .76)], (.16, .16, .18), "Metal")
    for i in range(3):
        a = i * math.tau / 3
        m.cyl((.18 * math.cos(a), .18 * math.sin(a), .56), (.34 * math.cos(a), .34 * math.sin(a), 0), .018, colour=STEEL, seg=8)
    m.cyl((0, 0, .70), (0, 0, .71), .31, colour=(1, .34, .08), slot="Lamp", seg=28, glow=.5)
    for i in range(9):
        y = -.28 + i * .07
        r = math.sqrt(max(.0, .32 ** 2 - y * y))
        m.cyl((-r, y, .765), (r, y, .765), .007, colour=STEEL, seg=6)
    for x, y in ((-.12, -.10), (.08, .02), (-.05, .15), (.14, -.16)):  # Fish, naturally
        m.ball((x, y, .79), (.095, .035, .025), (.80, .52, .30), "Paint", 14)
        m.cyl((x - .09, y, .79), (x - .13, y, .79), .008, .030, (.62, .38, .22), "Paint", 4)
    m.hull((0, 0, .39), (.6, .6, .78))
    m = new("RoofRecord")
    m.box((0, 0, .30), (.46, .74, .56), WOOD, "Wood", .02, solid=True)
    for i in range(14):
        m.box((.20, -.30 + i * .045, .30), (.08, .030, .40), rng_colour(i), "Paint", .004)
    m.box((0, 0, .63), (.40, .56, .10), (.86, .30, .26), "Paint", .02)
    m.cyl((0, -.06, .68), (0, -.06, .692), .17, colour=(.04, .04, .05), slot="Rubber", seg=40)
    m.cyl((0, -.06, .692), (0, -.06, .696), .055, colour=GOLD, slot="Paint", seg=24)
    m.cyl((-.13, .19, .68), (-.13, .19, .74), .02, colour=STEEL, seg=10)
    m.cyl((-.13, .19, .73), (.04, .05, .705), .008, colour=STEEL, seg=6)
    m.lathe((-.14, .25, .68), [(.012, 0), (.020, .16), (.05, .30), (.15, .40), (.19, .42), (.15, .41), (.04, .31)], GOLD, "Metal")
    m = new("RoofTank")
    m.box((0, 0, .28), (.44, 1.0, .54), WOOD, "Wood", .02, solid=True)
    m.box((0, 0, .575), (.40, .92, .05), (.88, .74, .48), "Sand", .005)
    m.box((-.19, 0, .84), (.015, .94, .52), (.10, .42, .62), "Neon", .003, glow=.30)
    for x, y in ((-.20, -.46), (-.20, .46), (.20, -.46), (.20, .46)):
        m.box((x, y, .84), (.025, .025, .56), DARK, "Metal", .003)
    for z in (.57, 1.11):
        for k in (-1, 1):
            m.box((k * .20, 0, z), (.03, .95, .03), DARK, "Metal", .003)
            m.box((0, k * .46, z), (.42, .03, .03), DARK, "Metal", .003)
    for x, y, z, c in ((.05, -.25, .80, CORAL), (-.04, .05, .95, GOLD), (.08, .28, .74, (1, .92, .85)), (0, -.05, .70, CORAL), (.04, .22, 1.0, GOLD)):
        m.ball((x, y, z), (.022, .060, .034), c, "Paint", 14)
        m.cyl((x, y - .05, z), (x, y - .095, z), .006, .032, c, "Paint", 4)
    for y in (-.36, -.32, .38):
        for q in range(3):
            m.cyl((-.08 + q * .06, y, .59), (-.10 + q * .06, y + .03, .80 + .07 * q), .012, .003, (.20, .55, .25), "Leaf", 6)
    m.hull((0, 0, .84), (.44, 1.0, .56))
    m = new("RoofScope")
    for i in range(3):
        a = i * math.tau / 3
        m.cyl((0, 0, .86), (.34 * math.cos(a), .34 * math.sin(a), 0), .020, colour=WOOD, slot="Wood", seg=8)
    m.ball((0, 0, .90), .05, GOLD, "Metal", 14)
    m.cyl((-.30, 0, .78), (.12, 0, .98), .048, .055, GOLD, "Metal", 22)
    m.cyl((.10, 0, .97), (.46, 0, 1.14), .066, .075, NAVY, "Paint", 22)
    m.cyl((.46, 0, 1.14), (.48, 0, 1.15), .080, colour=GOLD, slot="Metal", seg=22)
    m.cyl((-.30, 0, .78), (-.36, 0, .75), .034, .040, DARK, "Rubber", 16)
    m.hull((0, 0, .45), (.4, .4, .9))
    m = new("RoofTower")
    fluff, rope = (.88, .80, .70), (.80, .64, .42)
    m.box((0, 0, .04), (.86, .86, .08), fluff, "Cloth", .03)
    for x, y, h in ((-.26, -.26, 1.70), (.26, .26, 1.05), (-.26, .26, .62)):
        m.cyl((x, y, .06), (x, y, h), .06, colour=rope, slot="Cloth", seg=16)
        for q in range(int(h / .05)):
            m.cyl((x, y, .10 + q * .05), (x, y, .115 + q * .05), .066, colour=(.70, .54, .34), slot="Cloth", seg=16)
    m.box((-.20, .20, .64), (.46, .46, .06), fluff, "Cloth", .02)
    m.box((.18, .18, 1.07), (.50, .50, .06), fluff, "Cloth", .02)
    m.box((-.16, -.16, 1.72), (.56, .56, .06), fluff, "Cloth", .02)
    for k in (-1, 1):
        m.box((-.16 + k * .27, -.16, 1.79), (.05, .58, .11), fluff, "Cloth", .02)
        m.box((-.16, -.16 + k * .27, 1.79), (.58, .05, .11), fluff, "Cloth", .02)
    m.cyl((.36, .36, 1.05), (.36, .36, .80), .005, colour=DARK, slot="Rubber", seg=5)
    m.ball((.36, .36, .76), .055, CORAL, "Cloth", 14)
    m.hull((0, 0, .04), (.86, .86, .08))
    m.hull((-.20, .20, .64), (.46, .46, .06))
    m.hull((.18, .18, 1.07), (.50, .50, .06))
    m.hull((-.16, -.16, 1.72), (.56, .56, .06))
    m = new("RoofGarden")
    m.box((0, 0, .18), (.70, 1.7, .34), WOOD, "Wood", .02, solid=True)
    m.box((0, 0, .35), (.62, 1.62, .04), (.24, .16, .11), "Wood", .01)
    for i in range(2):
        for j in range(5):
            x, y = -.16 + i * .32, -.64 + j * .32
            for q in range(9):
                a = q * math.tau / 9 + i + j
                r = .05 + .035 * (q % 3)
                m.ball((x + r * math.cos(a), y + r * math.sin(a), .42 + .02 * (q % 3)), (.055, .055, .035), (.38 + .05 * (q % 3), .66, .24), "Leaf", 8)
    m.box((.30, .70, .52), (.02, .26, .16), CREAM, "Wood", .005)
    m = new("Bobber")
    m.ball((0, 0, 0), .10, (.90, .16, .12), "Paint", 20)
    m.cyl((0, 0, -.01), (0, 0, .015), .104, colour=WHITE, slot="Paint", seg=24)
    m.cyl((0, 0, .08), (0, 0, .24), .012, colour=WHITE, slot="Paint", seg=8)
    m.ball((0, 0, .25), .025, GOLD, "Paint", 10)
    m = new("FishRod")  # Leans on the pier's rail, over a bucket
    was = None
    for i in range(9):
        t = i / 8
        q = Vector((-.10 + 1.9 * t, 0, .10 + 1.75 * t - .30 * t * t))
        if was is not None:
            m.cyl(was, q, .022 * (1.1 - t), .022 * (1.0 - t) + .002, WOOD if i < 3 else (.78, .60, .30), "Wood", 8)
        was = q
    m.cyl((.18, -.05, .37), (.18, .05, .37), .055, colour=STEEL, seg=16)
    m.cyl((-.05, .42, 0), (-.05, .42, .30), .14, .18, SKY, "Paint", 22)
    m.cyl((-.05, .42, .25), (-.05, .42, .26), .16, colour=(.10, .32, .42), slot="Glass", seg=22)
    m.box((-.05, -.42, .14), (.34, .34, .28), CORAL, "Paint", .03)


def rng_colour(i):
    return [CORAL, TEAL, GOLD, PLUM, CREAM, NAVY, MINT, PINK][i * 5 % 8]


def props():
    out = {}

    def new(n):
        out[n] = Model(n)
        return out[n]
    rng = random.Random(3)
    # The finer street furniture is drawn in make_street.py
    street.setup(globals())
    for n, f in (("Lamp", street.lamp), ("Planter", street.planter), ("Fountain", street.fountain), ("Palm", street.palm), ("Parasol", street.parasol)):
        if not ONLY or n in ONLY:
            f(new(n), random.Random(n))
    if not ONLY or "Stall" in ONLY:
        out["Stall"] = street.KIT["Booth0"]("Stall")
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
    m = new("Vase")
    m.lathe((0, 0, 0), [(.0, 0), (.08, .0), (.10, .03), (.16, .16), (.17, .26), (.10, .38), (.06, .44), (.09, .50), (.07, .50), (.04, .44)], SKY)
    for z, r in ((.19, .172), (.24, .177), (.29, .167)):
        m.cyl((0, 0, z), (0, 0, z + .018), r, colour=CREAM, slot="Paint", seg=32)
    m.hull((0, 0, .25), (.28, .28, .5))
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
    m = new("Beam")  # A walkable cable bridge between roofs, across a street
    m.box((0, 0, 0), (22.4, .42, .10), WOOD, "Wood", solid=True)
    for i in range(45):
        m.box((-11 + i * .5, 0, .06), (.36, .62, .05), (.60, .42, .26), "Wood", .01)
    for k in (-.3, .3):
        m.cyl((-11.1, k, .04), (11.1, k, .04), .03, colour=DARK)
        for i in range(15):
            m.ball((-10.6 + i * 1.51, k, -.12), .07, [CORAL, GOLD, TEAL, PINK][i % 4], "Lamp", 8)
    m = new("Billboard")
    for y in (-2.4, 2.4):
        m.box((-.2, y, 1.2), (.18, .18, 2.4), DARK, "Metal", solid=True)
    m.box((0, 0, 3.6), (.25, 7.0, 3.2), DARK, "Metal", solid=True)
    m.box((.13, 0, 3.6), (.04, 6.7, 2.9), (.98, .55, .42), "Trim", .01)
    m.ball((.16, -2.0, 3.55), (.03, 1.1, 1.1), GOLD, "Trim", 28)
    m.text("ELECT\nBARKS", (.18, 1.0, 3.95), .95, WHITE, "Neon", .02)
    m.text("A FIRM PAW", (.18, 1.0, 2.55), .46, DARK, "Trim", .02)
    # The back is seen as often as the front, so it carries an advert too
    m.box((-.13, 0, 3.6), (.04, 6.7, 2.9), TEAL, "Trim", .01)
    m.ball((-.16, -2.1, 3.55), (.03, 1.0, 1.0), CREAM, "Trim", 28)
    m.text("NAP\nMORE", (-.18, 1.0, 3.95), .95, WHITE, "Neon", .02, yaw=-90)
    m.text("WORK CAN WAIT", (-.18, 1.0, 2.55), .40, WHITE, "Trim", .02, yaw=-90)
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
    clothes(new)
    pastimes(new)
    roof_signs(new)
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
    def tree(n, cols, H, R, seed, count, leaf, flowers=None):
        """A trunk with boughs, and a crown of single leaves lit as if it were one soft, round shape."""
        m = new(n)
        r = random.Random(seed)
        bark = (.42, .30, .22)
        blobs = [(Vector((r.uniform(-.62, .62), r.uniform(-.62, .62), r.uniform(-.22, .72))) * R + Vector((0, 0, H + R * .55)), r.uniform(.42, .62) * R) for _ in range(10)]
        if H > 1:
            for k in range(5):
                a = k * math.tau / 5
                m.cyl((.26 * math.cos(a), .26 * math.sin(a), -.05), (.05 * math.cos(a), .05 * math.sin(a), .55), .07, .10, bark, "Wood", 8)
            m.cyl((0, 0, 0), (.05, .03, H * .72), .19, .13, bark, "Wood", 14)
            for c, q in blobs[:6]:
                m.cyl((.05, .03, H * .66), c - Vector((0, 0, q * .2)), .085, .03, bark, "Wood", 8)
        m.hull((0, 0, H / 2), (.34, .34, H))
        mid = Vector((0, 0, H + R * .45))
        foliage(m, blobs, mid, cols, count, leaf, r, flowers)
    tree("TreeGreen", ((.16, .34, .16), (.46, .62, .24)), 2.4, 1.5, 1, 11500, .175)
    tree("TreePink", ((.70, .30, .44), (.98, .70, .78)), 2.2, 1.35, 7, 12000, .15)
    tree("Bush", ((.18, .36, .18), (.42, .58, .26)), .2, .62, 4, 3600, .11, ((PINK, WHITE), .07))
    for i in range(3):
        m = new(f"Tuft{i}")
        grass(m, -.9, .9, -.9, .9, 0, 46, rng, flowers=.10)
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
        # Rounded on top only: the box reaches below the sills, then is cut off level with them
        d = rbox(P, (0, 0, (low + belt) / 2 - .15), (L / 2, h2, (belt - low) / 2 + .15), .27)
        d = smax(d, low - z, .04)
        d = smax(d, (z - (belt - .10 * nose ** 2)) * .95, .15)
        d = smax(d, (np.abs(y) - (h2 - .10 * nose ** 2)) * .95, .15)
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
        d = smax((x - fr) * .86, (bk - x) * .86, .10)
        d = smax(d, np.abs(y) - side, .20)
        d = np.maximum(d, belt - .15 - z)
        return smax(d, (z - roof) + .09 * (np.abs(y) / h2) ** 2, .22) - g
    lo, hi = (-L / 2 - .1, -h2 - .1, low - .1), (L / 2 + .1, h2 + .1, belt + .15)
    m.sdf(body, lo, hi, .017, colour, "Paint")
    if stripe:
        for y in (-.22, .22):
            m.box(((a + L / 2) / 2 - .05, y, belt - .025), (L / 2 - a - .35, .20, .03), stripe, "Paint", .01)
    if not open_top:
        m.sdf(lambda P: cabin(P) + .012, (e - .2, -h2, belt - .2), (a + .2, h2, roof + .15), .017, colour if light != "roof" else WHITE, "Paint")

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
        m.sdf(glass, (e - .2, -h2, belt - .1), (a + .2, h2, roof + .1), .017, (.07, .10, .14), "Glass", glow=0)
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
    "Muscle": lambda: car_body.roadster(Model, "Muscle", 4.75, 1.95, .86, 1.36, 2.85, .37, (.96, .96, .96), CREAM, INFO),
    "Taxi": lambda: car("Taxi", 4.4, 1.85, .90, 1.50, (.95, .35, -1.1, -1.65), 2.7, .34, (.99, .72, .12), light="taxi"),
    "Van": lambda: car("Van", 4.9, 2.0, 1.15, 2.20, (2.0, 1.45, -2.25, -2.34), 3.1, .37, (.96, .96, .96), low=.30, box=True),
    "Police": lambda: car("Police", 4.6, 1.9, .90, 1.50, (.95, .35, -1.1, -1.65), 2.8, .35, (.10, .14, .28), light="police"),
}


def wheel():
    return car_body.wheel(Model)


# ---------------------------------------------------------------- layout
PX, PY, BX, BY, ROAD, WALK = 64, 56, 44, 36, 14, 3
DRIVE = ROAD / 2 - 2.08  # Half of the part to drive on. Cars park on the rest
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
                    if x == 0 and k > 0:  # Beside Olive's sign and beside the bank's steps, not in front of them
                        x = {(0, 1): 3.6, (3, 1): -9.5}.get((i, j), x)
                    put("Lamp", cx + x, cy + k * ey, 90 * k)
                    lamps.append([round((cx + x) * 100), round((cy + k * (ey + 1.3)) * 100), 480])
                put("Lamp", cx + k * ex, cy, 0 if k > 0 else 180)
                lamps.append([round((cx + k * (ex + 1.3)) * 100), round(cy * 100), 480])
                for x in (-22, -11, -5, 6, 11, 21):
                    n = rng.choice(["TreeGreen", "Bench", "Bin", "Hydrant", "Mailbox", "Planter", None, None, "TreeGreen", "Vase", None])
                    if j == NY - 1 and k > 0:
                        n = "Palm" if x in (-22, -5, 11) else n
                    if (i, j) == (3, 1) and k > 0 and n == "TreeGreen":  # The bank's front stays in view
                        x = {-11: -19.5, -5: 13.5, 6: 13.5, 11: 19.5}.get(x, x)
                    if n:
                        yaw = -90 * k if n == "Bench" else 90 if n == "Planter" else rng.uniform(0, 360) if "Tree" in n or n == "Palm" else 90 * k
                        put(n, cx + x + rng.uniform(-.8, .8), cy + k * ey, yaw, s=rng.uniform(.9, 1.1) if "Tree" in n or n == "Palm" else 1.0)
                for y in (-10, 10):
                    if rng.random() < .6:
                        put(rng.choice(["TreeGreen", "Bin", "Vending", "Planter"]), cx + k * ex, cy + y, 0 if k > 0 else 180)
    # Seafront
    sea = Y1 + ROAD / 2 + 4
    for k in range(20):
        x = X0 + 8 + k * 16
        put("Palm", x, sea - 1.2, rng.uniform(0, 360), s=rng.uniform(.95, 1.2))
        if k % 2:
            put("Bench", x + 5, sea - 1.4, -90 + 180)
        else:
            put("Lamp", x + 6, sea - 3.4, -90)
            lamps.append([round((x + 6) * 100), round((sea - 4.7) * 100), 480])
        put("Parasol", x + rng.uniform(-4, 4), sea + 8 + rng.uniform(-2, 7), rng.uniform(0, 90), -.45)
    places["Pier"] = dict(x=0, y=(sea + 50) * 100, z=35, yaw=90)
    places["Beach"] = dict(x=-5736, y=(sea + 11.5) * 100, z=-40, yaw=90)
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
                if 1500 < gap - (ROAD - 10) * 100 < 1720 and abs(p[o] - q[o]) < 350:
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
    """Roads, pavements, markings, beach and pier. Model Y is minus layout Y.

    Most of what shows is paved with stones by make_scatter.py. This lies just under them, and carries the collision.
    """
    m = Model("Ground")
    H, R, LOW = .15, ROAD / 2, .04
    ox0, ox1, oy0, oy1 = X0 - R, X1 + R, Y0 - R, Y1 + R
    rng = random.Random(2)

    def slab(x0, y0, x1, y1, z, t, colour, slot, solid=True, ch=.0):
        m.box(((x0 + x1) / 2, -(y0 + y1) / 2, z - t / 2), (x1 - x0, y1 - y0, t), colour, slot, ch or .002, solid=solid)

    def cloud(x, y, scale, seed=0):
        return noise.noise(Vector((x * scale, y * scale, seed * 7.7)))

    def field(x0, y0, x1, y1, step, height, colour, slot):
        """A surface with its own rise and fall, and colours that blend from point to point."""
        nx, ny = max(1, round((x1 - x0) / step)), max(1, round((y1 - y0) / step))
        pts = [(x0 + (x1 - x0) * i / nx, y0 + (y1 - y0) * j / ny) for i in range(nx + 1) for j in range(ny + 1)]
        v = [(x, -y, height(x, y)) for x, y in pts]
        q = [(i * (ny + 1) + j, i * (ny + 1) + j + 1, (i + 1) * (ny + 1) + j + 1, (i + 1) * (ny + 1) + j) for i in range(nx) for j in range(ny)]
        m.add(v, q, lambda p: colour(p[0], -p[1]), slot, smooth=True)

    # Everything rests on this. The old town is cobbled, so the asphalt only shows in the east and along the seafront
    m.hull(((ox0 + ox1) / 2, -(oy0 + oy1) / 2, -.3), (ox1 - ox0, oy1 - oy0, .6))
    slab(ox0, oy0, ox1, oy1, -LOW, .5, (.27, .25, .22), "Roof", solid=False)
    east = X0 + 2 * PX + R

    def tar(along, across):
        """Asphalt, darker where tyres run and oil drips, paler with dust at the edges."""
        def colour(x, y):
            c = across(x, y)
            k = .98 + .13 * cloud(x, y, .45) + .08 * cloud(x, y, 1.9, 1)
            k *= 1 - .13 * math.exp(-((abs(abs(c) - DRIVE / 2) - .75) / .4) ** 2) - .10 * math.exp(-(c / .35) ** 2) * (cloud(x, y, .8, 3) > 0)
            d = max(0, min(1, (abs(c) - DRIVE + .6) / 2.4))
            return ((.36 + .10 * d) * k, (.355 + .085 * d) * k, (.36 + .05 * d) * k)
        return colour
    flat = lambda x, y: 0
    for j in range(NY + 1):
        y = Y0 + j * PY
        for i in range(NX):
            x0, x1 = X0 + i * PX + R, X0 + (i + 1) * PX - R
            if x0 < east - 1 and j < NY:
                continue
            field(x0, y - DRIVE, x1, y + DRIVE, .5, flat, tar(0, lambda px, py, y=y: py - y), "Asphalt")
            for a, b in ((x0, x0 + 3.4), (x1 - 3.4, x1)):  # Full width by the crossings, where the parking strips stop
                field(a, y - R, b, y - DRIVE, .5, flat, tar(0, lambda px, py, y=y: py - y), "Asphalt")
                field(a, y + DRIVE, b, y + R, .5, flat, tar(0, lambda px, py, y=y: py - y), "Asphalt")
    for i in range(NX + 1):
        x = X0 + i * PX
        for j in range(NY + 1):
            y = Y0 + j * PY
            if x > east or j == NY:
                field(x - R, y - R, x + R, y + R, .5, flat, tar(0, lambda px, py: 9), "Asphalt")
            if j == NY or x < east:
                continue
            y0, y1 = y + R, y + PY - R
            field(x - DRIVE, y0, x + DRIVE, y1, .5, flat, tar(0, lambda px, py, x=x: px - x), "Asphalt")
            for a, b in ((y0, y0 + 3.4), (y1 - 3.4, y1)):
                field(x - R, a, x - DRIVE, b, .5, flat, tar(0, lambda px, py, x=x: px - x), "Asphalt")
                field(x + DRIVE, a, x + R, b, .5, flat, tar(0, lambda px, py, x=x: px - x), "Asphalt")

    for i in range(NX):
        for j in range(NY):
            cx, cy = centre(i, j)
            hx, hy = BX / 2 + WALK, BY / 2 + WALK
            m.hull((cx, -cy, H - .15), (2 * hx, 2 * hy, .30))
            slab(cx - hx + .1, cy - hy + .1, cx + hx - .1, cy + hy - .1, H - LOW, .30, (.30, .27, .22), "Roof", solid=False)
            if (i, j) in ((1, 1), (3, 1)):
                continue
            if (i, j) == (2, 2):
                field(cx - BX / 2, cy - BY / 2, cx + BX / 2, cy + BY / 2, .5, lambda x, y: H + .012, lambda x, y: tuple(c * (1 + .22 * cloud(x, y, .30) + .12 * cloud(x, y, 1.3, 2)) for c in (.33, .46, .19)), "Grass")
                continue
            yard = (.55, .50, .43) if i < 2 else (.40, .39, .38)
            field(cx - BX / 2, cy - BY / 2, cx + BX / 2, cy + BY / 2, 1.0, lambda x, y: H + .010, lambda x, y: tuple(c * (1 + .20 * cloud(x, y, .35) + .12 * cloud(x, y, 1.1, 4)) for c in yard), "Cobble" if i < 2 else "Asphalt")
    # Park paths: a cross, a ring round the lawn, and stones laid in circles round the fountain
    cx, cy = centre(2, 2)
    earth = lambda x, y: tuple(c * (1 + .12 * cloud(x, y, .5) + .07 * cloud(x, y, 2.2, 5)) for c in (.80, .70, .54))

    def path(f, wide, n):
        """A strip along the curve f(t), with ragged edges and a slight dip where feet go."""
        v, q, c = [], [], []
        for k in range(n + 1):
            p, p2 = Vector(f(k / n)), Vector(f(min(1, k / n + .002))) - Vector(f(max(0, k / n - .002)))
            side = Vector((-p2.y, p2.x)).normalized()
            for e in range(7):
                w = (e / 3 - 1) * wide / 2 * (1 + (.10 * cloud(p.x * 2, p.y * 2, 1, e) if e in (0, 6) else 0))
                a = p + side * w
                v.append((cx + a.x, -(cy + a.y), H + (.030 if 0 < e < 6 else .008)))
        q = [(k * 7 + e, k * 7 + e + 1, (k + 1) * 7 + e + 1, (k + 1) * 7 + e) for k in range(n) for e in range(6)]
        q = [f2 if (Vector(v[f2[1]]) - Vector(v[f2[0]])).cross(Vector(v[f2[3]]) - Vector(v[f2[0]])).z > 0 else f2[::-1] for f2 in q]
        m.add(v, q, lambda p: earth(p[0], -p[1]), "Sand", smooth=True)
    path(lambda t: ((t - .5) * BX, 0), 2.5, 60)
    path(lambda t: (0, (t - .5) * BY), 2.5, 50)
    path(lambda t: (14.6 * math.cos(t * math.tau), 11.4 * math.sin(t * math.tau)), 1.9, 120)
    m.cyl((cx, -cy, H - .05), (cx, -cy, H + .014), 6.5, colour=(.26, .23, .18), slot="Roof", seg=64)
    for k in range(15):
        q = 3.42 + k * .205
        n = round(q * math.tau / .27)
        for e in range(n):
            a, b = (e + .5 * (k % 2)) * math.tau / n, (e + 1 + .5 * (k % 2)) * math.tau / n - .010 / q
            base = [(.60, .42, .33), (.66, .48, .37), (.55, .38, .31)] if k in (4, 5, 13, 14) else [(.74, .66, .54), (.70, .63, .52), (.78, .70, .57), (.66, .60, .51)]
            street.block(m, [(cx + math.cos(t) * s, -cy + math.sin(t) * s) for t, s in ((a, q), (a, q + .195), (b, q + .195), (b, q))], H, H + .040 + rng.uniform(-.005, .003), street.tone(rng.choice(base), rng, .08), "Roof", .012, rng, tilt=.002)

    # Paint that years of tyres have worn away
    def worn(x0, y0, x1, y1, colour, keep=.86):
        nx, ny = max(1, round((x1 - x0) / .14)), max(1, round((y1 - y0) / .14))
        for a in range(nx):
            for b in range(ny):
                x, y = x0 + (a + .5) * (x1 - x0) / nx, y0 + (b + .5) * (y1 - y0) / ny
                k = .55 + .9 * cloud(x, y, 2.6, 6) + .5 * cloud(x, y, .5, 7)
                if k + rng.uniform(-.25, .25) < 1 - keep:
                    continue
                w, d = (x1 - x0) / nx / 2, (y1 - y0) / ny / 2
                t = max(.35, min(1, .62 + k * .5))
                m.quad([(x - w, -(y + d), .009), (x + w, -(y + d), .009), (x + w, -(y - d), .009), (x - w, -(y - d), .009)], tuple(colour[i] * t + .36 * (1 - t) for i in range(3)), "Asphalt")
    paint, yellow = (.90, .88, .82), (.88, .68, .30)
    for i in range(NX + 1):
        x = X0 + i * PX
        for j in range(NY + 1):
            y = Y0 + j * PY
            if x < east and j < NY:
                continue
            for sy in (-1, 1):  # Crossings
                if (j == 0 and sy < 0) or (j == NY and (sy > 0 or x < east)):
                    continue
                for k in range(round((ROAD - 1.5) / 1.15)):
                    worn(x - R + .75 + k * 1.15, y + sy * (R + 1.5) - 1.1, x - R + 1.30 + k * 1.15, y + sy * (R + 1.5) + 1.1, paint, .80)
            for sx in (-1, 1):
                if (i == 0 and sx < 0) or (i == NX and sx > 0) or (j < NY and x + sx * (R + 4) < east):
                    continue
                for k in range(round((ROAD - 1.5) / 1.15)):
                    worn(x + sx * (R + 1.5) - 1.1, y - R + .75 + k * 1.15, x + sx * (R + 1.5) + 1.1, y - R + 1.30 + k * 1.15, paint, .80)
            if j < NY and x > east:
                q = y + R + 4.4
                while q < y + PY - R - 5:
                    worn(x - .06, q, x + .06, q + 1.8, yellow)
                    q += 3.6
            if i < NX and (x > east - 1 or j == NY):
                q = x + R + 4.4
                while q < x + PX - R - 5:
                    worn(q, y - .06, q + 1.8, y + .06, yellow)
                    q += 3.6

    # Outer pavement, promenade, sand and pier
    E = 34
    slab(ox0 - E, oy0 - E, ox1 + E, oy0 - .1, H - LOW, .6, (.34, .31, .26), "Roof", ch=.02)
    m.hull(((ox0 + ox1) / 2, -(oy0 - E / 2), H - .15), (ox1 - ox0 + 2 * E, E, .3))
    for s in (-1, 1):
        a, b = (ox1, ox1 + E) if s > 0 else (ox0 - E, ox0)
        slab(a + (.1 if s > 0 else 0), oy0, b - (.1 if s < 0 else 0), oy1, H - LOW, .6, (.34, .31, .26), "Roof", ch=.02)
        m.hull(((a + b) / 2, -(oy0 + oy1) / 2, H - .15), (E, oy1 - oy0, .3))
    sea = Y1 + R + 4
    slab(ox0 - E, oy1 + .1, ox1 + E, sea, H - LOW, 1.6, (.34, .31, .26), "Roof", ch=.02)
    m.hull(((ox0 + ox1) / 2, -(oy1 + sea) / 2, H - .8), (ox1 - ox0 + 2 * E, sea - oy1, 1.6))
    x = ox0 - E
    for a, b in ((ox0 - E, -4), (4, ox1 + E)):  # Open where the pier begins
        m.hull(((a + b) / 2, -(sea - .175), H + .17), (b - a, .35, .5))
        slab(a, sea - .33, b, sea - .01, H + .30, 1.9, (.70, .63, .54), "Stone", solid=False, ch=.02)
    while x < ox1 + E:  # The sea wall, in blocks
        L = rng.uniform(1.5, 2.3)
        c = street.tone((.80, .75, .66), rng, .07)
        for a, b in ((x, min(x + L, -4)), (max(x, 4), x + L)):
            if b - a > .1:
                slab(a + .008, sea - .40, b - .008, sea + .06, H + .42, .16, c, "Stone", solid=False, ch=.035)
        x += L
    slab(-4, sea - .33, 4, sea - .01, H - LOW, 1.6, (.70, .63, .54), "Stone", solid=False, ch=.02)
    x0, x1, wide = ox0 - E, ox1 + E, 46

    def dune(x, y):
        t = (y - sea) / wide
        d = min(1, (y - sea) / 3) * max(0, 1 - max(0, t - .32) * 4)
        return -.42 - 2.18 * t + d * (.075 * cloud(x, y, .16) + .040 * cloud(x, y, .55, 8) + .012 * cloud(x * .4, y * 2.2, 1.0, 9))

    def sand(x, y):
        z = -.42 - 2.18 * (y - sea) / wide + .10 * cloud(x, y, .10, 10)
        wet = max(0, min(1, (-1.02 - z) / .16))
        k = 1 + .10 * cloud(x, y, .22, 11) + .06 * cloud(x, y, 1.1, 12)
        return tuple((a * (1 - wet) + b * wet) * k for a, b in zip((.90, .79, .60), (.60, .49, .36)))
    field(x0, sea, x1, sea + 24, .8, dune, sand, "Sand")
    field(x0, sea + 24, x1, sea + wide, 3.0, dune, sand, "Sand")
    for k in range(23):  # collision steps under the sloping sand
        m.hull((0, -(sea + 1 + k * 2), -.42 - (k + .5) * 2.18 / 23 - .5), (ox1 - ox0 + 2 * E, 2.0, 1.0))
    slab(-4, sea - .2, 4, sea + 56, H + .11, .18, (.30, .22, .15), "Wood", ch=.02)
    m.hull((0, -(sea + 27.9), H + .04), (8, 56.2, .22))
    y = sea
    while y < sea + 56:  # Boards of different widths and greys, no two quite level
        w = rng.uniform(.19, .27)
        c = street.tone(rng.choice([(.62, .51, .39), (.56, .47, .37), (.66, .56, .43), (.52, .45, .38)]), rng, .09)
        m.box((rng.uniform(-.03, .03), -(y + w / 2), H + .155 + rng.uniform(-.006, .004)), (8.14 + rng.uniform(-.10, .06), w - .014, .045), c, "Wood", .008, yaw=rng.uniform(-.10, .10))
        y += w
    for k in range(9):
        for s in (-1, 1):
            y = sea + 2 + k * 6.5
            m.cyl((s * 3.6, -y, -5), (s * 3.6, -y, H + .1), .20, colour=(.36, .28, .21), slot="Bark")
            m.cyl((s * 3.6, -y, -1.55), (s * 3.6, -y, -.92), .212, colour=(.20, .27, .17), slot="Soil")
        m.cyl((-3.7, -y, -.35), (3.7, -y, -.35), .12, colour=(.36, .28, .21), slot="Bark", seg=10)
    rope = (.74, .62, .44)
    for s in (-1, 1):  # Posts with two ropes between them
        m.hull((s * 3.95, -(sea + 28.5), H + .6), (.12, 55, .9))
        for k in range(24):
            y = sea + 1 + k * 2.39
            m.cyl((s * 3.95, -y, H), (s * 3.95 + rng.uniform(-.02, .02), -y, H + 1.06), .065, .058, (.50, .40, .30), "Bark", 10)
            m.cyl((s * 3.95, -y, H + 1.05), (s * 3.95, -y, H + 1.10), .068, .040, street.SAIL, "Plaster", 10)
            if k < 23:
                for z, d in ((.96, .13), (.56, .10)):
                    street.tube(m, [(s * 3.95, -(y + 2.39 * t / 8), H + z - d * 4 * t / 8 * (1 - t / 8)) for t in range(9)], .020, rope, "Cloth", 6)
    m.hull((0, -(sea + 56), H + .6), (8, .12, .9))
    for k in range(5):
        x = -3.95 + k * 1.975
        m.cyl((x, -(sea + 56), H), (x, -(sea + 56), H + 1.06), .065, .058, (.50, .40, .30), "Bark", 10)
        if k < 4:
            for z, d in ((.96, .12), (.56, .10)):
                street.tube(m, [(x + 1.975 * t / 8, -(sea + 56), H + z - d * 4 * t / 8 * (1 - t / 8)) for t in range(9)], .020, rope, "Cloth", 6)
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
    kit = {"B": {}, "P": {}, "V": {}, "G": {}, "S": {}, "H": {}}
    want = lambda n: not ONLY or n in ONLY
    for n, f in BUILDINGS.items():
        if want(n):
            kit["B"][n] = f().build()
    for n, m in props().items():
        if want(n):
            kit["P"][n] = m.build()
    for n, f in life_kit.KIT.items():
        if want(n):
            m = Model(n)
            f(m)
            kit["P"][n] = m.build()
    for n, f in town_kit.KIT.items():
        if want(n):
            m = Model(n)
            f(m, random.Random(n))
            kit["P"][n] = m.build()
    for n, f in VEHICLES.items():
        if want(n) or not ONLY:
            kit["V"][n] = f().build()
    if want("Wheel"):
        kit["V"]["Wheel"] = wheel().build()
    if want("SteerWheel"):
        kit["V"]["SteerWheel"] = car_body.steering(Model).build()
    if want("Ground"):
        kit["G"]["Ground"] = ground().build()
    if not ONLY or any(o.startswith("H_") for o in ONLY):  # H_ alone stands for all pieces of houses
        pieces = {}
        house_kit.kit(lambda n: pieces.setdefault("H_" + n, Model("H_" + n)), foliage, bouquet)
        for n, m in pieces.items():
            if not ONLY or any(o.startswith("H_") and n.startswith(o) for o in ONLY):
                kit["H"][n] = m.build()
    street.setup(globals())
    for n, f in street.KIT.items():
        if want(n):
            kit["S"][n] = f().build()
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
        for k, cols, cell, elev in (("B", 6, 19, 66), ("P", 8, 4.6, 66), ("V", 3, 5.6, 64), ("S", int(os.environ.get("NL3_COLS", 5)), float(os.environ.get("NL3_CELL", 4)), 66), ("H", int(os.environ.get("NL3_COLS", 8)), float(os.environ.get("NL3_CELL", 4)), 66)):
            if kit[k]:
                shoot(list(kit[k].values()), os.path.join(OUT, f"kit_{k}.png"), cols, cell, elev)


if __name__ == "__main__":
    main()
