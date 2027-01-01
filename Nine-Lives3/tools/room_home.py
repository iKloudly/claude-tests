"""Olive's rooms: 11.4 m wide, 10.4 m deep and 3.7 m high, and sixty years of not throwing anything away."""
from room_kit import *

OAK, NUT, PAINT = (.62, .38, .20), (.38, .20, .10), (.60, .66, .55)
LINEN, MUST, PLUMB, DUSK, BRICKS = (.93, .87, .76), (.86, .60, .20), (.46, .20, .34), (.24, .42, .46), (.72, .36, .25)
WALLS = [((-10.68, 0), 11.4, 0), ((-5.5, -5.68), 10.4, 90), ((-5.5, 5.68), 10.4, -90), ((-.32, 3.5), 4.4, 180), ((-.32, -3.5), 4.4, 180)]


def quilt(m, x0, x1, y0, y1, fn, cols, n=(8, 6), slot="Weave", r=None, puff=.022):
    """Patchwork bent over something: fn(u, v) gives the point."""
    r = r or random.Random(5)
    for i in range(n[0]):
        for j in range(n[1]):
            u0, v0, du, dv = i / n[0], j / n[1], 1 / n[0], 1 / n[1]
            def at(a, b):
                p = Vector(fn(u0 + a * du, v0 + b * dv))
                return p + Vector((0, 0, puff * (math.sin(math.pi * a) * math.sin(math.pi * b)) ** .5))
            c = cols[(i * 2 + j * 3 + r.randint(0, 1)) % len(cols)]
            m.surface(at, 6, 6, shade(c, r.uniform(.9, 1.1)), slot)
            if (i + j) % 2:
                m.surface(lambda a, b: at(.25 + a / 2, .25 + b / 2) + Vector((0, 0, .004)), 4, 4, shade(cols[(i + j * 2 + 2) % len(cols)], 1.05), slot)


def fringe(m, a, b, n, L, colour):
    a, b = Vector(a), Vector(b)
    for i in range(n):
        p = a.lerp(b, i / (n - 1))
        m.tube([p, p + Vector((m.rng.uniform(-.01, .01), m.rng.uniform(-.01, .01), -L * m.rng.uniform(.8, 1.1)))], .006, colour, "Knit", 5)


def yarn(m, c, r, colour):
    """A ball of wool with the thread wound round it."""
    m.ball(c, r * .93, shade(colour, .8), "Knit", 18)
    g = random.Random(str(c))
    for i in range(11):
        n = Vector((g.gauss(0, 1), g.gauss(0, 1), g.gauss(0, 1))).normalized()
        u = n.orthogonal().normalized()
        w = n.cross(u)
        for k in (-.28, 0, .28):
            q = math.sqrt(1 - k * k) * r
            m.tube([Vector(c) + n * k * r + (u * math.cos(a) + w * math.sin(a)) * q for a in np.linspace(0, TAU, 20, endpoint=False)], r * .075, shade(colour, g.uniform(.9, 1.15)), "Knit", 5, True)


def home_shell():
    m, r = Kit("HomeShell"), random.Random(21)
    for i in range(48):  # Old boards along the room, with gaps and nail heads
        y, x = -5.7 + i * .2375, -.3 - r.uniform(0, 1.4)
        c = shade((.80, .56, .36), r.uniform(.72, 1.05))
        ends = [-.3, x]
        while x > -10.7:
            x -= r.uniform(2.2, 3.4)
            ends.append(max(x, -10.7))
        for a, b in zip(ends, ends[1:]):
            m.box(((a + b) / 2, y + .119, .062), (a - b - .006, .231, .03), shade(c, r.uniform(.9, 1.1)), "Boards", .004)
            for e in (a - .05, b + .05):
                for q in (.06, .175):
                    m.cyl((e, y + q, .076), (e, y + q, .0785), .006, colour=(.2, .16, .13), slot="Steel", seg=6)
    for n, ((x, y), L, yaw) in enumerate(WALLS):
        with m.move(x, y, 0, yaw=yaw):
            m.box((0, 0, 2.35), (.04, L, 2.6), (1, 1, 1), "Wallpaper", .001)
            m.box((.01, 0, .62), (.05, L, 1.16), PAINT, "Satin", .001)
            k = max(3, int(L / .66))
            for i in range(k):  # Painted panelling
                q, w = -L / 2 + (i + .5) * L / k, L / k
                m.box((.05, q, .66), (.022, w - .17, .74), shade(PAINT, 1.10), "Satin", .010)
                m.box((.045, q - w / 2, .65), (.034, .085, 1.02), PAINT, "Satin", .008)
            m.box((.045, L / 2 - .02, .65), (.034, .085, 1.02), PAINT, "Satin", .008)
            m.box((.045, 0, 1.12), (.036, L, .11), PAINT, "Satin", .008)
            P = [(.02, L / 2), (.02, -L / 2)]
            m.run([(0, 1.19), (.09, 1.20), (.10, 1.225), (.05, 1.25), (.03, 1.28), (0, 1.29)], P, shade(PAINT, 1.05))
            m.run([(0, .07), (.055, .07), (.055, .23), (.035, .27), (0, .28)], P, PAINT)
            m.run([(0, 2.93), (.05, 2.94), (.055, 2.97), (.02, 3.0), (0, 3.0)], P, NUT, "Walnut")
            m.box((.012, 0, 3.32), (.045, L, .66), LINEN, "Plaster", .001)
            m.run([(0, 3.52), (.04, 3.53), (.06, 3.60), (.13, 3.66), (.14, 3.70), (0, 3.70)], P, LINEN)
    m.box((-5.5, 0, 3.70), (10.4, 11.4, .03), LINEN, "Plaster", .001)
    for i in range(6):  # Dark beams, none of them quite straight
        x = -1.15 - i * 1.78
        m.box((x, 0, 3.55), (.24, 11.4, .27), shade(NUT, r.uniform(.85, 1.1)), "Walnut", .025, rot=(r.uniform(-.3, .3), 0, r.uniform(-.3, .3)))
        for k in (-1, 1):
            with m.move(x, k * 5.62, 3.42):
                m.tube([(0, 0, -.62), (0, -k * .24, -.34), (0, -k * .62, -.02)], .055, NUT, "Walnut", 8, steps=6)
    m.box((-5.5, 0, 3.47), (10.4, .30, .30), shade(NUT, .85), "Walnut", .03)
    for k in (-1, 1):  # The door frame
        m.box((-.37, k * 1.38, 1.60), (.10, .17, 3.06), shade(PAINT, 1.15), "Satin", .02)
    m.box((-.37, 0, 3.08), (.12, 2.95, .20), shade(PAINT, 1.15), "Satin", .02)
    m.box((-.85, 0, .085), (.85, 1.9, .03), (.50, .36, .20), "Knit", .012)  # A doormat
    return m


