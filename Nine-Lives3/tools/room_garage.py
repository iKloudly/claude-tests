"""Wrench's garage: 16 m wide, 13 m deep, with a 6 m door at the front."""
from room_kit import *

IRON, GREASE = (.23, .24, .26), (.10, .10, .11)
CHROME = (.86, .87, .88)


def garage_shell():
    m, r = Kit("GarageShell"), random.Random(12)
    m.add([(-.3, -7.7, .085), (-.3, 7.7, .085), (-12.7, 7.7, .085), (-12.7, -7.7, .085)], [(0, 3, 2, 1)], (.92, .90, .86), "Floor", uv=[[(.02, .02), (.02, .97), (.98, .97), (.98, .02)]])
    walls = [((-12.68, 0), 15.4, 0), ((-6.5, -7.68), 12.4, 90), ((-6.5, 7.68), 12.4, -90), ((-.32, 5.35), 4.7, 180), ((-.32, -5.35), 4.7, 180)]
    for (x, y), L, yaw in walls:
        with m.move(x, y, 0, yaw=yaw):
            m.box((0, 0, 2.5), (.04, L, 2.5), (.80, .62, .50), "Brick", .002)
            m.box((.02, 0, .70), (.06, L, 1.26), (.09, .25, .27), "Enamel", .006)
            m.box((.03, 0, 1.36), (.07, L, .07), (.86, .62, .18), "Enamel", .01)
            m.box((.04, 0, .15), (.08, L, .14), GREASE, "Satin", .01)
            for i in range(int(L / .62)):  # Scuffs through the paint
                m.box((.0505, -L / 2 + r.uniform(.2, L - .2), r.uniform(.25, 1.2)), (.002, r.uniform(.03, .20), r.uniform(.008, .03)), r.choice([(.45, .42, .38), GREASE, (.30, .17, .10)]), "Satin", .0005, rot=(r.uniform(-40, 40), 0, 0))
    m.box((-6.5, 0, 3.69), (12.4, 15.4, .04), (.20, .20, .21), "Satin", .001)
    for i in range(5):  # Steel frames under the roof
        x = -1.4 - i * 2.75
        for z in (3.18, 3.60):
            m.box((x, 0, z), (.16, 15.3, .05), IRON, "Steel", .008)
        m.box((x, 0, 3.39), (.03, 15.3, .40), IRON, "Steel", .002)
        for k in range(22):
            a, b = -7.5 + k * .69, -7.5 + (k + 1) * .69
            m.tube([(x, a, 3.20 if k % 2 else 3.58), (x, b, 3.58 if k % 2 else 3.20)], .022, IRON, "Steel", 6)
        for k in (-1, 1):
            m.box((x, k * 7.52, 1.66), (.20, .05, 3.1), IRON, "Steel", .008)
            m.box((x, k * 7.60, 1.66), (.05, .16, 3.1), IRON, "Steel", .004)
            m.box((x, k * 7.52, .17), (.36, .26, .05), IRON, "Steel", .01)
            for e in (-.12, .12):
                m.cyl((x + e, k * 7.46, .19), (x + e, k * 7.46, .23), .025, colour=CHROME, slot="Steel", seg=6)
    for y, q, c in ((-4.9, .20, (.55, .57, .58)), (5.6, .06, (.60, .22, .12)), (5.85, .045, (.72, .60, .20))):  # Duct and pipes
        m.tube([(-.6, y, 2.98), (-12.4, y, 2.98)], q, c, "Steel" if q > .1 else "Enamel", 18)
        for i in range(8):
            m.tube([(-1.2 - i * 1.55, y + (q + .012) * math.cos(a), 2.98 + (q + .012) * math.sin(a)) for a in np.linspace(0, TAU, 20, endpoint=False)], .014, shade(c, .8), "Steel", 6, True)
    m.box((-.55, 0, 3.25), (.42, 6.3, .46), (.50, .52, .53), "Steel", .10)  # The door, rolled up
    for k in (-1, 1):
        m.box((-.42, k * 3.08, 1.6), (.10, .14, 3.1), IRON, "Steel", .01)
        for i in range(9):
            m.box((-.365, k * 3.08, .30 + i * .20), (.012, .13, .10), ((.86, .62, .10), GREASE)[i % 2], "Enamel", .001)
        m.tube([(-.5, k * 3.3, 3.2), (-.5, k * 3.32, 1.1), (-.46, k * 3.36, 1.0), (-.5, k * 3.40, 1.1), (-.5, k * 3.42, 3.2)], .010, CHROME, "Steel", 6)
    for y in (-5.3, 5.3):  # Old windows in the front, high up
        with m.move(-.36, y, 2.35, yaw=180):
            m.pic(None, (.01, 0, 0), 2.6, 1.3, slot="Outside", part=(300, 1500, 3400, 1700))
            for q in np.linspace(-1.3, 1.3, 6):
                m.box((.03, q, 0), (.05, .045, 1.36), IRON, "Steel", .006)
            for q in (-.66, -.22, .22, .66):
                m.box((.03, 0, q), (.05, 2.66, .045), IRON, "Steel", .006)
    return m


