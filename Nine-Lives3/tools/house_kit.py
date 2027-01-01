"""The pieces that make_dress.py puts together into houses: walls, windows, roofs and all that hangs on them.

make_city.py calls kit(). Pieces face +X, in metres. Those for a wall have its outer face at x = 0 and their foot at z = 0,
and those for a roof have the front wall at x = 0, the middle of the house at y = 0 and the roof deck at z = 0.
Whatever the game paints per house is drawn nearly white: Plaster and PlasterWorn (wall), Trim (woodwork), Concrete and
Stone (stonework), Sand and Slate (roof), Cloth (awning) and Paint (door). Rubber, Wood and Metal keep their own colour.
"""
import math
import random

from mathutils import Matrix, Vector, noise

W, FL, GF = 2.8, 3.1, 3.8   # One wall piece, and the height of upper and ground floors as in make_city.py
HOLE = (1.2, 1.8)           # Every opening is the same size, so that any window fits any wall
SILL, SILL_GF = .80, 1.15
EAVE, PITCH = .42, 38       # A cat can still swing round the eave, and walk on the slope
N = (.93, .92, .90)
IRON, COPPER = (.10, .11, .12), (.30, .58, .50)
CLOTHS = [(.96, .93, .86), (.90, .55, .48), (.42, .62, .68), (.93, .76, .46), (.62, .52, .72), (.55, .70, .52), (.82, .30, .28)]


def grey(r, lo, hi, warm=.03):
    v, w = r.uniform(lo, hi), r.uniform(-warm, warm)
    return (min(1, v + w), min(1, v), min(1, v - w))


def face(m, pts, colour, slot, out, glow=1.0, smooth=False):
    """A flat piece that is sure to look the way of out."""
    p = [Vector(q) for q in pts]
    n = sum(((p[i] - p[0]).cross(p[i + 1] - p[0]) for i in range(1, len(p) - 1)), Vector())
    m.add(p if n.dot(Vector(out)) > 0 else p[::-1], [tuple(range(len(p)))], colour, slot, glow=glow, smooth=smooth)


def tilt(m, c, size, roll=0, pitch=0, yaw=0):
    """A sloping collision box. Angles in degrees, as in Model.box(rot=...)."""
    m.hulls.append((c, size, yaw, roll, pitch))


