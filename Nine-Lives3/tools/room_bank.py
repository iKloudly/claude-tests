"""First Fidelity Fur: the hall, the counters and the vault. Heights are from the bank's floor slab, whose marble lies at .085."""
from room_kit import *

GILT, GREEN, STONE = (.95, .72, .36), (.62, .74, .68), (.96, .93, .86)
COLUMNS, ROW = (-3.0, -6.4, -9.8, -13.4, -16.75), 6.4
SPRING, CROWN = 5.3, 6.78


def slab(m, x0, y0, x1, y1, z, slot, colour, r=None, gap=.004):
    """One polished tile. Every tile shows another part of the stone."""
    a, b = (r.random(), r.random()) if r else (0, 0)
    s = SIZE[slot]
    P = [(x0 + gap, y0 + gap), (x1 - gap, y0 + gap), (x1 - gap, y1 - gap), (x0 + gap, y1 - gap)]
    m.add([(*p, z) for p in P], [(0, 1, 2, 3)], colour, slot, uv=[[(p[0] / s + a, p[1] / s + b) for p in P]])


def inlay(m, c, z, r0, r1, colour, slot, n=64, a0=0, a1=TAU):
    v = [(c[0] + r * math.cos(a0 + (a1 - a0) * i / n), c[1] + r * math.sin(a0 + (a1 - a0) * i / n), z) for i in range(n + 1) for r in (r0, r1)]
    m.add(v, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(n)], colour, slot)


def bank_floor():
    m, r = Kit("BankFloor"), random.Random(4)
    m.box((-9.5, 0, .055), (15.5, 23, .05), (.20, .17, .12), "Satin", .001)
    n = 14
    for i in range(n):  # Big cream tiles, with a small dark one where four corners meet
        for j in range(21):
            x, y, w, d = -1.75 - (i + 1) * 15.5 / n, -11.5 + j * 23 / 21, 15.5 / n, 23 / 21
            nave = abs(y + d / 2) < 2.2
            slab(m, x, y, x + w, y + d, .085, "Marble", shade(STONE if (i + j) % 2 else (.90, .84, .73), r.uniform(.95, 1.03)), r)
            if i and j and not nave:
                k = .13
                m.add([(x + k, y, .0865), (x, y + k, .0865), (x - k, y, .0865), (x, y - k, .0865)], [(0, 1, 2, 3)], (.8, .9, .85), "MarbleDark")
    for k in (-1, 1):  # Dark bands with brass lines, along the hall and along the walls
        for y, w in ((2.55, .5), (5.75, .34), (11.25, .5)):
            for i in range(10):
                slab(m, -17.25 + i * 1.55, k * y - w / 2, -15.7 + i * 1.55, k * y + w / 2, .088, "MarbleDark", GREEN, r)
            for e in (-1, 1):
                m.box((-9.5, k * y + e * w / 2, .087), (15.5, .022, .008), BRASS, "Brass", .001)
    c = (-6.6, 0)  # The medallion: a compass that points at the vault
    inlay(m, c, .0895, 0, 2.05, (.95, .92, .84), "Marble")
    inlay(m, c, .0905, 1.62, 2.05, GREEN, "MarbleDark")
    for q in (1.60, 2.05, .62):
        inlay(m, c, .0915, q, q + .03, BRASS, "Brass")
    for i in range(16):
        a, L = i * TAU / 16, (1.52, .85, 1.15, .85)[i % 4]
        for s, col, slot in ((1, GREEN, "MarbleDark"), (-1, GILT, "Brass")):
            p, q = (c[0] + L * math.cos(a), c[1] + L * math.sin(a)), (c[0] + .32 * math.cos(a + s * .22), c[1] + .32 * math.sin(a + s * .22))
            m.add([(*c, .0912), (*p, .0912), (*q, .0912)], [(0, 1, 2)[::-s]], col, slot)
    m.box((-13.3, 0, .092), (6.4, 2.7, .02), (.30, .035, .05), "Velvet", .004)  # The carpet to the vault
    for y in (-1.25, 1.25):
        m.box((-13.3, y, .098), (6.3, .05, .012), GILT, "Weave", .003)
    return m


def bank_column():
    m = Kit("BankColumn")
    m.box((0, 0, .17), (.98, .98, .20), STONE, "Marble", .015)
    m.lathe((0, 0, .27), [(.46, 0), (.48, .04), (.46, .08), (.41, .10), (.40, .14), (.44, .17), (.44, .21), (.38, .24)], GILT, "Brass", 48)
    v, n, H = [], 20, 3.55  # Fluted, and a little fuller below the middle
    seg = n * 6
    for i in range(13):
        t = i / 12
        for j in range(seg):
            a = j * TAU / seg
            q = (.365 - .055 * t ** 1.7) * (1 - .055 * abs(math.sin(a * n / 2)) ** .6 * min(1, 8 * t, 8 * (1 - t)))
            v.append((q * math.cos(a), q * math.sin(a), .51 + H * t))
    s = SIZE["MarbleDark"]
    m.add(v, [(i * seg + j, i * seg + (j + 1) % seg, (i + 1) * seg + (j + 1) % seg, (i + 1) * seg + j) for i in range(12) for j in range(seg)], (.72, .88, .80), "MarbleDark", smooth=True,
          uv=[[(q[0] * 2.3 / s, .51 / s + q[1] * H / s) for q in ((j / seg, i / 12), ((j + 1) / seg, i / 12), ((j + 1) / seg, (i + 1) / 12), (j / seg, (i + 1) / 12))] for i in range(12) for j in range(seg)])
    z = .51 + H
    m.lathe((0, 0, z), [(.31, 0), (.345, .02), (.31, .05), (.32, .15), (.36, .32), (.43, .42)], GILT, "Brass", 40)
    for ring, (h, out, k) in enumerate(((.20, .10, 12), (.34, .16, 12))):  # Two rows of leaves that curl over
        for i in range(k):
            a = (i + ring * .5) * TAU / k
            with m.move(0, 0, z + .04, yaw=math.degrees(a)):
                v = []
                for q in range(7):
                    t = q / 6
                    x, u, w = .315 + out * t ** 2.4 + .03, h * math.sin(min(1.9, t * 1.9)) / .97, .085 * math.sin(math.pi * min(1, .16 + t * .84)) ** .7
                    v += [(x, -w, u), (x + .018, 0, u), (x, w, u)]
                m.add(v, [f for q in range(6) for f in ((3 * q, 3 * q + 1, 3 * q + 4, 3 * q + 3), (3 * q + 1, 3 * q + 2, 3 * q + 5, 3 * q + 4))], GILT, "Brass", smooth=True)
    for i in range(4):  # Scrolls at the corners
        a = (i + .5) * TAU / 4
        m.tube([(math.cos(a) * (.44 + .10 * math.cos(q) * (1 - q / 9)), math.sin(a) * (.44 + .10 * math.cos(q) * (1 - q / 9)), z + .37 + .10 * math.sin(q) * (1 - q / 9)) for q in np.linspace(-2, 7, 26)], .024, GILT, "Brass", 8)
    m.box((0, 0, z + .47), (.90, .90, .09), STONE, "Marble", .02)
    return m