def home_window():
    """2.7 m wide with a seat under it, facing +X. The floor is at 0."""
    m, w, z0, z1 = Kit("HomeWindow"), 2.5, 1.02, 2.72
    u = lambda y, z: (.5 - y / 3.4, (z - z0 + .15) / 2.1)
    m.add([(.03, -w / 2, z0), (.03, w / 2, z0), (.03, w / 2, z1), (.03, -w / 2, z1)], [(0, 1, 2, 3)], (1, 1, 1), "Outside", uv=[[u(-w / 2, z0), u(w / 2, z0), u(w / 2, z1), u(-w / 2, z1)]])
    c = shade(PAINT, 1.2)
    for k in (-1, 1):
        m.box((.07, k * (w / 2 + .07), (z0 + z1) / 2), (.12, .15, z1 - z0 + .28), c, "Satin", .02)
    m.box((.08, 0, z1 + .08), (.16, w + .40, .16), c, "Satin", .02)
    m.box((.14, 0, z0 - .05), (.30, w + .36, .06), c, "Satin", .015)
    for i in range(1, 4):
        m.box((.05, -w / 2 + i * w / 4, (z0 + z1) / 2), (.05, .055 if i == 2 else .032, z1 - z0), c, "Satin", .006)
    for z in (z0 + .57, z0 + 1.13):
        m.box((.05, 0, z), (.045, w, .032), c, "Satin", .006)
    m.cyl((.22, -1.62, 2.90), (.22, 1.62, 2.90), .022, colour=BRASS, slot="Brass")
    for k in (-1, 1):
        m.ball((.22, k * 1.65, 2.90), .045, BRASS, "Brass", 14)
        def cloth(a, t, k=k):
            tie = math.exp(-((t - .30) / .20) ** 2)
            wide = .62 * (1 - .60 * tie)
            return (.22 + .045 * math.sin(a * 6 * TAU + 2 * t) * (1 - .4 * tie), k * (1.55 - a * wide), .62 + t * 2.27)
        m.surface(cloth, 50, 22, (.90, .62, .52), "Weave", double=True)
        m.tube([(.12, k * 1.60, 1.36), (.31, k * 1.40, 1.30), (.22, k * 1.24, 1.38)], .02, MUST, "Knit", 8, steps=6)
        for i in range(11):
            m.tube([(.22 + .03 * math.sin(i * 2), k * (1.53 - i * .055), 2.90 + .035 * math.cos(q)) for q in (0, 1)], .01, BRASS, "Brass", 6)
    m.surface(lambda a, t: (.17 + .025 * math.sin(a * 16 * TAU), -1.26 + 2.52 * a, 2.42 + .46 * t - .05 * abs(math.sin(a * 8 * TAU)) * (1 - t)), 130, 5, (.98, .95, .88), "Weave", double=True)  # Lace along the top
    m.box((.27, 0, .27), (.50, 2.9, .40), c, "Satin", .02)
    for i in range(4):
        m.box((.525, -1.08 + i * .72, .27), (.02, .60, .28), shade(c, 1.1), "Satin", .01)
        m.ball((.55, -1.08 + i * .72, .36), .018, BRASS, "Brass", 10)
    m.pillow((.28, 0, .53), (.50, 2.84, .13), DUSK, "Velvet", .22)
    for y, s, q, col, slot in ((-1.12, .46, 12, (1, 1, 1), "Crochet"), (-.78, .38, -8, MUST, "Knit"), (1.10, .48, -14, PLUMB, "Velvet"), (.74, .36, 16, (.90, .70, .66), "Knit")):
        m.pillow((.17, y, .53 + s * .55), (.15, s, s), col, slot, .5, yaw=q * .5, pitch=-16, roll=q * .4)
    m.box((.36, .22, .603), (.20, .27, .035), (.62, .16, .14), "Leather", .006, yaw=24)
    m.box((.35, .20, .637), (.18, .25, .030), (.20, .34, .42), "Leather", .006, yaw=8)
    return m


def light_shaft():
    """Sunlight falling in through one window: planes that fade out at their edges."""
    m = Kit("Shaft")
    for i in range(4):
        y0, y1 = -1.2 + i * .62, -1.2 + i * .62 + .52
        for e in (0, .10):
            m.add([(.05, y0 + e, 1.1), (.05, y1 - e, 2.7), (3.9, y1 - e - .5, .95), (3.1, y0 + e - .5, .06)], [(0, 1, 2, 3)], (1, .80, .50), "Shaft", uv=[[(0, 0), (0, 1), (1, 1), (1, 0)]])
    return m


def fireplace():
    """2.2 m wide with a chimney breast up to the ceiling. Faces +X; the wall is at x = 0."""
    m, r = Kit("Fireplace"), random.Random(6)
    for z in np.arange(.12, 1.30, .105):  # Bricks round the hearth
        for i in range(12):
            y = -1.02 + i * .186 + (.093 if int(z * 100 / 10.5) % 2 else 0)
            if abs(y) < .60 and z < .98 or abs(y) > 1.05:
                continue
            m.box((.30, y, z), (.36 + r.uniform(-.012, .012), .176, .095), shade(BRICKS, r.uniform(.7, 1.15)), "Brick", .010, rot=(r.uniform(-1, 1), 0, 0))
    for k in (-1, 1):
        m.box((.22, k * .84, .70), (.40, .44, 1.26), (.50, .42, .36), "Plaster", .004)
    m.box((.22, 0, 1.17), (.40, 1.3, .36), (.50, .42, .36), "Plaster", .004)
    m.box((.11, 0, .55), (.04, 1.3, .95), (.06, .045, .04), "Brick", .002)  # In front of the panelling of the room
    for k in (-1, 1):
        m.box((.21, k * .625, .55), (.40, .02, .95), (.10, .07, .06), "Brick", .002)
    m.box((.46, 0, .10), (.92, 2.30, .08), (.58, .54, .50), "Concrete", .02)
    m.box((.31, 0, 1.40), (.54, 2.34, .13), NUT, "Walnut", .025)  # The mantelpiece
    m.box((.28, 0, 1.31), (.46, 2.20, .06), shade(NUT, .8), "Walnut", .015)
    for k in (-1, 1):
        m.tube([(.12, k * .92, .98), (.42, k * .92, 1.12), (.48, k * .92, 1.28)], .055, NUT, "Walnut", 8, steps=5)
    m.box((.17, 0, 2.58), (.34, 1.75, 2.24), LINEN, "Plaster", .02)
    with m.move(.345, .02, 2.18):
        m.framed("photo0", (0, 0, 0), .86, .86, wood=BRASS, slot="Brass", t=.08)
    for y, h, c in ((-.98, .20, IVORY), (-.86, .13, IVORY), (.95, .24, (.80, .30, .28)), (.84, .16, IVORY)):  # Candles
        m.lathe((.34, y, 1.465), [(0, 0), (.055, 0), (.06, .012), (.02, .02), (.026, .04)], BRASS, "Brass", 20)
        m.lathe((.34, y, 1.50), [(0, 0), (.022, 0), (.021, h), (.014, h + .004), (0, h - .004)], c, "Satin", 14)
        m.lathe((.34, y, 1.51 + h), [(0, 0), (.010, .014), (.006, .032), (0, .05)], (1, .62, .20), "Glow", 10, glow=1)
    with m.move(.34, -.58, 1.465):  # A mantel clock that has stopped at tea time
        m.box((0, 0, .02), (.17, .40, .04), NUT, "Walnut", .01)
        m.pillow((0, 0, .15), (.13, .34, .28), OAK, "Walnut", .45)
        m.cyl((.055, 0, .16), (.075, 0, .16), .095, colour=BRASS, slot="Brass")
        m.pic("clock", (.0765, 0, .16), .125, .125)
    with m.move(.36, .62, 1.465, yaw=-12):
        m.framed("photo1", (0, 0, .13), .17, .19, wood=BRASS, slot="Brass", t=.025)
    with m.move(.36, .36, 1.465, yaw=8):
        m.framed("photo2", (0, 0, .10), .14, .14, wood=(.55, .16, .14), t=.022)
    m.lathe((.33, -.24, 1.465), [(0, 0), (.05, 0), (.075, .06), (.06, .13), (.035, .17), (.045, .20)], (.30, .50, .52), "Enamel", 24)
    leaves(m, .33, -.24, 1.64, .20, .15, 7, (.50, .56, .34), .06, .4, 3)
    fur = [(.40, y, 1.33 - .07 * math.sin(math.pi * (y + 1.05) / 2.1 * 3) ** 2) for y in np.linspace(-1.1, 1.1, 40)]
    m.tube([(.585, p[1], p[2] + .02) for p in fur], .008, IVORY, "Knit", 6)  # Bunting made of socks
    for i, y in enumerate(np.linspace(-.95, .95, 9)):
        c = [PLUMB, MUST, DUSK, (.80, .30, .28), LINEN][i % 5]
        m.pillow((.59, y, 1.20), (.035, .085, .19), c, "Knit", .5)
        m.pillow((.60, y + .035, 1.12), (.035, .12, .07), c, "Knit", .6)
        m.box((.59, y, 1.285), (.04, .09, .03), IVORY, "Knit", .01)
    for i, (y, z, a) in enumerate(((-.20, .26, 8), (.18, .25, -10), (0, .37, 24), (-.05, .20, 0))):  # Logs in a grate
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        m.cyl((.24 - .30 * s, y - .34 * c * .8, z), (.24 + .30 * s, y + .34 * c * .8, z + .03), .062, .055, (.24, .13, .08), "Brick", 12)
        m.cyl((.24 - .301 * s, y - .342 * c * .8, z), (.24 - .303 * s, y - .345 * c * .8, z), .05, colour=(1, .36, .08), slot="Glow", seg=12, glow=.6)
    for i in range(7):
        m.box((.26, -.42 + i * .14, .20), (.36, .02, .02), INKY, "Steel", .004)
    for i in range(60):
        m.ball((r.uniform(.12, .40), r.uniform(-.42, .42), .155 + r.uniform(0, .03)), r.uniform(.012, .03), (1, r.uniform(.2, .45), .05) if r.random() < .6 else (.10, .08, .07), "Glow" if r.random() < .6 else "Brick", 5, glow=.8)
    for i in range(3):
        for y, w, h in ((-.18, .34, .40), (.14, .38, .50), (.0, .30, .62)):
            with m.move(.20 + i * .05, y + (i - 1) * .05, .24, yaw=(i - 1) * 32):
                m.add([(0, -w / 2, 0), (0, w / 2, 0), (0, w / 2, h), (0, -w / 2, h)], [(0, 1, 2, 3)], (1, .55, .18), "Fire", uv=[[(0, 0), (1, 0), (1, 1), (0, 1)]], glow=1)
    for y in (-.62, .62):  # Brass fender and tools
        m.cyl((.84, y, .14), (.84, y, .34), .016, colour=BRASS, slot="Brass")
        m.ball((.84, y, .36), .03, BRASS, "Brass", 12)
        m.cyl((.84, y, .30), (.50, y, .30), .010, colour=BRASS, slot="Brass")
    m.cyl((.84, -.62, .30), (.84, .62, .30), .012, colour=BRASS, slot="Brass")
    m.cyl((.84, -.62, .18), (.84, .62, .18), .012, colour=BRASS, slot="Brass")
    m.lathe((.55, 1.32, .08), [(0, 0), (.13, 0), (.14, .02), (.03, .05), (.012, .08), (.012, .80), (.03, .84), (0, .86)], BRASS, "Brass", 20)
    for a, L in ((-.6, .62), (.4, .60), (1.6, .64)):
        x, y = .55 + .07 * math.cos(a), 1.32 + .07 * math.sin(a)
        m.cyl((x, y, .84 - L), (x, y, .82), .008, colour=INKY, slot="Steel")
        m.box((x, y, .84 - L), (.02, .07, .10), INKY, "Steel", .008)
    m.lathe((.52, -1.36, .085), [(0, 0), (.17, 0), (.21, .22), (.215, .26), (.20, .26), (.17, .02), (0, .02)], (.55, .36, .18), "Weave", 28)  # Logs in a basket
    for i in range(7):
        a = i * 2.4
        m.cyl((.52 + .08 * math.cos(a), -1.36 + .08 * math.sin(a), .13), (.52 + .11 * math.cos(a), -1.36 + .11 * math.sin(a), .50 + .05 * math.sin(i * 5)), .042, colour=shade((.45, .30, .20), r.uniform(.8, 1.2)), slot="Brick", seg=10)
    return m