def spanner(m, y, z, L, a=0, c=CHROME):
    with m.move(0, y, z, roll=a):
        m.box((0, 0, 0), (.012, L * .10, L * .8), c, "Chrome", .004)
        for k in (-1, 1):
            m.cyl((-.007, 0, k * L * .42), (.007, 0, k * L * .42), L * .115, colour=c, slot="Chrome", seg=6)
            m.cyl((-.009, 0, k * L * .44), (.009, 0, k * L * .44), L * .055, colour=(.25, .17, .11), slot="Satin", seg=6)


def work_bench():
    """6.4 m of bench against the back wall, with the tool board over it. Faces +X, the wall is at x = -.45."""
    m, r, top = Kit("WorkBench"), random.Random(21), (.42, .27, .15)
    for i in range(3):
        m.box((0, 0, .90 - i * .0), (.86, 6.4, .02), GREASE, "Steel", .002) if not i else None
    for i in range(4):
        m.box((-.30 + i * .205, 0, .95), (.20, 6.4, .075), shade(top, r.uniform(.8, 1.15)), "Walnut", .012)
    for y in (-3.1, -1.05, 1.05, 3.1):
        for x in (-.34, .34):
            m.box((x, y, .47), (.09, .09, .86), IRON, "Steel", .008)
    m.box((-.05, 0, .26), (.70, 6.2, .04), shade(top, .8), "Walnut", .008)
    for k, c in ((-2.08, (.60, .10, .08)), (2.08, (.60, .10, .08))):  # Drawers
        m.box((.02, k, .58), (.74, 1.7, .62), c, "Enamel", .02)
        for q, (z, h) in enumerate(((.38, .20), (.60, .18), (.79, .14))):
            for e in (-.42, .42):
                m.box((.40, k + e, z), (.03, .80, h), shade(c, 1.15), "Enamel", .012)
                m.tube([(.415, k + e - .16, z + h * .2), (.445, k + e - .15, z + h * .2), (.445, k + e + .15, z + h * .2), (.415, k + e + .16, z + h * .2)], .010, CHROME, "Chrome", 8)
    for y in np.linspace(-.8, .8, 4):  # Things pushed underneath
        m.box((0, y, .28 + .16), (.42, .34, .30), shade((.45, .30, .16), r.uniform(.8, 1.3)), "Walnut", .015)
    m.box((-.42, 0, 1.98), (.03, 6.2, 1.75), (.30, .20, .12), "Walnut", .006)
    m.pic("pegs", (-.402, -1.55, 1.98), 3.05, 1.66)
    m.pic("pegs", (-.402, 1.55, 1.98), 3.05, 1.66)
    with m.move(-.375, 0, 0):
        for i in range(11):
            spanner(m, -2.95 + i * .155, 2.45 - i * .012, .50 - i * .028)
        for i in range(8):  # Screwdrivers
            y, c = -1.05 + i * .105, r.choice([(.75, .12, .08), (.90, .62, .10), (.10, .35, .55)])
            m.cyl((0, y, 2.62), (0, y, 2.50), .018, .022, c, "Enamel", 10)
            m.cyl((0, y, 2.50), (0, y, 2.28), .006, colour=CHROME, slot="Chrome", seg=8)
        for i in range(4):  # Hammers
            y = .05 + i * .24
            m.cyl((0, y, 2.18), (0, y, 2.60), .017, .013, (.52, .33, .17), "Walnut", 10)
            m.cyl((0, y - .085, 2.62), (0, y + .06, 2.62), .030, .034, IRON, "Steel", 12)
        with m.move(0, 1.35, 2.38, roll=-22):  # Saw
            m.add([(.003, -.38, .02), (.003, .22, .10), (.003, .22, -.10), (.003, -.38, -.03)], [(0, 1, 2, 3), (3, 2, 1, 0)], CHROME, "Steel")
            m.box((0, .30, 0), (.03, .16, .20), (.52, .33, .17), "Walnut", .03)
        for y, q in ((2.05, .19), (2.45, .15), (2.80, .11)):  # Belts, cables
            m.tube([(.012, y + q * math.cos(a) * .8, 2.40 + q * 1.35 * math.sin(a)) for a in np.linspace(0, TAU, 26, endpoint=False)], .016, GREASE, "Rubber", 8, True)
        for i in range(6):  # Pliers and clamps, lower row
            y = -2.8 + i * .30
            for k in (-1, 1):
                m.tube([(0, y, 1.86), (0, y + k * .035, 1.76), (0, y + k * .05, 1.60)], .013, r.choice([(.75, .12, .08), (.10, .35, .55)]), "Rubber", 8, steps=4)
                m.cyl((0, y, 1.86), (0, y + k * .012, 1.97), .018, .006, IRON, "Steel", 8)
        for i in range(9):  # Sockets on a rail
            m.cyl((0, -.6 + i * .085, 1.80), (.05, -.6 + i * .085, 1.80), .018 + i * .0022, colour=CHROME, slot="Chrome", seg=12)
        m.framed("poster4", (.0, 1.0, 1.78), .36, .54, slot="Satin", wood=GREASE, t=.015)
        m.pic("calendar", (.004, 2.0, 1.80), .42, .42)
        for i, w in enumerate((.30, .24)):
            m.box((.08, 2.75, 1.45 + i * .32), (.18, .62, .02), top, "Walnut", .004)
            for q in range(5):
                m.lathe((.08, 2.52 + q * .115, 1.46 + i * .32), [(0, 0), (.045, 0), (.047, .10), (.036, .12), (.036, .14), (0, .145)], r.choice([(.75, .72, .62), (.75, .12, .08), (.12, .35, .33), (.86, .62, .18)]), "Enamel", 14)
    with m.move(.16, -2.6, .99):  # Vice
        m.box((0, 0, .05), (.22, .18, .10), (.10, .28, .42), "Enamel", .02)
        m.box((.02, 0, .15), (.30, .11, .10), (.10, .28, .42), "Enamel", .02)
        for x in (.05, .13):
            m.box((x, 0, .23), (.035, .20, .08), IRON, "Steel", .008)
        m.cyl((.17, 0, .15), (.30, 0, .15), .018, colour=CHROME, slot="Chrome")
        m.cyl((.29, -.12, .15), (.29, .12, .15), .009, colour=CHROME, slot="Chrome")
    with m.move(-.12, .9, .99):  # A radio that only gets one station
        c = (.78, .72, .56)
        m.pillow((0, 0, .14), (.20, .46, .28), c, "Enamel", .22)
        m.box((.10, -.10, .15), (.02, .20, .17), (.24, .15, .08), "Weave", .01)
        m.box((.10, .12, .20), (.02, .16, .06), (1, .72, .36), "Glow", .006, glow=.6)
        for y in (.07, .17):
            m.cyl((.095, y, .09), (.125, y, .09), .025, colour=BRASS, slot="Brass")
        m.cyl((-.02, .18, .27), (-.10, .30, .62), .004, colour=CHROME, slot="Chrome", seg=6)
    for i in range(9):  # Jars of screws, cans, rags
        y = 1.45 + i * .16
        m.lathe((-.20, y, .99), [(0, 0), (.055, 0), (.058, .10), (.045, .13), (.045, .15), (0, .15)], shade((.55, .52, .44), r.uniform(.7, 1.3)), "Enamel", 14)
        m.cyl((-.20, y, 1.14), (-.20, y, 1.165), .050, colour=r.choice([(.75, .12, .08), BRASS, CHROME]), slot="Steel", seg=16)
    m.pillow((.10, -.35, 1.03), (.34, .42, .10), (.52, .12, .10), "Weave", .8, yaw=20)
    m.box((.10, 1.9, 1.01), (.36, .52, .03), (.12, .14, .16), "Satin", .006, yaw=-8)
    m.pic("poster4", (.10, 1.9, 1.028), .30, .45, pitch=-90, yaw=-8)
    m.lathe((.18, .25, .99), [(0, 0), (.05, 0), (.052, .11), (.046, .115), (.044, .02), (0, .02)], (.85, .85, .80), "Enamel", 20)
    for i in range(12):
        m.cyl((.05 + r.uniform(-.2, .2), -1.4 + r.uniform(-.5, .5), .99), (.05 + r.uniform(-.2, .2), -1.4 + r.uniform(-.5, .5), .996), .012, colour=CHROME, slot="Chrome", seg=6)
    with m.move(-.05, -1.45, 1.13, yaw=25):  # An engine part, in pieces
        m.box((0, 0, 0), (.34, .24, .26), (.45, .46, .47), "Steel", .03)
        for i in range(5):
            m.box((0, 0, -.10 + i * .05), (.40, .30, .012), (.52, .53, .54), "Steel", .003)
        m.cyl((0, 0, .13), (0, 0, .28), .085, colour=CHROME, slot="Chrome")
        m.tube([(.12, 0, .05), (.26, .05, .08), (.30, .12, -.10)], .03, (.55, .28, .12), "Steel", 10, steps=5)
    return m


