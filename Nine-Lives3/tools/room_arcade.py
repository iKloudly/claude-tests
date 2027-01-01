"""The Nine Bit Arcade (14 m wide, 12 m deep) and Mabel's milk bar (the same size)."""
from room_kit import *

CHROME, INK = (.86, .87, .88), (.06, .055, .08)
PALE, CHERRY, JADE = (.95, .90, .80), (.66, .07, .09), (.42, .70, .62)
EDGES = [(1, .45, .15), (1, .15, .30), (.15, .85, .75), (.55, .25, 1), (1, .28, .65), (1, .75, .15)]


def side_shape():
    """The outline of a cabinet seen from the side, as (x, z)."""
    return [(-.40, .10), (.34, .10), (.36, .18), (.36, .76), (.46, .86), (.47, .95), (.20, 1.06), (.12, 1.48), (.17, 1.56), (.33, 1.62), (.34, 1.88), (.26, 1.93), (-.40, 1.93)]


def cabinet(n):
    m, P, c = Kit(f"Cabinet{n}"), side_shape(), EDGES[n]
    x, y, w, h = ART[f"side{n}"]
    for k in (-1, 1):
        v = [(a, k * .39, b) for a, b in P]
        uv = [((x + w * (.03 + .94 * ((a + .40) / .87 if k > 0 else 1 - (a + .40) / .87))) / 4096, 1 - (y + h * (1 - (b - .10) / 1.83)) / 4096) for a, b in P]
        m.add(v, [tuple(range(len(v)))[::-k]], (.95, .95, .95), "Art", uv=[uv[::-k]])
        m.add([(a, k * .355, b) for a, b in P], [tuple(range(len(v)))[::k]], INK, "Satin")
        m.tube([(a, k * .3725, b) for a, b in P], .021, c, "Rubber", 8, True)
    m.box((-.03, 0, .06), (.70, .70, .10), INK, "Rubber", .01)
    m.box((-.385, 0, 1.0), (.03, .72, 1.80), INK, "Satin", .004)
    m.box((-.08, 0, 1.905), (.66, .72, .03), INK, "Satin", .006)
    m.box((.345, 0, .47), (.02, .71, .60), INK, "Enamel", .006)
    m.box((.362, 0, .44), (.02, .36, .44), (.15, .15, .17), "Steel", .012)  # Coin door
    for k in (-1, 1):
        m.box((.378, k * .085, .55), (.02, .085, .12), (1, .30, .12), "Glow", .008, glow=.55)
        m.box((.392, k * .085, .555), (.006, .008, .05), INK, "Satin", .001)
        m.box((.376, k * .085, .34), (.012, .10, .10), INK, "Satin", .006)
    with m.move(.335, 0, .955, pitch=22):  # Controls
        m.box((0, 0, 0), (.30, .71, .03), INK, "Enamel", .01)
        m.box((.0, 0, .0165), (.27, .68, .002), shade(c, .55), "Enamel", .0005)
        for k in (-1, 1) if n % 2 else (-1,):
            m.lathe((.02, k * .20 - .02, .018), [(.032, 0), (.028, .010), (.009, .016), (.008, .075), (0, .08)], CHROME, "Chrome", 16)
            m.ball((.02, k * .20 - .02, .105), .028, (EDGES[n], (.9, .1, .1))[k > 0], "Enamel", 14)
        for i in range(6):
            a, b = .035 - (i // 3) * .075, .06 + (i % 3) * .085 + (i // 3) * .015
            m.lathe((a, b, .018), [(.030, 0), (.029, .010), (.021, .014), (.021, .022), (0, .025)], [(1, .85, .2), (.95, .2, .2), (.2, .7, 1)][i % 3], "Enamel", 16)
        for k in (-1, 1):
            m.lathe((-.10, k * .05, .018), [(.018, 0), (.016, .010), (0, .013)], (1, .95, .85), "Glow", 12, glow=.5)
    m.box((.205, 0, 1.30), (.012, .71, .52), INK, "Satin", .003, rot=(0, -10.5, 0))
    i, sc = n, []
    u0, v1 = (i % 4) / 4, 1 - (i // 4) / 2
    s = .245

    def glassy(u, v):  # A picture tube bulges a little
        a, b = (u - .5) * 2, (v - .5) * 2
        q = 1 - .05 * (a * a + b * b)
        return (.030 * (1 - .5 * (a * a + b * b)), -a * s * q * 1.12, b * s * q)
    with m.move(.200, 0, 1.285, pitch=-10.5):
        m.surface(glassy, 12, 12, (1, 1, 1), "Screen", uv=lambda u, v: (u0 + (.01 + .98 * u) / 4, v1 - (.01 + .98 * (1 - v)) / 2))
        for k in (-1, 1):
            m.box((.03, k * .325, 0), (.05, .085, .58), (.10, .10, .12), "Satin", .02)
            m.box((.03, 0, k * .272), (.05, .60, .045), (.10, .10, .12), "Satin", .015)
    m.box((.17, 0, 1.575), (.24, .71, .02), INK, "Satin", .003)
    for q in range(9):
        m.box((.13 + .02 * (q // 3), -.12 + .03 * q, 1.563), (.012, .012, .004), (.3, .3, .32), "Satin", .001)
    m.pic(f"sign{n}", (.342, 0, 1.75), .70, .235, slot="ArtGlow", glow=1, pitch=-2)
    for z in (1.625, 1.875):
        m.box((.345, 0, z), (.03, .72, .022), CHROME, "Chrome", .006)
    return m


def pinball():
    m = Kit("Pinball")
    for x in (-.55, .52):
        for y in (-.27, .27):
            m.tube([(x, y, .92 if x < 0 else .78), (x * 1.04, y * 1.04, .10)], .026, CHROME, "Chrome", 8)
            m.cyl((x * 1.04, y * 1.04, .085), (x * 1.04, y * 1.04, .11), .035, colour=INK, slot="Rubber")
    with m.move(0, 0, .92, pitch=6):
        m.box((0, 0, 0), (1.35, .64, .26), (.30, .07, .30), "Enamel", .02)
        for k in (-1, 1):
            m.pic("side4", (0, k * .322, 0), 1.30, .22, yaw=k * 90, part=(2080, 3080, 448, 140))
            m.box((0, k * .315, .15), (1.38, .035, .05), CHROME, "Chrome", .012)
        m.box((.67, 0, .13), (.06, .66, .08), CHROME, "Chrome", .02)
        m.box((0, 0, .128), (1.28, .58, .006), (.09, .25, .42), "Enamel", .001)
        m.pic("poster11", (-.02, 0, .134), .56, 1.24, pitch=-90, yaw=0, colour=(1.1, 1.1, 1.1), slot="ArtGlow", glow=.35)
        for i, (x, y) in enumerate(((-.32, -.10), (-.22, .10), (-.42, .08))):
            m.lathe((x, y, .135), [(.05, 0), (.05, .02), (.036, .03), (.036, .05), (.06, .055), (.055, .07), (0, .075)], (1, (.35, .75, .2)[i], .3), "Glow", 24, glow=.8)
        for k in (-1, 1):
            m.box((.44, k * .09, .15), (.03, .14, .025), (1, .95, .9), "Enamel", .01, yaw=k * 28)
            m.cyl((.50, k * .335, .02), (.50, k * .35, .02), .022, colour=(.9, .1, .1), slot="Enamel")

        m.box((0, 0, .172), (1.28, .60, .004), (.8, .9, 1), "Glass", .001)
    m.box((-.58, 0, 1.52), (.20, .70, .80), INK, "Satin", .02)
    m.pic("poster11", (-.475, 0, 1.55), .62, .62, slot="ArtGlow", glow=.9, part=(1560, 1822, 440, 440))
    m.box((-.47, 0, 1.18), (.02, .62, .06), (1, .5, .15), "Glow", .004, glow=.7)
    m.pic("poster11", (-.684, 0, 1.52), .60, .60, yaw=180, part=(1560, 1822, 440, 440))
    return m


def claw():
    """The claw machine: 1.1 m square and 2.1 m high, full of toys that nobody has ever won."""
    m, r = Kit("Claw"), random.Random(3)
    c = (.85, .10, .42)
    m.box((0, 0, .46), (1.06, 1.06, .76), c, "Enamel", .05)
    m.box((.535, .28, .40), (.02, .32, .30), INK, "Satin", .01)
    m.box((.55, -.22, .42), (.02, .36, .20), (1, .85, .3), "Glow", .01, glow=.5)
    m.text("TRY AGAIN", (.565, -.22, .42), .075, c, "Enamel", .004)
    m.box((.56, 0, .84), (.24, .96, .05), INK, "Enamel", .015)
    m.lathe((.58, -.18, .865), [(.03, 0), (.009, .015), (.008, .08), (0, .09)], CHROME, "Chrome", 14)
    m.ball((.58, -.18, .97), .028, (.9, .1, .1), "Enamel", 14)
    m.lathe((.58, .14, .865), [(.045, 0), (.043, .015), (.032, .02), (.032, .035), (0, .04)], (1, .3, .2), "Glow", 20, glow=.8)
    for y in (-.5, .5):
        for x in (-.5, .5):
            m.box((x, y, 1.33), (.05, .05, 1.0), CHROME, "Chrome", .012)
    for k in (-1, 1):
        m.box((0, k * .51, 1.33), (.94, .006, .96), (.8, .9, 1), "Glass", .001)
    m.box((.51, 0, 1.33), (.006, .94, .96), (.8, .9, 1), "Glass", .001)
    m.box((-.50, 0, 1.33), (.02, .96, .98), (.75, .82, .88), "Chrome", .002)
    m.box((0, 0, 1.96), (1.08, 1.08, .30), c, "Enamel", .05)
    m.box((.545, 0, 1.96), (.02, .92, .22), (1, .85, .35), "Glow", .01, glow=.7)
    m.text("CLAW", (.56, 0, 1.96), .20, c, "Enamel", .005)
    m.box((0, 0, 1.80), (.90, .90, .02), (1, .92, .80), "Glow", .004, glow=.8)
    m.box((0, .08, 1.76), (.92, .04, .04), CHROME, "Chrome", .008)
    m.cyl((.05, .08, 1.50), (.05, .08, 1.76), .012, colour=CHROME, slot="Chrome")
    m.lathe((.05, .08, 1.43), [(0, 0), (.05, .01), (.055, .05), (.02, .08)], CHROME, "Chrome", 20)
    for i in range(3):
        a = i * TAU / 3
        m.tube([(.05 + q * math.cos(a), .08 + q * math.sin(a), z) for q, z in ((.04, 1.45), (.12, 1.40), (.11, 1.30), (.05, 1.25))], .010, CHROME, "Chrome", 8, steps=4)
    for i in range(46):
        x, y = r.uniform(-.38, .38), r.uniform(-.38, .38)
        toy(m, x, y, .90 + r.uniform(0, .16), r.uniform(.055, .08), r.uniform(0, 360), r, r.uniform(-60, 60))
    return m


def toy(m, x, y, z, s, yaw, r, roll=0):
    """A plush cat, fish or bear. s is half its width."""
    c = r.choice([(.90, .30, .28), (.95, .62, .18), (.20, .62, .66), (.93, .55, .68), (.56, .40, .80), (.92, .87, .78), (.42, .66, .36)])
    kind = r.random()
    with m.move(x, y, z, yaw=yaw, roll=roll, s=s):
        if kind < .22:
            m.pillow((0, 0, .8), (1.0, 2.4, 1.2), c, "Knit", .9, seg=20)
            m.pillow((0, 1.4, .8), (.4, .9, 1.3), shade(c, .8), "Knit", .9, seg=14)
            for k in (-1, 1):
                m.ball((k * .42, -.7, 1.0), .17, INK, "Enamel", 8)
            return
        m.pillow((0, 0, .7), (1.5, 1.6, 1.5), c, "Knit", .9, seg=20)
        m.pillow((.1, 0, 1.85), (1.35, 1.5, 1.25), c, "Knit", .9, seg=20)
        m.pillow((.55, 0, 1.68), (.7, .8, .55), shade(c, 1.3), "Knit", .9, seg=12)
        for k in (-1, 1):
            if kind < .65:
                m.cyl((0, k * .48, 2.25), (0, k * .60, 2.85), .30, .02, c, "Knit", 8)
            else:
                m.ball((0, k * .58, 2.40), (.16, .30, .30), c, "Knit", 10)
            m.ball((.66, k * .30, 2.02), .11, INK, "Enamel", 8)
            m.pillow((.55, k * .62, .30), (.9, .5, .5), shade(c, .9), "Knit", .9, seg=12)
            m.pillow((.35, k * .80, 1.05), (.45, .4, .8), c, "Knit", .9, seg=12)


def prize_counter():
    """A glass counter 4.6 m wide with the prize wall behind it. Faces +X, the wall is at x = -.95."""
    m, r = Kit("PrizeCounter"), random.Random(8)
    c = (.20, .12, .42)
    m.box((0, 0, .30), (.74, 4.6, .42), c, "Enamel", .03)
    m.box((.385, 0, .30), (.02, 4.4, .06), (1, .28, .72), "Glow", .006, glow=.9)
    for i in range(5):
        m.box((.35, -2.27 + i * 1.135, .80), (.04, .05, .56), CHROME, "Chrome", .01)
    m.box((.35, 0, .80), (.008, 4.5, .54), (.8, .9, 1), "Glass", .001)
    m.box((0, 0, .53), (.70, 4.5, .02), (.95, .92, .98), "Glow", .002, glow=.20)
    m.box((-.05, 0, .80), (.55, 4.5, .012), (.8, .9, 1), "Glass", .001)
    m.box((0, 0, 1.095), (.82, 4.7, .05), (.12, .10, .16), "Enamel", .015)
    m.box((.42, 0, 1.095), (.02, 4.7, .055), CHROME, "Chrome", .008)
    for z, n in ((.55, 34), (.81, 30)):
        for i in range(n):
            y = -2.15 + i * 4.3 / (n - 1)
            if r.random() < .5:
                toy(m, r.uniform(-.1, .15), y, z, r.uniform(.045, .06), r.uniform(-30, 30), r)
            else:
                m.box((r.uniform(-.1, .15), y, z + .05), (.08, r.uniform(.07, .11), r.uniform(.07, .13)), r.choice(EDGES), "Enamel", .008, yaw=r.uniform(-20, 20))
    m.box((-.93, 0, 1.95), (.03, 5.6, 2.9), (.10, .06, .20), "Satin", .005)
    for i, z in enumerate((1.25, 1.75, 2.25, 2.72)):
        m.box((-.77, 0, z), (.30, 5.4, .03), (.16, .10, .30), "Enamel", .008)
        m.box((-.63, 0, z - .022), (.02, 5.4, .012), EDGES[(i + 1) % 6], "Glow", .003, glow=.8)
        y = -2.55
        while y < 2.55:
            s = r.uniform(.075, .125)
            if i == 3 and abs(y) < 1.9:
                y += .2
                continue
            toy(m, -.77, y, z + .015, s, r.uniform(-25, 25), r)
            y += s * 2.3 + r.uniform(0, .06)
    m.box((.05, 1.7, 1.24), (.34, .40, .24), INK, "Enamel", .03)  # The till, and a jar of tokens
    m.box((.10, 1.7, 1.42), (.10, .34, .13), (.2, 1, .75), "Glow", .01, glow=.5, rot=(0, -12, 0))
    m.lathe((.12, -1.5, 1.12), [(0, 0), (.11, 0), (.12, .04), (.12, .22), (.09, .26), (.09, .28)], (.85, .95, 1), "Glass", 28)
    for i in range(80):
        a, q = r.random() * TAU, r.random() ** .5 * .10
        m.cyl((.12 + q * math.cos(a), -1.5 + q * math.sin(a), 1.125 + r.uniform(0, .13)), (.12 + q * math.cos(a) + .003, -1.5 + q * math.sin(a), 1.13 + r.uniform(0, .13)), .018, colour=BRASS, slot="Brass", seg=8)
    m.box((.30, .2, 1.13), (.20, .30, .012), (1, .9, .4), "Satin", .002, yaw=9)
    return m


def nine_sign():
    m = Kit("NineSign")
    m.neon("NINE BIT", (.06, 0, .10), .66, (1, .25, .70), .017, back=(.08, .05, .16))
    y = -1.62  # A cat made of squares runs under it
    for i in range(27):
        m.box((.05, y + i * .125, -.40), (.02, .07, .035), (.20, .95, .95), "Glow", .004, glow=.8 if i % 3 else .2)
    return m


def air_hockey():
    """2.3 m along X and 1.2 m wide."""
    m = Kit("AirHockey")
    for k in (-1, 1):
        m.box((k * .72, 0, .42), (.42, .74, .66), INK, "Enamel", .05)
        m.box((k * .72, 0, .42), (.44, .60, .10), (.2, .9, 1), "Glow", .01, glow=.7)
    m.box((0, 0, .78), (2.26, 1.20, .14), (.22, .10, .42), "Enamel", .05)
    m.box((0, 0, .852), (2.08, 1.02, .008), (.90, .94, .98), "Enamel", .002)
    m.box((0, 0, .857), (.02, 1.02, .002), (.9, .15, .25), "Enamel", .0005)
    inlay = [(q, a) for a in np.linspace(0, TAU, 49) for q in (.17, .185)]
    m.add([(q * math.cos(a), q * math.sin(a), .8575) for q, a in inlay], [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(48)], (.9, .15, .25), "Enamel")
    for k in (-1, 1):
        m.box((0, k * .555, .885), (2.26, .07, .08), CHROME, "Chrome", .02)
        m.box((k * 1.09, 0, .885), (.07, 1.18, .08), CHROME, "Chrome", .02)
        m.box((k * 1.128, 0, .84), (.01, .40, .06), INK, "Satin", .004)
        m.box((0, k * .605, .78), (2.0, .012, .03), (1, .25, .70), "Glow", .004, glow=.9)
        m.lathe((k * .62, k * .18, .858), [(.07, 0), (.072, .02), (.05, .03), (.022, .035), (.020, .07), (0, .08)], [(1, .3, .2), (.2, .6, 1)][k > 0], "Enamel", 24)
    m.cyl((.12, -.22, .858), (.12, -.22, .868), .04, colour=(1, .35, .1), slot="Glow", glow=.7)
    m.tube([(0, -.58, .85), (0, -.58, 1.95), (0, 0, 2.02), (0, .58, 1.95), (0, .58, .85)], .025, CHROME, "Chrome", 10, steps=4)
    m.box((0, 0, 1.88), (.12, .62, .22), INK, "Enamel", .02)
    for k in (-1, 1):
        m.text("9 : 0", (k * .064, 0, 1.88), .19, (1, .30, .20), "Glow", .003, yaw=0 if k > 0 else 180, glow=.9)
    return m


def change_machine():
    m = Kit("ChangeMachine")
    m.box((0, 0, .92), (.46, .62, 1.66), (.90, .62, .10), "Enamel", .04)
    m.box((.235, 0, 1.50), (.02, .52, .32), (1, .95, .8), "Glow", .01, glow=.6)
    m.text("CHANGE", (.25, 0, 1.55), .13, (.7, .1, .1), "Enamel", .004)
    m.text("NOT ADVICE", (.25, 0, 1.44), .07, INK, "Enamel", .004)
    m.box((.235, 0, 1.12), (.03, .24, .10), CHROME, "Chrome", .01)
    m.box((.252, 0, 1.12), (.004, .15, .012), INK, "Satin", .001)
    m.box((.235, 0, .74), (.03, .36, .18), CHROME, "Chrome", .02)
    m.box((.250, 0, .74), (.01, .29, .12), INK, "Satin", .02)
    return m


def arcade_shell():
    m, r = Kit("ArcadeShell"), random.Random(14)
    m.box((-6, 0, .078), (11.4, 13.4, .012), (1, 1, 1), "Carpet", .001)
    walls = [((-11.68, 0), 13.4, 0), ((-6, -6.68), 11.4, 90), ((-6, 6.68), 11.4, -90), ((-.32, 4.0), 5.4, 180), ((-.32, -4.0), 5.4, 180)]
    for (x, y), L, yaw in walls:
        with m.move(x, y, 0, yaw=yaw):
            m.box((0, 0, 1.9), (.04, L, 3.65), (.085, .06, .15), "Satin", .002)
            m.box((.02, 0, .14), (.05, L, .16), INK, "Rubber", .01)
            for i, (z, c) in enumerate(((2.10, (.95, .24, .50)), (2.24, (.96, .56, .16)), (2.38, (.98, .82, .30)), (2.52, (.15, .68, .68)))):  # Painted stripes, all the way round
                m.box((.022, 0, z), (.006, L, .11), shade(c, .55), "Enamel", .001)
            for z, c in ((3.22, (1, .25, .70)), (3.08, (.20, .90, .95))):
                m.tube([(.09, -L / 2 + .15, z), (.09, L / 2 - .15, z)], .016, c, "Glow", 8, glow=.95)
                for q in np.linspace(-L / 2 + .4, L / 2 - .4, int(L)):
                    m.box((.05, q, z), (.06, .03, .03), CHROME, "Chrome", .004)
    m.box((-6, 0, 3.69), (11.4, 13.4, .04), (.03, .025, .06), "Satin", .001)
    for i in range(6):  # Black slats under the ceiling, and stars between them
        m.box((-1.2 - i * 1.95, 0, 3.55), (.12, 13.3, .22), (.05, .04, .09), "Satin", .01)
    for i in range(170):
        m.ball((r.uniform(-11.5, -.5), r.uniform(-6.5, 6.5), 3.665), r.uniform(.008, .016), r.choice([(1, .95, .85), (.6, .85, 1), (1, .6, .9)]), "Glow", 6, glow=1)
    for y, n in ((-5.55, 12), (-4.75, 13), (4.75, 9), (5.55, 8), (3.95, 5), (-3.95, 10)):
        m.framed(f"poster{n}", (-.36, y, 1.72 if abs(y) != 4.75 else 1.62), .60, .90, yaw=180, slot="Chrome", wood=CHROME, t=.03) if abs(y) != 4.75 else None
    return m


# ---------------------------------------------------------------- the milk bar
def milk_shell():
    m, r = Kit("MilkShell"), random.Random(15)
    m.box((-6, 0, .06), (11.4, 13.4, .03), (.30, .28, .26), "Satin", .001)
    s = SIZE["Marble"]
    for i in range(20):
        for j in range(23):
            x, y, d = -11.7 + i * .57, -6.7 + j * .5826, (.57, .5826)
            dark = (i + j) % 2
            a, b = r.random(), r.random()
            P = [(x + .003, y + .003), (x + d[0] - .003, y + .003), (x + d[0] - .003, y + d[1] - .003), (x + .003, y + d[1] - .003)]
            m.add([(*p, .086) for p in P], [(0, 1, 2, 3)], shade((.10, .10, .11) if dark else (.96, .93, .87), r.uniform(.92, 1.05)), "MarbleDark" if dark else "Marble", uv=[[(p[0] / s + a, p[1] / s + b) for p in P]])
    walls = [((-11.68, 0), 13.4, 0), ((-6, -6.68), 11.4, 90), ((-6, 6.68), 11.4, -90), ((-.32, 4.0), 5.4, 180), ((-.32, -4.0), 5.4, 180)]
    for (x, y), L, yaw in walls:
        with m.move(x, y, 0, yaw=yaw):
            m.box((0, 0, 2.45), (.04, L, 2.5), (.90, .66, .62), "Satin", .002)
            m.box((.015, 0, .66), (.05, L, 1.20), (.62, .82, .74), "Tile", .003)
            for z, h in ((1.28, .05), (1.36, .02), (.13, .10)):
                m.box((.05, 0, z), (.05, L, h), CHROME, "Chrome", .010)
            m.run([(0, 3.30), (.05, 3.31), (.10, 3.44), (.26, 3.58), (.30, 3.66), (0, 3.70)], [(.02, -L / 2), (.02, L / 2)][::-1], PALE)
            m.tube([(.24, -L / 2 + .2, 3.50), (.24, L / 2 - .2, 3.50)], .014, (1, .35, .50), "Glow", 8, glow=.85)
    n = 12
    for i in range(10):  # A pressed tin ceiling
        for j in range(n):
            x, y, w, d = -.6 - i * 1.11, -6.4 + j * 12.8 / n, 1.11, 12.8 / n
            m.box((x - w / 2, y + d / 2, 3.690), (w - .02, d - .02, .03), PALE, "Enamel", .012)
            m.box((x - w / 2, y + d / 2, 3.672), (w * .70, d * .70, .03), shade(PALE, .96), "Enamel", .020)
            m.lathe((x - w / 2, y + d / 2, 3.60), [(0, .0), (.05, .015), (.09, .05), (.16, .06)][::-1], PALE, "Enamel", 20)
    for k in (-1, 1):
        for i, p in enumerate((5, 6, 7)):
            m.framed(f"poster{(p + (k > 0)) if p < 7 else 5 + (k > 0)}", (-2.35 - i * 2.35, k * 6.63, 2.32), .74, 1.11, yaw=-k * 90, slot="Chrome", wood=CHROME, t=.03)
    return m


def milk_counter():
    """9 m of counter in quilted steel, with rounded ends. Customers sit on the +X side."""
    m, L, R = Kit("MilkCounter"), 9.0, .42

    def edge(r, n=14):
        return [(r * math.cos(a), -L / 2 + R + r * math.sin(a)) for a in np.linspace(-math.pi / 2, 0, n)] + [(r * math.cos(a), L / 2 - R + r * math.sin(a)) for a in np.linspace(0, math.pi / 2, n)]

    def skirt(r, z0, z1, colour, slot, quilt=0):
        P, d = [], 0
        E = edge(r)
        long = []
        for i, p in enumerate(E):  # The straight part needs more points than its two ends
            if i == 14:
                long += [(r, y) for y in np.linspace(E[13][1], p[1], 200 if quilt else 2)[1:-1]]
            long.append(p)
        rows = 26 if quilt else 1
        v = []
        for i, p in enumerate(long):
            d += math.dist(p, long[i - 1]) if i else 0
            q = Vector((p[0], p[1] - max(min(p[1], L / 2 - R), -L / 2 + R), 0)).normalized()
            for k in range(rows + 1):
                z = z0 + (z1 - z0) * k / rows
                a, b = (d + z) / .14, (d - z) / .14
                bump = quilt * (abs(math.sin(math.pi * a)) * abs(math.sin(math.pi * b))) ** .5 if quilt else 0
                v.append((p[0] + q.x * bump, p[1] + q.y * bump, z))
        n = rows + 1
        m.add(v, [(i * n + k, (i + 1) * n + k, (i + 1) * n + k + 1, i * n + k + 1) for i in range(len(long) - 1) for k in range(rows)], colour, slot, smooth=True)

    def top(r, z, h, colour, slot):
        E = [(-.42, -L / 2 + .0)] + edge(r) + [(-.42, L / 2 - .0)]
        m.add([(*p, z) for p in E], [tuple(range(len(E)))], colour, slot)
        m.add([(*p, z - h) for p in E], [tuple(range(len(E)))[::-1]], colour, slot)
        m.tube([(p[0], p[1], z - h / 2) for p in E], h * .56, CHROME, "Chrome", 10)
    skirt(R - .02, .08, 1.05, CHROME, "Chrome")
    skirt(R, .26, .92, (.90, .91, .92), "Chrome", .020)
    for z in (.20, .95):
        skirt(R + .012, z - .045, z + .045, CHERRY, "Enamel")
        for e in (-.05, .05):
            m.tube([(p[0] * 1.045, p[1], z + e) for p in edge(R)], .010, CHROME, "Chrome", 8)
    m.tube([(p[0] * 1.36, p[1] + (.12 if p[1] > 0 else -.12) * (p[0] < .1), .22) for p in edge(R)], .028, BRASS, "Brass", 10)
    m.box((-.40, 0, .56), (.02, L - .1, .98), PALE, "Enamel", .004)
    top(R + .10, 1.125, .055, (.93, .30, .30), "Enamel")
    r = random.Random(4)
    for i in range(6):  # Napkins, sugar, sauce and menus
        y = -3.6 + i * 1.44
        m.box((.10, y, 1.21), (.11, .17, .17), CHROME, "Chrome", .02)
        m.box((.10, y, 1.215), (.115, .12, .12), IVORY, "Satin", .004)
        for e, c, h in ((.16, CHERRY, .17), (.235, (.85, .62, .12), .17)):
            m.lathe((.10, y + e, 1.125), [(0, 0), (.032, 0), (.034, .10), (.024, .14), (.008, h), (0, h)], c, "Enamel", 14)
        m.lathe((.08, y - .15, 1.125), [(0, 0), (.036, 0), (.040, .11), (.030, .12)], (.95, .95, .95), "Glass", 16)
        m.lathe((.08, y - .15, 1.245), [(.034, 0), (.034, .02), (.008, .05), (.007, .07)], CHROME, "Chrome", 14)
    for y, c in ((-2.75, (.97, .66, .72)), (.62, (.96, .90, .76)), (2.1, (.55, .34, .22))):
        shake(m, .20, y, 1.125, c)
    m.lathe((.0, -1.45, 1.125), [(0, 0), (.09, 0), (.03, .03), (.025, .12), (.20, .14), (.205, .15), (0, .15)], (.95, .93, .90), "Enamel", 36)  # Pie under a dome
    m.lathe((.0, -1.45, 1.275), [(0, 0), (.16, 0), (.185, .05), (.15, .075), (0, .085)], (.78, .48, .20), "Satin", 36)
    m.lathe((.0, -1.45, 1.275), [(.195, 0), (.195, .12), (.14, .21), (0, .24)], (.9, .95, 1), "Glass", 36)
    m.ball((.0, -1.45, 1.53), .022, CHROME, "Chrome", 12)
    with m.move(-.10, 3.1, 1.125):  # The till
        c = (.70, .10, .10)
        m.box((0, 0, .08), (.44, .46, .16), c, "Enamel", .03)
        m.box((-.08, 0, .28), (.26, .44, .30), c, "Enamel", .06)
        m.box((-.08, 0, .47), (.14, .38, .13), CHROME, "Chrome", .03)
        m.box((-.007, 0, .47), (.004, .30, .08), (1, .9, .65), "Glow", .001, glow=.6)
        m.text("$9", (-.002, 0, .47), .08, INK, "Enamel", .002)
        for i in range(15):
            m.cyl((.08 + (i // 5) * .045, -.15 + (i % 5) * .075, .22 - (i // 5) * .035), (.095 + (i // 5) * .045, -.15 + (i % 5) * .075, .245 - (i // 5) * .035), .021, colour=IVORY, slot="Enamel", seg=12)
        m.tube([(0, .24, .22), (.02, .29, .24), (.10, .29, .38)], .012, CHROME, "Chrome", 8)
        m.ball((.10, .29, .39), .024, INK, "Enamel", 12)
    return m


def shake(m, x, y, z, c, s=1.0):
    with m.move(x, y, z, s=s):
        m.lathe((0, 0, 0), [(0, 0), (.045, 0), (.046, .008), (.016, .022), (.016, .035), (.036, .06), (.046, .20), (.052, .235)], (.95, .97, 1), "Glass", 24)
        m.lathe((0, 0, .058), [(0, 0), (.030, .004), (.041, .13), (.045, .165), (0, .17)], c, "Enamel", 24)
        for i in range(5):
            m.pillow((.010 * math.cos(i * 2), .010 * math.sin(i * 2), .235 + i * .013), (.095 - i * .017, .095 - i * .017, .036), (1, .98, .94), "Enamel", .9, seg=16)
        m.ball((0, 0, .318), .014, (.80, .05, .06), "Enamel", 12)
        m.tube([(.005, .015, .10), (.02, .045, .36), (.02, .075, .385)], .0055, CHERRY, "Enamel", 8)


def back_bar():
    """Shelves, machines and lit menus behind the counter: 9 m wide, facing +X, with the wall at x = -.35."""
    m, r = Kit("BackBar"), random.Random(6)
    m.box((0, 0, .52), (.62, 9.0, .86), (.58, .78, .70), "Enamel", .01)
    m.box((0, 0, .97), (.68, 9.1, .05), CHROME, "Steel", .012)
    for i in range(9):
        m.box((.315, -4 + i, .52), (.02, .92, .74), shade((.58, .78, .70), 1.12), "Enamel", .02)
        m.box((.335, -4 + i, .80), (.025, .34, .025), CHROME, "Chrome", .008)
    m.box((-.32, 0, 1.55), (.02, 9.0, 1.05), (.80, .84, .86), "Chrome", .003)
    for z in (1.42, 1.82):
        m.box((-.18, 0, z), (.26, 8.8, .025), (.8, .9, .95), "Glass", .004)
        m.tube([(-.05, -4.4, z), (-.05, 4.4, z)], .012, CHROME, "Chrome", 8)
        y = -4.25
        while y < 4.25:
            k = r.random()
            if k < .42:
                shake(m, -.18, y, z + .013, (.95, .95, .95), .92) if r.random() < .25 else m.lathe((-.18, y, z + .013), [(0, 0), (.035, 0), (.014, .02), (.014, .05), (.04, .09), (.05, .20)], (.92, .96, 1), "Glass", 18)
                y += .135
            elif k < .62:
                for q in range(r.randint(3, 7)):
                    m.lathe((-.18, y + .06, z + .013 + q * .016), [(0, 0), (.05, 0), (.095, .014), (.092, .018), (0, .006)], r.choice([PALE, (.93, .60, .64), (.55, .78, .70)]), "Enamel", 24)
                y += .25
            elif k < .85:
                c = r.choice([(.85, .30, .36), (.93, .72, .30), (.40, .22, .14), (.40, .64, .40), (.95, .85, .80)])
                m.lathe((-.18, y, z + .013), [(0, 0), (.04, 0), (.042, .15), (.018, .20), (.016, .25), (0, .255)], c, "Enamel", 16)
                m.box((-.137, y, z + .09), (.003, .05, .07), IVORY, "Satin", .001)
                y += .115
            else:
                m.lathe((-.18, y + .05, z + .013), [(0, 0), (.07, 0), (.08, .05), (.075, .15), (.06, .17)], (.9, .95, 1), "Glass", 24)
                for q in range(26):
                    a, d = r.random() * TAU, r.random() ** .5 * .055
                    m.ball((-.18 + d * math.cos(a), y + .05 + d * math.sin(a), z + .03 + r.random() * .10), .014, r.choice([(.9, .1, .2), (1, .8, .2), (.3, .7, .4), (1, .6, .75)]), "Enamel", 6)
                y += .22
    for y, n in ((-2.55, "shakes"), (2.55, "plates")):  # Lit menus
        m.box((-.24, y, 2.62), (.14, 2.62, 1.12), CHROME, "Chrome", .05)
        m.pic(n, (-.165, y, 2.62), 2.48, 1.0, slot="ArtGlow", glow=.8, part=None)
    for y in (-3.4, -3.05):  # Milkshake mixers
        c = JADE
        m.box((.02, y, 1.03), (.20, .17, .07), c, "Enamel", .02)
        m.tube([(-.05, y, 1.05), (-.05, y, 1.42)], .035, c, "Enamel", 14)
        m.pillow((.02, y, 1.47), (.24, .14, .15), c, "Enamel", .6)
        m.cyl((.06, y, 1.18), (.06, y, 1.42), .008, colour=CHROME, slot="Chrome")
        m.lathe((.06, y, 1.07), [(0, 0), (.045, 0), (.058, .19), (.060, .20)], CHROME, "Chrome", 24)
    with m.move(.02, -.95, .995):  # The coffee machine, which has never made coffee
        m.pillow((0, 0, .34), (.40, 1.05, .50), CHROME, "Chrome", .25)
        m.box((.05, 0, .05), (.46, 1.0, .08), CHROME, "Chrome", .02)
        m.box((.205, 0, .40), (.02, .80, .10), CHERRY, "Enamel", .02)
        m.text("CREAM", (.218, 0, .40), .08, PALE, "Enamel", .003)
        for y in (-.30, .30):
            m.cyl((.20, y, .24), (.26, y, .24), .045, colour=CHROME, slot="Chrome")
            m.cyl((.23, y, .19), (.23, y, .235), .05, colour=CHROME, slot="Chrome")
            m.tube([(.25, y, .21), (.42, y, .20)], .017, INK, "Enamel", 10)
            m.cyl((.20, y + .17, .52), (.215, y + .17, .52), .04, colour=IVORY, slot="Glow", glow=.3)
        for i in range(8):
            m.lathe((-.04 + (i % 2) * .10, -.38 + (i // 2) * .25, .60), [(0, 0), (.028, 0), (.040, .05), (.037, .05), (.0, .01)], PALE, "Enamel", 16)
    for i in range(5):  # Soda taps
        y = 1.0 + i * .13
        m.tube([(.06, y, .99), (.06, y, 1.22), (.13, y, 1.25), (.15, y, 1.18)], .012, CHROME, "Chrome", 8, steps=4)
        m.lathe((.06, y, 1.22), [(.010, 0), (.018, .03), (.022, .12), (.0, .15)], [CHERRY, JADE, (.9, .65, .15), (.93, .60, .64), PALE][i], "Enamel", 14)
    with m.move(.0, 3.1, .995):  # Glass case of cakes
        m.box((0, 0, .03), (.44, 1.3, .06), CHROME, "Chrome", .015)
        for z in (.06, .30, .53):
            m.box((0, 0, z), (.42, 1.28, .012), (.9, .95, 1), "Glass", .002)
        for x in (-.21, .21):
            for y in (-.64, .64):
                m.box((x, y, .30), (.02, .02, .50), CHROME, "Chrome", .005)
        m.box((0, 0, .56), (.44, 1.30, .02), CHROME, "Chrome", .008)
        m.box((.20, 0, .548), (.02, 1.2, .01), (1, .88, .65), "Glow", .002, glow=.9)
        for z in (.066, .306):
            for i in range(6):
                y, c = -.50 + i * .20, r.choice([(.95, .72, .76), (.42, .24, .15), (.96, .90, .78), (.86, .55, .25)])
                m.lathe((0, y, z), [(0, 0), (.085, 0), (.088, .008), (.0, .008)], PALE, "Enamel", 24)
                m.lathe((0, y, z + .008), [(0, 0), (.062, 0), (.066, .04), (.064, .075), (.045, .085), (0, .085)], c, "Enamel", 24)
                for q in range(6):
                    m.ball((.045 * math.cos(q * TAU / 6), y + .045 * math.sin(q * TAU / 6), z + .098), .012, (1, .97, .92) if q % 2 else (.80, .05, .06), "Enamel", 8)
    return m


def stool():
    m = Kit("Stool")
    m.lathe((0, 0, .085), [(0, 0), (.21, 0), (.215, .015), (.14, .035), (.06, .06), (.042, .12), (.040, .56), (.075, .60), (.075, .62)], CHROME, "Chrome", 40)
    m.tube([(.17 * math.cos(a), .17 * math.sin(a), .30) for a in np.linspace(0, TAU, 36, endpoint=False)], .012, CHROME, "Chrome", 8, True)
    for i in range(3):
        a = i * TAU / 3
        m.tube([(.04 * math.cos(a), .04 * math.sin(a), .30), (.17 * math.cos(a), .17 * math.sin(a), .30)], .009, CHROME, "Chrome", 6)
    for z in (.70, .73, .76):
        m.tube([(.200 * math.cos(a), .200 * math.sin(a), z) for a in np.linspace(0, TAU, 40, endpoint=False)], .016, CHROME, "Chrome", 8, True)
    m.lathe((0, 0, .77), [(.195, 0), (.215, .03), (.205, .06), (.16, .082), (.08, .09), (0, .088)], CHERRY, "Leather", 44)
    m.tube([(.206 * math.cos(a), .206 * math.sin(a), .825) for a in np.linspace(0, TAU, 40, endpoint=False)], .006, PALE, "Leather", 6, True)
    m.ball((0, 0, .858), (.016, .016, .006), PALE, "Leather", 12)
    return m


def booth():
    """Two benches and a table, 2.2 m along X and 1.25 m deep. The wall is at y = .62, and the walkway at -.62."""
    m, r = Kit("Booth"), random.Random(3)
    for s in (-1, 1):
        with m.move(s * .84, 0, 0, yaw=0 if s < 0 else 180):
            m.box((-.02, 0, .24), (.46, 1.22, .32), PALE, "Enamel", .02)
            m.box((.0, 0, .11), (.42, 1.18, .06), INK, "Rubber", .01)
            m.pillow((.02, 0, .47), (.56, 1.24, .17), CHERRY, "Leather", .22)
            n = 9
            for i in range(n):  # A back made of padded rolls
                y = -.62 + (i + .5) * 1.24 / n
                m.pillow((-.20, y, .84), (.17, 1.27 / n, .64), CHERRY if i % 2 == 0 else shade(CHERRY, 1.08), "Leather", .55, pitch=-7, seg=22)
            m.pillow((-.245, 0, 1.15), (.17, 1.27, .13), PALE, "Leather", .4)
            m.box((-.30, 0, .70), (.04, 1.24, .95), PALE, "Enamel", .015)
            m.tube([(-.30, -.62, .10), (-.30, -.62, 1.15), (-.24, -.625, 1.20)], .012, CHROME, "Chrome", 8)
    m.lathe((0, .05, .085), [(0, 0), (.24, 0), (.245, .015), (.10, .035), (.045, .07), (.040, .62), (.10, .66)], CHROME, "Chrome", 32)
    m.box((0, .02, .775), (.70, 1.16, .035), (.93, .92, .90), "Enamel", .015)
    for k in (-1, 1):
        m.box((k * .355, .02, .775), (.022, 1.18, .05), CHROME, "Chrome", .008)
        m.box((0, .02 + k * .59, .775), (.72, .022, .05), CHROME, "Chrome", .008)
    m.box((0, .46, .87), (.24, .12, .16), CHROME, "Chrome", .05)  # A small song selector
    m.box((0, .398, .88), (.17, .004, .08), (1, .80, .45), "Glow", .001, glow=.6)
    m.box((.24, .44, .87), (.08, .12, .15), CHROME, "Chrome", .015)
    for e, c in ((-.20, CHERRY), (-.27, (.85, .62, .12))):
        m.lathe((e, .46, .793), [(0, 0), (.030, 0), (.032, .10), (.022, .14), (.007, .17), (0, .17)], c, "Enamel", 14)
    shake(m, -.16, -.12, .793, (.97, .66, .72), .9)
    m.lathe((.15, -.20, .793), [(0, 0), (.06, 0), (.11, .016), (.105, .02), (0, .008)], PALE, "Enamel", 28)
    m.pillow((.15, -.20, .84), (.13, .13, .075), (.80, .50, .22), "Satin", .8, seg=20)
    m.pillow((.15, -.20, .832), (.142, .142, .018), (.38, .60, .24), "Satin", .9, seg=20)
    m.box((-.04, .16, .795), (.20, .28, .004), (.98, .95, .88), "Satin", .001, yaw=14)
    m.pic("poster6", (-.04, .16, .799), .17, .25, pitch=-90, yaw=14)
    return m


def jukebox():
    """An arch of coloured light with records inside, 1.55 m high, facing +X."""
    m, wood = Kit("Jukebox"), (.36, .16, .07)
    arch = lambda w, h, z=.10, n=24: [(-w, z)] + [(w * math.cos(a), h - w + w * math.sin(a)) for a in np.linspace(math.pi, 0, n)] + [(w, z)]
    A = arch(.48, 1.56)
    for x, f in ((.24, 1), (-.26, -1)):
        m.add([(x, y, z) for y, z in A], [tuple(range(len(A)))[::-f]], wood, "Walnut")
    v = [(x, y, z) for y, z in A for x in (.24, -.26)]
    m.add(v, [(2 * i, 2 * i + 2, 2 * i + 3, 2 * i + 1) for i in range(len(A) - 1)], wood, "Walnut", smooth=True)
    for w, h, r, cs in ((.43, 1.51, .034, [(1, .30, .12), (1, .72, .16), (.25, .85, .40)]), (.35, 1.43, .026, [(.95, .22, .52), (.30, .62, 1), (.95, .22, .52)])):
        P = arch(w, h, .22, 60)
        k = len(P) // 3
        Q = [(.262, P[0][0], z) for z in np.linspace(P[0][1], P[1][1], 12)][:-1] + [(.262, *p) for p in P[1:-1]] + [(.262, P[-1][0], z) for z in np.linspace(P[-2][1], P[-1][1], 12)][1:]
        n = len(Q)
        for c, (a, b) in zip(cs, ((0, n // 3), (n // 3, 2 * n // 3), (2 * n // 3, n - 1))):
            m.tube(Q[a:b + 1], r, c, "Glow", 12, glow=.75)
        for i in (0, n // 3, n // 2, 2 * n // 3, n - 1):
            m.ball(Q[i], r * 1.35, CHROME, "Chrome", 14)
    w = arch(.30, 1.38, .86)
    m.add([(.262, y, z) for y, z in w], [tuple(range(len(w)))[::-1]], (1, .82, .50), "Glow", glow=.30)
    for i in range(7):
        m.cyl((.275, -.17 + i * .057, 1.16), (.285, -.17 + i * .057, 1.16), .10, colour=INK, slot="Enamel")
        m.cyl((.285, -.17 + i * .057, 1.16), (.288, -.17 + i * .057, 1.16), .035, colour=[CHERRY, JADE, BRASS][i % 3], slot="Enamel")
    m.box((.29, 0, .84), (.12, .66, .05), CHROME, "Chrome", .02)
    m.box((.30, 0, .76), (.10, .60, .11), (1, .92, .72), "Glow", .02, glow=.45, rot=(0, 24, 0))
    for i in range(12):
        m.box((.345, -.265 + i * .048, .745), (.02, .036, .04), PALE if i % 2 else CHERRY, "Enamel", .006)
    m.box((.262, 0, .45), (.03, .56, .44), (.25, .17, .11), "Weave", .02)
    for i in range(5):
        m.tube([(.285, -.24 + i * .12, .24), (.31, 0 + (i - 2) * .05, .45), (.285, -.24 + i * .12, .66)], .013, BRASS, "Brass", 8, steps=6)

    m.box((0, 0, .09), (.52, .92, .08), INK, "Rubber", .02)
    return m


def milk_sign():
    m = Kit("MilkSign")
    m.neon("MILK BAR", (.07, 0, 0), .62, (.45, 1, .92), .017, back=(.55, .10, .16))
    m.tube([(.07, -1.75, -.42), (.07, 1.75, -.42)], .013, (1, .40, .55), "Glow", 8, glow=.9)
    m.tube([(.07, -1.55, -.50), (.07, 1.55, -.50)], .013, (1, .40, .55), "Glow", 8, glow=.9)
    return m


def gumball():
    m, r = Kit("Gumball"), random.Random(9)
    m.lathe((0, 0, .085), [(0, 0), (.17, 0), (.175, .02), (.05, .06), (.035, .12), (.035, .55), (.10, .60)], CHERRY, "Enamel", 28)
    m.box((0, 0, .80), (.24, .24, .24), CHERRY, "Enamel", .05)
    m.box((.125, 0, .80), (.02, .12, .14), CHROME, "Chrome", .02)
    m.ball((0, 0, 1.10), .185, (.9, .95, 1), "Glass", 30)
    for i in range(190):
        d = Vector((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 1))).normalized() * .160 * r.random() ** .2
        if d.z < .07:
            m.ball((d.x, d.y, 1.10 + d.z), .021, r.choice([(.9, .1, .15), (1, .78, .15), (.2, .6, .85), (.35, .7, .35), (1, .55, .7), (.95, .95, .9)]), "Enamel", 8)
    m.lathe((0, 0, 1.25), [(.12, 0), (.11, .03), (.03, .06), (0, .065)], CHERRY, "Enamel", 28)
    return m


def diner_lamp():
    """A glass and chrome saucer. Hangs from 0 to -.85."""
    m = Kit("DinerLamp")
    m.cyl((0, 0, -.62), (0, 0, 0), .010, colour=CHROME, slot="Chrome", seg=8)
    m.lathe((0, 0, -.85), [(.05, 0), (.17, .03), (.215, .09), (.17, .15), (.06, .19), (.03, .24)], (1, .80, .55), "Glow", 40, glow=.55)
    m.tube([(.217 * math.cos(a), .217 * math.sin(a), -.76) for a in np.linspace(0, TAU, 44, endpoint=False)], .012, CHROME, "Chrome", 8, True)
    m.lathe((0, 0, -.64), [(.075, 0), (.06, .05), (.02, .09)], CHERRY, "Enamel", 24)
    return m


MODELS = dict({f"Cabinet{i}": (lambda i=i: cabinet(i)) for i in range(6)}, Pinball=pinball, Claw=claw, PrizeCounter=prize_counter, NineSign=nine_sign, AirHockey=air_hockey, ChangeMachine=change_machine, ArcadeShell=arcade_shell,
              MilkShell=milk_shell, MilkCounter=milk_counter, BackBar=back_bar, Stool=stool, Booth=booth, Jukebox=jukebox, MilkSign=milk_sign, Gumball=gumball, DinerLamp=diner_lamp)