INKY = (.10, .095, .10)


def wing_chair():
    """Olive's chair. Faces +X, .85 m wide."""
    m, c = Kit("WingChair"), DUSK
    for x in (-.30, .32):
        for y in (-.31, .31):
            m.lathe((x, y, .08), [(.018, 0), (.030, .02), (.022, .06), (.036, .15), (.036, .18)], NUT, "Walnut", 14)
    m.pillow((.0, 0, .34), (.80, .80, .24), c, "Velvet", .22)
    m.pillow((.05, 0, .50), (.70, .56, .18), shade(c, 1.12), "Velvet", .34)
    m.pillow((-.34, 0, .84), (.24, .70, .98), c, "Velvet", .30, pitch=-9)
    m.pillow((-.25, 0, .82), (.16, .56, .72), shade(c, 1.10), "Velvet", .40, pitch=-9)
    for k in (-1, 1):
        m.pillow((-.17, k * .36, 1.02), (.40, .11, .52), c, "Velvet", .45, pitch=-9)
        m.pillow((.02, k * .37, .56), (.74, .15, .26), c, "Velvet", .35)
        m.pillow((.05, k * .37, .70), (.76, .19, .13), shade(c, 1.06), "Velvet", .6)
        m.pillow((.06, k * .375, .765), (.40, .21, .015), LINEN, "Knit", .5)
    for i in range(3):
        for j in range(2):
            m.ball((-.195 - i * .035, (j - .5) * .22 + (.0 if i % 2 else .0), .72 + i * .19), (.012, .018, .018), shade(c, .7), "Velvet", 10)

    def throw(u, v):  # A crocheted blanket over the back and one side
        y = -.40 + .52 * v
        s = u * 1.55
        if s < .52:
            return (-.50 - .02 * math.sin(v * 9), y, .82 + s)
        if s < .74:
            a = (s - .52) / .22 * math.pi
            return (-.415 - .085 * math.cos(a), y, 1.34 + .045 * math.sin(a))
        t = s - .74
        return (-.33 + t * .16 + .010 * math.sin(v * 12), y, 1.34 - t)
    m.surface(throw, 40, 12, (1, 1, 1), "Crochet", uv=lambda u, v: (u * 1.9, v * .66), double=True)
    fringe(m, (-.20, -.40, .53), (-.20, .12, .53), 24, .07, LINEN)
    m.pillow((.02, .13, .66), (.12, .32, .32), MUST, "Knit", .5, pitch=-28)
    return m


def sofa():
    """Two metres of sagging sofa. Faces +X."""
    m, c = Kit("OldSofa"), (.62, .30, .26)
    for x in (-.32, .36):
        for y in (-.98, .98):
            m.lathe((x, y, .08), [(.02, 0), (.035, .03), (.028, .07), (.04, .12)], NUT, "Walnut", 14)
    m.pillow((0, 0, .31), (.90, 2.10, .26), c, "Velvet", .16)
    for k in (-1, 0, 1):
        m.pillow((.07, k * .60, .50 - (.02 if k == 0 else 0)), (.74, .61, .20), shade(c, 1.08 + .03 * k), "Velvet", .28, roll=k * 1.5)
        m.pillow((-.27, k * .60, .78), (.24, .62, .54), shade(c, 1.05), "Velvet", .36, pitch=-13)
    m.pillow((-.42, 0, .70), (.22, 2.06, .78), c, "Velvet", .24, pitch=-7)
    for k in (-1, 1):
        m.pillow((-.02, k * 1.05, .48), (.88, .20, .52), c, "Velvet", .24)
        m.pillow((-.02, k * 1.07, .74), (.92, .29, .20), shade(c, 1.06), "Velvet", .75)
        m.tube([(.43, k * 1.07 + .115 * math.cos(a) * (1 - .8 * t), .74 + .085 * math.sin(a) * (1 - .8 * t)) for t, a in ((q / 26, q / 26 * 9) for q in range(27))], .010, shade(c, .75), "Velvet", 6)

    def over(y0, w, front):
        def f(u, v):
            y, s = y0 + w * v + .02 * math.sin(u * 9), u * (1.9 + front)
            if s < .45:
                return (-.545 - .01 * math.sin(v * 14), y, .72 + s)
            if s < .75:
                a = (s - .45) / .30 * math.pi
                return (-.45 - .10 * math.cos(a), y, 1.17 + .05 * math.sin(a))
            if s < 1.25:
                t = (s - .75)
                return (-.33 + t * .32 + .012 * math.sin(v * 11), y, 1.17 - t * 1.02)
            t = s - 1.25
            return (-.15 + t, y, .655 - .06 * max(0, t - .5) + .012 * math.sin(v * 9 + t * 6)) if t < .57 else (.42 + .05 * math.sin((t - .57) * 5), y, .64 - (t - .57))
        return f
    m.surface(over(-1.02, .92, .0), 56, 14, (1, 1, 1), "Crochet", uv=lambda u, v: (u * 2.1, v * 1.02), double=True)
    for i in range(7):  # A striped knitted one, thrown on
        q = [MUST, LINEN, DUSK, LINEN, PLUMB, LINEN, MUST][i]
        f = over(.30 + i * .085, .087, .25)
        m.surface(lambda u, v: Vector(f(.30 + u * .70, v)) + Vector((0, 0, .008)), 46, 3, q, "Knit", double=True)
    fringe(m, (.47, .30, .36), (.47, .89, .36), 28, .08, LINEN)
    for y, s, col, slot, q in ((-.80, .44, PLUMB, "Velvet", 10), (-.44, .38, MUST, "Knit", -14), (.84, .46, (.92, .86, .74), "Weave", -8), (.48, .36, (.38, .50, .36), "Knit", 14)):
        m.pillow((-.06, y, .60 + s * .45), (.16, s, s), col, slot, .5, pitch=-24, roll=q)
    return m