def car_lift():
    """Two posts, 3.1 m apart along Y, with arms at 1.62 m for a car that points along X."""
    m, c = Kit("CarLift"), (.09, .26, .46)
    for k in (-1, 1):
        y = k * 1.55
        m.box((0, y, .10), (.62, .56, .04), IRON, "Steel", .01)
        m.box((0, y + k * .10, 1.62), (.36, .06, 3.05), c, "Enamel", .01)
        for e in (-1, 1):
            m.box((e * .17, y, 1.62), (.05, .24, 3.05), c, "Enamel", .01)
        m.cyl((0, y, .12), (0, y, 3.1), .045, colour=CHROME, slot="Chrome")
        m.box((0, y - k * .10, 1.55), (.44, .22, .46), shade(c, .8), "Enamel", .02)
        for e in (-1, 1):
            m.tube([(e * .10, y - k * .18, 1.48), (e * .80, k * .74, 1.48)], .055, (.86, .62, .10), "Enamel", 10)
            m.cyl((e * .80, k * .74, 1.46), (e * .80, k * .74, 1.62), .075, colour=GREASE, slot="Rubber")
        for i in range(8):
            m.box((.196, y, .35 + i * .14), (.004, .22, .06), ((.86, .62, .10), GREASE)[i % 2], "Enamel", .001)
    m.box((.24, 1.62, 1.35), (.14, .24, .40), (.60, .61, .62), "Enamel", .02)
    for z, q in ((1.44, (.10, .60, .20)), (1.32, (.75, .10, .08))):
        m.cyl((.31, 1.62, z), (.34, 1.62, z), .032, colour=q, slot="Glow", glow=.4)
    m.box((0, 0, 3.16), (.24, 3.4, .10), c, "Enamel", .02)
    return m


