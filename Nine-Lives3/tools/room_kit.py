"""The modeller behind the furniture in room_*.py. make_room_models.py runs them all.

Metres, in Unreal's axes: X points out of the front, Y to the right, Z up. Rooms start at the middle of the front door.
"""
import math
import os
import random
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_city as city
from make_city import CORAL, CREAM, DARK, GOLD, MINT, NAVY, PINK, PLUM, SKY, TEAL, WHITE, WOOD, Model, smax

TAU = math.tau
# How many metres one picture covers, for every surface
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT = bpy.data.fonts.load(os.path.join(ROOT, "Content", "Data", "Fonts", "LilitaOne-Regular.ttf"))
SIZE = dict(Marble=2.4, MarbleDark=2.4, Brass=1.0, Chrome=1.0, Steel=1.6, Enamel=1.0, Satin=1.5, Walnut=1.5, Boards=2.2, Leather=.5, Weave=.45, Velvet=.45, Knit=.35, Tile=.9, Plaster=2.5, Brick=2.0,
            Rubber=1.0, Glow=1.0, Glass=1.0, Screen=1.0, Art=1.0, ArtGlow=1.0, Wallpaper=1.7, Carpet=3.2, Crochet=.9, Rug=1.0, Floor=1.0, Concrete=2.6, Outside=1.0, Leaf=1.0, Shaft=1.0, Fire=1.0)
GRAINED = ("Walnut", "Boards")
CLEAR = ("Glass", "Shaft", "Fire")
city.SLOTS += [s for s in SIZE if s not in city.SLOTS]
BRASS, IVORY, SAGE = (.93, .68, .32), (.93, .89, .80), (.55, .62, .50)
RED, OX = (.70, .10, .09), (.36, .09, .08)