# ---------------------------------------------------------------- walls
def wall(m, kind, h, hole, r):
    """One storey of wall, with its edges closed and an opening cut out."""
    t, sill = .14, SILL_GF if h > 3.5 else SILL
    slot = "Stone" if kind == "Stone" else kind if kind.startswith("Plaster") else "Plaster"
    y0, y1, z0, z1 = (-HOLE[0] / 2, HOLE[0] / 2, sill, sill + HOLE[1]) if hole else (0, 0, 0, 0)

    def free(a, b, z, high):
        """The parts of a course that the opening leaves over."""
        if not hole or z + high <= z0 or z >= z1:
            return [(a, b)]
        return [(p, q) for p, q in ((a, min(b, y0)), (max(a, y1), b)) if q - p > .02]
    if kind in ("Plaster", "PlasterWorn", "Stone") :
        ys = sorted({-W / 2, W / 2, *((y0, y1) if hole else ())})
        zs = sorted({0, h, *((z0, z1) if hole else ())})
        for a, b in zip(ys, ys[1:]):
            for c, d in zip(zs, zs[1:]):
                if not (hole and a >= y0 and b <= y1 and c >= z0 and d <= z1):
                    face(m, [(0, a, c), (0, b, c), (0, b, d), (0, a, d)], N, slot, (1, 0, 0))
    elif kind == "Brick":
        step, size = h / round(h / .088), .245
        for p, q in free(-W / 2, W / 2, z0, z1 - z0) if hole else ():
            face(m, [(-.014, p, z0), (-.014, q, z0), (-.014, q, z1), (-.014, p, z1)], (.80, .78, .74), "Concrete", (1, 0, 0))
        for c, d in ((0, z0), (z1, h)) if hole else ((0, h),):
            face(m, [(-.014, -W / 2, c), (-.014, W / 2, c), (-.014, W / 2, d), (-.014, -W / 2, d)], (.80, .78, .74), "Concrete", (1, 0, 0))
        for i in range(round(h / step)):
            z, y = i * step, -W / 2 - (size / 2 if i % 2 else 0)
            while y < W / 2 - .01:
                for p, q in free(max(y, -W / 2), min(y + size, W / 2), z, step):
                    out, e = r.uniform(-.004, .007), .006
                    p, q, a, b = p + .005, q - .005, z + .006, z + step - .005
                    if q - p > .03:
                        c = grey(r, .74, 1.0, .02) if r.random() > .07 else grey(r, .46, .62, .02)
                        v = [(-.014, p, a), (-.014, q, a), (-.014, q, b), (-.014, p, b), (out, p + e, a + e), (out, q - e, a + e), (out, q - e, b - e), (out, p + e, b - e)]
                        m.add(v, [(4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], c, "Plaster")
                y += size
    elif kind == "Board":
        step = h / round(h / .19)
        for i in range(round(h / step)):
            z, cut = i * step, r.uniform(-1, 1)
            for p, q in ((-W / 2, cut), (cut, W / 2)):
                for a, b in free(p + .002, q - .002, z, step):
                    c, k = grey(r, .84, 1.0, .015), r.uniform(-.003, .003)
                    face(m, [(.024 + k, a, z), (.024 + k, b, z), (.002, b, z + step), (.002, a, z + step)], c, "Plaster", (1, 0, 0))
                    face(m, [(.024 + k, a, z), (.024 + k, b, z), (-.01, b, z), (-.01, a, z)], tuple(q * .7 for q in c), "Plaster", (0, 0, -1))
    if kind == "Stone":  # Cut blocks with deep joints
        rows = 8
        for i in range(rows):
            z, high = i * h / rows, h / rows
            y = -W / 2 - (.35 if i % 2 else 0)
            while y < W / 2 - .01:
                for p, q in free(max(y, -W / 2), min(y + .70, W / 2), z, high):
                    if q - p > .08:
                        m.box((.012 + r.uniform(0, .008), (p + q) / 2, z + high / 2), (.05, q - p - .022, high - .022), grey(r, .86, 1.0, .02), "Concrete", .014)
                y += .70
    if hole:  # The sides of the opening
        for pts, out in (([(0, y0, z0), (0, y0, z1), (-.26, y0, z1), (-.26, y0, z0)], (0, 1, 0)), ([(0, y1, z0), (0, y1, z1), (-.26, y1, z1), (-.26, y1, z0)], (0, -1, 0)),
                         ([(0, y0, z1), (0, y1, z1), (-.26, y1, z1), (-.26, y0, z1)], (0, 0, -1)), ([(0, y0, z0), (0, y1, z0), (-.26, y1, z0), (-.26, y0, z0)], (0, 0, 1))):
            face(m, pts, (.84, .83, .81), slot, out)
    for pts, out in (([(0, -W / 2, 0), (0, -W / 2, h), (-t, -W / 2, h), (-t, -W / 2, 0)], (0, -1, 0)), ([(0, W / 2, 0), (0, W / 2, h), (-t, W / 2, h), (-t, W / 2, 0)], (0, 1, 0)),
                     ([(0, -W / 2, h), (0, W / 2, h), (-t, W / 2, h), (-t, -W / 2, h)], (0, 0, 1)), ([(0, -W / 2, 0), (0, W / 2, 0), (-t, W / 2, 0), (-t, -W / 2, 0)], (0, 0, -1))):
        face(m, pts, N, slot, out)


# ---------------------------------------------------------------- windows
def panes(m, w, h, x, across, up, lit, r, bar=.030, frame=.065, z0=0.0, curtain=None):
    """Glass, bars and what hangs behind them, in an opening that starts at z0."""
    glass = r.choice([(1, .76, .42), (1, .70, .36), (1, .84, .58)]) if lit else (.10, .15, .20)
    face(m, [(x - .05, -w / 2, z0), (x - .05, w / 2, z0), (x - .05, w / 2, z0 + h), (x - .05, -w / 2, z0 + h)], glass, "Glass", (1, 0, 0), glow=r.uniform(.55, .95) if lit else 0)
    cloth = r.choice(CLOTHS)
    curtain = curtain or r.choice(("sides", "sides", "half", "blind"))
    if curtain == "sides":
        for k in (-1, 1):
            for q in range(4):
                wide = .055 - q * .004
                m.box((x - .035, k * (w / 2 - frame - .025 - q * .050), z0 + h / 2), (.018, wide, h - .06), tuple(c * (.82 + .16 * (q % 2)) for c in cloth), "Rubber", .008)
    elif curtain == "half":
        for q in range(int((w - .1) / .055)):
            m.box((x - .035, -w / 2 + .07 + q * .055, z0 + h * .27), (.016, .050, h * .50), tuple(c * (.84 + .14 * (q % 2)) for c in cloth), "Rubber", .008)
    elif curtain == "blind":
        for q in range(int(h * r.uniform(.3, .55) / .055)):
            m.box((x - .035, 0, z0 + h - .08 - q * .055), (.014, w - .12, .048), tuple(c * (.88 + .10 * (q % 2)) for c in cloth), "Rubber", .005)
    for k in (-1, 1):
        m.box((x, k * (w / 2 - frame / 2), z0 + h / 2), (.07, frame, h), N, "Trim", .012)
        m.box((x, 0, z0 + h / 2 + k * (h / 2 - frame / 2)), (.07, w, frame), N, "Trim", .012)
    for i in range(1, across):
        m.box((x - .005, -w / 2 + i * w / across, z0 + h / 2), (.045, bar, h - frame), N, "Trim", .008)
    for i in range(1, up):
        m.box((x - .006, 0, z0 + i * h / up), (.043, w - frame, bar), N, "Trim", .008)


def sill(m, w=1.5):
    m.box((.045, 0, -.045), (.30, w, .09), N, "Concrete", .02)
    for k in (-1, 1):
        m.box((.05, k * (w / 2 - .16), -.13), (.16, .10, .10), N, "Concrete", .02)


def lintel(m, z, w=1.56, high=.24, key=True):
    m.box((.02, 0, z + high / 2), (.10, w, high), N, "Concrete", .018)
    if key:
        m.box((.045, 0, z + high / 2 + .02), (.14, .20, high + .08), N, "Concrete", .025)


def shutters(m, w, h, r, open_=True):
    """Slatted shutters, folded back against the wall or closed."""
    wide = w / 2
    for k in (-1, 1):
        y, x = (k * (w / 2 + wide / 2 + .05), .045) if open_ else (k * wide / 2, -.07)
        for e in (-1, 1):
            m.box((x, y + e * (wide / 2 - .035), h / 2), (.045, .07, h), N, "Trim", .010)
        for z in (.045, h * .46, h - .045):
            m.box((x, y, z), (.045, wide, .09), N, "Trim", .010)
        for z0, z1 in ((.09, h * .46 - .045), (h * .46 + .045, h - .09)):
            n = int((z1 - z0) / .055)
            for i in range(n):
                m.box((x, y, z0 + (i + .5) * (z1 - z0) / n), (.012, wide - .12, .058), grey(r, .80, .90, .01), "Trim", .003, rot=(0, 38, 0))
        if open_:
            m.box((.02, k * (w / 2 + .05), h * .8), (.06, .05, .03), IRON, "Metal", .004)


def arch_bricks(m, z, w, r, n=11):
    """A flat arch of standing bricks over an opening."""
    for i in range(n):
        a = (i - (n - 1) / 2) / n
        m.box((.012, a * (w + .20), z + .125), (.05, (w + .20) / n - .010, .25), grey(r, .74, .98, .02), "Plaster", .006, rot=(-a * 26, 0, 0))


def windows(new):
    w, h = HOLE
    for lit in (0, 1):
        for style in ("Sash", "Casement", "Shutter", "Arch", "Brick"):
            r = random.Random(style + str(lit))
            m = new(f"Win{style}{'ab'[lit]}")
            if style == "Sash":
                panes(m, w, h / 2, -.15, 2, 1, lit, r, curtain="sides")
                panes(m, w, h / 2 + .04, -.11, 2, 1, lit, r, z0=h / 2 - .04, curtain="sides")
                sill(m)
                lintel(m, h)
            elif style == "Casement":
                panes(m, w, h * .74, -.13, 2, 3, lit, r)
                panes(m, w, h * .26, -.13, 2, 1, lit, r, z0=h * .74, curtain="none")
                sill(m, 1.62)
                for k in (-1, 1):  # A moulded frame, and a hood on brackets
                    m.box((.03, k * (w / 2 + .08), h / 2), (.09, .16, h), N, "Concrete", .025)
                    m.box((.10, k * (w / 2 + .10), h + .15), (.22, .12, .26), N, "Concrete", .035)
                m.box((.03, 0, h + .09), (.09, w + .32, .18), N, "Concrete", .025)
                m.box((.14, 0, h + .32), (.36, w + .56, .09), N, "Concrete", .025)
                m.box((.10, 0, h + .39), (.26, w + .44, .06), N, "Concrete", .02)
            elif style == "Shutter":
                panes(m, w, h, -.13, 2, 3, lit, r)
                sill(m, 1.44)
                shutters(m, w, h, r)
                m.box((.015, 0, h + .07), (.07, w + .16, .14), N, "Concrete", .015)
            elif style == "Arch":
                panes(m, w, h, -.15, 2, 3, lit, r, curtain="half")
                sill(m)
                pts = [(math.cos(a) * w / 2, h - w / 2 + math.sin(a) * w / 2) for a in (i * math.pi / 14 for i in range(15))]
                for (y0, z0), (y1, z1) in zip(pts, pts[1:]):  # Fills the corners above the arch
                    face(m, [(-.02, y0, z0), (-.02, y1, z1), (-.02, y1, h), (-.02, y0, h)], N, "Plaster", (1, 0, 0))
                    face(m, [(-.02, y0, z0), (-.02, y1, z1), (-.16, y1, z1), (-.16, y0, z0)], N, "Plaster", (0, -(y0 + y1), -1))
                for i in range(11):
                    a = (i + .5) * math.pi / 11
                    size = (.15, .17, .30) if i == 5 else (.10, .17, .24)
                    m.box((.02, math.cos(a) * (w / 2 + .11), h - w / 2 + math.sin(a) * (w / 2 + .11)), size, grey(r, .88, 1, .01), "Concrete", .018, rot=(math.degrees(a) - 90, 0, 0))
                for k in (-1, 1):
                    m.box((.03, k * (w / 2 + .11), h - w / 2 - .06), (.14, .30, .10), N, "Concrete", .02)
            else:
                panes(m, w, h, -.15, 3, 4, lit, r, bar=.026, curtain="none" if lit else "blind")
                m.box((.03, 0, -.05), (.16, w + .16, .10), N, "Concrete", .015)
                arch_bricks(m, h, w, r)
    r = random.Random(9)
    m = new("WinClosed")
    shutters(m, w, h, r, False)
    face(m, [(-.10, -w / 2, 0), (-.10, w / 2, 0), (-.10, w / 2, h), (-.10, -w / 2, h)], (.12, .12, .12), "Rubber", (1, 0, 0))
    sill(m, 1.44)
    m.box((.015, 0, h + .07), (.07, w + .16, .14), N, "Concrete", .015)
    m = new("WinSmall")  # Mostly bricked up, with a bathroom window left
    for i in range(12):
        for j in range(6):
            y = -w / 2 + .10 + j * .20 + (.10 if i % 2 else 0)
            if y < w / 2:
                m.box((-.05, y, .045 + i * .088), (.05, .185, .076), grey(r, .72, .96, .02), "Plaster", .006)
    face(m, [(-.06, -w / 2, 0), (-.06, w / 2, 0), (-.06, w / 2, 1.1), (-.06, -w / 2, 1.1)], (.70, .68, .64), "Concrete", (1, 0, 0))
    panes(m, w, .70, -.12, 2, 1, True, r, z0=1.10, curtain="none")
    m.box((.03, 0, 1.07), (.16, w + .10, .07), N, "Concrete", .015)
    lintel(m, h, key=False)
    m = new("WinGrate")  # Ground floor, behind bars
    panes(m, w, h, -.17, 2, 2, False, r, curtain="blind")
    sill(m)
    lintel(m, h, key=False)
    for i in range(7):
        y = -w / 2 + .12 + i * (w - .24) / 6
        m.cyl((.05, y, -.02), (.05, y, h + .04), .013, colour=IRON, seg=8)
    for z in (.10, h * .5, h - .08):
        m.box((.05, 0, z), (.03, w + .06, .035), IRON, "Metal", .005)


# ---------------------------------------------------------------- what hangs on the walls
def rail(m, pts, z, high=.95, step=.13, curls=True):
    """Wrought iron between the points, with a scroll in every second gap."""
    for a, b in zip(pts, pts[1:]):
        a, b = Vector((*a, z)), Vector((*b, z))
        n = max(2, round((b - a).length / step))
        up = Vector((0, 0, high))
        d = (b - a).normalized()
        for q, s in ((up, .022), (up * .90, .012), (up * .10, .014)):
            m.cyl(a + q, b + q, s, colour=IRON, seg=8)
        for i in range(n + 1):
            p = a.lerp(b, i / n)
            m.cyl(p + up * (0 if i in (0, n) else .10), p + up * (1.04 if i in (0, n) else .90), .018 if i in (0, n) else .009, colour=IRON, seg=6)
            if i in (0, n):
                m.ball(p + up * 1.07, .032, IRON, "Metal", 10)
            elif curls and i % 2:
                for k in (-1, 1):
                    ring = [p + up * (.5 + k * .20) + d * math.cos(t) * step * .42 + Vector((0, 0, math.sin(t) * step * .42)) for t in (j * math.tau / 10 for j in range(11))]
                    for u, v in zip(ring, ring[1:]):
                        m.cyl(u, v, .007, colour=IRON, seg=4)


def hanging(new, foliage, bouquet):
    r = random.Random(41)
    m = new("Quoin")  # Stands inside the corner x < 0, y < 0
    for i in range(7):
        a, b = (.56, .36) if i % 2 else (.36, .56)
        m.box((-a / 2 + .045, -b / 2 + .045, (i + .5) * FL / 7), (a, b, FL / 7 - .025), grey(r, .86, 1, .02), "Concrete", .025)
    m = new("Band")
    m.box((.04, 0, 0), (.14, W + .004, .16), N, "Concrete", .02)
    m.box((.075, 0, .10), (.21, W + .004, .06), N, "Concrete", .015)
    m = new("Base")  # A stone foot that keeps the damp out
    for i in range(4):
        m.box((.03, -W / 2 + (i + .5) * W / 4, .21), (.12, W / 4 - .015, .42), grey(r, .78, .96, .02), "Concrete", .025)
    m.box((.045, 0, .45), (.16, W + .004, .07), N, "Concrete", .02)
    m = new("Pipe")
    m.cyl((.10, 0, 0), (.10, 0, FL), .052, colour=(.30, .33, .32), seg=14)
    for z in (.25, 1.75):
        m.cyl((.10, 0, z), (.10, 0, z + .07), .068, colour=(.24, .26, .26), seg=14)
        m.box((.05, 0, z + .035), (.11, .15, .05), (.24, .26, .26), "Metal", .008)
    m = new("PipeHead")
    m.box((.13, 0, .12), (.24, .30, .24), (.28, .31, .30), "Metal", .03)
    m.box((.13, 0, .26), (.29, .36, .05), (.28, .31, .30), "Metal", .012)
    for i, s in enumerate(("A", "B", "C")):
        m = new("Flowers" + s)
        m.box((.20, 0, -.12), (.28, 1.36, .24), ((.46, .30, .20), (.74, .42, .30), (.30, .40, .38))[i], "Wood" if i != 1 else "Rubber", .025)
        m.box((.20, 0, -.005), (.22, 1.28, .02), (.20, .14, .10), "Rubber", .003)
        bouquet(m, .22, 0, .04, 1.3, random.Random(70 + i), colours=(((.92, .30, .34), (.98, .92, .90)), ((.95, .52, .66), (.72, .30, .62)), ((.98, .76, .26), (.96, .94, .90)))[i])
    m = new("Balcony")
    m.box((.52, 0, -.08), (1.08, 2.50, .15), N, "Concrete", .04)
    m.box((.50, 0, -.19), (.96, 2.30, .09), N, "Concrete", .03)
    for y in (-.95, 0, .95):
        m.box((.18, y, -.40), (.34, .16, .36), N, "Concrete", .05)
        m.box((.38, y, -.29), (.40, .14, .14), N, "Concrete", .05)
    rail(m, [(.04, -1.18), (1.00, -1.18), (1.00, 1.18), (.04, 1.18)], 0)
    m.hull((.52, 0, -.10), (1.08, 2.5, .20))
    m.hull((1.00, 0, .48), (.07, 2.4, .96))
    for y, k in ((-.85, 0), (.80, 1)):
        m.lathe((.72, y, 0), [(.0, 0), (.12, 0), (.17, .26), (.19, .30), (.15, .29), (.0, .26)], (.72, .40, .28), "Rubber", 20)
        bouquet(m, .72, y, .42, .3, random.Random(80 + k))
    m = new("AirCon")
    m.box((.24, 0, .30), (.44, .82, .56), (.82, .82, .79), "Metal", .03)
    m.cyl((.45, -.12, .30), (.475, -.12, .30), .22, colour=(.30, .32, .33), seg=28)
    for i in range(5):
        m.cyl((.48, -.12, .30), (.485, -.12, .30), .20 - i * .04, colour=(.62, .63, .62) if i % 2 else (.36, .38, .39), seg=24)
    for i in range(6):
        m.box((.465, .28, .12 + i * .07), (.01, .20, .03), (.42, .44, .44), "Metal", .003)
    for y in (-.30, .30):
        m.box((.22, y, -.01), (.48, .04, .04), IRON, "Metal", .005)
        m.box((.18, y, -.13), (.44, .03, .03), IRON, "Metal", .004, rot=(0, 32, 0))
    m.cyl((.10, .36, .02), (.06, .38, -.9), .018, colour=(.85, .84, .80), slot="Rubber", seg=8)
    m.hull((.24, 0, .30), (.44, .82, .56))
    m = new("Vent")
    m.box((.10, 0, .25), (.22, .55, .50), (.52, .54, .54), "Metal", .02)
    for i in range(6):
        m.box((.22, 0, .07 + i * .075), (.07, .47, .012), (.40, .42, .42), "Metal", .003, rot=(0, 35, 0))
    m = new("Wires")  # From a junction box, along the wall and out of sight
    m.box((.07, 0, 0), (.14, .34, .46), (.56, .58, .56), "Metal", .02)
    for k in (-1, 1):
        for q in range(4):
            was = Vector((.05, k * .1, .16 - q * .09))
            for i in range(1, 11):
                t = i / 10
                p = Vector((.035 + .01 * q, k * (.1 + 1.3 * t), .16 - q * .09 + .10 * t - (.16 + .05 * q) * 4 * t * (1 - t) * (.3 + .1 * q)))
                m.cyl(was, p, .010, colour=IRON, slot="Rubber", seg=5)
                was = p
    m = new("WallLamp")
    m.cyl((0, 0, .05), (.05, 0, .05), .09, colour=IRON, seg=16)
    pts = [Vector((.05 + .34 * math.sin(a), 0, .05 + .24 * (1 - math.cos(a)) * 1.2)) for a in (i * math.pi / 14 for i in range(9))]
    for a, b in zip(pts, pts[1:]):
        m.cyl(a, b, .016, colour=IRON, seg=8)
    e = pts[-1]
    m.lathe((e.x, 0, e.z - .20), [(.20, 0), (.17, .05), (.09, .12), (.03, .20), (.0, .21)], (.14, .34, .32), "Metal", 24)
    m.ball((e.x, 0, e.z - .20), .075, (1, .82, .54), "Lamp", 14)
    m = new("Door")  # Back door, two steps and a little roof
    m.box((.02, 0, 1.25), (.14, 1.40, 2.5), N, "Concrete", .03)
    m.box((.07, 0, 1.18), (.10, 1.05, 2.26), N, "Paint", .02)
    for z, high in ((.62, .74), (1.62, .90)):
        for k in (-1, 1):
            m.box((.125, k * .24, z), (.03, .36, high), (.84, .83, .81), "Paint", .015)
    m.ball((.17, .40, 1.12), .035, (.93, .70, .28), "Metal", 12)
    m.box((.30, 0, .09), (.60, 1.5, .18), N, "Concrete", .03)
    m.hull((.30, 0, .09), (.60, 1.5, .18))
    slope(m, Vector((.72, -.85, 2.72)), Vector((0, 1, 0)), Vector((-.72, 0, .52)).normalized(), [(0, 0), (1.7, 0), (1.7, .88), (0, .88)], r, size=(.17, .24))
    for k in (-1, 1):
        m.box((.30, k * .68, 2.62), (.56, .07, .07), (.42, .28, .18), "Wood", .01)
        m.box((.24, k * .68, 2.40), (.07, .07, .60), (.42, .28, .18), "Wood", .01, rot=(0, 45, 0))
    for k, seed in (("A", 3), ("B", 8)):  # Fallen plaster with the bricks showing
        m, q = new("Patch" + k), random.Random(seed)
        lobes = [(q.uniform(-.5, .5), q.uniform(-.45, .45), q.uniform(.28, .5)) for _ in range(5)]
        for i in range(-12, 13):
            for j in range(-6, 7):
                y, z = j * .235 + (.117 if i % 2 else 0), i * .085
                if any(math.hypot((y - a) * .8, z - b) < c + q.uniform(-.06, .03) for a, b, c in lobes):
                    t = grey(q, .60, .95, 0)
                    m.box((.002 + q.uniform(0, .006), y, z), (.028, .222, .074), (.70 * t[0], .36 * t[1], .27 * t[2]), "Rubber", .007)
    m = new("IvyWall")
    q, blobs = random.Random(12), []
    for i in range(46):
        z = q.random() ** 1.3 * 6.0
        blobs.append((Vector((.03, q.gauss(0, .34 + .20 * math.sin(z * 1.3)) * (1.25 - z / 9), z + .1)), q.uniform(.20, .38)))
    foliage(m, blobs, Vector((-2, 0, 3)), ((.15, .30, .13), (.40, .54, .22)), 5200, .13, q)
    for i in range(7):
        p = Vector((.03, q.uniform(-.2, .2), 0))
        for j in range(9):
            n = p + Vector((0, q.uniform(-.22, .22), .55))
            m.cyl(p, n, .022 - j * .002, colour=(.34, .25, .18), slot="Wood", seg=6)
            p = n
    m = new("IvyHang")  # Spills over a parapet
    blobs = []
    for i in range(11):
        y, long_ = -1.3 + i * .26, q.uniform(.3, 1.9)
        blobs += [(Vector((.10 + .05 * q.random(), y + q.uniform(-.06, .06), .1 - j * .2)), .18 - .05 * j / max(1, long_ / .2)) for j in range(int(long_ / .2) + 1)]
    foliage(m, blobs, Vector((-2, 0, 0)), ((.18, .34, .15), (.44, .58, .26)), 3400, .11, q, ([(.94, .52, .66), (.96, .80, .86)], .06))
    for name, span in (("Laundry", 2.9), ("LaundryLong", 5.4)):  # From wall to wall, along X
        m, was = new(name), None
        sag = lambda t: -.22 * 4 * t * (1 - t)
        for i in range(17):
            p = Vector((span * i / 16, 0, sag(i / 16)))
            if was:
                m.cyl(was, p, .008, colour=(.80, .78, .72), slot="Rubber", seg=5)
            was = p
        x = .28
        while x < span - .45:
            c, kind, wide = q.choice(CLOTHS), q.random(), q.uniform(.30, .62)
            z, high = sag((x + wide / 2) / span), q.uniform(.45, .95)
            if kind < .45:  # Sheets and towels
                cols = 7
                v = [(x + wide * i / cols, .035 * math.sin(i * 1.7 + x * 5) * (.4 + j), z - high * j / 3) for j in range(4) for i in range(cols + 1)]
                f = [(j * (cols + 1) + i, j * (cols + 1) + i + 1, (j + 1) * (cols + 1) + i + 1, (j + 1) * (cols + 1) + i) for j in range(3) for i in range(cols)]
                tones = [c if (j == 2) == (q.random() < .0) else tuple(k * .92 for k in c) for j in range(3) for _ in range(cols)]
                m.add(v, f, tones, "Rubber", smooth=True)
                m.add([(a, b - .004, d) for a, b, d in v], [g[::-1] for g in f], tones, "Rubber", smooth=True)
            elif kind < .75:  # A shirt
                m.box((x + .24, 0, z - .30), (.36, .05, .58), c, "Rubber", .03)
                for k in (-1, 1):
                    m.box((x + .24 + k * .24, 0, z - .16), (.26, .05, .16), c, "Rubber", .03, rot=(0, k * 38, 0))
                wide = .62
            else:  # Trousers or a pair of socks
                for k in (0, 1):
                    m.box((x + .10 + k * .16, 0, z - .34), (.14, .05, .66), c, "Rubber", .03)
                wide = .34
            for e in (.06, wide - .06):
                m.box((x + e, 0, z + .01), (.02, .03, .09), (.80, .62, .40), "Wood", .003)
            x += wide + q.uniform(.08, .22)


# ---------------------------------------------------------------- the front
def fronts(new, bouquet):
    r = random.Random(17)
    m = new("Bay")  # One storey of a bay window. The parts below and above it follow
    wide, deep, side = 2.9, .85, .62
    corners = [(0, -wide / 2), (deep, -wide / 2 + side), (deep, wide / 2 - side), (0, wide / 2)]
    for a, b in zip(corners, corners[1:]):
        a, b = Vector((*a, 0)), Vector((*b, 0))
        L, mid, yaw = (b - a).length, (a + b) / 2, math.degrees(math.atan2((b - a).y, (b - a).x)) - 90
        turn = Matrix.Translation(mid) @ Matrix.Rotation(math.radians(yaw), 4, "Z")
        part = type(m)("part")
        n = 3 if L > 1.4 else 1
        for i in range(n):
            o, q = -L / 2 + (i + .5) * L / n, type(m)("pane")
            panes(q, L / n - .12, 1.75, -.02, 1 if n > 1 else 2, 3, (i + n) % 2 == 0, r, curtain="sides")
            take(part, q, Matrix.Translation((0, o, .82)))
        for i in range(n + 1):
            part.box((0, -L / 2 + i * L / n, 1.68), (.13, .13, 1.80), N, "Trim", .02)
        part.box((-.02, 0, .40), (.12, L + .02, .80), N, "Trim", .015)
        for i in range(n):
            part.box((.045, -L / 2 + (i + .5) * L / n, .40), (.03, L / n - .24, .52), (.86, .85, .83), "Trim", .012)
        part.box((.05, 0, .80), (.24, L + .10, .08), N, "Trim", .02)
        part.box((.02, 0, 2.82), (.16, L + .04, .50), N, "Trim", .02)
        part.box((.09, 0, 3.05), (.32, L + .16, .10), N, "Trim", .025)
        take(m, part, turn)
    m.hull((deep / 2, 0, FL / 2), (deep, wide - .5, FL))
    m = new("BayFoot")
    for i in range(5):
        s = 1 - (i / 5) ** 1.6
        m.box((deep * s / 2, 0, -.10 - i * .16), (deep * s + .06, (wide - side) * (.55 + .45 * s), .17), N, "Trim", .04)
    m = new("BayTop")
    top, a, b = Vector((0, 0, .95)), corners[1], corners[2]
    for p, q in zip(corners, corners[1:]):
        p, q = Vector((p[0] * 1.16, p[1] * 1.08, 0)), Vector((q[0] * 1.16, q[1] * 1.08, 0))
        u = (q - p).normalized()
        apex = Vector((0, max(-.7, min(.7, (p.y + q.y) / 2)), .95))
        foot = p + u * (apex - p).dot(u)
        v = (apex - foot).normalized()
        run = (apex - p).dot(u)
        poly = [(0, 0), ((q - p).length, 0), (min((q - p).length, run + (.7 if abs(u.y) > .9 else .02)), (apex - foot).length), (max(0, run - (.7 if abs(u.y) > .9 else .02)), (apex - foot).length)]
        slope(m, p, u, v, poly, r, size=(.17, .24))
        m.box((*((p + q) / 2).xy * .97, -.03), (.16, (q - p).length + .02, .10), N, "Trim", .02, rot=(0, 0, math.degrees(math.atan2(u.y, u.x)) - 90))
    for k in (-1, 1):
        ridge(m, Vector((deep * 1.16, k * b[1] * 1.08, .05)), Vector((0, k * .7, 1.0)), r, .07)
    m.box((.05, 0, .98), (.16, 1.5, .10), COPPER, "Metal", .02)
    m.hull((deep / 2, 0, .3), (deep, wide - .6, .6))
    m = new("Turret")  # A round corner tower, one storey
    R, n = 1.35, 12
    m.cyl((0, 0, 0), (0, 0, FL), R, R, N, "Plaster", 48)
    m.cyl((0, 0, FL - .16), (0, 0, FL), R + .12, R + .16, N, "Concrete", 48)
    m.cyl((0, 0, 0), (0, 0, .12), R + .07, R + .07, N, "Concrete", 48)
    for i in range(6):
        a = i * math.tau / 6 + math.pi / 6
        q = type(m)("w")
        panes(q, .74, 1.7, .06, 2, 3, i % 2, r)
        for k in (-1, 1):
            q.box((.04, k * .44, .85), (.14, .13, 1.78), N, "Concrete", .02)
        q.box((.08, 0, -.05), (.26, 1.06, .10), N, "Concrete", .02)
        q.box((.07, 0, 1.80), (.22, 1.06, .16), N, "Concrete", .02)
        take(m, q, Matrix.Rotation(a, 4, "Z") @ Matrix.Translation((R - .03, 0, .78)))
    m.hull((0, 0, FL / 2), (R * 1.75, R * 1.75, FL))
    m = new("TurretFoot")
    m.lathe((0, 0, -1.5), [(.0, 0), (.14, .02), (.22, .16), (.40, .40), (.80, .80), (1.12, 1.12), (1.44, 1.38), (1.44, 1.50)], N, "Concrete", 48)
    m = new("TurretRoof")
    cone(m, R + .34, 3.5, r)
    m.hull((0, 0, .5), (R * 1.6, R * 1.6, 1.0))
    m.hull((0, 0, 1.5), (R * .9, R * .9, 1.4))
    for name, wide in (("Awning", 3.0), ("AwningLong", 4.6)):  # Striped, with a scalloped edge
        m, n = new(name), int(wide / .30) | 1
        for i in range(n):
            y0, y1 = -wide / 2 + i * wide / n, -wide / 2 + (i + 1) * wide / n
            slot, c = ("Cloth", N) if i % 2 == 0 else ("Trim", (1, .98, .94))
            pts = [Vector((1.25 * t, 0, .62 - .62 * t ** 1.25 - .02)) for t in (k / 6 for k in range(7))]
            for a, b in zip(pts, pts[1:]):
                q = [(a.x, y0, a.z), (a.x, y1, a.z), (b.x, y1, b.z), (b.x, y0, b.z)]
                face(m, q, c, slot, (.4, 0, 1), smooth=True)
                face(m, [(x, y, z - .015) for x, y, z in q], tuple(k * .8 for k in c), slot, (-.4, 0, -1), smooth=True)
            low = [(1.25, y0 + (y1 - y0) * k / 8, -.16 - .07 * math.sin(math.pi * k / 8)) for k in range(9)]
            for x in (1.25, 1.235):
                face(m, [(x, y0, -.02), (x, y1, -.02), *low[::-1]], c, slot, (x - 1.24, 0, 0))
        for k in (-1, 1):
            m.cyl((.02, k * (wide / 2 - .04), -.02), (1.24, k * (wide / 2 - .04), -.03), .014, colour=IRON, seg=8)
        m.cyl((1.235, -wide / 2, -.03), (1.235, wide / 2, -.03), .016, colour=IRON, seg=8)
        tilt(m, (.63, 0, .26), (1.36, wide, .06), pitch=26)


def take(m, part, matrix):
    """Copies one model into another."""
    o, k = len(m.v), len(m.f)
    m.v += [tuple(matrix @ Vector(p)) for p in part.v]
    m.corners.update({i + k: c for i, c in part.corners.items()})
    m.f += [tuple(i + o for i in f) for f in part.f]
    m.c += part.c
    m.s += part.s
    m.smooth += part.smooth


# ---------------------------------------------------------------- roofs
def inside(poly, p, margin=0.0):
    """Whether a point lies in a convex shape."""
    side = 0
    for (x0, y0), (x1, y1) in zip(poly, poly[1:] + poly[:1]):
        L = math.hypot(x1 - x0, y1 - y0)
        if L < .001:
            continue
        d = ((x1 - x0) * (p[1] - y0) - (y1 - y0) * (p[0] - x0)) / L
        if d < -margin:
            return False
    return True


def slope(m, o, u, v, poly, r, size=(.23, .34), slate=False, thick=.09):
    """Tiles over a sloping shape. o is its lower corner, u runs along the eave and v up the slope. poly is in (u, v) metres."""
    n = u.cross(v).normalized()
    if n.z < 0:
        n = -n
    at = lambda s, t, k=0.0: o + u * s + v * t + n * k
    face(m, [at(*p, -.01) for p in poly], (.42, .40, .38), "Sand", n)
    face(m, [at(*p, -thick) for p in poly], (.50, .36, .26), "Wood", -n)
    for p, q in zip(poly, poly[1:] + poly[:1]):
        e = Vector(((q[1] - p[1]), -(q[0] - p[0]))).normalized() if math.hypot(q[0] - p[0], q[1] - p[1]) > .01 else None
        if e:
            face(m, [at(*p, .02), at(*q, .02), at(*q, -thick), at(*p, -thick)], (.52, .38, .28), "Wood", u * e.x + v * e.y)
    across, up = size
    top, wide = max(p[1] for p in poly), max(p[0] for p in poly)
    lo = min(p[0] for p in poly)
    rows, cols = max(1, round(top / up)), max(1, round((wide - lo) / across))
    up, across = top / rows, (wide - lo) / cols
    for i in range(rows):
        shift = across / 2 if slate and i % 2 else 0
        for j in range(-1 if shift else 0, cols):
            s, t = lo + (j + .5) * across + shift, i * up
            if not inside(poly, (s, t + up * .55), .02):
                continue
            c = grey(r, .78, 1.0, .035)
            k = r.random()
            if k < .10:
                c = tuple(q * .72 for q in c)
            elif k < .16 and i < rows * .5:
                c = (c[0] * .74, c[1] * .80, c[2] * .62)  # A little moss, low down where it is damp
            js, jt, lift = r.uniform(-.008, .008), r.uniform(-.012, .012), r.uniform(0, .010)
            long_ = up * 1.16
            if slate:
                w = across / 2 - .006
                q = [(-w, 0), (-w * .5, -.045), (w * .5, -.045), (w, 0), (w, long_), (-w, long_)]
                a = [at(s + x + js, t + y + jt, .035 + lift - .026 * max(0, y) / long_) for x, y in q]
                b = [at(s + x + js, t + y + jt, .012) for x, y in q[:4]]
                m.add(a, [tuple(range(6))] if n.dot((a[1] - a[0]).cross(a[2] - a[1])) > 0 else [tuple(range(6))[::-1]], c, "Slate")
                for e in range(3):
                    face(m, [a[e], a[e + 1], b[e + 1], b[e]], tuple(q * .8 for q in c), "Slate", -v + u * (e - 1))
                continue
            R = across * .56  # A half-round tile, wider at its lower end
            arc = [k * math.pi / 6 for k in range(7)]
            a = [at(s + js - math.cos(q) * R, t + jt, .012 + lift + math.sin(q) * R * .80) for q in arc]
            b = [at(s + js * .5 - math.cos(q) * R * .82, t + jt + long_, .004 + math.sin(q) * R * .58) for q in arc]
            fs = [(k, k + 1, 8 + k, 7 + k) for k in range(6)]
            if n.dot((a[4] - a[3]).cross(b[3] - a[3])) < 0:
                fs = [f[::-1] for f in fs]
            m.add(a + b, fs, c, "Sand", smooth=True)
            face(m, a, tuple(q * .52 for q in c), "Sand", -v)


def ridge(m, a, b, r, R=.15, slate=False):
    """Cap tiles along a ridge or a hip."""
    a, b = Vector(a), Vector(b)
    n = max(1, round((b - a).length / .36))
    d = (b - a) / n
    for i in range(n):
        c = grey(r, .74, .98, .03)
        m.cyl(a + d * i, a + d * (i + 1.12), R * 1.06, R * .92, c, "Slate" if slate else "Sand", 12)


def cone(m, R, high, r, seg=20):
    """A pointed round roof with a weathercock, or rather a weather fish."""
    rows = 13
    m.cyl((0, 0, -.06), (0, 0, .02), R, R, (.44, .32, .24), "Wood", 48)
    curve = lambda t: R * (1 - t) ** 1.12 + .05
    for i in range(rows):
        t0, t1 = i / rows, min(1, (i + 1.15) / rows)
        n = max(8, int(math.tau * curve(t0) / .24))
        for j in range(n):
            a, w, c = (j + (.5 if i % 2 else 0)) * math.tau / n, math.pi / n * .96, grey(r, .76, 1.0, .03)
            lift = .035 + r.uniform(0, .012)
            q = [((curve(t0) + lift) * math.cos(a + e), (curve(t0) + lift) * math.sin(a + e), t0 * high - .02 * (abs(e) < .001)) for e in (-w, 0, w)]
            q += [((curve(t1) + .008) * math.cos(a + e), (curve(t1) + .008) * math.sin(a + e), t1 * high) for e in (w, -w)]
            face(m, q, c, "Slate", (math.cos(a), math.sin(a), .4))
            face(m, [q[0], q[1], q[2], *((x * .96, y * .96, z) for x, y, z in (q[2], q[0]))], tuple(k * .6 for k in c), "Slate", (0, 0, -1))
    m.lathe((0, 0, high - .12), [(.10, 0), (.12, .10), (.05, .20), (.09, .32), (.03, .44), (.02, .9), (.0, .92)], COPPER, "Metal", 16)
    m.ball((0, 0, high + .98), (.26, .03, .10), (.92, .68, .26), "Metal", 16)
    m.cyl((-.22, 0, high + .98), (-.38, 0, high + .98), .01, .12, (.92, .68, .26), "Metal", 4)


def dormer(m, x, y, z, pitch, r, lit, slate=False, wide=1.5):
    """A window in the roof with a little gable of its own. x, y, z is its foot on the slope, and it looks along +X."""
    q = type(m)("dormer")
    high, back = 1.45, 1.45 / math.tan(math.radians(pitch)) + 1.0
    panes(q, wide - .42, high - .22, .02, 2, 2, lit, r, z0=.14)
    for k in (-1, 1):
        q.box((.0, k * (wide / 2 - .11), high / 2 + .02), (.14, .22, high), N, "Trim", .02)
        face(q, [(0, k * wide / 2, 0), (0, k * wide / 2, high), (-back, k * wide / 2, high), (-back * .98, k * wide / 2, high - .02)], N, "Plaster", (0, k, 0))
    q.box((.03, 0, .07), (.22, wide + .10, .13), N, "Trim", .02)
    q.box((.02, 0, high - .04), (.16, wide, .14), N, "Trim", .02)
    rise = wide / 2 * .92
    face(q, [(.02, -wide / 2, high), (.02, wide / 2, high), (.02, 0, high + rise)], N, "Plaster", (1, 0, 0))
    q.cyl((.0, 0, high + rise * .36), (.05, 0, high + rise * .36), .14, colour=(.12, .16, .20), slot="Glass", seg=20, glow=0)
    q.cyl((.0, 0, high + rise * .36), (.045, 0, high + rise * .36), .185, colour=N, slot="Trim", seg=20)
    L = back + rise / math.tan(math.radians(pitch)) + .15
    s = math.hypot(wide / 2 + .16, rise * (wide / 2 + .16) / (wide / 2))
    for k in (-1, 1):
        o = Vector((.24, k * (wide / 2 + .16), high - .16 * .92 + .05))
        slope(q, o, Vector((-1, 0, 0)), Vector((0, -k * (wide / 2 + .16), rise + .16 * .92)).normalized(), [(0, 0), (L, 0), (L, s), (0, s)], r, size=(.19, .28), slate=slate, thick=.07)
    ridge(q, (.26, 0, high + rise + .08), (.24 - L, 0, high + rise + .08), r, .10, slate)
    take(m, q, Matrix.Translation((x, y, z)))
    m.hull((x - .8, y, z + high * .8), (1.6, wide, high * 1.6))


def chimney(m, x, y, z, high, r, pots=3):
    """Bricks, a stone cap and clay pots. z is where it leaves the roof."""
    wide, deep = .36 + pots * .28, .62
    rows = int(high / .088)
    for i in range(rows):
        for sx, sy, a, b, along in ((1, 0, deep, wide, "y"), (-1, 0, deep, wide, "y"), (0, 1, wide, deep, "x"), (0, -1, wide, deep, "x")):
            n = max(2, round(b / .24))
            for j in range(n):
                p = -b / 2 + (j + .5) * b / n
                size = (.05, b / n - .012, .078) if along == "y" else (b / n - .012, .05, .078)
                at = (x + sx * (deep / 2 - .02), y + p, z + (i + .5) * .088) if along == "y" else (x + p, y + sy * (wide / 2 - .02), z + (i + .5) * .088)
                t = r.uniform(.72, 1.0)
                m.box(at, size, (.68 * t, .36 * t, .28 * t) if i < rows - 4 or i % 2 else (.80 * t, .66 * t, .52 * t), "Rubber", .006)
    m.box((x, y, z + high / 2), (deep - .04, wide - .04, high), (.62, .58, .52), "Concrete", .01)
    m.box((x, y, z + high + .05), (deep + .16, wide + .16, .12), N, "Concrete", .03)
    m.box((x, y, z + high + .13), (deep + .04, wide + .04, .08), N, "Concrete", .025)
    for i in range(pots):
        q = y + (i - (pots - 1) / 2) * .30
        tall = r.uniform(.36, .62)
        m.lathe((x, q, z + high + .15), [(.11, 0), (.12, .05), (.095, .10), (.085, tall - .08), (.12, tall - .04), (.115, tall), (.07, tall), (.06, tall - .15), (.0, tall - .16)], (.76, .42, .28), "Rubber", 18)
    m.hull((x, y, z + high / 2 + .1), (deep, wide, high + .3))


def boards(m, pts, r, x, c=(.96, .95, .93)):
    """Bargeboards along the edge of a gable, in the plane x."""
    for a, b in zip(pts, pts[1:]):
        a, b = Vector((x, *a)), Vector((x, *b))
        d = b - a
        m.box((a + b) / 2, (.07, d.length + .05, .24), c, "Trim", .02, rot=(math.degrees(math.atan2(d.z, d.y)), 0, 0))


def gable_wall(m, half, rise, x, out, r, top=None, kind="Plaster"):
    """The triangle of wall under a gable roof, looking along x. out is 1 or -1."""
    face(m, [(x, -half, 0), (x, half, 0), (x, 0, rise)], N, kind, (out, 0, 0))
    q = type(m)("w")
    panes(q, .84, 1.25, .02, 2, 2, True, r, z0=.7)
    for k in (-1, 1):
        q.box((.04, k * .50, 1.32), (.12, .15, 1.36), N, "Concrete", .02)
    q.box((.07, 0, .64), (.22, 1.24, .10), N, "Concrete", .02)
    q.box((.06, 0, 2.05), (.18, 1.24, .15), N, "Concrete", .02)
    if rise > 3.2:
        q.cyl((.0, 0, 2.75), (.04, 0, 2.75), .24, colour=(.10, .15, .20), slot="Glass", seg=28, glow=0)
        for i in range(12):
            a = i * math.tau / 12
            q.box((.04, .30 * math.cos(a), 2.75 + .30 * math.sin(a)), (.10, .16, .12), grey(r, .88, 1, .01), "Concrete", .012, rot=(math.degrees(a) + 90, 0, 0))
    take(m, q, Matrix.Translation((x, 0, 0)) @ Matrix.Rotation(0 if out > 0 else math.pi, 4, "Z"))


def gutter(m, a, b):
    a, b = Vector(a), Vector(b)
    m.cyl(a, b, .075, colour=(.34, .37, .36), seg=12)
    n = max(1, int((b - a).length / 1.0))
    for i in range(n + 1):
        p = a.lerp(b, i / n)
        m.box(p + Vector((0, 0, .02)), (.17, .03, .17) if abs((b - a).y) > .5 else (.03, .17, .17), (.28, .30, .30), "Metal", .01)


def roofs(new):
    tan, cos, sin = math.tan(math.radians(PITCH)), math.cos(math.radians(PITCH)), math.sin(math.radians(PITCH))
    D = 12.0
    for w in (8, 10, 12, 14):
        # The ridge runs along the street, with dormers looking out over it
        r, m = random.Random(w), new(f"RoofLong{w}")
        half, rise = D / 2, D / 2 * tan
        low, L = -EAVE * tan, w + .5
        for k in (1, -1):  # The front slope, then the back
            o = Vector((EAVE if k > 0 else -D - EAVE, -L / 2, low + .10))
            long_ = (half + EAVE) / cos
            slope(m, o, Vector((0, 1, 0)), Vector((-k * cos, 0, sin)), [(0, 0), (L, 0), (L, long_), (0, long_)], r)
            tilt(m, (-half + k * (half + EAVE) / 2, 0, (rise + low) / 2 + .06), (long_, L, .24), pitch=k * PITCH)
            gutter(m, (o.x + k * .05, -L / 2, low + .10), (o.x + k * .05, L / 2, low + .10))
            m.box((o.x - k * .20, 0, low + .06), (.36, L - .1, .08), N, "Trim", .01)
        ridge(m, (-half, -L / 2 - .05, rise + .14), (-half, L / 2 + .05, rise + .14), r)
        for k in (-1, 1):
            q = type(m)("g")
            gable_wall(q, half, rise - .02, w / 2 - .02, 1, r)
            boards(q, [(-half - EAVE, low), (0, rise + .06)], r, L / 2 + .02)
            boards(q, [(0, rise + .06), (half + EAVE, low)], r, L / 2 + .02)
            take(m, q, Matrix.Translation((-half, 0, 0)) @ Matrix.Rotation(k * math.pi / 2, 4, "Z"))
            for i in range(5):
                m.hull((-half, k * (w / 2 - .15), (i + .5) * rise / 5), ((1 - (i + .5) / 5) * D, .3, rise / 5))
        n = {8: 1, 10: 2, 12: 2, 14: 3}[w]
        for i in range(n):
            dormer(m, -1.15, (i - (n - 1) / 2) * (w / n if n > 1 else 0), 1.15 * tan - .05, PITCH, r, i % 2 == 0)
        chimney(m, -half - .9, -w / 2 + 1.0, rise - 1.6, 2.9, r)
        if w > 9:
            chimney(m, -half - 2.6, w / 2 - 1.2, rise - 2.8, 3.4, r, 2)

        # The gable looks at the street
        if w < 13:
            r, m = random.Random(w + 50), new(f"RoofGable{w}")
            half = w / 2
            pitch = 44 if w < 11 else 40
            tg, cg, sg = math.tan(math.radians(pitch)), math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
            rise, low, L = half * tg, -EAVE * tg, D + .45
            for k in (-1, 1):
                o = Vector((-D - .2, k * (half + EAVE), low + .10))
                long_ = (half + EAVE) / cg
                slope(m, o, Vector((1, 0, 0)), Vector((0, -k * cg, sg)), [(0, 0), (L, 0), (L, long_), (0, long_)], r)
                tilt(m, (o.x + L / 2, k * (half + EAVE) / 2, (rise + low) / 2 + .06), (L, long_, .24), roll=-k * pitch)
                gutter(m, (o.x, o.y + k * .05, low + .10), (o.x + L, o.y + k * .05, low + .10))
                m.box((o.x + L / 2, o.y - k * .20, low + .06), (L - .1, .36, .08), N, "Trim", .01)
            ridge(m, (-D - .25, 0, rise + .14), (.28, 0, rise + .14), r)
            for x, out in ((-.02, 1), (-D + .02, -1)):
                gable_wall(m, half, rise - .02, x, out, r)
                for i in range(5):
                    m.hull((x - out * .15, 0, (i + .5) * rise / 5), (.3, (1 - (i + .5) / 5) * w, rise / 5))
            boards(m, [(-half - EAVE, low), (0, rise + .06)], r, .26)
            boards(m, [(0, rise + .06), (half + EAVE, low)], r, .26)
            m.box((.30, 0, rise - .10), (.07, .10, .9), N, "Trim", .02)
            chimney(m, -D * .62, half * .42, rise * .58 - .3, 2.7, r)
            chimney(m, -D * .30, -half * .36, rise * .64 - .3, 2.2, r, 2)
            m = new(f"StepGable{w}")  # Stands in front of the gable, like the old merchants' houses
            n = 5
            for i in range(n):
                y0 = half + .12 - i * (half - .45) / n
                z1 = (i + 1) * (rise + .55) / n
                m.box((-.02, 0, z1 - (rise + .55) / n / 2 - .001 * i), (.34, y0 * 2, (rise + .55) / n), N, "Plaster", .01, solid=True)
                for k in (-1, 1):
                    m.box((.0, k * (y0 - .30), z1 + .05), (.50, .72, .12), N, "Concrete", .03)
            m.box((0, 0, rise + .70), (.50, 1.05, .14), N, "Concrete", .03)
            m.lathe((0, 0, rise + .76), [(.16, 0), (.18, .06), (.07, .14), (.20, .34), (.17, .50), (.05, .62), (.0, .74)], N, "Concrete", 20)
            q = type(m)("w")
            panes(q, .84, 1.25, .02, 2, 2, True, r, z0=.6)
            for k in (-1, 1):
                q.box((.04, k * .50, 1.22), (.12, .15, 1.36), N, "Concrete", .02)
                q.box((.05, k * half * .52, .95), (.10, .52, .70), N, "Concrete", .02)
                q.box((.07, k * half * .52, .95), (.08, .38, .56), (.14, .17, .20), "Glass", .01, glow=0)
            q.box((.07, 0, .54), (.22, 1.24, .10), N, "Concrete", .02)
            q.box((.06, 0, 1.95), (.18, 1.24, .15), N, "Concrete", .02)
            for i in range(14):
                a = i * math.tau / 14
                q.box((.03, .36 * math.cos(a), rise * .72 + .36 * math.sin(a)), (.10, .17, .13), grey(r, .88, 1, .01), "Concrete", .012, rot=(math.degrees(a) + 90, 0, 0))
            q.cyl((.0, 0, rise * .72), (.03, 0, rise * .72), .30, colour=(.12, .16, .20), slot="Glass", seg=28, glow=0)
            take(m, q, Matrix.Translation((.15, 0, 0)))
            m = new(f"BellGable{w}")  # The same with a curved outline
            prof = [(half + .12, 0), (half + .12, .35), (half * .86, .50), (half * .72, rise * .30), (half * .56, rise * .52), (half * .50, rise * .66), (half * .34, rise * .74), (half * .30, rise * .92), (half * .24, rise * 1.04), (half * .12, rise * 1.12), (0, rise * 1.15)]
            fine = []
            for i in range(len(prof) - 1):
                a, b, c, d = (Vector(prof[min(max(k, 0), len(prof) - 1)]) for k in (i - 1, i, i + 1, i + 2))
                fine += [.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) for t in (j / 5 for j in range(5))]
            fine.append(Vector(prof[-1]))
            for a, b in zip(fine, fine[1:]):
                if b.y <= a.y:
                    continue
                for x, out in ((.14, 1), (-.16, -1)):
                    face(m, [(x, -a.x, a.y), (x, a.x, a.y), (x, b.x, b.y), (x, -b.x, b.y)], N, "Plaster", (out, 0, 0))
                for k in (-1, 1):
                    p, d = Vector((-.01, k * (a.x + b.x) / 2, (a.y + b.y) / 2)), Vector((k * (b.x - a.x), b.y - a.y))
                    m.box(p, (.46, d.length + .04, .13), N, "Concrete", .02, rot=(math.degrees(math.atan2(d.y, d.x)), 0, 0))
            for i in range(5):
                z = (i + .5) * rise * 1.1 / 5
                y = next((a.x for a in fine if a.y >= z), .4)
                m.hull((0, 0, z), (.34, y * 2, rise * 1.1 / 5))
            m.lathe((0, 0, rise * 1.15), [(.16, 0), (.18, .06), (.07, .14), (.20, .34), (.17, .50), (.05, .62), (.0, .74)], N, "Concrete", 20)
            take(m, q, Matrix.Translation((.15, 0, 0)))

        # Four slopes to a short ridge
        r, m = random.Random(w + 90), new(f"RoofHip{w}")
        a, b = D / 2 + EAVE, w / 2 + EAVE
        short = min(a, b)
        rise, low = short * tan - EAVE * tan, -EAVE * tan
        C = Vector((-D / 2, 0, 0))
        for turn in range(4):
            along, out = (b, a) if turn % 2 == 0 else (a, b)  # Half the eave, and how far it is from the middle
            M = Matrix.Translation(C) @ Matrix.Rotation(turn * math.pi / 2, 4, "Z")
            q = type(m)("s")
            long_ = short / cos
            flat = max(0, along - short)
            slope(q, Vector((out, -along, low + .10)), Vector((0, 1, 0)), Vector((-cos, 0, sin)), [(0, 0), (2 * along, 0), (along + flat, long_), (along - flat, long_)], r)
            gutter(q, (out + .05, -along, low + .10), (out + .05, along, low + .10))
            q.box((out - .20, 0, low + .06), (.36, 2 * along - .1, .08), N, "Trim", .01)
            ridge(q, (out, along, low + .16), (out - short, flat, rise + .16), r, .13)
            take(m, q, M)
            for i in range(4):
                t = (i + .5) / 4
                p = M @ Vector((out - short * t, 0, low + short * tan * t + .06))
                size = (long_ / 4 + .05, 2 * (along - short * t), .24)
                yaw = turn * 90
                tilt(m, tuple(p), size, pitch=PITCH, yaw=yaw)
        if a > b:
            ridge(m, (-D / 2 - (a - b) - .1, 0, rise + .16), (-D / 2 + (a - b) + .1, 0, rise + .16), r)
        elif b > a:
            ridge(m, (-D / 2, -(b - a) - .1, rise + .16), (-D / 2, b - a + .1, rise + .16), r)
        for e in (-1, 1):
            p = (-D / 2 + e * max(0, a - b), e * 0 if a >= b else e * (b - a), rise + .20)
            m.lathe(p, [(.12, 0), (.14, .08), (.05, .20), (.12, .36), (.04, .52), (.0, .86)], (.80, .46, .32), "Rubber", 16)
        n = 1 if w < 11 else 2
        for i in range(n):
            dormer(m, -1.05, (i - (n - 1) / 2) * w * .42, 1.05 * tan - .05, PITCH, r, i % 2 == 0)
        chimney(m, -D * .66, w * .20, rise * .62, 2.4, r, 4)

        # Steep slates with a deck on top, as in the tall streets
        r, m = random.Random(w + 130), new(f"RoofMansard{w}")
        high, lean = 2.7, .74
        ang = math.degrees(math.atan2(high, lean))
        ca, sa = math.cos(math.radians(ang)), math.sin(math.radians(ang))
        long_ = high / sa
        for turn in range(4):
            along, out = (w / 2, D / 2) if turn % 2 == 0 else (D / 2, w / 2)
            M = Matrix.Translation(C) @ Matrix.Rotation(turn * math.pi / 2, 4, "Z")
            q = type(m)("s")
            slope(q, Vector((out + .02, -along - .02, .14)), Vector((0, 1, 0)), Vector((-ca, 0, sa)), [(0, 0), (2 * along + .04, 0), (2 * along + .04 - lean, long_), (lean, long_)], r, size=(.26, .24), slate=True)
            q.box((out + .13, 0, .02), (.44, 2 * along + .70, .16), N, "Concrete", .03)
            q.box((out + .06, 0, -.14), (.26, 2 * along + .36, .18), N, "Concrete", .03)
            for i in range(int(2 * along / .62)):
                q.box((out + .16, -along + (i + .5) * 2 * along / int(2 * along / .62), -.12), (.26, .16, .17), N, "Concrete", .03)
            q.box((out - lean + .02, 0, high + .16), (.40, 2 * (along - lean) + .44, .20), N, "Concrete", .04)
            ridge(q, (out + .02, along + .02, .16), (out - lean, along - lean, high + .16), r, .09, True)
            many = {8: 2, 10: 3, 12: 3, 14: 4}[w] if turn == 0 else 3 if turn % 2 else 2
            for i in range(many):  # Dormers all round
                y = (i - (many - 1) / 2) * 2 * (along - .6) / many
                p = type(m)("d")
                panes(p, .92, 1.5, .02, 2, 3, (i + turn) % 3 == 0, r, z0=.12)
                for k in (-1, 1):
                    p.box((.0, k * .57, .88), (.16, .24, 1.66), N, "Trim", .02)
                    p.box((-.42, k * .66, .88), (.90, .06, 1.62), N, "Plaster", .01)
                p.box((.06, 0, .05), (.30, 1.52, .12), N, "Trim", .02)
                arc = [k * math.pi / 10 for k in range(11)]
                for e0, e1 in zip(arc, arc[1:]):  # A curved lead cap
                    ring = [(.16, -.78 * math.cos(e), 1.68 + .36 * math.sin(e)) for e in (e0, e1)]
                    back = [(-.95, y_, z_) for _, y_, z_ in ring]
                    face(p, [ring[0], ring[1], back[1], back[0]], (.46, .50, .53), "Metal", (0, -math.cos((e0 + e1) / 2), math.sin((e0 + e1) / 2)), smooth=True)
                    face(p, [(.10, 0, 1.68), (.10, *ring[0][1:]), (.10, *ring[1][1:])], N, "Trim", (1, 0, 0))
                p.box((.10, 0, 1.70), (.16, 1.58, .10), N, "Trim", .02)
                take(q, p, Matrix.Translation((out + .05, y, .22)))
            take(m, q, M)
        m.box((-D / 2, 0, high + .02), (D - 2 * lean, w - 2 * lean, .10), (.45, .43, .42), "Roof")
        steps = 3
        for i in range(steps):  # Steep enough for a cat to climb straight on
            s = lean * i / steps
            m.hull((-D / 2, 0, (i + .5) * (high + .2) / steps), (D - 2 * s, w - 2 * s, (high + .2) / steps))
        chimney(m, -D * .62, w / 2 - 1.5, high, 1.9, r, 4)
        chimney(m, -D * .35, -w / 2 + 1.5, high, 1.6, r)

        # For flat roofs: a tiled skirt that leans on the front, with the deck behind it
        r, m = random.Random(w + 170), new(f"RoofSkirt{w}")
        depth, tg = 1.25, math.tan(math.radians(43))
        L = w + .5
        long_ = (depth + EAVE) / math.cos(math.radians(43))
        slope(m, Vector((EAVE, -L / 2, -EAVE * tg + .10)), Vector((0, 1, 0)), Vector((-math.cos(math.radians(43)), 0, math.sin(math.radians(43)))), [(0, 0), (L, 0), (L, long_), (0, long_)], r)
        gutter(m, (EAVE + .05, -L / 2, -EAVE * tg + .10), (EAVE + .05, L / 2, -EAVE * tg + .10))
        ridge(m, (-depth, -L / 2, depth * tg + .14), (-depth, L / 2, depth * tg + .14), r)
        m.box((-depth - .06, 0, depth * tg / 2), (.12, w, depth * tg + .1), N, "Plaster", .01)
        for k in (-1, 1):
            face(m, [(0, k * (w / 2 - .01), 0), (-depth, k * (w / 2 - .01), 0), (-depth, k * (w / 2 - .01), depth * tg)], N, "Plaster", (0, k, 0))
        tilt(m, ((EAVE - depth) / 2, 0, (depth - EAVE) * tg / 2 + .02), (long_, L, .24), pitch=43)
        m.hull((-depth - .06, 0, depth * tg / 2), (.14, w, depth * tg))