def coffer(m, at, i0, i1, j0, j1, colour, rosette=True):
    """A stepped panel sunk into a surface. at(u, v, depth) gives points on it."""
    was, d = None, 0
    for inset, depth in ((0, 0), (.13, 0), (.13, .07), (.21, .07), (.21, .14)):
        P = [at(i0 + (i1 - i0) * u, j0 + (j1 - j0) * v, depth) for u, v in ((inset, inset), (1 - inset, inset), (1 - inset, 1 - inset), (inset, 1 - inset))]
        if was:
            gilt = inset == .13 and depth == .07
            for k in range(4):
                m.add([was[k], was[(k + 1) % 4], P[(k + 1) % 4], P[k]], [(0, 1, 2, 3)], GILT if gilt else colour, "Brass" if gilt else "Satin")
        was = P
    m.add(was, [(0, 1, 2, 3)], (.36, .47, .43), "Satin")
    if rosette:
        c, n = at((i0 + i1) / 2, (j0 + j1) / 2, .13), (Vector(was[1]) - Vector(was[0])).cross(Vector(was[3]) - Vector(was[0])).normalized()
        u = n.cross(Vector((1, 0, 0))).normalized()
        w = n.cross(u)
        for k in range(8):
            a = k * TAU / 8
            m.ball(Vector(c) + (u * math.cos(a) + w * math.sin(a)) * .085 + n * .012, .038, GILT, "Brass", 8)
        m.ball(Vector(c) + n * .03, .045, GILT, "Brass", 10)


def bank_ceiling():
    """A coffered barrel over the hall with a long pane of daylight in it, and flat coffers over the sides."""
    m = Kit("BankCeiling")
    half, ivory = ROW - .36, (.93, .89, .80)

    def at(u, v, d):
        a = math.pi * v
        return (-1.75 - 15.5 * u, -(half + d) * math.cos(a), SPRING + (CROWN - SPRING + d) * math.sin(a) ** .92)
    nu, nv = 10, 12
    for i in range(nu):
        for j in range(nv):
            u0, u1, v0, v1 = i / nu, (i + 1) / nu, j / nv, (j + 1) / nv
            if j in (5, 6):  # Daylight through old glass
                P = [at(u, v, .05) for u, v in ((u0, v0), (u1, v0), (u1, v1), (u0, v1))]
                m.add(P, [(0, 1, 2, 3)], (1, .90, .70) if (i + j) % 2 else (1, .86, .62), "Glow", glow=.85)
                for q in range(1, 4):
                    a, b = at(u0 + (u1 - u0) * q / 4, v0, .03), at(u0 + (u1 - u0) * q / 4, v1, .03)
                    m.tube([a, b], .014, GILT, "Brass", 6)
                a, b = at(u0, (v0 + v1) / 2, .03), at(u1, (v0 + v1) / 2, .03)
                m.tube([a, b], .014, GILT, "Brass", 6)
            else:
                coffer(m, at, u0, u1, v0, v1, ivory)
    for v in (5 / nv, 7 / nv, 6 / nv):
        m.tube([at(0, v, .0), at(1, v, .0)], .045, GILT, "Brass", 8)
    for i in range(nu + 1):
        m.tube([at(i / nu, v, .0) for v in np.linspace(5 / nv, 7 / nv, 5)], .035, GILT, "Brass", 8)
    for k in (-1, 1):  # The beams that the columns carry
        y = k * ROW
        m.box((-9.5, y, 4.90), (15.5, .74, .80), ivory, "Satin", .01)
        for f in (-1, 1):
            prof = [(0, 4.52), (.05, 4.52), (.05, 4.60), (.02, 4.62), (.02, 4.92), (.10, 4.98), (.10, 5.04), (.20, 5.14), (.22, 5.22), (.22, 5.30), (0, 5.30)]
            a, b = (-1.75, -17.25) if f > 0 else (-17.25, -1.75)
            m.run([(o, h) for o, h in prof], [(a, y - f * .37), (b, y - f * .37)], ivory)
            for i in range(62):
                m.box((-1.9 - i * .25, y - f * .44, 5.07), (.12, .10, .09), GILT if i % 2 else ivory, "Brass" if i % 2 else "Satin", .01)
        flat = lambda u, v, d, k=k: (-1.75 - 15.5 * u, k * (ROW + .37 + (11.5 - ROW - .37) * v), 5.30 + d)
        for i in range(9):
            for j in range(3):
                coffer(m, (lambda u, v, d: flat(u, v, d)) if k > 0 else (lambda u, v, d: flat(1 - u, v, d)), i / 9, (i + 1) / 9, j / 3, (j + 1) / 3, ivory, j == 1)
    return m


def bank_wall():
    """One side of the hall, 15.5 m long, from the front wall at x = 0 back to -15.5. It faces -Y."""
    m = Kit("BankWall")
    m.box((-7.75, -.02, 3.2), (15.5, .06, 4.4), (.86, .79, .66), "Satin", .002)
    for i in range(12):
        x = -.65 - i * 1.29
        m.box((x, -.06, .66), (1.27, .10, 1.10), GREEN, "MarbleDark", .008)
        m.box((x, -.12, .70), (.95, .03, .66), shade(GREEN, 1.15), "MarbleDark", .010)
    prof = [(0, 1.20), (.10, 1.20), (.17, 1.24), (.18, 1.30), (.12, 1.34), (.06, 1.36), (0, 1.37)]
    m.run(prof, [(-15.5, 0), (0, 0)][::-1], GILT, "Brass")
    m.run([(0, .08), (.17, .08), (.17, .24), (.13, .28), (0, .30)], [(0, 0), (-15.5, 0)], STONE, "Marble")
    m.run([(0, 4.75), (.06, 4.76), (.08, 4.90), (.22, 5.10), (.26, 5.28), (.26, 5.34), (0, 5.34)], [(0, 0), (-15.5, 0)], (.93, .89, .80))
    for c in COLUMNS:  # A flat pillar opposite every column
        x = c + 1.75
        m.box((x, -.12, 2.75), (.62, .16, 4.1), STONE, "Marble", .02)
        m.box((x, -.14, 4.72), (.74, .24, .20), GILT, "Brass", .03)
        m.box((x, -.14, .72), (.74, .24, 1.10), STONE, "Marble", .02)
    for n, (a, b) in enumerate(zip(COLUMNS, COLUMNS[1:])):  # Past chairmen, lit from above
        x = (a + b) / 2 + 1.75
        with m.move(x, -.02, 3.0, yaw=-90):
            m.framed(f"chair{n}", (.02, 0, 0), 1.45, 1.75, wood=GILT, t=.16, slot="Brass")
            m.box((.05, 0, -1.10), (.03, .62, .12), GILT, "Brass", .01)
            m.tube([(0, 0, 1.10), (.20, 0, 1.20), (.30, 0, 1.12)], .012, GILT, "Brass", 8, steps=5)
            m.cyl((.30, -.30, 1.10), (.30, .30, 1.10), .035, colour=GILT, slot="Brass")
            m.box((.29, 0, 1.075), (.03, .54, .02), (1, .82, .52), "Glow", .004, glow=.9)
    return m