def low_table():
    """An oval table with everything on it that is needed for an afternoon."""
    m, r = Kit("LowTable"), random.Random(9)
    top = [(.38 * math.cos(a), .68 * math.sin(a)) for a in np.linspace(0, TAU, 44, endpoint=False)]
    for z, k, d in ((.48, 1, .045), (.24, .72, .03)):
        P = [(x * k, y * k) for x, y in top]
        n = len(P)
        s = SIZE["Walnut"]
        m.add([(*p, z) for p in P], [tuple(range(n))], OAK, "Walnut", uv=[[(p[0] / s, p[1] / s) for p in P]])
        m.add([(*p, z - d) for p in P], [tuple(range(n))[::-1]], OAK, "Walnut")
        m.tube([(*p, z - d / 2) for p in P], d * .55, shade(OAK, .85), "Walnut", 8, True)
    for a in (40, 140, 220, 320):
        x, y = .27 * math.cos(math.radians(a)), .50 * math.sin(math.radians(a))
        m.lathe((x, y, .08), [(.018, 0), (.028, .03), (.018, .08), (.030, .16), (.022, .30), (.032, .38)], OAK, "Walnut", 14)
    m.lathe((0, 0, .482), [(0, 0), (.29, .0), (.30, .003), (0, .005)], IVORY, "Knit", 40)  # A doily
    for i in range(20):
        a = i * TAU / 20
        m.lathe((.30 * math.cos(a), .30 * math.sin(a), .4815), [(.018, 0), (.036, .0), (.036, .003), (.018, .003)], IVORY, "Knit", 10)
    c = (.92, .88, .80)
    m.lathe((0, -.05, .487), [(0, 0), (.06, 0), (.095, .03), (.112, .08), (.10, .13), (.06, .155), (.05, .16)], c, "Enamel", 32)  # The teapot
    m.lathe((0, -.05, .487), [(.113, .07), (.1145, .085), (.112, .10)], DUSK, "Enamel", 32)
    m.lathe((0, -.05, .645), [(.058, 0), (.05, .015), (.015, .03), (.018, .045), (0, .055)], c, "Enamel", 24)
    m.tube([(.10, -.05, .55), (.16, -.05, .565), (.185, -.05, .62), (.205, -.05, .645)], [.022, .018, .013, .011], c, "Enamel", 12, steps=5)
    m.tube([(-.10, -.05, .61), (-.165, -.05, .615), (-.17, -.05, .56), (-.105, -.05, .52)], .010, c, "Enamel", 8, steps=5)
    for x, y in ((.17, .22), (-.16, .20)):
        cup(m, x, y, .487, c, DUSK)
    m.lathe((.20, -.34, .482), [(0, 0), (.05, 0), (.11, .018), (.108, .022), (0, .008)], c, "Enamel", 28)  # Biscuits
    for i in range(7):
        a = i * TAU / 6
        m.lathe((.20 + (.055 * math.cos(a) if i < 6 else 0), -.34 + (.055 * math.sin(a) if i < 6 else 0), .497 + (.012 if i == 6 else 0)), [(0, 0), (.032, 0), (.034, .008), (0, .012)], (.80, .55, .28), "Satin", 14)
    m.box((-.17, -.38, .492), (.20, .28, .022), (.30, .36, .50), "Leather", .005, yaw=18)
    m.box((-.16, -.38, .517), (.18, .26, .026), (.66, .22, .18), "Leather", .005, yaw=-6)
    m.pic("mag1", (.16, .47, .489), .19, .25, pitch=-90, yaw=-22)
    yarn(m, (-.13, -.36, .585), .055, (.85, .42, .40))
    glasses(m, .02, .42, .487)
    return m


def cup(m, x, y, z, c, line):
    m.lathe((x, y, z), [(0, 0), (.035, 0), (.075, .012), (.073, .016), (0, .006)], c, "Enamel", 26)
    m.lathe((x, y, z + .008), [(0, 0), (.022, 0), (.040, .028), (.044, .058), (.041, .058), (.037, .030), (0, .022)], c, "Enamel", 26)
    m.lathe((x, y, z + .05), [(0, 0), (.040, 0)], (.42, .20, .08), "Enamel", 20)
    m.tube([(x + .040, y, z + .055), (x + .068, y, z + .05), (x + .062, y, z + .028), (x + .036, y, z + .030)], .005, c, "Enamel", 7, steps=4)
    m.lathe((x, y, z + .062), [(.0435, 0), (.0445, .003)], line, "Enamel", 26)


def glasses(m, x, y, z):
    for k in (-1, 1):
        m.tube([(x + .0, y + k * .035 + .026 * math.cos(a), z + .026 + .022 * math.sin(a)) for a in np.linspace(0, TAU, 20, endpoint=False)], .0035, BRASS, "Brass", 6, True)
        m.tube([(x, y + k * .060, z + .034), (x - .11, y + k * .055, z + .030), (x - .13, y + k * .052, z + .010)], .003, BRASS, "Brass", 6)
    m.tube([(x, y - .010, z + .034), (x + .004, y, z + .040), (x, y + .010, z + .034)], .0035, BRASS, "Brass", 6)


def yarn_basket():
    m, r = Kit("YarnBasket"), random.Random(2)
    for i in range(9):
        q = .20 + .035 * math.sin(i / 8 * 2.2)
        m.tube([(q * math.cos(a) , q * math.sin(a), .10 + i * .027 + .004 * math.sin(a * 14 + i * math.pi)) for a in np.linspace(0, TAU, 56, endpoint=False)], .016, shade((.68, .46, .24), r.uniform(.85, 1.15)), "Weave", 7, True)
    m.lathe((0, 0, .085), [(0, 0), (.20, 0), (.215, .20), (.0, .12)], (.40, .26, .14), "Weave", 24)
    m.tube([(0, .23 * math.cos(a), .30 + .26 * math.sin(a)) for a in np.linspace(0, math.pi, 16)], .015, (.60, .40, .20), "Weave", 8)
    cols = [PLUMB, MUST, DUSK, (.85, .42, .40), LINEN, (.40, .56, .40), (.62, .36, .56)]
    for i in range(7):
        a = i * TAU / 6
        yarn(m, (.115 * math.cos(a) if i < 6 else 0, .115 * math.sin(a) if i < 6 else .01, .30 if i < 6 else .385), .072, cols[i])
    yarn(m, (.30, .16, .155), .075, (.85, .42, .40))
    m.tube([(.30, .16, .09), (.44, .10, .085), (.52, .26, .085), (.40, .40, .085), (.55, .50, .085)], .005, (.85, .42, .40), "Knit", 6, steps=8)
    for k in (-1, 1):
        a = (.05, .02 * k, .36)
        b = (.05 + .20 * k, .06, .62)
        m.tube([a, b], .006, OAK, "Walnut", 8)
        m.ball(b, .013, (.80, .30, .28), "Enamel", 10)
    m.surface(lambda u, v: (-.10 - .16 * u, -.16 + .26 * v, .36 + .06 * math.sin(math.pi * min(1, u * 1.6)) - .22 * max(0, u - .45)), 14, 10, MUST, "Knit", double=True)
    return m


def floor_lamp():
    m = Kit("FloorLamp")
    m.lathe((0, 0, .08), [(0, 0), (.16, 0), (.165, .02), (.06, .05), (.028, .10), (.045, .16), (.018, .24), (.016, .85), (.034, .90), (.016, .95), (.014, 1.40)], NUT, "Walnut", 28)
    lamp_shade(m, 0, 0, 1.36, .25, .15, .26)
    for i in range(48):
        a = i * TAU / 48
        m.tube([(.25 * math.cos(a), .25 * math.sin(a), 1.36), (.25 * math.cos(a), .25 * math.sin(a), 1.31)], .0055, (.80, .52, .26), "Knit", 5)
    m.tube([(.08, 0, 1.36), (.08, 0, 1.22)], .003, BRASS, "Brass", 6)
    m.ball((.08, 0, 1.21), .010, BRASS, "Brass", 8)
    return m