# ---------------------------------------------------------------- the edge of a flat roof, and what stands on it
def tops(new, foliage, bouquet):
    r = random.Random(23)

    def ledge(m):  # The same ledge as crown() in make_city.py, which a cat can swing over
        m.hull((-.04, 0, .21), (.52, W, .62))
    m = new("Cornice")
    m.box((-.06, 0, .20), (.24, W, .60), N, "Plaster", .01)
    m.box((.06, 0, .46), (.50, W, .12), N, "Concrete", .03)
    m.box((-.06, 0, .55), (.38, W, .08), N, "Concrete", .025)
    m.box((.05, 0, .02), (.22, W, .14), N, "Concrete", .03)
    for i in range(7):
        y = -W / 2 + (i + .5) * W / 7
        m.box((.13, y, .31), (.28, .15, .18), N, "Concrete", .035)
        m.box((.10, y, .16), (.14, .13, .14), N, "Concrete", .035)
    for i in range(20):
        m.box((.085, -W / 2 + (i + .5) * W / 20, -.09), (.09, .07, .07), N, "Concrete", .01)
    ledge(m)
    m = new("CorniceBrick")
    for i in range(7):
        out = (.0, .03, .06, .06, .10, .10, .13)[i]
        for j in range(12):
            if i in (2, 3) and j % 2:
                continue
            m.box((out - .10, -W / 2 + (j + .5) * W / 12, -.10 + (i + .5) * .088), (.24, W / 12 - .010, .078), grey(r, .74, 1, .02), "Plaster", .007)
    m.box((-.10, 0, .18), (.18, W, .60), (.74, .72, .68), "Concrete", .005)
    m.box((-.05, 0, .54), (.46, W, .09), N, "Concrete", .025)
    ledge(m)
    m = new("CorniceDeco")
    m.box((-.08, 0, .20), (.26, W, .64), N, "Plaster", .02)
    for z, x in ((.0, .10), (.16, .06), (.32, .06)):
        m.box((x - .06, 0, z), (.24, W, .07), N, "Concrete", .02)
    m.box((-.02, 0, .52), (.44, W, .10), N, "Concrete", .04)
    for i in range(4):
        m.box((.07, -W / 2 + (i + .5) * W / 4, .24), (.08, .34, .26), N, "Trim", .05)
    ledge(m)
    m = new("Balustrade")
    m.box((.05, 0, -.02), (.34, W, .14), N, "Concrete", .03)
    m.box((-.04, 0, .11), (.34, W, .10), N, "Concrete", .02)
    m.box((-.04, 0, .51), (.36, W, .10), N, "Concrete", .025)
    for i in range(12):
        m.lathe((-.04, -W / 2 + (i + .5) * W / 12, .15), [(.05, 0), (.05, .03), (.035, .05), (.065, .13), (.05, .20), (.03, .26), (.05, .30), (.05, .32)], N, "Concrete", 10)
    ledge(m)
    m = new("CornerPost")
    m.box((-.04, -.04, .24), (.62, .62, .84), N, "Concrete", .04)
    m.box((-.04, -.04, .70), (.74, .74, .12), N, "Concrete", .035)
    m.hull((-.04, -.04, .30), (.62, .62, .80))
    for name in ("Urn", "Ball"):
        m = new("Post" + name)
        if name == "Urn":
            m.lathe((0, 0, 0), [(.20, 0), (.20, .05), (.08, .11), (.10, .18), (.27, .34), (.30, .50), (.35, .55), (.33, .58), (.0, .56)], N, "Concrete", 28)
            bouquet(m, 0, 0, .66, .4, r)
        else:
            m.lathe((0, 0, 0), [(.20, 0), (.20, .05), (.09, .10), (.10, .16)], N, "Concrete", 24)
            m.ball((0, 0, .38), .25, N, "Concrete", 28)
    m = new("Pediment")  # Raises the middle of a front
    for i, (y, z) in enumerate(((1.75, .55), (1.30, 1.0), (.80, 1.35))):
        m.box((-.10, 0, z / 2), (.34 - i * .02, y * 2, z), N, "Plaster", .02)
        m.box((-.08, 0, z), (.48, y * 2 + .16, .11), N, "Concrete", .03)
    m.cyl((.05, 0, .78), (.12, 0, .78), .36, colour=N, slot="Concrete", seg=36)
    for k in (-1, 1):  # A cat's head in relief
        m.cyl((.12, k * .14, .92), (.15, k * .20, 1.12), .10, .01, N, "Concrete", 12)
    m.ball((.12, 0, .78), (.07, .23, .20), N, "Concrete", 24)
    m.hull((-.10, 0, .5), (.34, 3.5, 1.0))
    m = new("Dome")
    m.cyl((0, 0, 0), (0, 0, 1.3), 1.5, colour=N, slot="Plaster", seg=48)
    for i in range(8):
        a = i * math.tau / 8
        q = type(m)("w")
        q.box((.03, 0, .68), (.10, .52, .92), (.10, .15, .20), "Glass", .01, glow=.8 * (i % 2))
        q.box((.05, 0, .16), (.18, .70, .10), N, "Concrete", .02)
        for k in (-1, 1):
            q.box((.05, k * .30, .68), (.12, .10, 1.0), N, "Concrete", .02)
        take(m, q, Matrix.Rotation(a, 4, "Z") @ Matrix.Translation((1.46, 0, 0)))
    m.cyl((0, 0, 1.3), (0, 0, 1.46), 1.66, 1.70, N, "Concrete", 48)
    m.lathe((0, 0, 1.46), [(1.58, 0), (1.62, .30), (1.50, .75), (1.18, 1.25), (.70, 1.62), (.30, 1.80), (.22, 1.95), (.30, 2.05), (.30, 2.35), (.12, 2.55), (.03, 2.75), (.02, 3.3), (0, 3.32)], N, "Slate", 48)
    for i in range(16):
        a = i * math.tau / 16
        for (R0, z0), (R1, z1) in zip(((1.63, .0), (1.65, .30), (1.53, .75), (1.21, 1.25)), ((1.65, .30), (1.53, .75), (1.21, 1.25), (.72, 1.63))):
            m.cyl((R0 * math.cos(a), R0 * math.sin(a), 1.46 + z0), (R1 * math.cos(a), R1 * math.sin(a), 1.46 + z1), .03, colour=(.84, .83, .81), slot="Slate", seg=6)
    m.ball((0, 0, 4.8), .12, (.92, .68, .26), "Metal", 16)
    m.hull((0, 0, .75), (2.6, 2.6, 1.5))
    m.hull((0, 0, 2.1), (1.9, 1.9, 1.4))
    # On the deck
    m = new("StairHut")
    m.box((0, 0, 1.12), (2.2, 2.4, 2.25), N, "PlasterWorn", .02)
    m.box((1.12, .25, .98), (.08, 1.0, 1.90), N, "Paint", .02)
    m.box((1.10, .25, .98), (.06, 1.2, 2.06), N, "Trim", .02)
    m.ball((1.18, -.10, .95), .035, (.93, .70, .28), "Metal", 10)
    m.cyl((1.12, -.72, 1.75), (1.30, -.72, 1.70), .07, .11, (1, .82, .54), "Lamp", 14)
    m.hull((0, 0, 1.15), (2.2, 2.4, 2.3))
    slope(m, Vector((1.45, -1.45, 2.18)), Vector((0, 1, 0)), Vector((-1, 0, .34)).normalized(), [(0, 0), (2.9, 0), (2.9, 3.05), (0, 3.05)], r)
    m.box((-1.05, 0, 2.55), (.12, 2.3, .80), N, "PlasterWorn", .01)
    for k in (-1, 1):
        face(m, [(1.08, k * 1.19, 2.2), (-1.09, k * 1.19, 2.2), (-1.09, k * 1.19, 2.96)], N, "PlasterWorn", (0, k, 0))
    m = new("WaterTower")
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.box((sx * .80, sy * .80, 1.15), (.14, .14, 2.3), (.34, .24, .17), "Wood", .02)
        m.box((sx * .80, 0, 1.2), (.05, 2.25, .10), (.34, .24, .17), "Wood", .01, rot=(45, 0, 0))
        m.box((0, sx * .80, 1.2), (2.25, .05, .10), (.34, .24, .17), "Wood", .01, rot=(0, 45, 0))
        m.box((sx * .80, 0, 2.25), (.16, 2.2, .18), (.34, .24, .17), "Wood", .02)
    for i in range(8):
        m.box((0, -1.05 + i * .30, 2.38), (2.3, .28, .07), (.46, .33, .23), "Wood", .01)
    R, n = 1.12, 30
    for i in range(n):  # Staves
        a = i * math.tau / n
        t = r.uniform(.78, 1.08)
        m.box((R * math.cos(a), R * math.sin(a), 3.55), (.07, math.tau * R / n + .004, 2.25 + r.uniform(-.03, .03)), (.52 * t, .36 * t, .25 * t), "Wood", .012, yaw=math.degrees(a))
    for z in (2.62, 3.1, 3.65, 4.25):
        m.cyl((0, 0, z), (0, 0, z + .05), R + .05, colour=(.24, .24, .25), seg=40)
    cone_ = [(R + .22, 0), (R + .10, .16), (.60, .72), (.10, 1.12), (.0, 1.16)]
    m.lathe((0, 0, 4.62), cone_, (.42, .45, .46), "Metal", 32)
    m.cyl((.3, .3, 0), (.3, .3, 2.4), .07, colour=(.30, .32, .33), seg=12)
    m.hull((0, 0, 1.2), (1.75, 1.75, 2.4))
    m.hull((0, 0, 3.8), (2.1, 2.1, 2.8))
    m = new("Skylight")
    m.box((0, 0, .18), (1.7, 2.5, .36), N, "Concrete", .03)
    for k in (-1, 1):
        q = [(k * .78, -1.18, .36), (k * .78, 1.18, .36), (0, 1.18, .98), (0, -1.18, .98)]
        face(m, q, (1, .80, .50), "Glass", (k, 0, 1), glow=.9)
        for i in range(6):
            y = -1.18 + i * 2.36 / 5
            m.cyl((k * .79, y, .37), (0, y, .99), .025, colour=(.30, .36, .34), seg=6)
        face(m, [(-.78, k * 1.18, .36), (.78, k * 1.18, .36), (0, k * 1.18, .98)], (1, .80, .50), "Glass", (0, k, 0), glow=.9)
    m.cyl((0, -1.25, .99), (0, 1.25, .99), .04, colour=(.30, .36, .34), seg=8)
    m.hull((0, 0, .35), (1.7, 2.5, .70))
    m = new("Pergola")  # Vines, a table and somewhere to sit
    wood = (.50, .35, .24)
    for x in (-1.3, 1.3):
        for y in (-1.6, 1.6):
            m.box((x, y, 1.15), (.13, .13, 2.3), wood, "Wood", .015)
            m.lathe((x + .28, y, 0), [(.0, 0), (.14, 0), (.20, .30), (.22, .34), (.17, .33), (.0, .30)], (.74, .42, .30), "Rubber", 18)
        m.box((x, 0, 2.32), (.10, 3.7, .16), wood, "Wood", .015)
    for i in range(9):
        m.box((0, -1.68 + i * .42, 2.44), (3.2, .07, .12), wood, "Wood", .01)
    q = random.Random(5)
    blobs = [(Vector((q.uniform(-1.5, 1.5), q.uniform(-1.8, 1.8), 2.55 + q.uniform(-.05, .15))), q.uniform(.22, .38)) for _ in range(24)]
    blobs += [(Vector((1.3 + q.uniform(-.1, .1), k * 1.6 + q.uniform(-.1, .1), .5 + j * .3)), .17) for k in (-1, 1) for j in range(7)]
    foliage(m, blobs, Vector((0, 0, 1.8)), ((.18, .34, .14), (.46, .60, .26)), 5200, .13, q, ([(.62, .42, .86), (.80, .62, .95)], .16))
    m.cyl((0, 0, .70), (0, 0, .75), .50, colour=N, slot="Paint", seg=32)
    m.cyl((0, 0, 0), (0, 0, .70), .035, colour=IRON, seg=10)
    m.cyl((0, 0, 0), (0, 0, .03), .26, colour=IRON, seg=20)
    for k in (-1, 1):
        m.box((0, k * .95, .42), (.44, .42, .05), wood, "Wood", .01)
        m.box((0, k * 1.14, .72), (.44, .05, .55), wood, "Wood", .01)
        for e in (-.18, .18):
            m.box((e, k * .80, .20), (.04, .04, .40), wood, "Wood", .005)
            m.box((e, k * 1.13, .20), (.04, .04, .40), wood, "Wood", .005)
    m.hull((0, 0, 2.45), (3.0, 3.6, .30))
    m = new("Greenhouse")
    m.box((0, 0, .25), (2.4, 3.2, .50), (.66, .38, .30), "Rubber", .02)
    green = (.86, .87, .84)
    for k in (-1, 1):
        for i in range(6):
            y = -1.55 + i * .62
            m.box((k * 1.15, y, 1.15), (.05, .05, 1.3), green, "Trim", .008)
            m.cyl((k * 1.15, y, 1.80), (0, y, 2.55), .026, colour=green, slot="Trim", seg=6)
        for z in (.52, 1.15, 1.80):
            m.box((k * 1.15, 0, z), (.05, 3.2, .05), green, "Trim", .008)
        for x in (-.6, 0, .6):
            m.box((x, k * 1.55, 1.35), (.05, .05, 1.7 if x == 0 else 1.45), green, "Trim", .008)
        for z in (.52, 1.80):
            m.box((0, k * 1.55, z), (2.35, .05, .05), green, "Trim", .008)
    m.cyl((0, -1.6, 2.56), (0, 1.6, 2.56), .035, colour=green, slot="Trim", seg=8)
    blobs = [(Vector((q.uniform(-.8, .8), q.uniform(-1.2, 1.2), q.uniform(.6, 1.5))), q.uniform(.2, .36)) for _ in range(16)]
    foliage(m, blobs, Vector((0, 0, .5)), ((.20, .40, .16), (.46, .66, .28)), 1900, .16, q, ([(.92, .28, .22), (.98, .72, .24)], .12))
    m.hull((0, 0, 1.0), (2.4, 3.2, 2.0))
    m = new("RoofBed")
    m.box((0, 0, .20), (.70, 2.2, .40), wood, "Wood", .02)
    m.box((0, 0, .40), (.62, 2.1, .03), (.22, .15, .10), "Rubber", .005)
    blobs = [(Vector((q.uniform(-.2, .2), -.95 + i * .19, .52 + q.uniform(0, .25))), q.uniform(.14, .24)) for i in range(11)]
    foliage(m, blobs, Vector((0, 0, .2)), ((.22, .42, .18), (.48, .66, .30)), 1100, .12, q, ([(.95, .45, .40), (.98, .82, .36), (.94, .90, .94)], .25))
    m.hull((0, 0, .21), (.70, 2.2, .42))
    m = new("Aerial")
    m.cyl((0, 0, 0), (0, 0, 2.9), .024, colour=(.55, .57, .58), seg=8)
    m.box((0, 0, 2.55), (1.5, .02, .02), (.60, .62, .63), "Metal", .003)
    for i in range(8):
        m.box((-.7 + i * .2, 0, 2.55), (.012, .95 - i * .08, .012), (.60, .62, .63), "Metal", .002)
    m.cyl((0, 0, 1.6), (.28, 0, 1.7), .012, colour=(.55, .57, .58), seg=6)
    m.lathe((0, 0, 0), [(.20, 0), (.16, .10), (.04, .14)], (.40, .41, .42), "Metal", 14)
    m = new("ChimneyA")
    chimney(m, 0, 0, 0, 1.9, r, 3)
    m = new("ChimneyB")
    chimney(m, 0, 0, 0, 2.6, r, 5)