def bank_window():
    """A tall arched window, 1.9 m wide, facing +X. Its sill is at 0."""
    m, w, h = Kit("BankWindow"), .85, 2.35
    arch = [(w * math.cos(a), h + w * math.sin(a)) for a in np.linspace(0, math.pi, 25)]
    v = [(.02, -w, 0), (.02, w, 0)] + [(.02, y, z) for y, z in arch]
    uv = [(.5 - p[1] / 3.4, p[2] / 3.4) for p in v]
    m.add(v, [tuple(range(len(v)))], (1, 1, 1), "Outside", uv=[uv])
    out = [(w, 0)] + arch + [(-w, 0)]
    for r, x, c, s in ((.055, .05, GILT, "Brass"), (.09, .03, STONE, "Marble")):
        o = 0 if r < .06 else .11
        m.tube([(x, y + math.copysign(o, y) * min(1, abs(y) / w) if z <= h else (w + o) * y / w, z if z <= h else h + (z - h) * (w + o) / w) for y, z in out], r, c, s, 10)
    m.box((.10, 0, -.06), (.28, 2.3, .12), STONE, "Marble", .02)
    for y in (-.43, 0, .43):
        top = h + math.sqrt(w * w - y * y)
        m.box((.035, y, top / 2), (.03, .035, top), GILT, "Brass", .006)
    for z in (.6, 1.2, 1.8, 2.4):
        m.box((.035, 0, z), (.03, 1.7, .03), GILT, "Brass", .006)
    for k in (-1, 1):  # Heavy curtains, tied back
        def cloth(u, t, k=k):
            tie = math.exp(-((t - .34) / .22) ** 2)
            wide = .50 * (1 - .62 * tie)
            return (.20 + .055 * math.sin(u * 5 * TAU + t) * (1 - .5 * tie), k * (1.24 - u * wide), t * 3.15)
        m.surface(cloth, 40, 22, (.34, .05, .06), "Velvet", double=True)
        m.tube([(.14, k * 1.30, 1.10), (.29, k * 1.12, 1.06), (.20, k * .98, 1.12)], .022, GILT, "Weave", 8, steps=6)
    m.cyl((.20, -1.42, 3.22), (.20, 1.42, 3.22), .035, colour=GILT, slot="Brass")
    for k in (-1, 1):
        m.ball((.20, k * 1.45, 3.22), .065, GILT, "Brass", 14)
    return m


def bank_front():
    """The inside of the front wall. It faces -X, and the way in is 4 m wide."""
    m = Kit("BankFront")
    for k in (-1, 1):
        m.box((0, k * 6.75, 3.2), (.05, 9.5, 4.4), (.86, .79, .66), "Satin", .002)
        for i in range(7):
            m.box((-.05, k * (2.68 + i * 1.36), .66), (.10, 1.34, 1.10), GREEN, "MarbleDark", .008)
        m.box((-.09, k * 6.75, 1.28), (.18, 9.5, .10), GILT, "Brass", .02)
        m.box((-.10, k * 2.22, 2.35), (.24, .44, 4.55), STONE, "Marble", .03)
        m.box((-.12, k * 2.22, 4.45), (.32, .56, .20), GILT, "Brass", .03)
        m.box((-.28, k * 2.22, 2.6), (.10, .16, .50), GILT, "Brass", .02)  # Wall lights
        m.box((-.36, k * 2.22, 2.6), (.10, .24, .42), (1, .80, .50), "Glow", .03, glow=.8)
    m.box((-.06, 0, 4.95), (.14, 23, .75), (.93, .89, .80), "Satin", .02)
    m.text("MIND THE STEPS. WE DO NOT.", (-.14, 0, 4.92), .30, GILT, "Brass", .012, yaw=180)
    m.box((-.9, 0, .10), (1.5, 3.4, .025), (.16, .15, .13), "Knit", .01)
    return m