def table_lamp():
    m = Kit("TableLamp")
    m.lathe((0, 0, 0), [(0, 0), (.07, 0), (.075, .015), (.04, .03), (.085, .10), (.09, .15), (.05, .22), (.018, .25), (.014, .32)], (.30, .50, .52), "Enamel", 30)
    lamp_shade(m, 0, 0, .28, .15, .085, .16)
    return m


def side_table():
    """Round, .5 m wide, with a cloth to the floor, a lamp, tea, and pills she does not take."""
    m = Kit("SideTable")

    def cloth(u, v):
        a, q = u * TAU, v
        r = .27 if q < .02 else .27 + (.055 * math.sin(a * 9) + .05) * min(1, q * 1.6)
        return (r * math.cos(a), r * math.sin(a), .62 - .52 * q)
    m.surface(cloth, 108, 10, (.90, .82, .74), "Weave", double=True)
    m.lathe((0, 0, .615), [(0, .012), (.262, .012), (.272, 0)], (.90, .82, .74), "Weave", 40)
    m.lathe((0, 0, .628), [(0, 0), (.20, .0), (.205, .003), (0, .004)], IVORY, "Knit", 32)
    with m.move(-.06, .06, .631):
        m.lathe((0, 0, 0), [(0, 0), (.07, 0), (.075, .015), (.04, .03), (.085, .10), (.09, .15), (.05, .22), (.018, .25), (.014, .32)], (.80, .52, .34), "Enamel", 30)
        lamp_shade(m, 0, 0, .28, .16, .09, .17)
    cup(m, .13, -.09, .631, (.92, .88, .80), PLUMB)
    for x, y, c in ((.05, -.20, (.85, .42, .12)), (.0, -.17, (.85, .42, .12))):
        m.lathe((x, y, .631), [(0, 0), (.02, 0), (.02, .045), (.016, .05)], c, "Glass", 14)
        m.lathe((x, y, .68), [(.021, 0), (.021, .016), (0, .017)], IVORY, "Enamel", 14)
    with m.move(-.12, -.13, .631, yaw=-24):
        m.framed("photo3", (0, 0, .085), .10, .12, wood=BRASS, slot="Brass", t=.02)
    return m


def day_bed():
    """2 m along Y. The headboard is at -Y and it is open to +X."""
    m = Kit("DayBed")
    for y, h in ((-1.02, 1.15), (1.02, .78)):
        m.tube([(-.44, y, .08), (-.44, y, h), (-.22, y, h + .14), (0, y, h + .18), (.22, y, h + .14), (.44, y, h), (.44, y, .08)], .024, BRASS, "Brass", 12)
        for x in np.linspace(-.33, .33, 7):
            m.cyl((x, y, .34), (x, y, h + .16 - .9 * x * x), .010, colour=BRASS, slot="Brass", seg=8)
        m.cyl((-.44, y, .34), (.44, y, .34), .016, colour=BRASS, slot="Brass")
        for x in (-.44, .44):
            m.ball((x, y, h + .02), .042, BRASS, "Brass", 16)
    m.box((0, 0, .33), (.86, 1.98, .06), NUT, "Walnut", .01)
    m.pillow((0, 0, .47), (.90, 2.0, .24), LINEN, "Weave", .16)
    cols = [PLUMB, LINEN, MUST, DUSK, (.88, .62, .58), (.40, .52, .40)]

    def lay(u, v):
        x, y = -.47 + .97 * v, -.55 + 1.52 * u
        z = .605 + .012 * math.sin(y * 7 + x * 3)
        d = max(0, x - .42) / .08
        return (min(x, .455 + .01 * math.sin(y * 11)), y, z - (.0 if d <= 0 else .05 * d))
    quilt(m, 0, 0, 0, 0, lay, cols, (12, 8))

    def hang(u, v):
        return (.462 + .018 * math.sin(u * 40) * v, -.55 + 1.52 * u, .59 - .36 * v)
    for i in range(12):
        for j in range(3):
            c = cols[(i * 2 + j * 3 + 1) % 6]
            m.surface(lambda a, b, i=i, j=j: Vector(hang((i + a) / 12, (j + b) / 3)) + Vector((.012 * (math.sin(math.pi * a) * math.sin(math.pi * b)) ** .5, 0, 0)), 6, 4, c, "Weave", double=True)
    m.pillow((0, -.80, .70), (.62, .40, .20), IVORY, "Weave", .45, roll=-14)
    m.pillow((.05, -.62, .74), (.46, .34, .17), (.90, .70, .66), "Knit", .5, roll=-26)
    m.surface(lambda u, v: (-.30 + .55 * v, .62 + .34 * u, .635 + .035 * math.sin(math.pi * u) + .01 * math.sin(v * 14)), 14, 18, (1, 1, 1), "Crochet", uv=lambda u, v: (u * .5, v * .9), double=True)  # Folded at the foot
    return m


def wardrobe():
    """1.5 m wide and 2.3 m high, with a long mirror. Faces +X."""
    m, c = Kit("Wardrobe"), (.44, .24, .12)
    m.box((0, 0, 1.16), (.58, 1.46, 1.96), c, "Walnut", .015)
    m.box((.01, 0, .13), (.62, 1.52, .12), shade(c, .8), "Walnut", .02)
    m.run([(0, 2.12), (.05, 2.13), (.06, 2.18), (.12, 2.25), (.13, 2.30), (0, 2.30)], [(.29, .73), (.29, -.73), (-.29, -.73)], c, "Walnut")
    m.box((0, 0, 2.24), (.60, 1.48, .11), c, "Walnut", .01)
    m.pillow((.27, 0, 2.38), (.06, .74, .30), c, "Walnut", .8)
    for k in (-1, 1):
        m.box((.30, k * .37, 1.24), (.03, .68, 1.64), shade(c, 1.15), "Walnut", .012)
        m.box((.32, k * .37, 1.24), (.02, .52, 1.46), shade(c, .8) if k > 0 else (.78, .84, .86), "Walnut" if k > 0 else "Chrome", .010)
        m.ball((.345, k * .06, 1.20), .02, BRASS, "Brass", 12)
    for z in (.72, 1.24, 1.76):
        m.pillow((.335, .37, z), (.02, .36, .40), shade(c, 1.3), "Walnut", .9)
    for (x, y, z, s), q in zip(((0, -.42, 2.40, (.40, .52, .22)), (.02, -.40, 2.60, (.34, .44, .17)), (0, .42, 2.42, (.42, .46, .26))), ((.55, .36, .20), (.72, .28, .26), (.32, .44, .40))):
        m.box((x, y, z), s, q, "Leather", .02, yaw=6 * y)
        m.box((x, y, z + s[2] / 2 - .03), (s[0] + .015, s[1] + .015, .05), shade(q, 1.2), "Leather", .01, yaw=6 * y)
    m.tube([(.33, .66, 1.86), (.40, .66, 1.80), (.38, .66, 1.30)], .02, (.62, .20, .30), "Knit", 8)
    return m