def tyre(m, r=.34, w=.21, rim=True, c=(.045, .045, .05)):
    """Lies flat, its middle at 0."""
    prof = [(.60, -.42), (.80, -.50), (.93, -.47), (1.0, -.34), (1.0, .34), (.93, .47), (.80, .50), (.60, .42), (.58, 0), (.60, -.42)]
    seg = 48
    v = [(q * r * math.cos(j * TAU / seg), q * r * math.sin(j * TAU / seg), h * w) for q, h in prof for j in range(seg)]
    m.add(v, [(i * seg + j, i * seg + (j + 1) % seg, (i + 1) * seg + (j + 1) % seg, (i + 1) * seg + j) for i in range(len(prof) - 1) for j in range(seg)], c, "Rubber", smooth=True)
    for j in range(seg):  # Tread
        for q in (-1, 0, 1):
            with m.move(0, 0, 0, yaw=(j + (q % 2) * .5) * 360 / seg):
                m.box((r * 1.0, 0, q * w * .22), (.014, r * .085, w * .17), c, "Rubber", .003)
    if rim:
        m.lathe((0, 0, -w * .3), [(0, .05), (.05, .05), (r * .42, .02), (r * .58, .06), (r * .60, w * .62)], (.62, .63, .66), "Steel", 40)
        for j in range(5):
            a = j * TAU / 5
            m.cyl((r * .22 * math.cos(a), r * .22 * math.sin(a), -w * .3 + .04), (r * .22 * math.cos(a), r * .22 * math.sin(a), -w * .3 + .065), .014, colour=CHROME, slot="Chrome", seg=6)