# ---------------------------------------------------------------- words and pictures
SHOPS = ["LITTER & SONS", "CAFE PAWS", "YARN BARN", "FISH & CO", "NINE LIVES INSURANCE", "LOBBY", "THE SCRATCH CLUB", "RAW DEAL", "CLAW & ORDER LLP",
         "HARBOUR BAKERY", "THE TIN OPENER", "WHISKER & BLADE", "MOUSE & MORTAR", "NAPTIME BOOKS", "THE SALTY PAW", "STITCH & TAIL", "CATNIP APOTHECARY", "PURL & CO",
         "THE LAST SARDINE", "FELINE FINE WINES", "HISS & HERS", "MILK ROUND", "SCALES & TAILS", "OLD ROPE CHANDLERY"]
NEONS = {"MEOWTEL": (.20, .95, .90), "PURR": (1, .30, .62), "SUSHI": (1, .42, .22), "JAZZ": (1, .72, .20), "TUNA": (.30, .80, 1), "CINEMA": (1, .28, .30), "ROOMS": (.50, 1, .60), "NAPS": (.80, .50, 1),
         "ARCADE": (.30, .90, 1), "MILK": (1, .50, .72)}
ADS = {"AdTonic": (("DR. MITTENS'", "TUNA TONIC", "FOR DROOPY WHISKERS"), (.16, .34, .36), (.94, .86, .68), "bottle"),
       "AdSardine": (("CAPTAIN BRISTLE", "SARDINES", "A TIN A DAY"), (.62, .20, .16), (.95, .86, .66), "fish"),
       "AdSoap": (("NOBODY LIKES", "MOPPET'S SOAP", "BUT IT WORKS"), (.86, .74, .48), (.20, .28, .38), "drop"),
       "AdMilk": (("ASK FOR", "HALF MOON MILK", "WARM"), (.20, .26, .44), (.94, .90, .80), "moon")}