def roof_ladder():
    """Steep steps from the left wall up to the hatch, 1 m wide. They run along X, and the bottom is at x = +1.1."""
    m, n = Kit("RoofLadder"), 12
    a, b = Vector((1.10, 0, .07)), Vector((-.95, 0, 3.66))
    for k in (-1, 1):
        o = Vector((0, k * .44, 0))
        d = (b - a).normalized()
        w = d.cross(Vector((0, 1, 0))).normalized() * .10
        P = [a + o + w, a + o - w, b + o - w, b + o + w]
        t = Vector((0, .025, 0))
        m.add([p + s * t for s in (-1, 1) for p in P], [(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)], PAINT, "Satin")
        m.add([p + s * t for s in (-1, 1) for p in P], [(0, 1, 2, 3)[::-1], (7, 6, 5, 4)[::-1], (0, 4, 5, 1)[::-1], (1, 5, 6, 2)[::-1], (2, 6, 7, 3)[::-1], (3, 7, 4, 0)[::-1]], PAINT, "Satin")
        m.tube([a + o + Vector((.05, 0, .92)), a.lerp(b, .5) + o + Vector((.10, 0, .80)), b + o + Vector((.10, 0, -.10))], .022, NUT, "Walnut", 10, steps=5)
        for q in (.06, .40, .74):
            p = a.lerp(b, q) + o
            m.cyl(p, p + Vector((.05 + q * .05, 0, .90 - .25 * q)), .014, colour=NUT, slot="Walnut")
    for i in range(n):
        p = a.lerp(b, (i + .7) / n)
        m.box(p, (.24, .86, .035), shade(OAK, 1 + .1 * math.sin(i * 7)), "Boards", .008)
        m.box(p + Vector((.0, 0, .020)), (.20, .46, .012), [PLUMB, MUST][i % 2], "Knit", .004)
    m.box((-.45, 0, 3.675), (1.6, 1.15, .04), NUT, "Walnut", .01)
    m.box((-.45, 0, 3.65), (1.4, .95, .02), (1, .93, .78), "Glow", .002, glow=.35)
    for i, (h, c) in enumerate(((.85, (.62, .20, .30)), (1.62, (.88, .66, .25)), (2.35, DUSK))):  # Books and a plant live on the steps too
        p = a.lerp(b, h / 3.66)
        m.box(p + Vector((0, .30, .075)), (.17, .15, .10), c, "Leather", .006, yaw=9 * i)
    return m


def photo_wall():
    """Her whole life in frames, 3.4 m wide. Faces +X; the middle is at 0."""
    m = Kit("PhotoWall")
    spec = [(-1.42, .22, .42, .42, "photo1", 0), (-1.42, -.32, .32, .40, "photo4", 1), (-.90, .05, .50, .62, "photo5", 2), (-.36, .32, .34, .34, "photo2", 0), (-.36, -.17, .40, .40, "photo3", 1), (.17, .10, .46, .56, "poster4", 2), (.17, -.45, .28, .28, "photo0", 0), (.66, .34, .32, .32, "photo4", 1),
            (.70, -.14, .44, .44, "photo1", 2), (1.20, .16, .38, .50, "poster10", 0), (1.18, -.36, .30, .30, "photo5", 1), (1.62, .30, .26, .26, "photo3", 2), (1.60, -.14, .28, .36, "photo2", 0)]
    for y, z, w, h, n, k in spec:
        with m.move(0, y, z, roll=m.rng.uniform(-1.6, 1.6)):
            m.framed(n, (0, 0, 0), w - .13, h - .13, wood=(NUT, BRASS, (.62, .42, .26))[k], slot=("Walnut", "Brass", "Walnut")[k], t=.035, mat=.03)
    return m


def book_case():
    """1.7 m wide and 2.2 m high. Faces +X."""
    m, r, c = Kit("BookCase"), random.Random(17), (.40, .23, .12)
    m.box((-.17, 0, 1.16), (.02, 1.70, 2.16), shade(c, .6), "Walnut", .004)
    for y in (-.85, 0, .85):
        m.box((0, y, 1.16), (.34, .045, 2.16), c, "Walnut", .008)
    m.box((.01, 0, 2.26), (.40, 1.84, .06), c, "Walnut", .015)
    zs = (.12, .56, .96, 1.36, 1.76)
    for z in zs:
        m.box((0, 0, z), (.34, 1.70, .035), c, "Walnut", .006)
    m.box((.02, 0, .07), (.36, 1.74, .08), shade(c, .8), "Walnut", .01)
    cols = [(.55, .14, .13), (.16, .28, .36), (.24, .36, .24), (.72, .50, .22), (.40, .20, .30), (.80, .72, .58), (.20, .18, .24), (.62, .34, .22)]
    for i, z in enumerate(zs):
        for k in (-1, 1):
            y, end = -.81 if k < 0 else .04, -.04 if k < 0 else .81
            z0, room = z + .018, (.40 if i else .42) - .05
            if (i, k) in ((1, 1), (3, -1), (4, 1)):  # Things, not books
                things(m, i, y, end, z0)
                continue
            while y < end - .05:
                w, h, d = r.uniform(.022, .055), room * r.uniform(.62, .95), r.uniform(.17, .24)
                if r.random() < .10 and end - y > .30:  # A pile lying down
                    for q in range(r.randint(2, 4)):
                        m.box((.02, y + .11, z0 + .02 + q * .036), (.17, .21, .033), r.choice(cols), "Leather", .004, yaw=r.uniform(-8, 8))
                    y += .24
                    continue
                q = r.choice(cols)
                lean = r.uniform(-1, 1) if r.random() < .8 else -9
                m.box((.12 - d / 2, y + w / 2 + (.02 if lean < -5 else 0), z0 + h / 2), (d, w - .002, h), q, "Leather", .004, rot=(lean, 0, 0))
                for e in (.16, .82):
                    m.box((.12 + .001, y + w / 2 + (.02 if lean < -5 else 0), z0 + h * e), (.003, w - .004, .010), BRASS, "Brass", .001, rot=(lean, 0, 0))
                y += w + (.03 if lean < -5 else 0)
    leaves(m, .0, -.55, 2.42, .10, .34, 13, (.24, .46, .22), .10, 1.2, 4)
    m.lathe((0, -.55, 2.29), [(0, 0), (.07, 0), (.10, .13), (.105, .15), (.09, .14)], (.78, .44, .30), "Plaster", 24)
    m.box((0, .30, 2.36), (.28, .36, .15), (.42, .48, .42), "Leather", .012, yaw=5)
    yarn(m, (.02, .66, 2.37), .08, MUST)
    return m


def things(m, i, y0, y1, z):
    mid = (y0 + y1) / 2
    if i == 1:
        with m.move(.02, mid - .22, z):
            m.framed("photo4", (0, 0, .15), .20, .22, wood=BRASS, slot="Brass", t=.025)
        for q in range(3):  # Tins of buttons
            m.pic(f"tin{q}", (.121, mid + .06 + q * .13, z + .07), .09, .12)
            m.box((.06, mid + .06 + q * .13, z + .07), (.12, .10, .13), [(.7, .3, .25), (.3, .45, .45), (.8, .6, .3)][q], "Enamel", .01)
    elif i == 3:
        m.lathe((.03, mid - .22, z), [(0, 0), (.05, 0), (.08, .06), (.05, .16), (.02, .20), (.03, .24)], (.62, .30, .40), "Enamel", 24)
        toycat(m, .03, mid + .02, z, .055, LINEN)
        toycat(m, .03, mid + .20, z, .045, (.80, .50, .26))
    else:
        m.pillow((.03, mid, z + .11), (.22, .44, .20), (.70, .54, .34), "Weave", .3)
        m.pillow((.03, mid, z + .22), (.18, .36, .10), PLUMB, "Knit", .7)


def toycat(m, x, y, z, s, c):
    """A china cat that waves."""
    m.lathe((x, y, z), [(0, 0), (s, 0), (s * 1.1, s * .5), (s * .85, s * 1.5), (s * .4, s * 2.0)], c, "Enamel", 20)
    m.ball((x, y, z + s * 2.5), s * .78, c, "Enamel", 18)
    for k in (-1, 1):
        m.cyl((x, y + k * s * .42, z + s * 2.9), (x, y + k * s * .60, z + s * 3.6), s * .28, .002, c, "Enamel", 8)
        m.ball((x + s * .68, y + k * s * .28, z + s * 2.6), s * .10, INKY, "Enamel", 8)
    m.tube([(x + s * .3, y + s * .8, z + s * 1.4), (x + s * .5, y + s * 1.1, z + s * 2.2), (x + s * .5, y + s * 1.0, z + s * 2.9)], s * .22, c, "Enamel", 8, steps=3)