def tyre_stack():
    m, r = Kit("TyreStack"), random.Random(2)
    for i in range(4):
        with m.move(r.uniform(-.04, .04), r.uniform(-.04, .04), .085 + .105 + i * .205, yaw=i * 20):
            tyre(m, rim=i < 3)
    with m.move(.50, .18, .34, pitch=78, yaw=18):
        tyre(m)
    return m


def tyre_rack():
    """A wall rack 3 m wide, facing +X with the wall at x = -.3."""
    m, r = Kit("TyreRack"), random.Random(5)
    for z in (.45, 1.30, 2.15):
        for x in (-.14, .16):
            m.cyl((x, -1.5, z), (x, 1.5, z), .022, colour=(.86, .62, .10), slot="Enamel", seg=10)
        for i in range(9):
            if r.random() < .12:
                continue
            with m.move(.01, -1.34 + i * .335, z + .315, pitch=90, yaw=90 + r.uniform(-4, 4)):
                tyre(m, r=r.choice([.34, .32, .36]), w=.23, rim=r.random() < .55)
    for y in (-1.5, 0, 1.5):
        for x in (-.16, .18):
            m.box((x, y, 1.25), (.04, .05, 2.4), (.86, .62, .10), "Enamel", .006)
    return m


def tool_chest():
    m, c = Kit("ToolChest"), (.62, .06, .05)
    for x in (-.22, .22):
        for y in (-.40, .40):
            m.cyl((x, y - .02, .15), (x, y + .02, .15), .065, colour=GREASE, slot="Rubber")
    m.box((0, 0, .56), (.56, .96, .68), c, "Enamel", .02)
    m.box((0, 0, 1.08), (.46, .92, .32), c, "Enamel", .02)
    m.box((0, 0, .915), (.60, 1.0, .03), GREASE, "Rubber", .008)
    for z, h in ((.32, .18), (.51, .16), (.68, .14), (.83, .12), (1.00, .11), (1.13, .11)):
        x = .285 if z < .9 else .235
        m.box((x, 0, z), (.02, .88, h), shade(c, 1.2), "Enamel", .008)
        m.box((x + .02, 0, z + h * .30), (.03, .84, .018), CHROME, "Chrome", .005)
    m.box((-.05, 0, 1.30), (.44, .90, .02), GREASE, "Rubber", .005)
    with m.move(.02, .1, 1.325, pitch=90, yaw=30):
        spanner(m, 0, 0, .40)
    m.box((-.05, -.25, 1.36), (.18, .30, .10), (.10, .28, .42), "Enamel", .02)
    return m