def vault_wall():
    """The wall the vault door sits in. It faces +X. The door's middle is 1.9 m up and it is 1.62 m wide each way."""
    m, zc = Kit("VaultWall"), 1.90
    for k in (-1, 1):
        for i in range(2):
            m.box((.03, k * (4.15 + i * 3.9), 2.70), (.06, 3.86, 5.30), (.90, .84, .74), "Marble", .01)
        for y in (2.75, 6.4, 10.3):
            m.box((.10, k * y, 2.62), (.16, .52, 5.1), GREEN, "MarbleDark", .02)
            m.box((.12, k * y, 4.95), (.24, .66, .22), GILT, "Brass", .03)
            m.box((.12, k * y, .32), (.24, .66, .48), STONE, "Marble", .03)
        m.framed("directory" if k > 0 else "notice", (.07, k * 4.55, 2.55), 1.5, 1.5, wood=GILT, slot="Brass", t=.09)
        m.box((.10, k * 4.55, 1.35), (.08, 2.4, .05), GILT, "Brass", .01)
        for i in range(5):  # Brass lines that spread from the door
            a = math.radians(18 + i * 15)
            m.tube([(.075, k * 2.35 * math.cos(a), zc + 2.35 * math.sin(a)), (.075, k * min(9, 6.2 / max(.3, math.cos(a))) * math.cos(a) * .62, min(5.2, zc + 3.3 * math.sin(a) + .5))], .016, GILT, "Brass", 6)
    seg = 72  # A steel plate with a way through it: round like the door, so that nothing shows past it, with straight sides at the foot
    pts = [(1.50 * math.cos(a), zc + 1.50 * math.sin(a)) for a in np.linspace(math.radians(-50), math.radians(230), seg)]
    inner = [(pts[0][0], .08)] + pts + [(pts[-1][0], .08)]
    outer = [(2.30, .08)] + [(2.30 * math.cos(a), zc + 2.30 * math.sin(a)) for a in np.linspace(0, math.pi, seg)] + [(-2.30, .08)]
    for x, face in ((.16, 1), (-.52, -1)):
        v = [(x, y, z) for p in zip(inner, outer) for y, z in p]
        m.add(v, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2)[::face] for i in range(len(inner) - 1)], (.62, .63, .66), "Steel")
    v = [(x, y, z) for y, z in inner for x in (.16, -.52)]
    m.add(v, [(2 * i, 2 * i + 2, 2 * i + 3, 2 * i + 1) for i in range(len(inner) - 1)], (.70, .71, .74), "Steel", smooth=True)
    for r, q, c in ((2.30, .07, GILT), (2.06, .025, GILT), (1.72, .03, (.8, .8, .82))):
        m.tube([(.17, r, .08)] + [(.17, r * math.cos(a), zc + r * math.sin(a)) for a in np.linspace(0, math.pi, 60)] + [(.17, -r, .08)], q, c, "Brass" if c == GILT else "Chrome", 10)
    for i in range(27):
        a = math.radians(-22 + i * 224 / 26)
        with m.move(.16, 1.89 * math.cos(a), zc + 1.89 * math.sin(a)):
            m.cyl((0, 0, 0), (.05, 0, 0), .055, .045, GILT if i % 2 else (.8, .8, .82), "Brass" if i % 2 else "Steel", 12)
    m.box((.16, 0, 4.68), (.14, 2.9, .52), (.07, .12, .11), "Enamel", .04)
    for z in (4.42, 4.94):
        m.box((.18, 0, z), (.16, 3.0, .05), GILT, "Brass", .015)
    m.text("THE VAULT", (.235, 0, 4.67), .40, (1, .78, .38), "Glow", .018, glow=.75)
    m.run([(0, 5.02), (.08, 5.03), (.10, 5.12), (.22, 5.24), (.24, 5.34), (0, 5.34)], [(0, 11.5), (0, -11.5)][::-1], (.93, .89, .80))
    arc = [(ROW - .36) * math.cos(a) for a in np.linspace(0, math.pi, 40)]
    v = [(.02, y, z) for a, y in zip(np.linspace(0, math.pi, 40), arc) for z in (SPRING, SPRING + (CROWN - SPRING) * math.sin(a) ** .92 + .02)]
    m.add(v, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(39)], (.80, .74, .62), "Satin")
    with m.move(.05, 0, 5.95):  # The clock, a little slow
        m.tube([(.05, .60 * math.cos(a), .60 * math.sin(a)) for a in np.linspace(0, TAU, 48, endpoint=False)], .075, GILT, "Brass", 12, True)
        x, y, w, h = ART["clock"]
        v = [(.06, 0, 0)] + [(.06, .58 * math.cos(a), .58 * math.sin(a)) for a in np.linspace(0, TAU, 49)]
        uv = lambda p: ((x + w / 2 - p[1] / .58 * w * .49) / 4096, 1 - (y + h / 2 - p[2] / .58 * h * .49) / 4096)
        m.add(v, [(0, i, i + 1) for i in range(1, 49)], (1, 1, 1), "Art", uv=[[uv(v[0]), uv(v[i]), uv(v[i + 1])] for i in range(1, 49)])
        for k in (-1, 1):  # Bronze hounds asleep on either side
            m.pillow((.12, k * 1.35, -.36), (.26, 1.05, .42), (.55, .38, .20), "Brass", .8)
            m.ball((.17, k * .86, -.20), (.13, .20, .16), (.55, .38, .20), "Brass", 16)
            m.ball((.24, k * .72, -.26), (.09, .12, .08), (.55, .38, .20), "Brass", 14)
            m.ball((.18, k * .99, -.20), (.05, .06, .15), (.42, .28, .14), "Brass", 12)
    return m


def vault_door():
    """Turns about its left edge. Its middle is 1.75 m up, and it faces +X."""
    m, z = Kit("VaultDoor"), 1.75
    ring = lambda r, x: [(x, r * math.cos(a), z + r * math.sin(a)) for a in np.linspace(0, TAU, 96, endpoint=False)]

    def disc(prof, colour, slot, seg=96):
        v = [(x, r * math.cos(j * TAU / seg), z + r * math.sin(j * TAU / seg)) for r, x in prof for j in range(seg)]
        m.add(v, [(i * seg + j, (i + 1) * seg + j, (i + 1) * seg + (j + 1) % seg, i * seg + (j + 1) % seg) for i in range(len(prof) - 1) for j in range(seg)], colour, slot, smooth=False)
    steel = (.74, .75, .78)
    disc([(1.40, -.30), (1.40, -.10), (1.50, -.10), (1.50, .06), (1.62, .06), (1.62, .20), (1.58, .26), (1.36, .26), (1.36, .22), (1.18, .22), (1.18, .30), (1.12, .33), (.70, .33), (.70, .28), (.55, .28), (.55, .40), (.50, .43), (.001, .43)], steel, "Steel")
    disc([(.001, -.30), (1.40, -.30)], (.55, .56, .60), "Steel")
    for r, x, q, c in ((1.47, .27, .035, GILT), (1.27, .23, .022, GILT), (.93, .34, .018, GILT), (.56, .40, .03, GILT)):
        m.tube(ring(r, x), q, c, "Brass", 10, True)
    for i in range(24):
        a = i * TAU / 24
        m.cyl((.25, 1.42 * math.cos(a) * 1.0, z + 1.42 * math.sin(a)), (.30, 1.42 * math.cos(a), z + 1.42 * math.sin(a)), .035, .028, steel, "Chrome", 10) if i % 2 else None
    for i in range(12):  # The bolts, drawn back into the door
        a = i * TAU / 12 + .13
        c, s = math.cos(a), math.sin(a)
        m.cyl((-.20, 1.30 * c, z + 1.30 * s), (-.20, 1.55 * c, z + 1.55 * s), .075, colour=(.85, .86, .88), slot="Chrome")
        m.cyl((.36, .60 * c, z + .60 * s), (.36, 1.08 * c, z + 1.08 * s), .032, colour=(.85, .86, .88), slot="Chrome")
        m.box((.36, .84 * c, z + .84 * s), (.10, .13, .13), GILT, "Brass", .02, rot=(math.degrees(a), 0, 0))
    m.tube(ring(.80, .62), .042, GILT, "Brass", 12, True)  # The wheel
    for i in range(5):
        a = i * TAU / 5 + TAU / 4
        c, s = math.cos(a), math.sin(a)
        m.tube([(.50, .10 * c, z + .10 * s), (.60, .45 * c, z + .45 * s), (.62, .80 * c, z + .80 * s)], .034, GILT, "Brass", 10, steps=6)
        m.cyl((.62, .80 * c, z + .80 * s), (.62, 1.0 * c, z + 1.0 * s), .036, .028, (.25, .12, .06), "Walnut", 14)
        m.ball((.62, 1.02 * c, z + 1.02 * s), .045, GILT, "Brass", 12)
    disc([(.22, .43), (.22, .60), (.17, .66), (.06, .69), (.001, .69)], GILT, "Brass", 40)
    for y in (-.36, .36):  # Two small dials
        with m.move(.44, y, z + .30):
            m.cyl((0, 0, 0), (.06, 0, 0), .09, .085, (.09, .09, .10), "Enamel")
            m.cyl((.06, 0, 0), (.10, 0, 0), .035, .03, GILT, "Brass")
            for q in range(12):
                m.box((.062, .07 * math.cos(q * TAU / 12), .07 * math.sin(q * TAU / 12)), (.004, .006, .018), IVORY, "Satin", .001, rot=(math.degrees(q * TAU / 12) - 90, 0, 0))
    for h in (.95, 2.55):  # Hinges on the left
        m.box((.06, -1.66, h), (.34, .34, .46), (.55, .56, .60), "Steel", .04)
        m.cyl((.06, -1.78, h - .32), (.06, -1.78, h + .32), .12, colour=GILT, slot="Brass")
    return m


