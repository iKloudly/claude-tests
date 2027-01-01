"""The outside of First Fidelity Fur: portico, arched windows, clock tower and lantern. make_city.py's bank() calls outside().

The collision is the same plain boxes as ever, because a mission climbs to the top: ornaments stay within a hand's width of them.
In metres, with the street at +X. z = 1.12 is the floor of the hall and 9.52 the first roof.
"""
import math
import random

import numpy as np
from mathutils import Matrix, Vector

from house_kit import COPPER, face, take, tilt

STONE, PALE, DARK, BRONZE, GOLD = (.87, .82, .72), (.95, .91, .82), (.62, .57, .49), (.17, .24, .21), (.95, .72, .28)
WARM = [(1, .78, .45), (1, .70, .36), (1, .86, .62)]


def turned(x, y, yaw=0, z=0.0, s=1.0):
    return Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(yaw), 4, "Z") @ Matrix.Scale(s, 4)


def glazing(m, y, z, w, h, lit, r, x=.02, arch=True, across=3, up=4):
    """Glass behind bronze bars. With an arch its round top is on top of h."""
    c, g = r.choice(WARM) if lit else (.10, .15, .20), r.uniform(.5, .95) if lit else 0
    pts = [(x, y - w / 2, z), (x, y + w / 2, z)]
    pts += [(x, y + w / 2 * math.cos(a), z + h + w / 2 * math.sin(a)) for a in (i * math.pi / 16 for i in range(17))] if arch else [(x, y + w / 2, z + h), (x, y - w / 2, z + h)]
    face(m, pts, c, "Glass", (1, 0, 0), glow=g)
    for i in range(across + 1):
        m.box((x + .03, y - w / 2 + i * w / across, z + h / 2), (.06, .06 if i in (0, across) else .04, h), BRONZE, "Metal", .01)
    for i in range(up + 1):
        m.box((x + .03, y, z + i * h / up), (.06, w, .07 if i in (0, up) else .04), BRONZE, "Metal", .01)
    if arch:
        for i in range(1, 6):
            a = i * math.pi / 6
            m.box((x + .03, y + w * .25 * math.cos(a), z + h + w * .25 * math.sin(a)), (.05, .035, w / 2), BRONZE, "Metal", .008, rot=(math.degrees(a) - 90, 0, 0))
        for i in range(10):
            a = (i + .5) * math.pi / 10
            m.box((x + .03, y + w * .24 * math.cos(a), z + h + w * .24 * math.sin(a)), (.05, .035, w * .08), BRONZE, "Metal", .008, rot=(math.degrees(a), 0, 0))


def grand(m, y, z, w, h, lit, r):
    """A tall arched window in a carved surround."""
    glazing(m, y, z, w, h, lit, r)
    for k in (-1, 1):
        m.box((.07, y + k * (w / 2 + .14), z + h / 2), (.16, .28, h), PALE, "Concrete", .03)
        m.box((.10, y + k * (w / 2 + .15), z + h - .02), (.22, .38, .16), PALE, "Concrete", .03)
        m.box((.10, y + k * (w / 2 + .02), z - .26), (.20, .18, .30), PALE, "Concrete", .05)
    n = 13
    for i in range(n):
        a = (i + .5) * math.pi / n
        size = (.30, .26, .46) if i == n // 2 else (.16 if i % 2 else .12, (w / 2 + .15) * math.pi / n - .012, .30)
        m.box((.06, y + math.cos(a) * (w / 2 + .15), z + h + math.sin(a) * (w / 2 + .15)), size, PALE, "Concrete", .025, rot=(math.degrees(a) - 90, 0, 0))
    m.box((.10, y, z - .06), (.26, w + .66, .13), PALE, "Concrete", .03)
    m.box((.03, y, z - .52), (.08, w + .1, .36), PALE, "Concrete", .02)