def oil_drums():
    m = Kit("OilDrums")
    prof = [(0, 0), (.27, 0), (.285, .015), (.275, .03), (.275, .28), (.29, .30), (.275, .32), (.275, .58), (.29, .60), (.275, .62), (.275, .86), (.285, .875), (.27, .89), (.262, .87), (0, .87)]

    def drum(x, y, c, yaw=0):
        v, seg = [(q * math.cos(j * TAU / 40), q * math.sin(j * TAU / 40), h) for q, h in prof for j in range(40)], 40
        with m.move(x, y, .085, yaw=yaw):
            m.add(v, [(i * seg + j, i * seg + (j + 1) % seg, (i + 1) * seg + (j + 1) % seg, (i + 1) * seg + j) for i in range(len(prof) - 1) for j in range(seg)], c, "Enamel", smooth=True)
            m.cyl((.15, 0, .87), (.15, 0, .90), .035, colour=IRON, slot="Steel")
            m.pic("poster2", (.281, 0, .45), .26, .26, part=(1152, 1200, 256, 256))
    drum(0, 0, (.08, .30, .32))
    drum(-.10, .64, (.62, .12, .08), 20)
    with m.move(.56, .30, .085):  # Jerry can
        m.box((0, 0, .22), (.17, .34, .42), (.20, .27, .13), "Enamel", .05)
        for a in (-20, 20):
            m.box((.088, 0, .20), (.01, .035, .34), (.24, .32, .16), "Enamel", .004, rot=(a, 0, 0))
        for y in (-.09, 0, .09):
            m.tube([(0, y - .05, .43), (0, y - .04, .49), (0, y + .04, .49), (0, y + .05, .43)], .011, (.20, .27, .13), "Enamel", 8)
    return m


def engine_hoist():
    """A red crane on wheels with a V8 hanging from it. The engine is .95 m up at x = .55."""
    m, c, r = Kit("EngineHoist"), (.68, .10, .06), random.Random(1)
    for k in (-1, 1):
        m.tube([(-.85, k * .22, .17), (1.05, k * .48, .17)], .045, c, "Enamel", 8)
        for x, y in ((-.85, .22), (1.05, .48)):
            m.cyl((x, k * y - .025, .115), (x, k * y + .025, .115), .045, colour=GREASE, slot="Rubber")
    m.box((-.72, 0, 1.0), (.10, .10, 1.68), c, "Enamel", .012)
    m.tube([(-.80, 0, 1.80), (.62, 0, 2.18)], .055, c, "Enamel", 8)
    m.tube([(-.68, 0, .75), (-.10, 0, 1.92)], .038, CHROME, "Chrome", 12)
    m.tube([(-.68, 0, .75), (-.42, 0, 1.28)], .058, GREASE, "Enamel", 12)
    m.tube([(-.76, 0, 1.2), (-1.08, 0, 1.45)], .016, CHROME, "Chrome", 8)
    for i in range(9):
        with m.move(.58, 0, 2.10 - i * .055, yaw=90 * (i % 2)):
            m.tube([(.018 * math.cos(a), 0, .036 * math.sin(a)) for a in np.linspace(0, TAU, 12, endpoint=False)], .007, CHROME, "Chrome", 6, True)
    with m.move(.56, 0, 1.12):
        s = (.36, .37, .39)
        m.box((0, 0, 0), (.62, .34, .34), s, "Steel", .04)
        m.box((0, 0, -.24), (.54, .28, .16), (.20, .20, .21), "Steel", .05)
        for k in (-1, 1):
            m.box((0, k * .20, .20), (.60, .20, .22), s, "Steel", .03, rot=(-k * 42, 0, 0))
            m.box((0, k * .27, .29), (.56, .17, .07), c, "Enamel", .025, rot=(-k * 42, 0, 0))
            for i in range(4):
                x = -.21 + i * .14
                m.tube([(x, k * .30, .12), (x, k * .40, .06), (x - .02, k * .40, -.10), (-.26, k * .37, -.18)], .027, (.60, .42, .28), "Steel", 10, steps=5)
                m.tube([(x, k * .30, .30), (x, k * .20, .44), (.24, .02, .42)], .009, r.choice([(.70, .10, .08), (.10, .20, .45)]), "Rubber", 6, steps=6)
        m.box((0, 0, .34), (.30, .22, .10), (.55, .56, .58), "Steel", .02)
        m.lathe((0, 0, .39), [(0, 0), (.15, 0), (.17, .02), (.17, .09), (.15, .11), (0, .12)], CHROME, "Chrome", 36)
        for x, z, q in ((.34, -.05, .13), (.35, .17, .08), (.35, -.20, .07)):
            m.cyl((x, .02, z), (x + .04, .02, z), q, colour=GREASE, slot="Steel")
        for a in range(6):
            m.box((.41, .02 + .09 * math.cos(a * TAU / 6), .17 + .09 * math.sin(a * TAU / 6)), (.012, .06, .15), CHROME, "Steel", .004, rot=(math.degrees(a * TAU / 6) + 60, 15, 0))
    m.tube([(.56, -.14, 1.60), (.58, 0, 1.64), (.56, .14, 1.60)], .012, CHROME, "Chrome", 6)
    return m