def plant(name, pot, h, spread, n, colour, wide, droop, stand=0):
    def f():
        m = Kit(name)
        z = .08 + stand
        if stand:
            for a in (30, 150, 270):
                x, y = math.cos(math.radians(a)), math.sin(math.radians(a))
                m.tube([(.17 * x, .17 * y, .08), (.12 * x, .12 * y, .08 + stand)], .016, NUT, "Walnut", 8)
            m.lathe((0, 0, .06 + stand), [(0, 0), (.17, 0), (.17, .025), (0, .025)], OAK, "Walnut", 28)
        s = .16 if not stand else .13
        m.lathe((0, 0, z), [(0, 0), (s * .7, 0), (s * .95, s * 1.4), (s * 1.08, s * 1.4), (s * 1.10, s * 1.7), (s * .95, s * 1.7), (s * .9, s * 1.55), (0, s * 1.55)], pot, "Enamel", 32)
        m.lathe((0, 0, z + s * 1.56), [(0, .01), (s * .92, 0)], (.20, .13, .09), "Knit", 20)
        leaves(m, 0, 0, z + s * 1.5, h, spread, n, colour, wide, droop, len(name))
        return m
    return f


def hanging_plant():
    """Hangs from 0 in a knotted net."""
    m = Kit("HangingPlant")
    m.lathe((0, 0, -.95), [(0, 0), (.08, .01), (.13, .08), (.14, .17), (.12, .18)], (.88, .80, .68), "Enamel", 28)
    for i in range(4):
        a = i * TAU / 4
        x, y = math.cos(a), math.sin(a)
        m.tube([(0, 0, 0), (0, 0, -.18), (.14 * x, .14 * y, -.78), (.10 * x, .10 * y, -.93), (0, 0, -1.0)], .007, LINEN, "Knit", 6)
    m.tube([(0, 0, -1.0), (.01, 0, -1.22)], .012, LINEN, "Knit", 6)
    r = random.Random(3)
    for i in range(15):  # Trailing stems with small leaves
        a, L = i * 2.4, r.uniform(.35, .95)
        P = [Vector((math.cos(a) * (.10 + .13 * min(1, t * 2.2)), math.sin(a) * (.10 + .13 * min(1, t * 2.2)), -.77 + .08 * math.sin(min(1, t * 3) * math.pi) - L * t * t)) for t in np.linspace(0, 1, 12)]
        m.tube(P, .004, (.36, .50, .24), "Leaf", 5)
        for q, p in enumerate(P[1:]):
            o = Vector((math.cos(a + (1.3 if q % 2 else -1.3)), math.sin(a + (1.3 if q % 2 else -1.3)), -.25)).normalized()
            s = o.cross(Vector((0, 0, 1))).normalized() * .026
            t = [p, p + o * .035 + s, p + o * .085, p + o * .035 - s]
            m.add(t, [(0, 1, 2, 3)], shade((.30, .54, .24), r.uniform(.8, 1.3)), "Leaf", normal=(0, 0, 1))
            m.add(t, [(3, 2, 1, 0)], shade((.30, .54, .24), r.uniform(.8, 1.3)), "Leaf", normal=(0, 0, 1))
    return m


def cat_bed():
    m = Kit("CatBed")
    for i in range(3):
        q = .30 + .02 * i
        m.tube([(q * math.cos(a), q * 1.12 * math.sin(a), .14 + i * .055) for a in np.linspace(0, TAU, 48, endpoint=False)], .055 - i * .006, shade((.72, .52, .32), 1 - i * .06), "Weave", 12, True)
    m.pillow((0, 0, .15), (.58, .66, .16), (.92, .80, .66), "Knit", .7)
    m.pillow((-.12, .10, .24), (.22, .26, .10), PLUMB, "Velvet", .7, yaw=30)
    m.pillow((.44, -.20, .11), (.05, .16, .055), (.55, .62, .66), "Knit", .9, yaw=30)  # A knitted mouse
    m.tube([(.44, -.12, .10), (.46, -.02, .09), (.52, .02, .085)], .005, (.55, .62, .66), "Knit", 5, steps=4)
    return m


def floor_blanket():
    """What Olive is knitting. It is still on the needles, and Leo is usually asleep on it."""
    m = Kit("KnitPile")
    cols = [PLUMB, LINEN, MUST, LINEN, DUSK, LINEN, (.85, .42, .40)]
    for i in range(14):
        m.surface(lambda u, v, i=i: (-.62 + (i + u) * 1.24 / 14, -.50 + v * 1.0 + .02 * math.sin((i + u) * .9), .088 + .018 + .012 * math.sin((i + u) * 1.7 + v * 5) + .010 * math.sin(v * 13)), 5, 24, cols[i % 7], "Knit")
    fringe(m, (-.62, -.50, .11), (-.62, .50, .11), 36, .02, LINEN)
    for k in (-1, 1):
        m.tube([(.64, .1 * k, .115), (.66, .46 * k, .15)], .008, OAK, "Walnut", 8)
        m.ball((.66, .47 * k, .15), .016, (.80, .30, .28), "Enamel", 10)
    yarn(m, (.78, .30, .155), .07, PLUMB)
    m.tube([(.64, .2, .115), (.72, .18, .10), (.80, .22, .10), (.78, .30, .10)], .005, PLUMB, "Knit", 6, steps=6)
    return m


def home_rug():
    """The big worn one, 4.2 m by 2.8 m."""
    m, L, W = Kit("HomeRug"), 2.1, 1.4
    m.surface(lambda u, v: (-W + 2 * W * u, -L + 2 * L * v, .090 + .003 * math.sin(u * 17 + v * 9)), 20, 30, (1, 1, 1), "Rug", uv=lambda u, v: (v, u))
    for e, k in ((0, -1), (1, 1)):
        for i in range(90):
            x = -W + (i + .5) * 2 * W / 90
            m.box((x, k * (L + .035), .084), (.010, .07, .006), LINEN, "Knit", .001, yaw=m.rng.uniform(-10, 10))
    for k in (-1, 1):
        m.box((k * W, 0, .084), (.02, 2 * L, .012), (.40, .16, .16), "Knit", .003)
    return m


def gramophone():
    """On its own cabinet, .55 m wide. Faces +X."""
    m = Kit("Gramophone")
    m.box((0, 0, .44), (.46, .54, .70), NUT, "Walnut", .02)
    m.box((.235, 0, .42), (.02, .42, .50), shade(NUT, 1.3), "Walnut", .012)
    m.ball((.255, .16, .44), .016, BRASS, "Brass", 10)
    m.box((0, 0, .88), (.40, .44, .16), OAK, "Walnut", .02)
    m.cyl((0, 0, .96), (0, 0, .985), .17, colour=(.10, .09, .10), slot="Enamel", seg=36)
    m.cyl((0, 0, .985), (0, 0, .987), .055, colour=(.75, .22, .20), slot="Satin", seg=24)
    m.tube([(-.16, .12, .98), (-.18, .10, 1.12), (-.10, .04, 1.16), (0, 0, 1.03), (.05, -.06, .995)], .012, BRASS, "Brass", 8, steps=5)
    v, n, seg = [], 14, 40  # The horn
    for i in range(n + 1):
        t = i / n
        c = Vector((-.18 + .42 * t ** 1.3, .10 - .02 * t, 1.12 + .34 * t ** .8))
        q = .018 + .26 * t ** 2.6
        d = Vector((.75 * t + .1, 0, 1 - .55 * t)).normalized()
        u = Vector((0, 1, 0))
        w = d.cross(u)
        v += [c + (u * math.cos(a) + w * math.sin(a)) * q * (1 + .05 * t * t * math.cos(a * 9)) for a in (j * TAU / seg for j in range(seg))]
    f = [(i * seg + j, i * seg + (j + 1) % seg, (i + 1) * seg + (j + 1) % seg, (i + 1) * seg + j) for i in range(n) for j in range(seg)]
    m.add(v, f, BRASS, "Brass", smooth=True)
    m.add(v, [q[::-1] for q in f], (.62, .20, .18), "Enamel", smooth=True)
    return m