def column(m, x, y, z0, z1):
    """Fluted, a little fuller below the middle, with two rows of curling leaves at the top."""
    m.box((x, y, z0 + .16), (1.15, 1.15, .32), PALE, "Concrete", .04)
    m.lathe((x, y, z0 + .32), [(.55, 0), (.58, .06), (.54, .12), (.48, .15), (.47, .19), (.52, .24), (.50, .29), (.45, .31)], PALE, "Concrete", 40)
    n, lo, high = 20, z0 + .62, z1 - z0 - 1.42
    seg, v = n * 6, []
    for i in range(13):
        t = i / 12
        for j in range(seg):
            a = j * math.tau / seg
            q = (.45 - .07 * t ** 1.7) * (1 - .07 * abs(math.sin(a * n / 2)) ** .6 * min(1, 8 * t, 8 * (1 - t)))
            v.append((x + q * math.cos(a), y + q * math.sin(a), lo + high * t))
    m.add(v, [(i * seg + j, i * seg + (j + 1) % seg, (i + 1) * seg + (j + 1) % seg, (i + 1) * seg + j) for i in range(12) for j in range(seg)], PALE, "Concrete", smooth=True)
    z = lo + high
    m.lathe((x, y, z), [(.38, 0), (.43, .03), (.38, .06), (.40, .2), (.46, .42), (.54, .56)], PALE, "Concrete", 32)
    for ring, (h, out) in enumerate(((.28, .12), (.46, .18))):
        for i in range(10):
            a = (i + ring * .5) * math.tau / 10
            p = [(.41 + out * t ** 2.4, h * math.sin(min(1.9, t * 1.9)) / .97, .12 * math.sin(math.pi * min(1, .16 + t * .84)) ** .7) for t in (q / 6 for q in range(7))]
            leaf = [turned(x, y, math.degrees(a), z + .04) @ Vector(c) for u, up, wide in p for c in ((u, -wide, up), (u + .03, 0, up), (u, wide, up))]
            m.add(leaf, [f for q in range(6) for f in ((3 * q, 3 * q + 1, 3 * q + 4, 3 * q + 3), (3 * q + 1, 3 * q + 2, 3 * q + 5, 3 * q + 4))], PALE, "Concrete", smooth=True)
    for i in range(4):  # Scrolls
        a = (i + .5) * math.tau / 4
        for k in range(9):
            q = k * .75
            m.ball((x + math.cos(a) * (.56 + .13 * math.cos(q) * (1 - k / 10)), y + math.sin(a) * (.56 + .13 * math.cos(q) * (1 - k / 10)), z + .50 + .13 * math.sin(q) * (1 - k / 10)), .05, PALE, "Concrete", 10)
    m.box((x, y, z + .69), (1.12, 1.12, .20), PALE, "Concrete", .03)