def gas_pump():
    """A retired petrol pump with a lit globe, 2.1 m high, facing +X."""
    m, c, i = Kit("GasPump"), (.62, .06, .05), (.90, .86, .76)
    m.box((0, 0, .15), (.58, .66, .14), GREASE, "Enamel", .02)
    m.box((0, 0, .72), (.48, .56, 1.04), c, "Enamel", .07)
    m.box((0, 0, 1.42), (.46, .54, .40), i, "Enamel", .10)
    m.box((.245, 0, .70), (.02, .40, .80), shade(c, 1.2), "Enamel", .03)
    for z in (1.21, 1.63):
        m.box((0, 0, z), (.51, .59, .035), CHROME, "Chrome", .014)
    m.cyl((.22, 0, 1.42), (.25, 0, 1.42), .16, colour=CHROME, slot="Chrome")
    m.cyl((.25, 0, 1.42), (.256, 0, 1.42), .145, colour=(1, .90, .70), slot="Glow", glow=.35)
    m.box((.262, .03, 1.45), (.006, .012, .13), c, "Enamel", .002, rot=(-35, 0, 0))
    for q in range(12):
        a = q * TAU / 12
        m.box((.260, .118 * math.cos(a), 1.42 + .118 * math.sin(a)), (.004, .008, .026), GREASE, "Satin", .001, rot=(math.degrees(a) - 90, 0, 0))
    m.lathe((0, 0, 1.64), [(0, 0), (.09, 0), (.10, .03), (.07, .06)], CHROME, "Chrome", 24)
    m.cyl((-.06, 0, 1.90), (.06, 0, 1.90), .22, colour=(1, .92, .78), slot="Glow", seg=44, glow=.55)
    for x in (-.065, .065):
        m.tube([(x, .215 * math.cos(a), 1.90 + .215 * math.sin(a)) for a in np.linspace(0, TAU, 40, endpoint=False)], .018, c, "Enamel", 8, True)
    m.text("FUR", (.066, 0, 1.93), .15, c, "Enamel", .006)
    m.text("OIL", (.066, 0, 1.80), .10, GREASE, "Enamel", .006)
    m.tube([(.02, .28, 1.15), (.12, .42, .95), (.10, .44, .40), (.06, .40, .28), (.05, .36, .60), (.06, .33, .98)], .022, GREASE, "Rubber", 10, steps=8)
    m.tube([(.06, .33, .98), (.08, .34, 1.12), (.20, .35, 1.16)], .020, CHROME, "Chrome", 10, steps=4)
    return m


def compressor():
    m, c = Kit("Compressor"), (.10, .30, .46)
    m.tube([(-.55, 0, .42), (.55, 0, .42)], .22, c, "Enamel", 32)
    for x in (-.55, .55):
        m.ball((x, 0, .42), (.10, .22, .22), c, "Enamel", 28)
    for x in (-.4, .4):
        for y in (-.16, .16):
            m.box((x, y, .16), (.06, .05, .16), IRON, "Steel", .008)
    m.box((0, 0, .66), (.80, .30, .03), IRON, "Steel", .006)
    m.cyl((-.32, 0, .82), (.02, 0, .82), .12, colour=(.55, .12, .08), slot="Enamel")
    m.box((.24, 0, .82), (.18, .22, .28), (.40, .41, .43), "Steel", .02)
    for i in range(6):
        m.box((.24, 0, .86 + i * .035), (.24, .28, .012), (.40, .41, .43), "Steel", .003)
    m.cyl((.20, .17, .84), (.20, .21, .84), .17, colour=GREASE, slot="Steel")
    m.tube([(.2, -.14, 1.0), (.42, -.16, .96), (.46, -.12, .66)], .014, (.70, .42, .22), "Steel", 8, steps=5)
    m.tube([(-.6, .10, .45), (-.80, .30, .30), (-.65, .55, .105), (-.25, .62, .10), (-.1, .45, .10), (-.35, .36, .10), (-.6, .5, .12), (-.4, .75, .10)], .014, (.72, .12, .08), "Rubber", 8, steps=10)
    return m