def lettering(new):
    for i, name in enumerate(SHOPS):  # A carved board over the shop
        m = new(f"Sign{i}")
        r = random.Random(name)
        bg, ink = r.choice([((.12, .24, .23), (.96, .82, .46)), ((.20, .12, .11), (.96, .86, .66)), ((.14, .18, .30), (.96, .90, .78)), ((.93, .87, .74), (.52, .14, .14)), ((.44, .13, .15), (.97, .88, .70)), ((.92, .88, .78), (.13, .28, .28))])
        w = m.text(name, (.115, 0, .02), .40, ink, "Paint", .018)
        w = max(2.4, w + .7)
        m.box((.05, 0, 0), (.10, w, .62), bg, "Rubber", .03)
        for k in (-1, 1):
            m.box((.085, 0, k * .265), (.06, w - .10, .035), ink, "Paint", .01)
            m.box((.085, k * (w / 2 - .07), 0), (.06, .035, .53), ink, "Paint", .01)
        for y in (-w * .3, w * .3):  # Little lamps that lean over it
            m.cyl((.05, y, .31), (.30, y, .46), .012, colour=IRON, seg=6)
            m.cyl((.30, y, .47), (.33, y, .40), .035, .075, IRON, "Metal", 14)
            m.ball((.325, y, .405), .045, (1, .84, .58), "Lamp", 10)
    for name, c in NEONS.items():  # Upright, seen from along the street
        m = new("Neon" + name)
        h = .60 * len(name) + .5
        m.box((.72, 0, h / 2), (.86, .16, h), (.13, .14, .18), "Metal", .04)
        for e in (.28, 1.16):
            m.box((e, 0, h / 2), (.03, .20, h + .06), c, "Neon", .01)
        for z in (-.02, h + .02):
            m.box((.72, 0, z), (.90, .20, .03), c, "Neon", .01)
        for i, ch in enumerate(name):
            for y, yaw in ((.10, 180), (-.10, 0)):
                m.text(ch, (.72, y, h - .55 - .60 * i), .58, (1, .96, .88), "Neon", .02, yaw)
        for z in (.4, h - .4):
            m.box((.15, 0, z), (.32, .06, .06), IRON, "Metal", .01)
        m.hull((.72, 0, h / 2), (.9, .2, h))
    for name in ("Fish", "Cup", "Yarn", "Bone", "Anchor", "Moon"):  # Hanging signs for those who cannot read
        m = new("Hang" + name)
        r = random.Random(name)
        m.cyl((0, 0, 1.0), (1.02, 0, 1.0), .018, colour=IRON, seg=8)
        m.cyl((0, 0, .62), (.55, 0, .99), .012, colour=IRON, seg=6)
        m.box((.02, 0, .82), (.04, .12, .56), IRON, "Metal", .01)
        for x in (.36, .84):
            m.cyl((x, 0, .80), (x, 0, 1.0), .008, colour=IRON, seg=5)
        gold = (.93, .72, .34)
        q = type(m)("s")
        q.cyl((-.03, 0, 0), (.03, 0, 0), .40, colour=r.choice([(.13, .28, .28), (.44, .14, .15), (.15, .19, .32), (.90, .84, .70)]), slot="Rubber", seg=40)
        q.cyl((-.036, 0, 0), (.036, 0, 0), .425, colour=gold, slot="Metal", seg=40)
        q.cyl((-.040, 0, 0), (.040, 0, 0), .385, colour=r.choice([(.13, .28, .28), (.44, .14, .15), (.15, .19, .32)]), slot="Rubber", seg=40)
        for k in (-1, 1):
            x = k * .045
            if name == "Fish":
                q.ball((x, .04, 0), (.02, .20, .10), gold, "Paint", 20)
                q.box((x, -.20, 0), (.03, .13, .13), gold, "Paint", .02, rot=(45, 0, 0))
            elif name == "Cup":
                q.cyl((x, 0, -.13), (x, 0, .10), .02, colour=gold, slot="Paint", seg=8)
                q.box((x, 0, -.02), (.03, .28, .20), gold, "Paint", .05)
                q.box((x, 0, -.17), (.03, .40, .04), gold, "Paint", .015)
                for e in (-.07, .03, .12):
                    q.box((x, e, .16), (.02, .025, .11), gold, "Paint", .01, rot=(12, 0, 0))
            elif name == "Yarn":
                q.ball((x, 0, 0), (.03, .20, .20), gold, "Paint", 24)
                for e in range(-2, 3):
                    q.box((x + k * .028, 0, e * .06), (.01, .34 - abs(e) * .05, .014), (.60, .24, .22), "Paint", .004, rot=(24, 0, 0))
            elif name == "Bone":
                q.box((x, 0, 0), (.03, .36, .07), gold, "Paint", .015)
                for a in (-1, 1):
                    for b in (-1, 1):
                        q.ball((x, a * .19, b * .05), (.02, .065, .065), gold, "Paint", 14)
            elif name == "Anchor":
                q.box((x, 0, .02), (.03, .045, .40), gold, "Paint", .01)
                q.box((x, 0, .13), (.03, .24, .045), gold, "Paint", .01)
                for e in range(9):
                    a = math.pi + e * math.pi / 8
                    q.box((x, .19 * math.cos(a), -.02 + .17 * math.sin(a)), (.03, .09, .045), gold, "Paint", .01, rot=(math.degrees(a) + 90, 0, 0))
            else:
                for e in range(12):
                    a = math.pi * .35 + e * math.pi * 1.3 / 11
                    q.ball((x, .05 + .17 * math.cos(a), .19 * math.sin(a)), (.018, .02 + .045 * math.sin(math.pi * e / 11), .02 + .045 * math.sin(math.pi * e / 11)), gold, "Paint", 12)
        take(m, q, Matrix.Translation((.60, 0, .42)) @ Matrix.Rotation(math.pi / 2, 4, "Z"))
    for name, (lines, bg, ink, art) in ADS.items():  # Painted on the brick long ago
        m, r = new(name), random.Random(name)
        wide, high, cell, seed = 5.0, 4.2, .05, Vector((r.uniform(0, 90), 0, 0))
        for i in range(int(wide / cell)):
            for j in range(int(high / cell)):
                y, z = -wide / 2 + (i + .5) * cell, (j + .5) * cell
                edge = min(wide / 2 - abs(y), z, high - z)
                at = Vector((0, y, z))
                worn = noise.noise(at * 1.3 + seed) * .55 + noise.noise(at * 5 + seed) * .35 + noise.noise(at * 14 + seed) * .25
                if worn > .42 - .5 * max(0, 1 - edge / .3) - .12 * max(0, 1 - z):  # Flaked off, most of all round the edge
                    continue
                shade = .96 + .10 * noise.noise(at * 2.2 - seed) - .5 * max(0, worn - .30)
                c = tuple(min(1, q * shade) for q in (ink if .14 < edge < .22 else bg))
                m.quad([(.016, y - cell / 2, z - cell / 2), (.016, y + cell / 2, z - cell / 2), (.016, y + cell / 2, z + cell / 2), (.016, y - cell / 2, z + cell / 2)], c, "Rubber")
        for text, z, size in zip(lines, (3.55, 2.72, .52), (.42, min(.92, 4.3 / len(lines[1]) * 1.45), .32)):
            m.text(text, (.018, 0, z), size, ink, "Rubber", .002)
        if art == "fish":
            m.ball((.018, .1, 1.55), (.006, 1.15, .42), ink, "Rubber", 32)
            m.box((.018, -1.25, 1.55), (.006, .62, .62), ink, "Rubber", .001, rot=(45, 0, 0))
            m.ball((.024, .85, 1.66), (.006, .07, .07), bg, "Rubber", 16)
            for e in range(4):
                m.box((.024, -.5 + e * .3, 1.55), (.006, .04, .5 - e * .02), bg, "Rubber", .001)
        elif art == "bottle":
            m.box((.018, 0, 1.40), (.006, .55, .95), ink, "Rubber", .002)
            m.box((.018, 0, 2.02), (.006, .20, .36), ink, "Rubber", .002)
            m.box((.022, 0, 1.38), (.006, .42, .42), (.80, .30, .22), "Rubber", .002)
            for k in (-1, 1):
                for e in (-1, 0, 1):
                    m.box((.018, k * 1.3, 1.6 + e * .22), (.006, .9, .05), ink, "Rubber", .001, rot=(k * e * 16, 0, 0))
        elif art == "drop":
            for y, z, s in ((-1.2, 1.5, .40), (0, 1.35, .52), (1.15, 1.62, .34), (.55, 1.95, .16), (-.55, 1.98, .20)):
                m.ball((.018, y, z), (.006, s, s), ink, "Rubber", 32)
                m.ball((.024, y + s * .3, z + s * .35), (.005, s * .22, s * .16), bg, "Rubber", 16)
        else:
            m.ball((.018, 0, 1.45), (.006, .72, .72), ink, "Rubber", 40)
            m.ball((.026, .30, 1.58), (.006, .62, .62), bg, "Rubber", 40)
            for y, z in ((-1.6, 1.8), (1.5, 1.2), (1.7, 1.95), (-1.3, 1.05)):
                m.box((.018, y, z), (.006, .15, .15), ink, "Rubber", .001, rot=(45, 0, 0))


def kit(new, foliage, bouquet):
    for kind in ("Plaster", "PlasterWorn", "Brick", "Board"):
        for h, g in ((FL, ""), (GF, "G")):
            if (kind, g) != ("Board", "G"):
                for hole in (False, True):
                    wall(new(f"Wall{kind}{g}{'H' if hole else ''}"), kind, h, hole, random.Random(kind + g))
    for hole in (False, True):
        wall(new(f"WallStoneG{'H' if hole else ''}"), "Stone", GF, hole, random.Random(77))
    windows(new)
    hanging(new, foliage, bouquet)
    fronts(new, bouquet)
    roofs(new)
    tops(new, foliage, bouquet)
    lettering(new)