def statue(new, colour, slot):
    """A seated cat one metre high, looking along +X."""
    def ball(g, c, r):
        return (np.linalg.norm((g - np.array(c)) / np.array(r), axis=-1) - 1) * min(r)

    def limb(g, a, b, ra, rb):
        a, b = np.array(a, float), np.array(b, float)
        t = np.clip(((g - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
        return np.linalg.norm(g - a - t[..., None] * (b - a), axis=-1) - (ra + (rb - ra) * t)

    def join(a, b, k):
        h = np.clip(.5 + .5 * (b - a) / k, 0, 1)
        return b * (1 - h) + a * h - k * h * (1 - h)

    def cat(g):
        s = np.concatenate([g[..., :1], np.abs(g[..., 1:2]), g[..., 2:]], -1)  # Both halves alike
        d = join(ball(g, (-.10, 0, .20), (.22, .19, .20)), ball(g, (.01, 0, .42), (.145, .145, .27)), .10)
        d = join(d, ball(s, (-.02, .13, .13), (.18, .08, .14)), .04)   # Haunches
        d = join(d, limb(s, (.10, .07, .42), (.15, .065, .04), .06, .040), .05)
        d = join(d, ball(s, (.19, .065, .035), (.065, .045, .035)), .02)
        d = join(d, ball(s, (.12, .15, .035), (.10, .05, .035)), .02)
        d = join(d, ball(g, (.07, 0, .78), (.135, .135, .12)), .06)      # Head
        d = join(d, ball(s, (.18, .03, .745), (.05, .045, .038)), .03)
        d = join(d, limb(s, (.05, .085, .86), (.04, .105, .975), .052, .008), .02)
        d = join(d, limb(g, (-.24, .04, .06), (-.10, .24, .045), .045, .045), .03)
        d = join(d, limb(g, (-.10, .24, .045), (.12, .25, .04), .045, .035), .03)
        return np.minimum(d, limb(g, (.04, 0, .61), (.075, 0, .635), .12, .12) + .012)
    m = new("cat")
    m.sdf(cat, (-.4, -.35, -.02), (.32, .35, 1.02), .014, colour, slot)
    for k in (-1, 1):
        m.ball((.185, k * .055, .80), (.02, .026, .022), tuple(c * .6 for c in colour), slot, 12)
    return m


def cornice(m, cx, wide, deep, z, high, over=.16, teeth=.36):
    """A moulding round a square block, between z and z + high, with a row of teeth below."""
    m.box((cx, 0, z + high * .78), (deep + 2 * over, wide + 2 * over, high * .44), PALE, "Concrete", .05)
    m.box((cx, 0, z + high * .42), (deep + over, wide + over, high * .30), PALE, "Concrete", .04)
    for along, out, flat in ((wide, deep / 2, True), (deep, wide / 2, False)):
        n = int(along / teeth)
        for i in range(n):
            q = (i + .5) * along / n - along / 2
            for k in (-1, 1):
                at = (cx + k * (out + .02), q) if flat else (cx + q, k * (out + .02))
                m.box((*at, z + high * .14), (.14, teeth * .55, high * .26) if flat else (teeth * .55, .14, high * .26), PALE, "Concrete", .012)


def paw(m, y, z, s, x):
    m.ball((x, y, z - .10 * s), (.05, .26 * s, .20 * s), GOLD, "Metal", 20)
    for i in range(4):
        a = math.radians(30 + i * 40)
        m.ball((x, y + .36 * s * math.cos(a), z + .02 * s + .32 * s * math.sin(a)), (.045, .095 * s, .12 * s), GOLD, "Metal", 14)


def outside(m, w=24.0, d=24.0, base=1.12, H=7.0):
    new, r, mid, top = type(m), random.Random(12), -d / 2, base + H
    cat, bronze = statue(new, PALE, "Concrete"), statue(new, COPPER, "Metal")
    # Portico
    for k in (-1, 1):
        m.box((1.38, k * 8.2, .62), (2.76, 1.5, 1.24), STONE, "Stone", .04, solid=True)
        m.box((1.38, k * 8.2, 1.28), (2.9, 1.64, .14), PALE, "Concrete", .03)
        take(m, bronze, turned(1.35, k * 8.2, 0, 1.35, 1.7))
        m.hull((1.3, k * 8.2, 2.1), (.9, .7, 1.5))
        for i in range(3):
            y = k * (2.9 + i * 3.6)
            m.hull((-.35, y, base + .22), (1.15, 1.15, .44))
            m.hull((-.35, y, base + (H - .06) / 2), (.792, .792, H - .94))
            column(m, -.35, y, base, top)
            m.box((-1.17, y, base + H / 2), (.18, .86, H), PALE, "Concrete", .03)  # And its shadow on the wall
            m.box((-1.13, y, base + .3), (.26, 1.0, .6), PALE, "Concrete", .03)
            m.box((-1.13, y, top - .3), (.26, 1.0, .5), PALE, "Concrete", .05)
        front = new("front")
        for i in range(2):
            grand(front, k * (4.7 + i * 3.6), base + 1.45, 1.6, 3.2, r.random() < .7, r)
        take(m, front, turned(-1.25, 0))
        for e in range(2):  # The doors stand open, flat against the wall
            m.box((-1.19, k * 2.24, base + 2.3), (.20, .30, 4.6), PALE, "Concrete", .04)
        m.box((-.98, k * 2.9, base + 2.85), (.10, .20, .46), BRONZE, "Metal", .03)
        m.box((-.78, k * 2.9, base + 2.95), (.24, .24, .40), (1, .80, .50), "Lamp", .03)
        for z in (2.72, 3.18):
            m.box((-.78, k * 2.9, base + z), (.32, .32, .07), BRONZE, "Metal", .02)
        m.cyl((-.78, k * 2.9, base + 3.2), (-.78, k * 2.9, base + 3.42), .13, .02, BRONZE, "Metal", 12)
    m.box((-1.12, 0, base + 4.76), (.34, 5.0, .34), PALE, "Concrete", .05)
    m.box((-1.05, 0, base + 4.98), (.52, 5.4, .14), PALE, "Concrete", .04)
    door = new("over")
    glazing(door, 0, base + 5.12, 3.6, 1.1, True, r, arch=False, across=7, up=2)
    take(m, door, turned(-1.25, 0))
    for i in range(9):  # A coffered ceiling behind the columns
        m.box((-.35, -11.2 + i * 2.8, top - .06), (1.9, .22, .14), PALE, "Concrete", .03)
    # Sides and back: a storey of arched windows between pilasters
    for x, y, yaw, n in ((mid, w / 2, 90, 6), (-d, 0, 180, 6), (mid, -w / 2, -90, 6)):
        q = new("side")
        for i in range(n):
            grand(q, (i - (n - 1) / 2) * 3.9, base + 1.45, 1.7, 3.3, r.random() < .45, r)
        for i in range(n + 1):
            u = max(-11.55, min(11.55, (i - n / 2) * 3.9))
            q.box((.07, u, base + H / 2), (.18, .90, H), PALE, "Concrete", .03)
            q.box((.11, u, base + .35), (.28, 1.06, .7), PALE, "Concrete", .03)
            q.box((.11, u, top - .32), (.28, 1.06, .46), PALE, "Concrete", .05)
        q.box((.05, 0, base - .04), (.24, w + .2, .16), PALE, "Concrete", .03)
        take(m, q, turned(x, y, yaw))
    # The beam over it all, with the name on it
    cx, deep, wide = -d / 2 + .3, d + 1.4, w + 1.0
    m.hull((cx, 0, top + .7), (deep, wide, 1.4))
    m.box((cx, 0, top + .18), (deep - .16, wide - .16, .36), PALE, "Concrete", .03)
    m.box((cx, 0, top + .55), (deep - .06, wide - .06, .42), STONE, "Concrete", .03)
    m.box((cx, 0, top + .70), (deep - .10, wide - .10, .60), STONE, "Concrete", .03)
    cornice(m, cx, wide - .06, deep - .06, top + .92, .48, .14)
    m.text("FIRST FIDELITY FUR", (1.03, 0, top + .56), .82, GOLD, "Neon", .05)
    for k in (-1, 1):
        for e in (7.6, 11.2):
            paw(m, k * e, top + .58, .62, 1.0)
    # Parapet
    z = top + 1.4
    m.box((cx, 0, z + .02), (deep - .3, wide - .3, .10), (.45, .43, .42), "Roof")
    x0, x1, y1, gable = cx - deep / 2 + .17, cx + deep / 2 - .17, wide / 2 - .17, 7.4
    runs = [((x0, -y1), (x0, y1)), ((x0, y1), (x1, y1)), ((x0, -y1), (x1, -y1)), ((x1, gable), (x1, y1)), ((x1, -y1), (x1, -gable))]
    for a, b in runs:
        a, b = Vector((*a, z)), Vector((*b, z))
        L, u = (b - a).length, (b - a).normalized()
        flat = abs(u.y) > .5
        for h, t, high in ((.09, .32, .18), (.57, .32, .12)):
            m.box(tuple((a + b) / 2 + Vector((0, 0, h))), (t, L, high) if flat else (L, t, high), PALE, "Concrete", .03)
        m.hull(tuple((a + b) / 2 + Vector((0, 0, .31))), (.32, L, .62) if flat else (L, .32, .62))
        n = max(1, round(L / 4))
        for i in range(n + 1):
            p = a + u * (i * L / n)
            m.box((p.x, p.y, z + .35), (.52, .52, .70), PALE, "Concrete", .03)
            m.box((p.x, p.y, z + .74), (.62, .62, .10), PALE, "Concrete", .03)
        k = int(L / .30)
        for i in range(k):
            p = a + u * ((i + .5) * L / k)
            m.lathe((p.x, p.y, z + .17), [(.06, 0), (.085, .08), (.075, .16), (.04, .26), (.06, .34)], PALE, "Concrete", 10)
    # Gable over the portico, with the founder's own face in it
    rise, thick = 2.15, 1.3
    x = 1.0 - thick / 2
    slope = math.degrees(math.atan2(rise, gable))
    for s in (1, -1):
        face(m, [(x + s * (thick / 2 - .12), -gable + .1, z), (x + s * (thick / 2 - .12), gable - .1, z), (x + s * (thick / 2 - .12), 0, z + rise)], STONE, "Concrete", (s, 0, 0))
    for k in (-1, 1):
        L = math.hypot(gable, rise) + .1
        m.box((x, k * gable / 2, z + rise / 2 + .10), (thick + .24, L, .22), PALE, "Concrete", .04, rot=(-k * slope, 0, 0))
        m.box((x, k * gable / 2, z + rise / 2 - .08), (thick + .06, L - .2, .18), PALE, "Concrete", .03, rot=(-k * slope, 0, 0))
        tilt(m, (x, k * gable / 2, z + rise / 2 + .08), (thick, L, .24), roll=-k * slope)
        for i in range(9):  # Swags of sardines either side of the face
            t = i / 8
            y, h = k * (1.35 + 2.9 * t), .62 - .34 * math.sin(math.pi * t) + .10 * (1 - t)
            m.ball((x + thick / 2 - .08, y, z + h), (.05, .19, .075), GOLD, "Metal", 14)
        m.lathe((x, k * (gable - .1), z + .2), [(.30, 0), (.30, .12), (.12, .2), (.16, .32), (.34, .62), (.36, .8), (.22, .84), (.1, 1.0), (.03, 1.2), (0, 1.22)], PALE, "Concrete", 24)
    m.hull((x, 0, z + .5), (thick - .2, gable, 1.0))
    m.cyl((x + .4, 0, z + .95), (x + thick / 2, 0, z + .95), .86, .82, PALE, "Concrete", 40)
    f = x + thick / 2
    m.ball((f, 0, z + .90), (.16, .52, .46), GOLD, "Metal", 28)
    for k in (-1, 1):
        m.cyl((f, k * .33, z + 1.18), (f, k * .46, z + 1.62), .17, .01, GOLD, "Metal", 10)
        m.ball((f + .13, k * .20, z + .98), (.04, .085, .065), DARK, "Metal", 14)
        m.ball((f + .14, k * .09, z + .78), (.06, .12, .09), GOLD, "Metal", 14)
        for e in (-1, 0, 1):
            m.box((f + .12, k * .42, z + .78 + e * .07), (.015, .42, .018), GOLD, "Metal", .004, rot=(k * e * 9, 0, 0))
    m.ball((f + .18, 0, z + .84), (.03, .05, .035), DARK, "Metal", 12)
    # Lower tower: piers that run the whole height, with the windows set back between them
    for tw, fl, corner, n in ((15.0, 5, 2.0, 5), (11.0, 2, 1.7, 3)):
        h = fl * 3.1
        m.hull((mid, 0, z + h / 2), (tw, tw, h))
        m.box((mid, 0, z + h / 2), (tw - .5, tw - .5, h), STONE, "Concrete", .02)
        for x in (-1, 1):
            for y in (-1, 1):
                m.box((mid + x * (tw / 2 - corner / 2), y * (tw / 2 - corner / 2), z + h / 2), (corner, corner, h), STONE, "Stone", .06)
        step = (tw - 2 * corner) / n
        for yaw in range(0, 360, 90):
            q = new("face")
            q.box((-.05, 0, .45), (.22, tw - 2 * corner, .9), PALE, "Concrete", .03)
            for i in range(n + 1):
                q.box((-.10, -tw / 2 + corner + i * step, h / 2), (.26, .42, h), PALE, "Concrete", .04)
            if fl > 2:
                for i in range(n):
                    y = -tw / 2 + corner + (i + .5) * step
                    for k in range(fl):
                        lit = r.random() < .42
                        if k == fl - 1:
                            glazing(q, y, k * 3.1 + 1.0, step - .52, .75, lit, r, x=-.21, across=2, up=1)
                        else:
                            glazing(q, y, k * 3.1 + 1.0, step - .46, 2.0, lit, r, x=-.21, arch=False, across=2, up=3)
                        q.box((-.17, y, k * 3.1 + .50), (.12, step - .46, .80), BRONZE, "Metal", .03)  # Cast panels, with a diamond
                        q.box((-.12, y, k * 3.1 + .50), (.08, .36, .36), COPPER, "Metal", .03, rot=(45, 0, 0))
            else:
                for y in (-step, step):
                    glazing(q, y, 1.1, step - .9, 2.6, r.random() < .6, r, x=-.21, across=3, up=4)
                q.cyl((-.2, 0, 3.35), (.10, 0, 3.35), 1.62, 1.62, PALE, "Concrete", 48)  # The clock, always five to dinner
                q.cyl((.10, 0, 3.35), (.13, 0, 3.35), 1.42, 1.42, (1, .93, .78), "Lamp", 48)
                for k in range(12):
                    a = k * math.tau / 12
                    q.box((.145, 1.20 * math.sin(a), 3.35 + 1.20 * math.cos(a)), (.03, .07, .24 if k % 3 else .36), DARK, "Rubber", .005, rot=(-math.degrees(a), 0, 0))
                for a, L, t in ((150 - 2.5, .75, .10), (330, 1.12, .07)):
                    a = math.radians(a)
                    q.box((.165, L / 2 * math.sin(a), 3.35 + L / 2 * math.cos(a)), (.02, t, L), (.10, .10, .12), "Rubber", .005, rot=(-math.degrees(a), 0, 0))
                q.ball((.17, 0, 3.35), .09, GOLD, "Metal", 14)
            take(m, q, turned(mid + math.cos(math.radians(yaw)) * tw / 2, math.sin(math.radians(yaw)) * tw / 2, yaw, z))
        z += h
        m.hull((mid, 0, z + .15), (tw + .7, tw + .7, .5))
        cornice(m, mid, tw + .30, tw + .30, z - .30, .70, .20)
        z += .4
        m.box((mid, 0, z - .03), (tw + .3, tw + .3, .06), (.45, .43, .42), "Roof", .01)
        for x in (-1, 1):  # Something at every corner that looks down on you
            for y in (-1, 1):
                px, py = mid + x * (tw / 2 - .25), y * (tw / 2 - .25)
                if fl > 2:
                    m.box((px, py, z + .2), (.95, .95, .4), PALE, "Concrete", .04)
                    take(m, cat, turned(px, py, 45 if x > 0 and y > 0 else -45 if x > 0 else 135 if y > 0 else -135, z + .4, 1.65))
                    m.hull((px, py, z + .9), (.85, .85, 1.8))
                else:
                    m.box((px, py, z + .25), (.55, .55, .5), PALE, "Concrete", .04)
                    m.cyl((px, py, z + .5), (px, py, z + 1.75), .20, .07, PALE, "Concrete", 4)
                    m.ball((px, py, z + 1.85), .14, GOLD, "Metal", 16)
                    m.hull((px, py, z + .5), (.5, .5, 1.0))
    # Lantern under a copper dome
    m.hull((mid, 0, z + 1.0), (4.4, 4.4, 2.0))
    m.cyl((mid, 0, z), (mid, 0, z + .4), 2.25, 2.2, PALE, "Concrete", 48)
    m.cyl((mid, 0, z + .4), (mid, 0, z + 2.0), 1.75, 1.75, (1, .82, .52), "Glass", 48, glow=.9)
    for i in range(8):
        a = (i + .5) * math.tau / 8
        x, y = mid + 1.95 * math.cos(a), 1.95 * math.sin(a)
        m.cyl((x, y, z + .4), (x, y, z + 1.95), .16, .14, PALE, "Concrete", 16)
        for g in (.45, 1.88):
            m.cyl((x, y, z + g - .05), (x, y, z + g + .07), .21, .21, PALE, "Concrete", 16)
        for e in (-.25, 0, .25):
            m.box((mid + 1.76 * math.cos(a + math.pi / 8 + e), 1.76 * math.sin(a + math.pi / 8 + e), z + 1.2), (.05, .05, 1.6), BRONZE, "Metal", .008, yaw=math.degrees(a + math.pi / 8 + e))
    m.cyl((mid, 0, z + 1.95), (mid, 0, z + 2.12), 2.3, 2.42, PALE, "Concrete", 48)
    m.cyl((mid, 0, z + 2.12), (mid, 0, z + 2.26), 2.42, 2.36, PALE, "Concrete", 48)
    dome = [(2.2, 2.26), (2.18, 2.6), (2.0, 3.15), (1.6, 3.7), (1.05, 4.1), (.55, 4.34), (.42, 4.5), (.44, 4.8), (.18, 4.95)]
    m.lathe((mid, 0, z), dome, COPPER, "Metal", 48)
    for i in range(16):
        a = i * math.tau / 16
        for (r0, h0), (r1, h1) in zip(dome[:6], dome[1:6]):
            m.cyl((mid + r0 * math.cos(a), r0 * math.sin(a), z + h0), (mid + r1 * math.cos(a), r1 * math.sin(a), z + h1), .045, .045, tuple(c * .85 for c in COPPER), "Metal", 8)
    m.ball((mid, 0, z + 5.3), .55, GOLD, "Neon", 24)
    for k in (-1, 1):  # A cat's ears on the finial
        m.cyl((mid, k * .28, z + 5.65), (mid, k * .38, z + 6.25), .20, .01, GOLD, "Neon", 10)
    # What the mission photographs: a cabinet with far too many wires coming out of it
    m.box((mid - 4.4, 3.1, z + .75), (.50, 1.1, 1.3), (.46, .52, .50), "Metal", .04, solid=True)
    for k in (-1, 1):
        m.box((mid - 4.67, 3.1 + k * .27, z + .75), (.05, .48, 1.16), (.54, .60, .57), "Metal", .02)
    m.box((mid - 4.70, 3.1, z + 1.05), (.03, .26, .24), (.96, .76, .18), "Paint", .01)
    for i in range(7):
        a, b = Vector((mid - 4.3, 2.75 + i * .11, z + 1.38)), Vector((mid - 2.15, -.6 + i * .2, z + 1.5 + .06 * (i % 3)))
        pts = [a.lerp(b, t / 8) - Vector((0, 0, (.5 + .14 * (i % 3)) * math.sin(math.pi * t / 8))) for t in range(9)]
        for p, q in zip(pts, pts[1:]):
            m.cyl(p, q, .022, colour=((.10, .10, .11), (.62, .16, .13), (.12, .12, .13), (.86, .66, .20))[i % 4], slot="Rubber", seg=6)