# Boxes in the 4096 pixel picture that room_art.html paints: x, y, width, height from the top left
ART = {**{f"photo{i}": (i * 512, 0, 512, 512) for i in range(6)}, "clock": (3072, 0, 512, 512), "calendar": (3584, 0, 512, 512), **{f"chair{i}": (i * 512, 512, 512, 512) for i in range(4)},
       "notice": (2048, 512, 512, 512), "directory": (2560, 512, 512, 512), "money": (3072, 520, 512, 240), "books": (3584, 512, 512, 256), "books2": (3584, 768, 512, 256),
       **{f"poster{i}": ((i % 8) * 512, 1024 + i // 8 * 768, 512, 768) for i in range(16)}, **{f"side{i}": (i * 512, 2560, 512, 1024) for i in range(6)},
       **{f"sign{i}": (3072 + (i % 2) * 512, 2560 + i // 2 * 170, 512, 170) for i in range(6)}, "shakes": (3072, 3072, 1024, 512), "plates": (3072, 3584, 1024, 512), "pegs": (0, 3584, 1024, 512),
       **{f"mag{i}": (1024 + i * 256, 3584, 256, 340) for i in range(4)}, "lease": (2048, 3584, 512, 256), "plate": (2560, 3584, 512, 256), "cloth": (2048, 3840, 512, 256), "tins": (2560, 3840, 512, 256),
       **{f"tin{i}": (1024 + i * 128, 3924, 128, 172) for i in range(8)}}


def shade(c, k):
    return tuple(min(1, q * k) for q in c)


class Kit(Model):
    """Adds to the city's modeller: a stack of positions, pictures, soft bevels and grain that runs along the wood."""

    def __init__(self, name):
        super().__init__(name)
        self.at, self.uvs, self.rng = [Matrix()], {}, random.Random(name)

    def move(self, x=0, y=0, z=0, yaw=0, pitch=0, roll=0, s=1):
        """Use as: with m.move(...): everything inside is placed from there."""
        self.at.append(self.at[-1] @ Matrix.Translation((x, y, z)) @ Euler([math.radians(a) for a in (roll, pitch, yaw)]).to_matrix().to_4x4() @ Matrix.Scale(s, 4))
        return self

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.at.pop()

    def add(self, verts, faces, colour, slot, smooth=False, glow=1.0, normal=None, uv=None, normals=None):
        M, o, n = self.at[-1], len(self.v), len(self.f)
        R = M.to_3x3().normalized()
        super().add([M @ Vector(p) for p in verts], faces, colour, slot, smooth, glow, R @ Vector(normal) if normal is not None else None)
        if normals:
            for i, q in enumerate(normals):
                self.normals[o + i] = tuple(R @ Vector(q))
        if uv:
            for i, q in enumerate(uv):
                self.uvs[n + i] = q

    def box(self, c, size, colour, slot="Satin", ch=.01, yaw=0, glow=1.0, rot=None, **_):
        """Chamfered, and shaded as if the edges were round."""
        k = len(self.f)
        o = len(self.v)
        super().box(c, size, colour, slot, ch, yaw, False, glow, rot)
        m = self.at[-1].to_3x3() @ (Euler([math.radians(r) for r in rot]).to_matrix() if rot else Matrix.Rotation(math.radians(yaw), 3, "Z"))
        for i in range(24):
            s = [(-1, 1)[(i // 12) % 2], (-1, 1)[(i // 6) % 2], (-1, 1)[(i // 3) % 2]]
            q = Vector((0, 0, 0))
            q[i % 3] = s[i % 3]
            self.normals[o + i] = tuple((m @ q).normalized())
        for i in range(k, len(self.f)):
            self.smooth[i] = True
        if slot in GRAINED:
            axes = sorted(range(3), key=lambda a: -size[a])
            inv, a, b = m.normalized().inverted(), self.rng.random() * 3, self.rng.random() * 3
            for i in range(k, len(self.f)):
                P = [inv @ self.v[j] if isinstance(self.v[j], Vector) else inv @ Vector(self.v[j]) for j in self.f[i]]
                n = (P[1] - P[0]).cross(P[2] - P[1])
                flat = max(range(3), key=lambda q: abs(n[q]))
                u = next(q for q in axes if q != flat)
                w = next(q for q in axes[::-1] if q != flat)
                self.uvs[i] = [(p[w] / SIZE[slot] + b, p[u] / SIZE[slot] + a) for p in P]

    def pic(self, name, c, w, h, yaw=0, slot="Art", colour=(1, 1, 1), glow=1.0, pitch=0, part=None):
        """A picture facing +X. name is a box in ART, or None for the whole picture."""
        x, y, a, b = ART[name] if name else (0, 0, 4096, 4096)
        if part:
            x, y, a, b = part
        e = 2 if name else 0
        u0, u1, v0, v1 = (x + e) / 4096, (x + a - e) / 4096, 1 - (y + b - e) / 4096, 1 - (y + e) / 4096
        with self.move(*c, yaw=yaw, pitch=pitch):
            self.add([(0, w / 2, -h / 2), (0, -w / 2, -h / 2), (0, -w / 2, h / 2), (0, w / 2, h / 2)], [(0, 3, 2, 1)], colour, slot, glow=glow, uv=[[(u0, v0), (u0, v1), (u1, v1), (u1, v0)]])

    def framed(self, name, c, w, h, yaw=0, wood=(.30, .17, .09), t=.05, slot="Walnut", mat=0):
        with self.move(*c, yaw=yaw):
            if mat:
                self.box((.008, 0, 0), (.012, w + 2 * mat, h + 2 * mat), IVORY, "Satin", .002)
            self.pic(name, (.016, 0, 0), w, h)
            W, H = w + 2 * mat + t, h + 2 * mat + t
            for k in (-1, 1):
                self.box((.018, k * W / 2, 0), (.036, t, H + t), wood, slot, .010)
                self.box((.018, 0, k * H / 2), (.036, W + t, t), wood, slot, .010)

    def text(self, s, c, size, colour, slot="Glow", depth=.02, yaw=0, glow=1.0, font=None):
        cu = bpy.data.curves.new("t", "FONT")
        cu.font = FONT
        cu.body, cu.size, cu.extrude, cu.align_x, cu.align_y, cu.resolution_u = s, size, depth, "CENTER", "CENTER", 4
        ob = bpy.data.objects.new("t", cu)
        bpy.context.collection.objects.link(ob)
        me = bpy.data.meshes.new_from_object(ob)
        with self.move(*c, yaw=yaw):
            self.add([(v.co.z, -v.co.x, v.co.y) for v in me.vertices], [tuple(p.vertices)[::-1] for p in me.polygons], colour, slot, glow=glow)
        bpy.data.objects.remove(ob)

    def neon(self, s, c, size, colour, r=.018, yaw=0, glow=1.0, back=None):
        """Lettering bent out of glass tube, on small metal feet."""
        cu = bpy.data.curves.new("t", "FONT")
        cu.font, cu.body, cu.size, cu.align_x, cu.align_y, cu.fill_mode, cu.bevel_depth, cu.bevel_resolution, cu.resolution_u = FONT, s, size, "CENTER", "CENTER", "NONE", r, 2, 6
        ob = bpy.data.objects.new("t", cu)
        bpy.context.collection.objects.link(ob)
        me = bpy.data.meshes.new_from_object(ob)
        with self.move(*c, yaw=yaw):
            self.add([(v.co.z, -v.co.x, v.co.y) for v in me.vertices], [tuple(p.vertices)[::-1] for p in me.polygons], colour, "Glow", smooth=True, glow=glow)
            if back:
                cu.fill_mode, cu.bevel_depth, cu.extrude, cu.offset = "FRONT", 0, .012, size * .05
                me = bpy.data.meshes.new_from_object(ob)
                self.add([(v.co.z - r * 2.4, -v.co.x, v.co.y) for v in me.vertices], [tuple(p.vertices)[::-1] for p in me.polygons], back, "Enamel")
        bpy.data.objects.remove(ob)

    def tube(self, pts, r, colour, slot="Brass", seg=10, closed=False, glow=1.0, steps=0):
        """A round bar along a curve through the points."""
        P = [Vector(p) for p in pts]
        if steps:
            Q, n = [], len(P)
            for i in range(n if closed else n - 1):
                a, b, c, d = (P[(i + k) % n] if closed else P[min(max(i + k, 0), n - 1)] for k in (-1, 0, 1, 2))
                Q += [.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) for t in (q / steps for q in range(steps))]
            P = Q if closed else Q + [P[-1]]
        n, u, v = len(P), None, []
        for i in range(n):
            d = (P[(i + 1) % n] - P[i - 1] if closed or 0 < i < n - 1 else P[1] - P[0] if i == 0 else P[-1] - P[-2]).normalized()
            u = d.cross(Vector((0, 0, 1)) if abs(d.z) < .9 else Vector((1, 0, 0))) if u is None else u - d * u.dot(d)
            u.normalize()
            w = d.cross(u)
            q = r[i * len(r) // n] if hasattr(r, "__len__") else r
            v += [P[i] + (u * math.cos(k * TAU / seg) + w * math.sin(k * TAU / seg)) * q for k in range(seg)]
        f = [(i * seg + k, i * seg + (k + 1) % seg, (i + 1) % n * seg + (k + 1) % seg, (i + 1) % n * seg + k) for i in range(n if closed else n - 1) for k in range(seg)]
        self.add(v, f, colour, slot, smooth=True, glow=glow)
        if not closed:
            self.add(v[:seg], [tuple(range(seg))[::-1]], colour, slot, glow=glow)
            self.add(v[-seg:], [tuple(range(seg))], colour, slot, glow=glow)

    def pillow(self, c, size, colour, slot="Weave", e=.32, yaw=0, pitch=0, roll=0, seg=36):
        """A stuffed block: e is how round it is, from .1 (a box) to 1 (a ball)."""
        def p(t, k):
            return math.copysign(abs(t) ** k, t)
        v = []
        n = seg // 2
        for i in range(n + 1):
            a = -math.pi / 2 + math.pi * i / n
            for j in range(seg):
                b = j * TAU / seg
                v.append((size[0] / 2 * p(math.cos(a), e) * p(math.cos(b), e), size[1] / 2 * p(math.cos(a), e) * p(math.sin(b), e), size[2] / 2 * p(math.sin(a), max(e, .55))))
        with self.move(*c, yaw=yaw, pitch=pitch, roll=roll):
            self.add(v, [(i * seg + j, i * seg + (j + 1) % seg, (i + 1) * seg + (j + 1) % seg, (i + 1) * seg + j) for i in range(n) for j in range(seg)], colour, slot, smooth=True)

    def run(self, prof, path, colour, slot="Satin", closed=False):
        """A moulding: prof is (out, up) and path is (x, y) points. Out is to the left of the way it runs."""
        P = [Vector((*p, 0)) for p in path]
        n, rings = len(P), []
        for i in range(n):
            a = (P[i] - P[i - 1]).normalized() if closed or i else None
            b = (P[(i + 1) % n] - P[i]).normalized() if closed or i < n - 1 else None
            a, b = a or b, b or a
            na, nb = Vector((-a.y, a.x, 0)), Vector((-b.y, b.x, 0))
            q = (na + nb) / max(.2, 1 + na.dot(nb))
            rings.append([P[i] + q * o + Vector((0, 0, h)) for o, h in prof])
        k = len(prof)
        for i in range(n if closed else n - 1):
            for j in range(k - 1):
                self.add([rings[i][j], rings[(i + 1) % n][j], rings[(i + 1) % n][j + 1], rings[i][j + 1]], [(0, 3, 2, 1)], colour, slot)

    def surface(self, fn, nu, nv, colour, slot, uv=None, close=False, double=False):
        """A grid bent by fn(u, v), both from 0 to 1."""
        v = [fn(i / nu, j / nv) for i in range(nu + 1) for j in range(nv + 1)]
        f = [(i * (nv + 1) + j, (i + 1) * (nv + 1) + j, (i + 1) * (nv + 1) + j + 1, i * (nv + 1) + j + 1) for i in range(nu) for j in range(nv)]
        t = [[uv(i / nu, j / nv), uv((i + 1) / nu, j / nv), uv((i + 1) / nu, (j + 1) / nv), uv(i / nu, (j + 1) / nv)] for i in range(nu) for j in range(nv)] if uv else None
        self.add(v, f, colour, slot, smooth=True, uv=t)
        if double:
            self.add(v, [q[::-1] for q in f], colour, slot, smooth=True, uv=[q[::-1] for q in t] if t else None)

    def parts(self):
        """The solid part, and what one can see through, which Unreal has to draw in another way."""
        clear = [city.SLOTS[s] in CLEAR for s in self.s]
        if all(clear) or not any(clear):
            return [self.build()]
        return [self.build(""), self.build("_Clear")]

    def build(self, part=None):
        keep = [i for i, s in enumerate(self.s) if part is None or (city.SLOTS[s] in CLEAR) == (part == "_Clear")]
        faces = [self.f[i] for i in keep]
        if part is not None:  # Only the corners that are left
            old = sorted({v for f in faces for v in f})
            at = {v: i for i, v in enumerate(old)}
            v, faces, normals = [self.v[i] for i in old], [tuple(at[q] for q in f) for f in faces], {at[i]: n for i, n in self.normals.items() if i in at}
        else:
            v, normals = self.v, self.normals
        slots, c, smooth, uvs_own = [self.s[i] for i in keep], [self.c[i] for i in keep], [self.smooth[i] for i in keep], {k: self.uvs[i] for k, i in enumerate(keep) if i in self.uvs}
        me = bpy.data.meshes.new(self.name + (part or ""))
        me.from_pydata([(x * 100, -y * 100, z * 100) for x, y, z in v], [], [f[::-1] for f in faces])
        used = sorted(set(slots))
        for s in used:
            me.materials.append(bpy.data.materials.get(city.SLOTS[s]) or preview_material(city.SLOTS[s]))
        me.polygons.foreach_set("material_index", [used.index(q) for q in slots])
        me.polygons.foreach_set("use_smooth", smooth)
        me.update()
        col, uv, cs, uvs = me.color_attributes.new("Col", "FLOAT_COLOR", "CORNER"), me.uv_layers.new(name="UVMap"), [], []
        for p in me.polygons:
            r, g, b, a = c[p.index]
            own, n = uvs_own.get(p.index), p.normal
            ax, size = max(range(3), key=lambda k: abs(n[k])), SIZE.get(city.SLOTS[slots[p.index]], 2.5) * 100
            for q, li in enumerate(p.loop_indices):
                cs += [r ** 2.2, g ** 2.2, b ** 2.2, a]
                if own:
                    uvs += own[len(own) - 1 - q]
                else:
                    co = me.vertices[me.loops[li].vertex_index].co
                    u = (co.y, co.z) if ax == 0 else (co.x, co.z) if ax == 1 else (co.x, co.y)
                    uvs += [u[0] / size, u[1] / size]
        col.data.foreach_set("color", cs)
        uv.data.foreach_set("uv", uvs)
        if normals:
            me.normals_split_custom_set([(lambda q: (q[0], -q[1], q[2]))(normals[l.vertex_index]) if l.vertex_index in normals else tuple(l.normal) for l in me.loops])
        ob = bpy.data.objects.new(self.name + (part or ""), me)
        bpy.context.collection.objects.link(ob)
        return ob


# ---------------------------------------------------------------- shared pieces
def leaves(m, x, y, z, tall, spread, n, colour=(.20, .42, .18), wide=.30, droop=.5, seed=1):
    """Broad arching leaves out of a pot."""
    r = random.Random(seed)
    for i in range(n):
        a, L = i * 2.4 + r.uniform(-.3, .3), r.uniform(.65, 1)
        o, sd = Vector((math.cos(a), math.sin(a), 0)), Vector((-math.sin(a), math.cos(a), 0))
        pts = [Vector((x, y, z)) + o * spread * L * t + Vector((0, 0, tall * L * (math.sin(t * (1.6 + droop))))) for t in (q / 9 for q in range(10))]
        w = [wide * L * v for v in (.05, .10, .30, .62, .90, 1, .92, .70, .38, .02)]
        c = shade(colour, r.uniform(.75, 1.35))
        for s in (-1, 1):
            v = [q for p, k in zip(pts, w) for q in (p, p + sd * s * k / 2 + Vector((0, 0, k * .16)))]
            f = [(2 * q, 2 * q + 1, 2 * q + 3, 2 * q + 2)[::s] for q in range(9)]
            m.add(v, f, c, "Leaf", smooth=True, normal=(o * .5 + Vector((0, 0, 1))).normalized())


def fold(m, x0, x1, y, z0, z1, colour, slot="Weave", waves=7, depth=.05, along="y", gather=1.0):
    """A hanging curtain. It hangs along Y (or X) at x = y."""
    def fn(u, v):
        q = x0 + (x1 - x0) * u
        g = 1 - (1 - gather) * math.sin(math.pi * v) ** 2
        q = x0 + (q - x0) * g
        d = depth * math.sin(u * waves * TAU + .7 * math.sin(v * 3)) * (.55 + .45 * (1 - v))
        return (y + d, q, z0 + (z1 - z0) * v) if along == "y" else (q, y + d, z0 + (z1 - z0) * v)
    m.surface(fn, waves * 10, 14, colour, slot, double=True)


def lamp_shade(m, x, y, z, r0, r1, h, colour=(1, .78, .48), glow=.55):
    m.lathe((x, y, z), [(r0, 0), ((r0 + r1) / 2 * 1.02, h / 2), (r1, h)], colour, "Glow", 40, glow=glow)
    for q, w in ((0, r0), (h, r1)):
        m.tube([(x + w * math.cos(a * TAU / 40), y + w * math.sin(a * TAU / 40), z + q) for a in range(40)], .008, (.62, .36, .20), "Weave", 6, True)


def tap_bolt(m, x, y, z, r=.03, slot="Steel", colour=(.75, .76, .78)):
    m.cyl((x, y, z), (x + r * .6, y, z), r, r * .8, colour, slot, 6)



def preview_material(name):
    """Rough stand-ins, to judge shapes by in Blender."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    N, L = m.node_tree.nodes, m.node_tree.links
    b, c = N["Principled BSDF"], N.new("ShaderNodeVertexColor")
    c.layer_name = "Col"
    out = c.outputs[0]
    pics = dict(Art="Art", ArtGlow="Art", Screen="Screens", Wallpaper="Wallpaper", Carpet="Carpet", Crochet="Crochet", Rug="Rug", Floor="Floor", Outside="Outside")
    file = os.path.join(ROOT, "Intermediate", "Rooms", f"T_R_{pics.get(name)}.png")
    if name in pics and os.path.exists(file):
        t, mix = N.new("ShaderNodeTexImage"), N.new("ShaderNodeMix")
        t.image, mix.data_type, mix.blend_type = bpy.data.images.load(file, check_existing=True), "RGBA", "MULTIPLY"
        mix.inputs[0].default_value = 1
        L.new(out, mix.inputs[6])
        L.new(t.outputs[0], mix.inputs[7])
        out = mix.outputs[2]
    L.new(out, b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = dict(Marble=.12, MarbleDark=.1, Brass=.25, Chrome=.05, Steel=.3, Enamel=.15, Leather=.35, Glass=.05, Walnut=.3).get(name, .7)
    b.inputs["Metallic"].default_value = 1 if name in ("Brass", "Chrome", "Steel") else 0
    if name in ("Glow", "ArtGlow", "Screen", "Outside", "Fire", "Shaft"):
        L.new(out, b.inputs["Emission Color"])
        b.inputs["Emission Strength"].default_value = 1.4
    if name in ("Glass", "Shaft"):
        b.inputs["Alpha"].default_value = .2
    return m
