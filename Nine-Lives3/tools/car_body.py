"""The player's open car: a round-nosed roadster with chrome, cream seats and a folded roof. make_city.py calls it."""
import math

import numpy as np

CHROME, CREAM, PIPE, DARK, RED, WOOD = (.86, .87, .90), (.90, .82, .68), (.62, .16, .10), (.05, .05, .055), (.80, .05, .03), (.34, .16, .07)


def smin(a, b, k):
    h = np.clip(.5 + .5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def smax(a, b, k):
    return -smin(-a, -b, k)


def tube(m, pts, r, colour, slot="Metal", seg=12):
    for a, b in zip(pts, pts[1:]):
        m.cyl(a, b, r, colour=colour, slot=slot, seg=seg)
    for p in pts[1:-1]:
        m.ball(p, r, colour, slot, 12)


def ring(m, c, R, r, colour, slot, axis, seg=40):
    """A torus around the given axis."""
    ax = np.array(axis, float)
    ax /= np.linalg.norm(ax)
    u = np.cross(ax, (0, 1, 0) if abs(ax[1]) < .9 else (1, 0, 0))
    u /= np.linalg.norm(u)
    w = np.cross(ax, u)
    n = 12
    v = [tuple(np.array(c) + (u * math.cos(a) + w * math.sin(a)) * (R + r * math.cos(b)) + ax * r * math.sin(b))
         for a in (i * math.tau / seg for i in range(seg)) for b in (j * math.tau / n for j in range(n))]
    m.add(v, [(i * n + j, ((i + 1) % seg) * n + j, ((i + 1) % seg) * n + (j + 1) % n, i * n + (j + 1) % n) for i in range(seg) for j in range(n)], colour, slot, smooth=True)


def roadster(Model, name, L, W, belt, roof, wheelbase, wr, colour, stripe, info, low=.22):
    m = Model(name)
    h2, f = W / 2, L / 2
    wx = wheelbase / 2
    front, back = .52, -1.18  # Cockpit
    mid = (front + back) / 2

    def top(x):
        """The line of the bonnet, doors and boot, seen from the side."""
        t = x / f
        return belt - .015 - .17 * np.clip((t - .30) / .70, 0, 1) ** 2.2 - .20 * np.clip((-t - .42) / .58, 0, 1) ** 2.0 - .035 * np.exp(-((x + .15) / .55) ** 2)

    def plan(x):
        """Half the width along the car: pinched at both ends."""
        t = np.abs(x) / f
        return h2 - .055 - .30 * np.clip((t - .62) / .38, 0, 1) ** 2.4

    def body(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]
        ay = np.abs(y)
        crown = top(x) + .035 * (1 - (ay / h2) ** 2)
        tuck = .10 * np.clip((.46 - z) / .28, 0, 1) ** 2
        d = smax((z - crown) * .95, (ay - (plan(x) - tuck)) * .95, .16)
        d = smax(d, np.abs(x) - f + .10 * ((z - .50) / .35) ** 2 + .16 * (ay / h2) ** 3, .14)
        d = smax(d, low - z, .05)
        for s, r in ((1, 1.0), (-1, 1.04)):  # Round wings over the wheels
            q = np.sqrt(((x - s * wx + (.10 if s > 0 else .06)) / (wr * 2.05 * r)) ** 2 + ((z - wr - .02) / (wr * 1.42)) ** 2 + ((ay - h2 + .20) / .25) ** 2)
            d = smin(d, (q - 1) * .21, .10)
        for s in (1, -1):
            d = smax(d, wr * 1.17 - np.hypot(x - s * wx, z - wr), .025)
            # A lip around each arch
            lip = np.maximum(np.abs(np.hypot(x - s * wx, z - wr) - wr * 1.20) - .018, np.abs(ay - h2 + .035) - .03)
            d = smin(d, np.maximum(lip, low + .02 - z), .02)
        hole = np.maximum(np.maximum(np.abs(x - mid) - (front - back) / 2, ay - (h2 - .20)), .30 - z)
        d = smax(d, -(hole - .02), .045)
        # Seams of the doors, bonnet and boot
        for sx in (front - .10, front - 1.22):
            d = np.maximum(d, .009 - np.maximum(np.abs(x - sx), np.maximum(.36 - z, .60 - ay)))
        for sx, wide in ((front + .16, .62), (f - .42, .54), (back - .20, .56)):
            d = np.maximum(d, .007 - np.maximum(np.abs(x - sx), np.maximum(ay - wide, .60 - z)))
        d = np.maximum(d, .007 - np.maximum(np.abs(ay - .62 + .08 * np.clip((x - 1) / 1.2, 0, 1)), np.maximum(np.maximum(front + .16 - x, x - f + .42), .60 - z)))
        mouth = np.sqrt(((y) / .50) ** 2 + ((z - .47) / .115) ** 2) - 1
        return smax(d, -np.maximum(mouth * .10, f - .20 - x), .02)
    m.sdf(body, (-f - .1, -h2 - .12, low - .08), (f + .1, h2 + .12, belt + .16), .0125, colour, "Paint")
    m.box((mid, 0, .30), (front - back + .02, W - .42, .05), (.16, .08, .06), "Cloth", .01)  # Carpet
    m.box((0, 0, low + .02), (wheelbase - wr * 2.5, W - .26, .08), DARK, "Rubber")

    # Two stripes that follow the bonnet and the boot
    for y in (-.17, .17):
        for a, b in ((front + .20, f - .46), (-f + .34, back - .24)):
            xs = np.linspace(a, b, 22)
            v = [(x, y + e, float(top(np.array(x)) + .035 * (1 - ((y + e) / h2) ** 2)) + .0045) for x in xs for e in (-.085, .085)]
            m.add(v, [(2 * i, 2 * i + 2, 2 * i + 3, 2 * i + 1) for i in range(len(xs) - 1)], stripe, "Trim", smooth=True)

    # Chrome: a line along the side, bumpers with overriders, grille
    for s in (-1, 1):
        xs = np.linspace(-1.02, 1.0, 12)
        tube(m, [(x, s * (float(plan(np.array(x))) - .004), .60 + .02 * x) for x in xs], .011, CHROME)
        for e in (1, -1):
            ys = np.linspace(-1, 1, 15)
            if s == 1:
                tube(m, [(e * (f + .055 - .20 * abs(t) ** 2.6), t * (h2 - .16), .335) for t in ys], .042, CHROME, seg=16)
            m.box((e * (f + .07), s * .44, .345), (.07, .075, .17), CHROME, "Metal", .03)
        m.cyl((front - .42, s * (h2 - .045), .665), (front - .60, s * (h2 - .045), .665), .013, colour=CHROME, seg=12)  # Door handle
        m.cyl((front - .02, s * (h2 - .17), belt - .02), (front - .02, s * (h2 - .08), belt + .11), .012, colour=CHROME, seg=12)
        m.ball((front - .02, s * (h2 - .07), belt + .13), (.045, .085, .058), CHROME, "Metal", 24)
        # Lamps in chrome rims
        m.cyl((f - .32, s * (h2 - .36), .635), (f - .065, s * (h2 - .36), .625), .125, .135, colour, "Paint", 32)
        ring(m, (f - .065, s * (h2 - .36), .625), .128, .017, CHROME, "Metal", (1, 0, 0))
        m.ball((f - .080, s * (h2 - .36), .625), (.055, .122, .122), (1, .95, .82), "Lamp", 32)
        m.ball((f - .13, s * (h2 - .37), .435), (.03, .05, .035), (1, .45, .08), "Neon", 20, glow=.35)
        m.cyl((-f + .20, s * (h2 - .36), .555), (-f + .045, s * (h2 - .36), .55), .065, .072, CHROME, "Metal", 28)
        m.ball((-f + .045, s * (h2 - .36), .55), (.035, .060, .060), (1, .06, .04), "Neon", 28, glow=.6)
        m.cyl((-f + .30, s * .52, .235), (-f - .06, s * .52, .225), .032, colour=CHROME, seg=20)
    m.box((f - .19, 0, .47), (.03, .98, .23), DARK, "Metal")
    ring_pts = [(f - .055 - .05 * abs(math.cos(a)), .50 * math.cos(a), .47 + .115 * math.sin(a)) for a in (i * math.tau / 40 for i in range(41))]
    tube(m, ring_pts, .013, CHROME)
    for i in range(-6, 7):
        y = i * .072
        h = .105 * math.sqrt(max(0, 1 - (y / .50) ** 2))
        m.cyl((f - .085, y, .47 - h), (f - .085, y, .47 + h), .009, colour=CHROME, seg=10)
    m.ball((f - .035, 0, .47), (.018, .055, .042), (.95, .70, .18), "Metal", 20)  # A paw on the grille
    for y, z in ((-.045, .035), (0, .055), (.045, .035)):
        m.ball((f - .035, y, .47 + z), (.014, .018, .018), (.95, .70, .18), "Metal", 14)
    m.box((-f - .055, 0, .46), (.015, .46, .12), CREAM, "Trim", .004)
    m.text("9 LIVES", (-f - .066, 0, .46), .085, (.10, .14, .30), "Trim", .003, -90)

    # Windscreen, bowed forward in the middle
    n, base, rise = 14, [], []
    for i in range(n + 1):
        t = i / n * 2 - 1
        bow = .13 * (1 - t * t)
        base.append((front - .02 + bow, t * (h2 - .17), belt + .012 + .02 * (1 - t * t)))
        rise.append((front - .27 + bow * .8, t * (h2 - .25), roof - .045))
    m.add([p for pair in zip(base, rise) for p in pair], [(2 * i, 2 * i + 2, 2 * i + 3, 2 * i + 1) for i in range(n)], (.80, .90, .92), "Pane", smooth=True)
    tube(m, [base[0]] + rise + [base[-1]], .017, CHROME)
    tube(m, base, .014, CHROME)
    for y in (-.28, .28):
        m.cyl((front + .15, y, belt + .035), (front - .02, y + .24, belt + .20), .006, colour=DARK, slot="Rubber", seg=8)

    # Dashboard in wood, dials, wheel, gear stick
    m.box((front - .06, 0, belt - .10), (.12, W - .46, .17), WOOD, "Wood", .04)
    m.box((front - .02, 0, belt - .005), (.20, W - .44, .05), DARK, "Rubber", .025)
    for y, r in ((.50, .055), (.36, .055), (.24, .032), (0, .032), (-.10, .032)):
        ring(m, (front - .126, y, belt - .095), r, .008, CHROME, "Metal", (1, 0, 0), 28)
        m.cyl((front - .115, y, belt - .095), (front - .128, y, belt - .095), r * .95, colour=(1, .92, .75), slot="Neon", seg=28, glow=.25)
    m.cyl((front - .30, .40, belt - .055), (front - .08, .40, belt - .16), .022, colour=DARK, slot="Rubber")  # Unreal turns Y over, so this is the left seat
    m.cyl((front - .46, 0, .33), (front - .50, 0, .52), .010, colour=CHROME, seg=10)
    m.ball((front - .50, 0, .54), .030, (.90, .84, .72), "Paint", 18)

    # Seats of rolled leather with piping, and the folded roof behind
    for y in (-.40, .40):
        for i in range(5):
            m.ball((mid - .02, y + (i - 2) * .098, .46), (.30, .056, .085), CREAM, "Cloth", 22)
            m.ball((mid - .36, y + (i - 2) * .096, .70), (.085, .056, .245), CREAM, "Cloth", 22)
        m.box((mid - .02, y, .40), (.60, .54, .12), PIPE, "Cloth", .05)
        m.box((mid - .42, y, .66), (.07, .54, .50), PIPE, "Cloth", .03, rot=(0, -6, 0))
        tube(m, [(mid - .37, y - .26, .60), (mid - .38, y - .25, .84), (mid - .39, y - .16, .935), (mid - .39, y + .16, .935), (mid - .38, y + .25, .84), (mid - .37, y + .26, .60)], .013, PIPE, "Cloth")
    for i, (x, z, r) in enumerate(((back + .07, belt + .005, .070), (back - .03, belt + .035, .075), (back - .14, belt + .015, .065))):
        half = h2 - .27 + .02 * (i % 2)
        m.cyl((x, -half, z), (x, half, z), r, colour=(.86, .77, .62) if i % 2 else (.80, .70, .55), slot="Cloth", seg=28)
        for s in (-1, 1):
            m.ball((x, s * half, z), (r, r * 1.3, r), (.80, .70, .55), "Cloth", 20)
    for y in (-.42, .42):  # Straps
        m.box((back - .03, y, belt + .055), (.26, .035, .125), PIPE, "Cloth", .02)

    m.hull((0, 0, (low + belt) / 2 + .02), (L, W, belt - low))
    info[name] = dict(length=L * 100, width=W * 100, height=roof * 100, wheel=wr * 100, base=wheelbase * 100, track=(h2 - .16) * 200, seat=[-40, -40, 59])
    return m


def steering(Model):
    """The steering wheel, apart from the car so that it can turn. It turns about X."""
    m = Model("SteerWheel")
    ring(m, (0, 0, 0), .185, .016, (.16, .07, .03), "Wood", (1, 0, 0))
    m.ball((0, 0, 0), (.030, .045, .045), CHROME, "Metal", 20)
    for a in (math.radians(90), math.radians(210), math.radians(330)):
        m.cyl((0, 0, 0), (0, .18 * math.cos(a), .18 * math.sin(a)), .010, colour=CHROME, seg=10)
    return m


def wheel(Model):
    """Radius 1, turning about Y. A tyre with tread and a white band, a painted rim and a chrome cap."""
    m = Model("Wheel")
    n = 72
    prof = [(.66, -.19), (.74, -.225), (.88, -.245), (.955, -.225), (.985, -.19), (.985, -.075), (.965, -.066), (.965, -.054), (.985, -.045), (.985, .045), (.965, .054), (.965, .066), (.985, .075), (.985, .19), (.955, .225), (.88, .245), (.74, .225), (.66, .19)]
    v = []
    for k, (r, y) in enumerate(prof):
        for i in range(n):
            groove = .022 if i % 3 == 0 and 3 <= k <= 14 and r > .95 else 0
            v.append(((r + (.015 if r > .98 else 0) - groove) * math.cos(i * math.tau / n), y, (r + (.015 if r > .98 else 0) - groove) * math.sin(i * math.tau / n)))
    m.add(v, [(k * n + i, (k + 1) * n + i, (k + 1) * n + (i + 1) % n, k * n + (i + 1) % n) for k in range(len(prof) - 1) for i in range(n)], (.045, .045, .05), "Rubber", True)
    for s in (-1, 1):
        def disc(rows, colour, slot):
            pts = [(r * math.cos(i * math.tau / 48), s * y, r * math.sin(i * math.tau / 48)) for r, y in rows for i in range(48)]
            face = [(k * 48 + i, k * 48 + (i + 1) % 48, (k + 1) * 48 + (i + 1) % 48, (k + 1) * 48 + i) for k in range(len(rows) - 1) for i in range(48)]
            m.add(pts, face if s < 0 else [q[::-1] for q in face], colour, slot, smooth=True)
        disc([(.70, .2215), (.72, .2270), (.80, .2420), (.83, .2445)][::-1], (.90, .88, .82), "Rubber")
        disc([(.67, .21), (.655, .235), (.62, .235), (.60, .17), (.52, .13), (.40, .16), (.33, .19)], CHROME, "Metal")
        disc([(.35, .19), (.33, .235), (.24, .275), (.12, .295), (.001, .30)], CHROME, "Metal")
        for i in range(10):
            a = i * math.tau / 10
            m.ball((.47 * math.cos(a), s * .150, .47 * math.sin(a)), (.045, .012, .045), DARK, "Rubber", 14)
        for i in range(5):
            a = i * math.tau / 5
            m.ball((.285 * math.cos(a), s * .262, .285 * math.sin(a)), .020, CHROME, "Metal", 10)
    return m