def coat_rack():
    m = Kit("CoatRack")
    m.lathe((0, 0, .08), [(0, 0), (.05, 0), (.03, .06), (.022, .10), (.022, 1.66), (.04, 1.70), (0, 1.76)], NUT, "Walnut", 16)
    for i in range(4):
        a = i * TAU / 4 + .4
        x, y = math.cos(a), math.sin(a)
        m.tube([(.02 * x, .02 * y, .24), (.16 * x, .16 * y, .20), (.25 * x, .25 * y, .09)], .016, NUT, "Walnut", 8, steps=5)
        m.tube([(.02 * x, .02 * y, 1.52), (.12 * x, .12 * y, 1.50), (.18 * x, .18 * y, 1.60)], .011, BRASS, "Brass", 8, steps=5)
    for a, c, L in ((.4, PLUMB, 1.0), (.4 + TAU / 4, MUST, .55), (.4 + TAU / 2, (.28, .36, .30), .92)):
        x, y = .16 * math.cos(a), .16 * math.sin(a)
        m.surface(lambda u, v: (x + (.05 + .13 * v ** .7) * math.cos(u * TAU) * (1 + .10 * math.sin(u * 5 * TAU)), y + (.04 + .11 * v ** .7) * math.sin(u * TAU) * (1 + .10 * math.sin(u * 5 * TAU)), 1.58 - L * v), 40, 12, c, "Weave", double=True)
    m.lathe((0, 0, 1.76), [(.20, .0), (.10, .015), (.095, .09), (.06, .13), (0, .135)], (.80, .62, .34), "Weave", 30)
    m.lathe((0, 0, 1.76), [(.098, .02), (.098, .05)], PLUMB, "Velvet", 30)
    m.tube([(.30, -.12, .10), (.27, -.10, .80), (.25, -.09, .92), (.20, -.08, .93)], .012, NUT, "Walnut", 8)
    return m


def kitchen_wall():
    """Shelves, tiles, pans and a sink corner that go with the kitchen from the pack. 5.4 m along Y, facing +X."""
    m, r = Kit("KitchenWall"), random.Random(31)
    m.box((.045, 0, 1.62), (.02, 5.3, .92), (.93, .90, .80), "Tile", .002)
    m.box((.05, 0, 2.09), (.03, 5.32, .035), (.42, .60, .54), "Enamel", .008)
    for z, a, b in ((2.32, -1.5, .5), (2.32, 1.15, 2.6)):
        m.box((.17, (a + b) / 2, z), (.26, b - a, .04), OAK, "Walnut", .01)
        for y in (a + .15, b - .15):
            m.tube([(.05, y, z - .22), (.24, y, z - .02)], .012, INKY, "Steel", 8)
        y = a + .08
        while y < b - .08:
            k = r.random()
            if k < .35:
                q = r.choice([(.92, .88, .80), (.42, .60, .54), (.86, .60, .20)])
                for e in range(r.randint(3, 6)):
                    m.lathe((.17, y + .05, z + .02 + e * .015), [(0, 0), (.05, 0), (.10, .014), (.096, .018), (0, .006)], q, "Enamel", 24)
                y += .24
            elif k < .7:
                q = r.randint(0, 7)
                m.box((.17, y + .02, z + .09), (.10, .10, .14), [(.7, .3, .25), (.3, .45, .45), (.8, .6, .3), (.5, .55, .4)][q % 4], "Enamel", .012)
                m.pic(f"tin{q}", (.2215, y + .02, z + .09), .085, .12)
                y += .135
            else:
                m.lathe((.17, y + .02, z + .02), [(0, 0), (.05, 0), (.052, .13), (.04, .15)], (.9, .95, .95), "Glass", 20)
                m.lathe((.17, y + .02, z + .025), [(0, 0), (.045, 0), (.046, r.uniform(.05, .11)), (0, .10)], r.choice([(.80, .62, .36), (.62, .22, .14), (.90, .84, .70), (.34, .20, .12)]), "Satin", 18)
                m.lathe((.17, y + .02, z + .168), [(.042, 0), (.042, .018), (0, .02)], OAK, "Walnut", 16)
                y += .14
    m.cyl((.11, -1.45, 1.98), (.11, .45, 1.98), .012, colour=BRASS, slot="Brass")
    for i, y in enumerate((-1.30, -1.02, -.72, -.44, -.18, .06, .30)):  # Pans and ladles on a rail
        m.tube([(.11, y, 1.99), (.13, y, 1.96), (.11, y, 1.93)], .004, INKY, "Steel", 6)
        if i < 4:
            s, c = (.13, .11, .095, .08)[i], (.80, .42, .24)
            m.cyl((.09, y, 1.80 - s), (.14, y, 1.80 - s), s * .93, s, c, "Brass", 36)
            m.box((.12, y, 1.86), (.012, .022, .14), INKY, "Steel", .004)
        else:
            m.box((.11, y, 1.83), (.008, .018, .20), CHROME_, "Chrome", .003)
            m.pillow((.12, y, 1.71), (.03, .075, .07), CHROME_, "Chrome", .9)
    for i, y in enumerate((1.45, 1.75, 2.05)):
        m.tube([(.10, y, 2.06), (.12, y, 2.02)], .004, INKY, "Steel", 6)
        m.surface(lambda u, v: (.10 + .02 * math.sin(u * 5 * math.pi) * v, y - .09 + .18 * u, 2.02 - .36 * v), 20, 8, [(.80, .30, .28), (.92, .88, .80), DUSK][i], "Weave", double=True)
    for i in range(5):  # Garlic, onions and herbs hung up to dry
        m.pillow((.12, .72, 2.18 - i * .055), (.06, .07, .06), (.92, .88, .80) if i % 2 else (.72, .42, .22), "Satin", .9)
    leaves(m, .14, .92, 2.24, -.26, .10, 14, (.36, .46, .26), .05, .2, 9)
    return m


CHROME_ = (.86, .87, .88)


def kettle():
    m, c = Kit("Kettle"), (.82, .30, .22)
    m.lathe((0, 0, 0), [(0, 0), (.09, 0), (.115, .03), (.11, .09), (.07, .135), (.045, .145)], c, "Enamel", 36)
    m.lathe((0, 0, .145), [(.05, 0), (.04, .012), (.012, .02), (.016, .035), (0, .042)], c, "Enamel", 24)
    m.tube([(0, .10, .06), (0, .16, .09), (0, .19, .14)], [.022, .016, .011], c, "Enamel", 12, steps=5)
    m.tube([(0, -.085, .12), (0, -.06, .24), (0, .06, .24), (0, .075, .125)], .010, NUT, "Walnut", 10, steps=6)
    return m


def pendant():
    """A tasselled lamp over the room. Hangs from 0 to -1."""
    m = Kit("HomePendant")
    m.cyl((0, 0, -.70), (0, 0, 0), .008, colour=(.35, .22, .12), slot="Weave", seg=8)
    m.lathe((0, 0, -1.0), [(.36, 0), (.34, .10), (.25, .22), (.10, .30), (.04, .32)], (1, .74, .42), "Glow", 48, glow=.42)
    for i in range(8):
        a = i * TAU / 8
        m.tube([(q * math.cos(a), q * math.sin(a), -1.0 + z) for q, z in ((.362, 0), (.342, .10), (.252, .222), (.10, .302))], .007, (.55, .28, .20), "Weave", 6)
    for i in range(72):
        a = i * TAU / 72
        m.tube([(.36 * math.cos(a), .36 * math.sin(a), -1.0), (.36 * math.cos(a), .36 * math.sin(a), -1.07)], .0055, (.80, .52, .26), "Knit", 5)
    return m


MODELS = dict(HomeShell=home_shell, HomeWindow=home_window, Shaft=light_shaft, Fireplace=fireplace, WingChair=wing_chair, OldSofa=sofa, LowTable=low_table, YarnBasket=yarn_basket, FloorLamp=floor_lamp, TableLamp=table_lamp,
              SideTable=side_table, DayBed=day_bed, Wardrobe=wardrobe, RoofLadder=roof_ladder, PhotoWall=photo_wall, BookCase=book_case, CatBed=cat_bed, KnitPile=floor_blanket, HomeRug=home_rug, Gramophone=gramophone, CoatRack=coat_rack,
              KitchenWall=kitchen_wall, Kettle=kettle, HomePendant=pendant, HangingPlant=hanging_plant,
              PlantTall=plant("PlantTall", (.78, .44, .30), 1.05, .55, 16, (.22, .44, .22), .22, .4), PlantStand=plant("PlantStand", (.88, .80, .68), .42, .34, 16, (.30, .50, .24), .12, .9, .62),
              PlantSmall=plant("PlantSmall", (.30, .50, .52), .34, .26, 14, (.34, .52, .26), .09, .8))