def garage_lamp():
    """An enamel shade on a chain. Hangs from 0 to -.75."""
    m = Kit("GarageLamp")
    m.cyl((0, 0, -.50), (0, 0, 0), .010, colour=IRON, slot="Steel", seg=6)
    m.lathe((0, 0, -.75), [(.27, 0), (.26, .03), (.17, .12), (.07, .17), (.05, .25), (.0, .26)], (.09, .25, .22), "Enamel", 44)
    m.lathe((0, 0, -.752), [(.262, 0), (.245, .03), (.16, .11), (.05, .16)][::-1], IVORY, "Enamel", 44)
    m.tube([(.268 * math.cos(a), .268 * math.sin(a), -.75) for a in np.linspace(0, TAU, 44, endpoint=False)], .007, IVORY, "Enamel", 6, True)
    m.ball((0, 0, -.68), .055, (1, .80, .50), "Glow", 14, glow=1)
    return m


def tube_light():
    """A twin fluorescent fitting, 1.5 m along X, on two chains."""
    m = Kit("TubeLight")
    for x in (-.55, .55):
        m.cyl((x, 0, -.30), (x, 0, 0), .006, colour=CHROME, slot="Steel", seg=6)
    m.box((0, 0, -.33), (1.56, .18, .06), (.80, .81, .80), "Enamel", .02)
    for y in (-.05, .05):
        m.cyl((-.72, y, -.385), (.72, y, -.385), .019, colour=(.80, .94, 1), slot="Glow", glow=.9)
        for x in (-.74, .74):
            m.box((x, y, -.385), (.04, .05, .05), (.80, .81, .80), "Enamel", .006)
    return m


def wrench_sign():
    """Neon over the bench, 3.4 m wide."""
    m = Kit("WrenchSign")
    m.neon("WRENCH", (.06, 0, 0), .62, (1, .36, .12), .016, back=(.07, .07, .08))
    m.tube([(.06, -1.45, -.38), (.06, 1.05, -.38), (.06, 1.18, -.30), (.06, 1.38, -.27), (.06, 1.46, -.36), (.06, 1.34, -.39), (.06, 1.46, -.42), (.06, 1.36, -.51), (.06, 1.17, -.47), (.06, 1.05, -.42), (.06, -1.45, -.42)], .013, (.30, .85, 1), "Glow", 8, glow=.9)
    return m


def covered_car():
    """Something long and low under a dust sheet."""
    m = Kit("CoveredCar")

    def f(P):
        x, y, z = P[..., 0], P[..., 1], P[..., 2]
        top = .62 + .24 * np.exp(-((np.abs(x) - 1.25) / .95) ** 2) + .52 * np.exp(-((x + .45) / .72) ** 4) * (1 - .25 * np.abs(y))
        flare = .05 * np.sin(np.arctan2(y, x) * 26) * np.clip((.75 - z) / .7, 0, 1)
        d = city.rbox(np.stack([x, y, np.zeros_like(z)], -1), (0, 0, 0), (2.30 + .04, .95, 1), .55) - flare - .10 * np.clip((.6 - z) / .6, 0, 1) ** 2
        for wx in (-1.38, 1.38):
            top = top + .05 * np.exp(-((x - wx) / .34) ** 2) * np.clip((np.abs(y) - .45) / .4, 0, 1)
        return smax(d, z - top - .05, .22)
    m.sdf(f, (-2.6, -1.3, .085), (2.6, 1.3, 1.65), .028, (.62, .60, .52), "Weave")
    for x in (-1.42, 1.42):
        for y in (-.80, .80):
            with m.move(x, y, .085 + .33, roll=90):
                tyre(m, .33, .20)
    return m


MODELS = dict(GarageShell=garage_shell, WorkBench=work_bench, CarLift=car_lift, TyreStack=tyre_stack, TyreRack=tyre_rack, ToolChest=tool_chest, OilDrums=oil_drums, EngineHoist=engine_hoist, GasPump=gas_pump, Compressor=compressor,
              GarageLamp=garage_lamp, TubeLight=tube_light, WrenchSign=wrench_sign, CoveredCar=covered_car)