def teller_counter():
    """7.5 m of walnut, marble and brass bars. Customers stand on the +X side."""
    m, dark, L = Kit("TellerCounter"), (.33, .17, .08), 7.5
    m.box((-.03, 0, .60), (.78, L, 1.04), dark, "Walnut", .01)
    m.box((0, 0, .12), (.92, L + .06, .10), GILT, "Brass", .02)
    m.box((0, 0, 1.17), (1.12, L + .20, .07), (.82, .92, .87), "MarbleDark", .02)
    m.box((0, 0, 1.115), (1.00, L + .10, .05), GILT, "Brass", .015)
    for i in range(5):
        y = -L / 2 + .06 + i * (L - .12) / 4
        m.box((.38, y, .62), (.12, .22, .98), shade(dark, .9), "Walnut", .02)
        m.lathe((.47, y, .19), [(.05, 0), (.07, .04), (.045, .10), (.055, .42), (.045, .74), (.07, .80), (.05, .84)], GILT, "Brass", 16)
        m.box((-.05, y, 1.90), (.10, .10, 1.42), GILT, "Brass", .015)
        m.ball((-.05, y, 2.68), .075, GILT, "Brass", 16)
    for i in range(4):
        y, w = -L / 2 + .06 + (i + .5) * (L - .12) / 4, (L - .12) / 4
        for z, h in ((.42, .40), (.86, .34)):  # Raised panels
            m.box((.37, y, z), (.05, w - .42, h), shade(dark, 1.25), "Walnut", .02)
            m.box((.40, y, z), (.03, w - .58, h - .14), shade(dark, 1.6), "Walnut", .012)
        n = 15
        for q in range(n):  # Bars that rise to an arch, with a gap for paws below
            t = -1 + 2 * (q + .5) / n
            m.cyl((-.05, y + t * (w / 2 - .06), 1.56), (-.05, y + t * (w / 2 - .06), 2.25 + .32 * math.sqrt(1 - t * t)), .011, colour=GILT, slot="Brass", seg=8)
        for z in (1.56, 1.98):
            m.box((-.05, y, z), (.05, w - .08, .035), GILT, "Brass", .008)
        m.tube([(-.05, y + (w / 2 - .06) * math.cos(a), 2.25 + .32 * math.sin(a)) for a in np.linspace(0, math.pi, 20)], .028, GILT, "Brass", 8)
        m.box((-.02, y, 2.12), (.03, .80, .15), (.06, .13, .11), "Enamel", .02)
        m.text(("DEPOSITS", "LOANS", "COMPLAINTS", "CLOSED")[i], (0, y, 2.12), .105, (1, .80, .42), "Glow", .006, glow=.7)
        m.pillow((.16, y + .52, 1.235), (.16, .26, .05), (.62, .12, .10), "Leather", .3)  # Ink pad, forms, bell and lamp
        m.box((.22, y - .10, 1.212), (.24, .32, .012), IVORY, "Satin", .002, yaw=8)
        m.box((.20, y - .12, 1.222), (.24, .32, .010), IVORY, "Satin", .002, yaw=-5)
        m.lathe((.30, y + .26, 1.205), [(.0, .0), (.055, .0), (.055, .012), (.048, .03), (.03, .052), (.0, .058)], GILT, "Brass", 24)
        m.lathe((-.24, y - .55, 1.205), [(0, 0), (.085, 0), (.09, .015), (.03, .03), (.014, .05), (.014, .30)], GILT, "Brass", 24)
        for t in range(14):
            a, b = math.pi * t / 14, math.pi * (t + 1) / 14
            m.add([(-.24 + .085 * math.cos(q), y - .55 + e * .17, 1.49 + .085 * math.sin(q)) for q in (a, b) for e in (-1, 1)], [(0, 1, 3, 2), (2, 3, 1, 0)], (.10, .55, .34), "Glow", smooth=True, glow=.35)
        m.cyl((-.24, y - .69, 1.50), (-.24, y - .41, 1.50), .02, colour=(1, .86, .6), slot="Glow", glow=1)
        m.box((-.28, y + .30, 1.26), (.26, .34, .12), (.16, .15, .14), "Enamel", .03)  # An adding machine
        for q in range(12):
            m.cyl((-.32 + (q % 3) * .06, y + .20 + (q // 3) * .065, 1.32), (-.32 + (q % 3) * .06, y + .20 + (q // 3) * .065, 1.34), .018, colour=IVORY, slot="Enamel", seg=8)
    return m


def chandelier():
    """Hangs from 0. The lowest crystal is 2.5 m down."""
    m = Kit("Chandelier")
    m.lathe((0, 0, -.16), [(.24, .16), (.25, .13), (.14, .08), (.05, .02), (.0, .0)], GILT, "Brass")
    m.cyl((0, 0, -.9), (0, 0, -.1), .022, colour=GILT, slot="Brass")
    m.lathe((0, 0, -2.3), [(0, 0), (.05, .02), (.09, .10), (.04, .20), (.06, .34), (.17, .46), (.10, .62), (.05, .78), (.09, .92), (.14, 1.02), (.05, 1.14), (.035, 1.40)], GILT, "Brass", 32)
    for z, R, n, q in ((-1.72, 1.10, 14, 0), (-1.18, .64, 8, .2)):
        m.tube([(R * .93 * math.cos(a), R * .93 * math.sin(a), z - .02) for a in np.linspace(0, TAU, 60, endpoint=False)], .022, GILT, "Brass", 8, True)
        for i in range(n):
            a = i * TAU / n + q
            c, s = math.cos(a), math.sin(a)
            m.tube([(r * R * c, r * R * s, z + h) for r, h in ((.06, .10), (.35, -.16), (.75, -.17), (1, .04))], .017, GILT, "Brass", 8, steps=7)
            m.lathe((R * c, R * s, z + .04), [(.02, 0), (.075, .02), (.08, .035), (.022, .04)], GILT, "Brass", 18)
            m.cyl((R * c, R * s, z + .08), (R * c, R * s, z + .20), .018, colour=IVORY, slot="Enamel", seg=10)
            m.lathe((R * c, R * s, z + .20), [(.012, 0), (.030, .04), (.022, .08), (.0, .14)], (1, .80, .50), "Glow", 12, glow=1)
            b = a + TAU / n
            for t in range(1, 8):  # Strings of glass between the arms
                u = t / 8
                p = ((c * (1 - u) + math.cos(b) * u) * R, (s * (1 - u) + math.sin(b) * u) * R, z + .02 - .24 * math.sin(math.pi * u))
                m.ball(p, .016, (.95, .93, .88), "Chrome", 6)
            m.ball((R * c, R * s, z - .10), (.018, .018, .05), (.98, .93, .82), "Chrome", 8)
    for i in range(10):
        a = i * TAU / 10
        for t in range(9):
            u = t / 8
            m.ball(((.62 * (1 - u) + .06) * math.cos(a), (.62 * (1 - u) + .06) * math.sin(a), -1.24 - .5 * u - .16 * math.sin(math.pi * u) + .75 * (1 - u) * 0), .014, (.95, .93, .88), "Chrome", 6)
    m.ball((0, 0, -2.38), .07, (.98, .93, .82), "Chrome", 16)
    return m


def queue_rope():
    """Two posts and a velvet rope, 1.75 m apart along X."""
    m = Kit("QueueRope")
    for x in (-.875, .875):
        m.lathe((x, 0, .09), [(0, 0), (.17, 0), (.175, .02), (.12, .05), (.035, .075), (.026, .12), (.026, .80), (.045, .83), (.045, .88), (.024, .90), (.05, .95), (.048, 1.0), (.0, 1.03)], GILT, "Brass", 28)
    m.tube([(-.84 + 1.68 * t, 0, .93 - .26 * math.sin(math.pi * t) ** .9) for t in np.linspace(0, 1, 22)], .030, (.42, .03, .06), "Velvet", 14)
    for x in (-.81, .81):
        m.cyl((x, 0, .93), (x * .95, 0, .89), .036, colour=GILT, slot="Brass")
    return m


def desk():
    """A manager's desk with its leather chair behind it, on the -X side."""
    m, w = Kit("BankDesk"), (.36, .18, .09)
    for k in (-1, 1):
        m.box((0, k * .62, .46), (.86, .52, .70), w, "Walnut", .015)
        for z in (.24, .46, .68):
            m.box((-.435, k * .62, z), (.03, .44, .18), shade(w, 1.3), "Walnut", .012)
            m.ball((-.46, k * .62, z), .02, GILT, "Brass", 10)
        m.box((.435, k * .62, .46), (.03, .40, .52), shade(w, 1.3), "Walnut", .015)
    m.box((.30, 0, .52), (.03, .74, .56), w, "Walnut", .01)
    m.box((0, 0, .84), (1.02, 1.92, .06), shade(w, 1.25), "Walnut", .02)
    m.box((-.02, 0, .872), (.80, 1.66, .006), (.07, .22, .16), "Leather", .002)
    m.box((-.12, -.05, .885), (.34, .48, .02), (.42, .09, .07), "Leather", .006)
    m.pic("lease", (-.12, -.05, .897), .30, .20, pitch=-90)
    for i in range(7):
        m.box((.18, .58, .885 + i * .018), (.23, .31, .016), (IVORY, (.80, .74, .60))[i % 2], "Satin", .002, yaw=(i * 37) % 11 - 5)
    m.lathe((.20, -.62, .875), [(0, 0), (.09, 0), (.095, .015), (.03, .03), (.014, .06), (.014, .34)], GILT, "Brass", 24)
    m.lathe((.20, -.62, 1.17), [(.17, 0), (.15, .08), (.07, .13), (.0, .14)], (.10, .55, .34), "Glow", 28, glow=.40)
    m.box((.32, .10, .93), (.05, .52, .10), (.06, .05, .05), "Enamel", .02)
    m.text("MANAGER, PROBABLY", (.347, .10, .928), .05, GILT, "Brass", .003)
    with m.move(-.92, 0, 0):
        ox = (.32, .07, .05)
        for i in range(5):
            a = i * TAU / 5
            m.tube([(0, 0, .16), (.14 * math.cos(a), .14 * math.sin(a), .15), (.32 * math.cos(a), .32 * math.sin(a), .10)], .022, GILT, "Brass", 8)
        m.cyl((0, 0, .14), (0, 0, .46), .03, colour=GILT, slot="Brass")
        m.pillow((0, 0, .54), (.60, .60, .18), ox, "Leather", .30)
        m.pillow((-.28, 0, .96), (.18, .62, .78), ox, "Leather", .35, pitch=-8)
        for z in (.80, 1.0, 1.16):
            for y in (-.18, 0, .18):
                m.ball((-.195 - (z - .8) * .12, y, z), .016, shade(ox, .6), "Leather", 8)
        for k in (-1, 1):
            m.pillow((-.02, k * .31, .74), (.50, .10, .12), ox, "Leather", .5)
    return m


def bank_palm():
    m = Kit("BankPalm")
    m.lathe((0, 0, .085), [(0, 0), (.26, 0), (.28, .05), (.20, .10), (.22, .16), (.38, .42), (.43, .66), (.40, .74), (.45, .80), (.42, .82), (.38, .76), (0, .74)], GILT, "Brass", 48)
    for i in range(18):
        a = i * TAU / 18
        m.ball((.395 * math.cos(a), .395 * math.sin(a), .52), .028, GILT, "Brass", 8)
    leaves(m, 0, 0, .80, 1.35, 1.05, 15, (.16, .36, .16), .26, .55, 5)
    leaves(m, 0, 0, .80, 1.75, .55, 7, (.22, .44, .18), .22, .30, 9)
    return m


def bust():
    """The founder, in bronze, on a plinth."""
    m, b = Kit("Bust"), (.46, .31, .17)
    m.box((0, 0, .17), (.74, .74, .18), STONE, "Marble", .02)
    m.box((0, 0, .66), (.56, .56, .84), GREEN, "MarbleDark", .02)
    m.box((0, 0, 1.12), (.70, .70, .10), STONE, "Marble", .025)
    m.box((.285, 0, .74), (.02, .40, .16), GILT, "Brass", .01)
    m.lathe((0, 0, 1.17), [(0, 0), (.20, 0), (.20, .04), (.12, .09), (.10, .16)], b, "Brass", 28)

    def f(P):
        def e(c, r):
            q = (P - np.array(c)) / np.array(r)
            return (np.linalg.norm(q, axis=-1) - 1) * min(r)
        k = city.smin(e((0, 0, 1.45), (.20, .34, .20)), e((.02, 0, 1.80), (.21, .22, .20)), .08)
        k = city.smin(k, e((.17, 0, 1.73), (.15, .16, .10)), .05)
        for s in (-1, 1):
            k = city.smin(k, e((.0, s * .235, 1.76), (.09, .055, .17)), .025)
            k = city.smin(k, e((.20, s * .09, 1.70), (.10, .085, .09)), .03)
            k = city.smin(k, e((.16, s * .10, 1.88), (.05, .07, .03)), .03)
        k = np.minimum(k, e((.31, 0, 1.79), (.045, .06, .038)))
        return np.maximum(k, 1.30 - P[..., 2])
    m.sdf(f, (-.4, -.5, 1.25), (.5, .5, 2.15), .011, b, "Brass")
    return m


def deposit_boxes():
    """A wall of small brass doors, 2.4 m wide and 3.2 m high, facing +X."""
    m, r = Kit("DepositBoxes"), random.Random(2)
    m.box((.02, 0, 1.68), (.10, 2.40, 3.20), (.10, .09, .08), "Steel", .01)
    nx, z = 4, .10
    for h in (.52, .40, .40, .28, .28, .28, .28, .28, .28, .18):
        n = nx if h > .3 else nx * 2 if h < .2 else 6
        w = 2.36 / n
        for i in range(n):
            y, c = -1.18 + (i + .5) * w, shade((.86, .62, .32), r.uniform(.72, 1.08))
            m.box((.085, y, z + h / 2), (.05, w - .018, h - .018), c, "Brass", .010)
            m.box((.115, y, z + h / 2), (.02, w - .085, h - .075), shade(c, 1.1), "Brass", .008)
            m.cyl((.12, y + w * .22, z + h / 2), (.155, y + w * .22, z + h / 2), .026, .022, (.95, .80, .5), "Brass", 12)
            m.box((.128, y - w * .14, z + h / 2 + h * .10), (.008, .085, .036), IVORY, "Enamel", .003)
            for q in range(3):
                m.box((.133, y - w * .14 - .024 + q * .024, z + h / 2 + h * .10), (.002, .009, .020), (.1, .1, .1), "Satin", .0005)
        z += h
    return m


def vault_shell():
    """Floor, ribs, ceiling and hidden light of the vault: 23 m along Y and 5.75 m deep, from x = 0 back to -5.75."""
    m, r = Kit("VaultShell"), random.Random(8)
    m.box((-2.875, 0, .055), (5.75, 23, .05), (.10, .09, .07), "Satin", .001)
    for i in range(5):
        for j in range(20):
            slab(m, -5.75 + i * 1.15, -11.5 + j * 1.15, -4.60 + i * 1.15, -10.35 + j * 1.15, .085, "MarbleDark", shade((.75, .80, .80), r.uniform(.8, 1.1)), r)
            m.box((-5.75 + i * 1.15, -11.5 + j * 1.15, .086), (.05, .05, .006), GILT, "Brass", .001, yaw=45)
    c = (-4.45, 1.8)
    for q, k in ((1.30, .03), (1.10, .015), (.78, .02)):
        inlay(m, c, .088, q, q + k, GILT, "Brass")
    for i in range(12):
        a = i * TAU / 12
        m.add([(c[0] + 1.07 * math.cos(a), c[1] + 1.07 * math.sin(a), .0885), (c[0] + .80 * math.cos(a + .10), c[1] + .80 * math.sin(a + .10), .0885), (c[0] + .80 * math.cos(a - .10), c[1] + .80 * math.sin(a - .10), .0885)], [(0, 1, 2)], GILT, "Brass")
    arc = lambda t, d=0: (-2.875 + (2.875 - d) * math.cos(math.pi * t), 3.55 + (1.55 - d) * math.sin(math.pi * t))
    n = 10
    for i in range(n + 1):  # Steel ribs with brass edges
        y = -11.5 + i * 2.3
        for w, d, col, slot in ((.34, .16, (.55, .56, .60), "Steel"), (.12, .22, GILT, "Brass")):
            P = [arc(t, d) for t in np.linspace(0, 1, 25)]
            v = [(x, y + e * w / 2, z) for x, z in P for e in (-1, 1)]
            m.add(v, [(2 * q, 2 * q + 1, 2 * q + 3, 2 * q + 2) for q in range(24)], col, slot, smooth=True)
            for e in (-1, 1):
                v = [p for x, z in P for p in ((x, y + e * w / 2, z), (-2.875 + (x + 2.875) * 1.08, y + e * w / 2, 3.55 + (z - 3.55) * 1.12))]
                m.add(v, [(2 * q, 2 * q + 1, 2 * q + 3, 2 * q + 2)[::e] for q in range(24)], shade(col, .8), slot)
        for x in (-.10, -5.65):
            m.box((x, y, 1.84), (.24, .34, 3.52), (.55, .56, .60), "Steel", .02)
            for z in (.4, 1.2, 2.0, 2.8, 3.3):
                m.ball((x + (.13 if x < -1 else -.13), y, z), .035, GILT, "Brass", 10)
    v = [(x, y, z) for x, z in (arc(t) for t in np.linspace(0, 1, 25)) for y in (-11.5, 11.5)]
    m.add(v, [(2 * q, 2 * q + 1, 2 * q + 3, 2 * q + 2) for q in range(24)], (.30, .32, .35), "Steel", smooth=True)
    for x, k in ((-5.55, 1), (-.20, -1)):  # A ledge that hides a strip of light
        m.box((x, 0, 3.46), (.30, 23, .10), GILT, "Brass", .02)
        m.box((x + k * -.04, 0, 3.54), (.10, 23, .05), (1, .74, .40), "Glow", .005, glow=.9)
    for k in (-1, 1):
        a = [arc(t) for t in np.linspace(0, 1, 25)]
        v = [(x, k * 11.49, z) for x, h in a for z in (3.4, h)]
        m.add(v, [(2 * q, 2 * q + 1, 2 * q + 3, 2 * q + 2)[::-k] for q in range(24)], (.36, .38, .42), "Steel")
    return m


def bar(m, x, y, z, yaw=0, c=(1, .72, .28)):
    """A gold bar with sloping sides."""
    with m.move(x, y, z, yaw=yaw):
        a, b, h = (.125, .05), (.105, .034), .055
        v = [(sx * p[0], sy * p[1], q) for p, q in ((a, 0), (b, h)) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        m.add(v, [(4, 5, 6, 7)] + [(i, (i + 1) % 4, 4 + (i + 1) % 4, 4 + i) for i in range(4)], c, "Brass")
        m.box((0, 0, h), (.10, .036, .004), shade(c, .8), "Brass", .001)


def gold_trolley():
    m, r = Kit("GoldTrolley"), random.Random(3)
    for x in (-.55, .55):
        for y in (-.32, .32):
            m.cyl((x, y - .025, .16), (x, y + .025, .16), .075, colour=(.08, .08, .08), slot="Rubber")
            m.cyl((x, y - .03, .16), (x, y + .03, .16), .035, colour=GILT, slot="Brass")
    m.box((0, 0, .27), (1.36, .84, .06), (.42, .05, .06), "Enamel", .015)
    m.box((0, 0, .305), (1.28, .76, .012), (.05, .12, .10), "Velvet", .003)
    m.tube([(-.66, -.36, .30), (-.80, -.36, .95), (-.80, .36, .95), (-.66, .36, .30)], .022, GILT, "Brass", 10, steps=5)
    for lay in range(6):
        cols, rows = 5 - lay // 2, 7 - lay
        for i in range(cols):
            for j in range(rows):
                if lay > 3 and r.random() < .25:
                    continue
                bar(m, (i - (cols - 1) / 2) * .245 + .06, (j - (rows - 1) / 2) * .105, .312 + lay * .057, r.uniform(-3, 3), shade((1, .72, .28), r.uniform(.88, 1.05)))
    return m


def coin(m, p, n, r=.045):
    u = Vector(n).cross(Vector((1, 0, 0))).normalized()
    w = Vector(n).cross(u)
    v = [Vector(p) + (u * math.cos(k * TAU / 14) + w * math.sin(k * TAU / 14)) * r + Vector(n) * h for h in (0, .008) for k in range(14)]
    m.add(v, [tuple(range(14, 28))] + [(k, (k + 1) % 14, 14 + (k + 1) % 14, 14 + k) for k in range(14)], (1, .74, .30), "Brass")


def coin_heap():
    m, r = Kit("CoinHeap"), random.Random(6)
    H = lambda a, q: .52 * max(0, 1 - q) ** 1.2 * (1 + .14 * math.sin(3 * a + 1))
    m.surface(lambda u, v: (1.05 * v * math.cos(u * TAU), 1.05 * v * math.sin(u * TAU), .085 + H(u * TAU, v)), 40, 12, (.92, .64, .22), "Brass")
    for _ in range(900):
        a, q = r.random() * TAU, r.random() ** .6 * 1.12
        n = Vector((math.cos(a) * .4 + r.uniform(-.5, .5), math.sin(a) * .4 + r.uniform(-.5, .5), 1)).normalized()
        coin(m, (1.05 * q * math.cos(a), 1.05 * q * math.sin(a), .088 + H(a, q)), n)
    with m.move(.35, -.42, .30, pitch=50, yaw=-35):  # A sack that has given up
        m.pillow((0, 0, 0), (.42, .42, .55), (.62, .52, .36), "Weave", .7)
    for p, c in (((-.3, .35, .42), (.75, .03, .08)), ((.42, .22, .30), (.05, .45, .30)), ((-.1, -.5, .30), (.10, .2, .65))):
        with m.move(*p, pitch=25, yaw=40):
            m.lathe((0, 0, 0), [(0, -.05), (.05, .01), (.045, .03), (.025, .045), (0, .045)], c, "Enamel", 8)
    return m


def cash_shelf():
    """A steel rack of banknotes, boxes and other people's treasures. 1.9 m wide, facing +X."""
    m, r = Kit("CashShelf"), random.Random(9)
    for y in (-.92, .92):
        for x in (-.24, .24):
            m.box((x, y, 1.02), (.045, .045, 1.88), (.32, .34, .37), "Steel", .006)
    for i in range(4):
        z = .20 + i * .52
        m.box((0, 0, z), (.54, 1.90, .035), (.32, .34, .37), "Steel", .006)
        y = -.80
        while i < 4 and y < .80:
            k = r.random()
            if k < .55:  # Bundles of notes
                n = r.randint(2, 6)
                for q in range(n):
                    for e in (-.115, .115):
                        with m.move(e, y, z + .02 + q * .062, yaw=r.uniform(-4, 4)):
                            m.box((0, 0, .03), (.20, .13, .056), (.62, .72, .54), "Satin", .006)
                            m.box((0, 0, .03), (.05, .134, .060), (.80, .34, .16), "Satin", .003)
                y += .16
            elif k < .72:
                m.box((0, y + .10, z + .16), (.34, .30, .28), shade((.42, .28, .15), r.uniform(.8, 1.3)), "Walnut", .02)
                m.box((.175, y + .10, z + .20), (.02, .08, .07), GILT, "Brass", .006)
                y += .36
            elif k < .88:
                m.lathe((0, y + .10, z + .018), [(0, 0), (.06, 0), (.05, .03), (.12, .14), (.13, .22), (.05, .30), (.07, .36), (0, .36)], (GILT, (.12, .30, .48), (.75, .74, .70))[r.randrange(3)], ("Brass", "Enamel", "Chrome")[r.randrange(3)], 24)
                y += .28
            else:
                for q in range(3):
                    bar(m, 0, y + .05, z + .018 + q * .057, 90)
                y += .26
    return m


def pedestal():
    """Where the Crown Sardine floats: the cushion is .78 m up."""
    m = Kit("Pedestal")
    m.lathe((0, 0, .085), [(.42, 0), (.43, .05), (.36, .09), (.33, .12)], GILT, "Brass", 48)
    m.lathe((0, 0, .20), [(.30, 0), (.28, .20), (.29, .42)], (.72, .88, .80), "MarbleDark", 48)
    m.lathe((0, 0, .62), [(.30, 0), (.37, .03), (.38, .07), (.34, .09), (0, .09)], GILT, "Brass", 48)
    m.pillow((0, 0, .755), (.50, .50, .13), (.42, .02, .05), "Velvet", .45)
    for a in range(4):
        m.tube([(.22 * math.cos(a * TAU / 4 + TAU / 8), .22 * math.sin(a * TAU / 4 + TAU / 8), .755), (.29 * math.cos(a * TAU / 4 + TAU / 8), .29 * math.sin(a * TAU / 4 + TAU / 8), .70)], .012, GILT, "Weave", 6)
        m.ball((.29 * math.cos(a * TAU / 4 + TAU / 8), .29 * math.sin(a * TAU / 4 + TAU / 8), .69), .02, GILT, "Weave", 8)
    return m


MODELS = dict(BankFloor=bank_floor, BankColumn=bank_column, BankCeiling=bank_ceiling, BankWall=bank_wall, BankWindow=bank_window, BankFront=bank_front, VaultWall=vault_wall, VaultDoor=vault_door, TellerCounter=teller_counter,
              Chandelier=chandelier, QueueRope=queue_rope, BankDesk=desk, BankPalm=bank_palm, Bust=bust, DepositBoxes=deposit_boxes, VaultShell=vault_shell, GoldTrolley=gold_trolley, CoinHeap=coin_heap, CashShelf=cash_shelf, Pedestal=pedestal)
