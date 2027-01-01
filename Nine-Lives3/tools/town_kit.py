"""Things in the streets of Port Clawdia that can be used: a snack machine, a phone box, a piano, a notice board. make_city.py builds them.

Sizes in metres, facing +X, standing on z = 0.
"""
import math

WHITE, CREAM, DARK, STEEL, BRASS = (.93, .93, .90), (.90, .84, .70), (.05, .05, .06), (.52, .54, .56), (.80, .58, .22)
CORAL, TEAL, GOLD, PINK, SKY, PINE = (.86, .30, .22), (.12, .48, .47), (.93, .66, .18), (.90, .52, .56), (.46, .68, .80), (.10, .30, .24)
WOOD, WALNUT, RED = (.55, .36, .20), (.24, .13, .08), (.62, .10, .08)


def vending(m, r):
    """A snack machine with real shelves behind the glass, so that its goods show from the side too."""
    W, D, T = 1.02, .80, 1.98
    m.box((-.36, 0, 1.02), (.06, W, 1.88), CORAL, "Paint", .02)
    for s in (-1, 1):
        m.box((0, s * (W / 2 - .025), 1.02), (D, .05, 1.88), CORAL, "Paint", .022)
    m.box((0, 0, T - .03), (D + .02, W + .02, .06), CORAL, "Paint", .025)
    m.box((0, 0, .11), (D, W, .10), DARK, "Rubber", .01)
    for x in (-.3, .3):
        for y in (-.42, .42):
            m.cyl((x, y, 0), (x, y, .07), .035, colour=STEEL, seg=12)
    # The window side, with the pickup flap under it
    m.box((.02, -.135, .70), (.68, .66, .03), WHITE, "Paint", .005)
    m.box((-.30, -.135, 1.22), (.02, .66, 1.05), (.95, .92, .84), "Lamp", .004, glow=.55)
    m.box((.36, -.135, .43), (.05, .70, .50), CREAM, "Paint", .014)
    m.box((.388, -.135, .40), (.012, .46, .20), DARK, "Rubber", .006)
    m.box((.400, -.135, .425), (.016, .42, .14), STEEL, "Metal", .006, rot=(0, -9, 0))
    m.text("PUSH", (.412, -.135, .42), .055, DARK, "Trim", .003)
    goods = (PINK, GOLD, TEAL, WHITE, SKY, CORAL, (.55, .72, .32), (.72, .52, .80))
    for k in range(5):
        z = .72 + k * .215
        m.box((.02, -.135, z), (.62, .66, .014), STEEL, "Metal", .003)
        m.box((.335, -.135, z + .012), (.012, .64, .035), WHITE, "Trim", .003)
        for j in range(5):
            y = -.405 + j * .135
            m.box((.343, y, z + .012), (.004, .05, .018), GOLD if (j + k) % 3 else CORAL, "Trim", .001)  # The price
            c, kind = goods[(j * 3 + k * 5) % len(goods)], (j + k * 2) % 4
            for x in (.24, .12, 0):
                if kind == 0:  # Cans
                    m.cyl((x, y, z + .008), (x, y, z + .125), .034, colour=c, slot="Paint", seg=18)
                    m.cyl((x, y, z + .125), (x, y, z + .131), .030, colour=STEEL, seg=18)
                    m.cyl((x, y, z + .045), (x, y, z + .085), .0348, colour=WHITE, slot="Paint", seg=18)
                elif kind == 1:  # Milk
                    m.lathe((x, y, z + .008), [(.03, 0), (.032, .07), (.014, .115), (.016, .14), (0, .141)], (.96, .95, .90), "Paint", 16)
                    m.cyl((x, y, z + .125), (x, y, z + .152), .017, colour=c, slot="Paint", seg=14)
                elif kind == 2:  # Bags of crisps, leaning a little
                    m.box((x, y, z + .085), (.035, .095, .145), c, "Paint", .015, rot=(0, r.uniform(-8, 3), 0))
                    m.ball((x + .018, y, z + .085), (.006, .030, .030), CREAM, "Paint", 12)
                else:  # Flat tins of fish, stacked
                    for q in range(3):
                        m.box((x, y, z + .024 + q * .030), (.075, .10, .026), c if q % 2 else GOLD, "Metal", .010)
    m.box((.372, -.135, 1.225), (.010, .665, 1.08), (.80, .92, .95), "Glass", .002)
    for y in (-.475, .205):
        m.box((.375, y, 1.225), (.034, .024, 1.11), STEEL, "Metal", .006)
    for z in (.675, 1.775):
        m.box((.375, -.135, z), (.034, .70, .024), STEEL, "Metal", .006)
    # The side with the buttons
    m.box((.36, .355, .98), (.05, .255, 1.60), CREAM, "Paint", .012)
    m.box((.388, .355, 1.53), (.010, .19, .10), (.03, .07, .06), "Glass", .004)
    m.text("MEOW?", (.395, .355, 1.53), .046, (.45, 1, .62), "Neon", .003)
    for a in range(4):
        for b in range(3):
            m.box((.392, .295 + b * .060, 1.425 - a * .052), (.014, .042, .036), WHITE if (a, b) != (3, 2) else CORAL, "Paint", .005)
    m.box((.388, .355, 1.12), (.012, .13, .13), STEEL, "Metal", .008)
    m.box((.396, .355, 1.14), (.006, .008, .055), DARK, "Trim", .001)  # Coins go in here
    m.cyl((.388, .355, 1.075), (.408, .355, 1.075), .016, colour=BRASS, seg=16)
    m.box((.388, .355, .86), (.012, .13, .09), DARK, "Rubber", .008)  # And change comes out here
    m.lathe((.395, .355, .845), [(.0, 0), (.05, .0), (.055, .02)], STEEL, "Metal", 18)
    for k in range(6):  # The grille that the voice comes from
        m.box((.387, .355, .66 - k * .022), (.006, .13, .008), DARK, "Trim", .001)
    # The sign on top
    m.box((.375, 0, 1.865), (.05, .96, .15), TEAL, "Paint", .012)
    m.text("MEOW-MATIC", (.402, 0, 1.865), .115, (1, .93, .74), "Neon", .008)
    m.box((.405, .30, .30), (.004, .10, .07), GOLD, "Trim", .001, rot=(9, 0, 0))  # Stickers
    m.ball((.387, .40, .40), (.004, .035, .035), PINK, "Trim", 16)
    m.hull((0, 0, T / 2), (D, W, T))


def phone(m, r):
    """A phone box in dark red iron, open on one side."""
    S, T = .92, 2.42
    m.box((0, 0, .06), (S + .10, S + .10, .12), (.42, .40, .37), "Stone", .015)
    for x in (-1, 1):
        for y in (-1, 1):
            m.box((x * (S / 2 - .035), y * (S / 2 - .035), 1.17), (.075, .075, 2.10), RED, "Paint", .012)
    for x, y, a in ((-S / 2 + .035, 0, 0), (0, S / 2 - .035, 90), (0, -S / 2 + .035, 90)):
        size = (lambda w, h: (.035, w, h)) if a == 0 else (lambda w, h: (w, .035, h))
        m.box((x, y, .32), size(S - .13, .40), RED, "Paint", .008)
        for k in range(1, 7):
            m.box((x, y, .52 + k * .235), size(S - .13, .026), RED, "Paint", .004)
        for k in (-.22, .22):
            m.box((x + (k if a else 0), y + (0 if a else k), 1.34), size(.024, 1.62), RED, "Paint", .004)
        m.box((x, y, 1.34), ((.008, S - .13, 1.62) if a == 0 else (S - .13, .008, 1.62)), (.80, .90, .92), "Glass", .001)
    m.box((0, 0, 2.17), (S, S, .20), RED, "Paint", .014)
    for a in range(4):
        t = a * math.pi / 2
        m.box((math.cos(t) * (S / 2 + .004), math.sin(t) * (S / 2 + .004), 2.17), (.012 if a % 2 == 0 else .62, .62 if a % 2 == 0 else .012, .12), CREAM, "Lamp", .003, glow=.6)
        m.text("PHONE", (math.cos(t) * (S / 2 + .013), math.sin(t) * (S / 2 + .013), 2.17), .095, DARK, "Trim", .004, yaw=90 + a * 90)
    m.lathe((0, 0, 2.26), [(.56, 0), (.56, .04), (.47, .07), (.30, .135), (.12, .16), (0, .165)], RED, "Paint", 32)
    m.ball((0, 0, 2.45), .035, BRASS, "Metal", 14)
    # Inside: the set at a cat's height, and a shelf to stand on
    m.box((-S / 2 + .12, 0, 1.10), (.12, .34, .46), DARK, "Paint", .02)
    m.cyl((-.275, .0, 1.14), (-.262, 0, 1.14), .085, colour=BRASS, seg=28)
    for k in range(9):
        t = k * math.tau / 11 + .5
        m.cyl((-.263, .058 * math.cos(t), 1.14 + .058 * math.sin(t)), (-.257, .058 * math.cos(t), 1.14 + .058 * math.sin(t)), .013, colour=CREAM, slot="Paint", seg=12)
    m.cyl((-.27, -.13, 1.30), (-.27, .13, 1.30), .022, colour=DARK, slot="Rubber", seg=14)
    for s in (-1, 1):
        m.lathe((-.27, s * .13, 1.245), [(0, 0), (.036, .0), (.040, .03), (.022, .06), (0, .062)], DARK, "Rubber", 16)
    for k in range(14):  # The coiled cord
        a = k / 13
        m.ball((-.25 + .03 * math.sin(k * 2.4), .15 - .02 * math.cos(k * 2.4), 1.24 - .42 * math.sin(a * math.pi) * .8), .010, DARK, "Rubber", 8)
    m.box((-.24, 0, .52), (.34, .62, .035), WOOD, "Wood", .008)
    m.box((-.24, .22, .565), (.22, .15, .05), GOLD, "Cloth", .008)  # The phone book
    m.ball((0, 0, 2.05), (.09, .09, .035), (1, .88, .66), "Lamp", 16)
    for x, y, w, d in ((-S / 2 + .035, 0, .07, S), (0, S / 2 - .035, S, .07), (0, -S / 2 + .035, S, .07)):
        m.hull((x, y, 1.2), (w, d, 2.4))
    m.hull((0, 0, .06), (S + .1, S + .1, .12))


def piano(m, r):
    """A painted upright that somebody left out for everyone, with its stool."""
    W = 1.42
    m.box((-.12, 0, .62), (.34, W, 1.10), TEAL, "Paint", .02)
    m.box((-.12, 0, 1.19), (.42, W + .08, .045), WALNUT, "Wood", .012)
    m.box((.14, 0, .66), (.34, W, .10), TEAL, "Paint", .016)
    for s in (-1, 1):
        m.box((.14, s * (W / 2 - .04), .73), (.36, .08, .17), TEAL, "Paint", .025)
        m.lathe((.27, s * (W / 2 - .06), .06), [(.028, 0), (.040, .05), (.026, .12), (.045, .28), (.030, .42), (.046, .52), (.046, .56)], CREAM, "Paint", 18)
        m.cyl((.27, s * (W / 2 - .06), 0), (.27, s * (W / 2 - .06), .06), .035, colour=BRASS, seg=14)
        m.box((.02, s * (W / 2 - .05), .07), (.60, .09, .10), TEAL, "Paint", .016)
    n = 36
    for k in range(n):
        y = -W / 2 + .10 + (k + .5) * (W - .20) / n
        m.box((.225, y, .725), (.165, (W - .20) / n - .0022, .022), (.94, .91, .82) if k != 22 else (.80, .70, .52), "Paint", .003)
        if k % 7 not in (2, 6) and k < n - 1:
            m.box((.185, y + (W - .20) / n / 2, .742), (.095, .017, .020), DARK, "Paint", .004)
    m.box((.055, 0, .80), (.02, W - .16, .13), WALNUT, "Wood", .006)
    m.box((.075, 0, .93), (.02, .62, .20), WALNUT, "Wood", .006, rot=(0, -14, 0))  # The music stand
    for s in (-1, 1):
        m.box((.094, s * .105, .935), (.004, .19, .165), CREAM, "Trim", .001, rot=(0, -14, 0))
        for k in range(4):
            m.box((.099 - k * .0, s * .105, .985 - k * .035), (.003, .16, .004), DARK, "Trim", .0005, rot=(0, -14, 0))
    for k, (y, z, c) in enumerate(((-.48, .40, PINK), (-.28, .30, GOLD), (-.05, .42, CORAL), (.22, .30, SKY), (.46, .41, PINK))):  # Painted flowers
        m.cyl((.052, y, .14), (.052, y, z), .006, colour=PINE, slot="Paint", seg=8)
        for q in range(5):
            t = q * math.tau / 5 + k
            m.ball((.052, y + .034 * math.cos(t), z + .034 * math.sin(t)), (.008, .024, .024), c, "Paint", 12)
        m.ball((.056, y, z), (.009, .018, .018), CREAM, "Paint", 12)
    for s in (-.09, .09):
        m.box((.13, s, .055), (.16, .05, .014), BRASS, "Metal", .005)
    m.lathe((.0, .50, 1.212), [(0, 0), (.055, 0), (.065, .06), (.05, .11), (.058, .12), (.04, .12), (.03, .05)], CORAL, "Paint", 20)  # A tip jar
    m.lathe((.72, 0, .40), [(0, 0), (.17, 0), (.185, .025), (.18, .06), (.10, .085), (0, .09)], RED, "Cloth", 28)
    m.cyl((.72, 0, .16), (.72, 0, .41), .025, colour=BRASS, seg=14)
    for q in range(3):
        t = q * math.tau / 3
        m.cyl((.72, 0, .20), (.72 + .19 * math.cos(t), .19 * math.sin(t), .0), .020, colour=WALNUT, slot="Wood", seg=12)
    m.hull((-.02, 0, .6), (.60, W + .06, 1.2))
    m.hull((.72, 0, .24), (.34, .34, .48))


def cat_flap(m, r):
    """For the lower half of a door. The origin is on the door, at its foot."""
    m.box((.012, 0, .27), (.030, .44, .46), CREAM, "Paint", .012)
    m.box((.030, 0, .26), (.010, .33, .34), DARK, "Trim", .004)
    m.box((.045, 0, .27), (.016, .30, .32), (.78, .60, .36), "Wood", .010, rot=(0, -7, 0))
    m.cyl((.036, -.16, .43), (.036, .16, .43), .010, colour=BRASS, seg=12)
    m.ball((.062, 0, .20), .014, BRASS, "Metal", 12)
    for y, z, q in ((0, .285, .026), (-.040, .325, .014), (-.014, .340, .014), (.014, .340, .014), (.040, .325, .014)):  # A paw
        m.ball((.052, y, z), (.006, q, q), DARK, "Trim", 12)


def notice_board(m, r):
    """Cork under a small roof, thick with other people's business."""
    for s in (-1, 1):
        m.box((0, s * .72, .92), (.09, .09, 1.84), WALNUT, "Wood", .014, solid=True)
    m.box((0, 0, 1.18), (.055, 1.36, .94), WALNUT, "Wood", .010)
    m.box((.030, 0, 1.18), (.012, 1.26, .84), (.66, .47, .28), "Cloth", .004)
    for s in (-1, 1):
        m.box((s * .13, 0, 1.86), (.34, 1.76, .035), PINE, "Paint", .008, rot=(0, s * 24, 0))
    m.box((0, 0, 1.935), (.05, 1.78, .04), WALNUT, "Wood", .01)
    m.text("NEWS & NOSES", (.065, 0, 1.70), .085, CREAM, "Trim", .006)
    m.box((.045, 0, 1.70), (.03, .96, .13), PINE, "Paint", .008)
    for k in range(13):
        y, z = -.50 + (k % 5) * .25 + r.uniform(-.03, .03), 1.46 - (k // 5) * .27 + r.uniform(-.03, .03)
        w, h, c = r.uniform(.14, .21), r.uniform(.15, .22), r.choice((CREAM, WHITE, GOLD, PINK, SKY, CREAM))
        a = (r.uniform(-7, 7), 0, 0)
        m.box((.040 + k % 3 * .002, y, z), (.004, w, h), c, "Trim", .001, rot=a)
        m.ball((.048, y, z + h / 2 - .02), .010, r.choice((CORAL, TEAL, GOLD)), "Paint", 10)
        if k % 4 == 1:  # A photo of somebody who is missing, or says so
            m.ball((.045, y, z), (.004, .042, .038), (.35, .30, .27), "Trim", 14)
            for s in (-1, 1):
                m.add([(.046, y + s * .034, z + .020), (.046, y + s * .010, z + .034), (.046, y + s * .032, z + .058)], [(0, 1, 2) if s > 0 else (0, 2, 1)], (.35, .30, .27), "Trim")
        else:
            for q in range(4):
                m.box((.045 + k % 3 * .002, y - (.02 if q == 3 else 0), z + h * .22 - q * .032), (.002, w * (.72 if q < 3 else .45), .009), DARK if q else CORAL, "Trim", .0004, rot=a)


def fiddle(m, r):
    """A fiddle small enough for paws. The strings face +X, the neck points up."""
    c = (.58, .24, .08)
    for z, a, b in ((-.075, .062, .055), (.035, .048, .045)):
        m.ball((0, 0, z), (.020, a, b), c, "Paint", 24)
    m.box((0, 0, -.018), (.034, .066, .06), c, "Paint", .012)
    m.box((.016, 0, .10), (.014, .020, .20), DARK, "Wood", .004)
    m.box((.004, 0, .15), (.016, .018, .12), WALNUT, "Wood", .005)
    m.ball((.0, 0, .222), (.018, .012, .018), WALNUT, "Wood", 14)
    for s in (-1, 1):
        for z in (.185, .205):
            m.cyl((0, 0, z), (0, s * .030, z), .0035, .005, WALNUT, "Wood", 8)
        m.cyl((.021, s * .024, -.050), (.021, s * .017, -.005), .0022, colour=DARK, slot="Trim", seg=6)
    m.box((.026, 0, -.040), (.012, .032, .005), CREAM, "Wood", .001)
    m.box((.022, 0, -.095), (.006, .016, .045), DARK, "Wood", .002)
    for k in range(4):
        y = -.0075 + k * .005
        m.cyl((.030, y * 1.5, -.040), (.024, y, .195), .0007, colour=(.9, .9, .85), seg=5)


def bus_stop(m, r):
    """A post with a round sign and a timetable, and a bench under a small roof."""
    m.cyl((0, -1.35, 0), (0, -1.35, 2.55), .035, colour=DARK, seg=16)
    m.lathe((0, -1.35, 0), [(.12, 0), (.12, .03), (.05, .08), (.04, .14)], DARK, "Metal", 20)
    m.cyl((-.022, -1.35, 2.42), (.022, -1.35, 2.42), .27, colour=CREAM, slot="Paint", seg=40)
    m.cyl((-.026, -1.35, 2.42), (.026, -1.35, 2.42), .225, colour=TEAL, slot="Paint", seg=40)
    m.text("BUS", (.028, -1.35, 2.42), .15, WHITE, "Trim", .004)
    m.text("BUS", (-.028, -1.35, 2.42), .15, WHITE, "Trim", .004, yaw=-90)
    m.box((.04, -1.35, 1.42), (.03, .30, .42), DARK, "Metal", .008)
    m.box((.058, -1.35, 1.42), (.006, .26, .38), CREAM, "Trim", .002)
    for q in range(7):
        m.box((.062, -1.35, 1.56 - q * .045), (.003, .20 - (q % 3) * .03, .012), DARK if q else CORAL, "Trim", .0005)
    for s in (-1, 1):
        m.box((-.45, s * .95, 1.12), (.07, .07, 2.24), PINE, "Metal", .01, solid=True)
        m.box((-.02, s * .95, 2.24), (.92, .05, .06), PINE, "Metal", .008)
        m.box((-.24, s * .95, 1.18), (.40, .012, 1.30), (.80, .90, .92), "Glass", .001)
    m.box((-.47, 0, 1.32), (.014, 1.84, 1.50), (.80, .90, .92), "Glass", .001)
    m.box((-.02, 0, 2.30), (1.04, 2.14, .05), PINE, "Metal", .014)
    m.box((-.02, 0, 2.335), (.96, 2.06, .03), TEAL, "Paint", .012)
    m.box((.505, 0, 2.30), (.02, 1.10, .11), CREAM, "Lamp", .004, glow=.5)
    m.text("PURRFECT TRANSIT", (.517, 0, 2.30), .075, DARK, "Trim", .003)
    for k in range(4):
        m.box((-.36 + k * .085, 0, .47), (.070, 1.66, .030), WOOD, "Wood", .008)
    for s in (-.7, .7):
        m.box((-.24, s, .23), (.30, .05, .46), DARK, "Metal", .008)
    m.hull((-.24, 0, .24), (.38, 1.70, .48))
    m.hull((-.47, 0, 1.15), (.06, 1.94, 2.2))
    m.hull((0, -1.35, 1.2), (.10, .10, 2.4))


def parcel(m, r):
    """A box to deliver, tied with string."""
    c = (.70, .52, .32)
    m.box((0, 0, .14), (.36, .28, .28), c, "Cloth", .010)
    m.box((0, 0, .283), (.362, .055, .004), (.82, .66, .44), "Trim", .001)
    m.box((0, 0, .141), (.366, .012, .286), CORAL, "Cloth", .003)
    m.box((0, 0, .141), (.012, .286, .286), CORAL, "Cloth", .003)
    for s in (-1, 1):
        m.ball((s * .035, s * .012, .302), (.036, .014, .018), CORAL, "Cloth", 14)
    m.box((.183, .06, .16), (.004, .11, .08), CREAM, "Trim", .001)
    for q in range(3):
        m.box((.186, .06, .18 - q * .02), (.002, .08 - q * .015, .005), DARK, "Trim", .0004)


def coin_cup(m, r):
    """A paper cup with a few coins and a sign, for whoever asks nicely."""
    m.lathe((0, 0, 0), [(0, 0), (.034, 0), (.046, .10), (.050, .10), (.048, .104), (.043, .10), (.034, .03)], CREAM, "Paint", 24)
    m.lathe((0, 0, .035), [(.0405, 0), (.0445, .035)], CORAL, "Paint", 24)
    for k in range(5):
        t = k * 2.4
        m.cyl((.018 * math.cos(t), .018 * math.sin(t), .078 + k * .004), (.018 * math.cos(t) + .001, .018 * math.sin(t), .083 + k * .004), .013, colour=BRASS, seg=14)
    m.cyl((.10, .06, 0), (.10, .06, .004), .013, colour=BRASS, seg=14)


def stall(m, W, D, T, colours, counter=.86, cloth=True):
    """The bones of a market stall: posts, a counter with planks, and a striped roof with a scalloped edge."""
    for x in (-D / 2 + .06, D / 2 - .06):
        for y in (-W / 2 + .06, W / 2 - .06):
            tall = T - max(0, x) * .24  # The roof slopes to the front
            m.box((x, y, tall / 2), (.07, .07, tall), WALNUT, "Wood", .010)
    if counter:
        for k in range(5):
            m.box((D / 2 - .10 - k * .115, 0, counter - .02), (.108, W - .04, .04), WOOD, "Wood", .008)
        n = round(W / .17)
        for k in range(n):
            y = -W / 2 + .10 + (k + .5) * (W - .20) / n
            m.box((D / 2 - .09, y, counter / 2 - .01), (.025, (W - .20) / n - .008, counter - .10), colours[0] if k % 2 else tuple(c * .86 for c in colours[0]), "Paint", .006)
        m.hull((D / 2 - .30, 0, counter / 2), (.60, W, counter))
    for x in (-D / 2 + .06, D / 2 - .06):
        for y in (-W / 2 + .06, W / 2 - .06):
            m.hull((x, y, T / 2), (.09, .09, T))
    if cloth:
        n = max(6, round(W / .24))
        w = (W + .20) / n
        for k in range(n):
            y, c = -(W + .20) / 2 + (k + .5) * w, colours[1 + k % 2]
            m.box((.06, y, T + .03), (D + .42, w + .002, .022), c, "Cloth", .004, rot=(0, 11, 0))
            m.ball((D / 2 + .26, y, T - .075), (.012, w / 2, .075), c, "Cloth", 16)


def hanging_sign(m, x, y, z, c, wide=.62, tall=.34):
    for s in (-1, 1):
        m.cyl((x, y + s * wide * .36, z + tall / 2), (x, y + s * wide * .36, z + tall / 2 + .14), .006, colour=BRASS, seg=8)
    m.box((x, y, z), (.035, wide, tall), c, "Paint", .02)
    m.box((x, y, z), (.041, wide - .05, tall - .05), CREAM, "Trim", .012)


def smith(m, r):
    """Claws, slingshots and a small forge."""
    W, D, T = 2.2, 1.4, 2.12
    stall(m, W, D, T, ((.30, .24, .20), (.22, .25, .28), CORAL))
    # The forge at the back
    m.box((-.38, -.62, .42), (.56, .66, .84), (.42, .22, .16), "Stone", .03)
    m.box((-.12, -.62, .55), (.06, .40, .30), DARK, "Stone", .02)
    for k in range(16):
        a, q = r.uniform(0, math.tau), r.uniform(0, .20)
        m.ball((-.38 + q * math.cos(a), -.62 + q * math.sin(a), .85 + r.uniform(0, .03)), r.uniform(.03, .055), (1, .36, .08) if k % 3 else (.14, .08, .06), "Lamp" if k % 3 else "Stone", 8, 1.4)
    m.lathe((-.38, -.62, 1.10), [(.34, 0), (.30, .10), (.13, .42), (.10, .52), (.10, .95), (.12, .96), (.12, 1.0)], (.24, .24, .25), "Metal", 20)
    # Anvil on a log
    m.cyl((-.32, .32, 0), (-.32, .32, .46), .19, .17, WOOD, "Wood", 18, solid=True)
    for z, sx, sy, h in ((.49, .14, .26, .06), (.55, .09, .16, .08), (.64, .15, .34, .10)):
        m.box((-.32, .32, z + h / 2 - .03), (sx, sy, h), (.30, .32, .34), "Metal", .014)
    m.cyl((-.32, .49, .655), (-.32, .68, .670), .055, .010, (.30, .32, .34), "Metal", 14)
    m.cyl((-.36, .14, .74), (-.24, .44, .75), .014, colour=WOOD, slot="Wood", seg=10)
    m.box((-.36, .15, .745), (.10, .055, .055), STEEL, "Metal", .008)
    # The rail, with goods on hooks
    m.cyl((.48, -W / 2 + .08, 1.86), (.48, W / 2 - .08, 1.86), .016, colour=BRASS, seg=12)
    for k in range(7):
        y = -.84 + k * .28
        m.cyl((.48, y, 1.85), (.48, y, 1.76), .005, colour=STEEL, seg=6)
        if k % 3 == 1:  # A slingshot
            m.cyl((.48, y, 1.50), (.48, y, 1.62), .017, colour=WALNUT, slot="Wood", seg=12)
            for s in (-1, 1):
                m.cyl((.48, y, 1.62), (.48, y + s * .060, 1.735), .014, .012, WALNUT, "Wood", 12)
                m.cyl((.48, y + s * .060, 1.735), (.50, y, 1.64), .005, colour=CORAL, slot="Rubber", seg=6)
        else:  # A paw guard with four claws
            m.ball((.48, y, 1.70), (.028, .058, .056), (.45, .24, .14) if k % 2 else TEAL, "Cloth", 18)
            for q in range(4):
                a = (q - 1.5) * .036
                m.cyl((.485, y + a, 1.675), (.515, y + a * 1.25, 1.575), .011, .001, (.86, .88, .90) if k != 6 else BRASS, "Metal", 10)
    for k, (y, c) in enumerate(((-.75, STEEL), (-.45, BRASS), (.70, CORAL))):  # On the counter: marbles in jars, a whetstone
        m.lathe((.42, y, .86), [(0, 0), (.085, 0), (.095, .02), (.095, .15), (.07, .18), (.075, .20)], (.80, .92, .94), "Glass", 24)
        for q in range(18):
            a = q * 2.399
            m.ball((.42 + .055 * math.sqrt(q % 6 / 6) * math.cos(a), y + .055 * math.sqrt(q % 6 / 6) * math.sin(a), .885 + (q // 6) * .038), .021, (c, TEAL, GOLD, PINK)[q % 4], "Paint", 10)
    m.cyl((.40, .02, .98), (.40, .10, .98), .12, colour=(.50, .48, .45), slot="Stone", seg=28)
    m.box((.40, .06, .875), (.20, .18, .03), WOOD, "Wood", .006)
    hanging_sign(m, .86, 0, 1.70, DARK)
    for q in range(3):
        m.cyl((.884, -.09 + q * .09, 1.80), (.884, -.05 + q * .09, 1.60), .013, .002, CORAL, "Trim", 8)
    m.hull((-.38, -.62, .8), (.60, .70, 1.6))


def records(m, r):
    """Crates of records, a turntable, and a sign with a note."""
    W, D, T = 2.0, 1.2, 1.95
    stall(m, W, D, T, (TEAL, (.90, .56, .20), CREAM), .74)
    sleeves = (CORAL, TEAL, GOLD, PINK, SKY, CREAM, PINE, (.45, .30, .52), DARK)
    for k in range(3):
        y = -.66 + k * .42
        for s in (-1, 1):
            m.box((.30, y + s * .175, .835), (.42, .016, .17), WOOD, "Wood", .004)
            m.box((.30 + s * .205, y, .835), (.016, .35, .17), WOOD, "Wood", .004)
        for q in range(16):
            m.box((.12 + q * .0235, y, .89 + r.uniform(-.012, .02)), (.008, .315, .315 * .9), r.choice(sleeves), "Trim", .001, rot=(0, r.uniform(-16, -9), 0))
        m.box((.515, y, .84), (.006, .22, .07), CREAM, "Trim", .002)
    # The turntable
    m.box((.28, .68, .795), (.40, .46, .10), WALNUT, "Wood", .014)
    m.cyl((.28, .66, .845), (.28, .66, .857), .165, colour=STEEL, seg=40)
    m.cyl((.28, .66, .857), (.28, .66, .862), .155, colour=DARK, slot="Rubber", seg=40)
    for q in (.075, .10, .125, .145):
        m.lathe((.28, .66, .862), [(q, 0), (q + .003, .0015), (q + .006, 0)], (.12, .12, .13), "Rubber", 40)
    m.cyl((.28, .66, .862), (.28, .66, .865), .052, colour=CORAL, slot="Trim", seg=24)
    m.cyl((.13, .85, .88), (.33, .76, .872), .006, colour=STEEL, seg=8)
    m.lathe((.05, .78, .85), [(.02, 0), (.02, .10), (.05, .16), (.12, .27), (.21, .36), (.215, .365), (.12, .29), (.03, .18)], BRASS, "Metal", 28)
    for k in range(6):  # Favourites on the back wall
        y, z = -.75 + (k % 3) * .52, 1.12 + (k // 3) * .40
        m.box((-.50, y, z), (.012, .32, .32), sleeves[(k * 2 + 1) % 9], "Trim", .002)
        m.cyl((-.495, y + .10, z), (-.489, y + .10, z), .145, colour=DARK, slot="Rubber", seg=32)
        m.cyl((-.489, y + .10, z), (-.486, y + .10, z), .05, colour=sleeves[(k + 2) % 7], slot="Trim", seg=20)
        m.box((-.488, y - .02, z), (.010, .28, .315), sleeves[(k * 2 + 1) % 9], "Trim", .002)
        m.ball((-.482, y - .02, z), (.004, .07, .07), sleeves[(k * 3) % 9], "Trim", 18)
    m.box((-.525, 0, 1.30), (.03, W - .14, .98), (.34, .22, .15), "Wood", .006)
    hanging_sign(m, .76, 0, 1.56, (.90, .56, .20))
    for y, z in ((-.07, 1.50), (.06, 1.53)):
        m.ball((.784, y, z), (.004, .034, .026), DARK, "Trim", 16)
        m.box((.784, y + .030, z + .065), (.005, .010, .13), DARK, "Trim", .001)
    m.box((.784, .026, 1.635), (.005, .142, .026), DARK, "Trim", .001, rot=(12, 0, 0))


def furniture(m, r):
    """An armchair, a lamp and a scratching post under an awning."""
    W, D, T = 2.6, 1.5, 2.12
    stall(m, W, D, T, (CREAM, (.42, .56, .40), CREAM), 0)
    m.box((0, 0, .02), (D + .1, W, .04), WOOD, "Wood", .01, solid=True)
    m.box((.05, -.05, .046), (1.10, 1.9, .012), (.62, .26, .22), "Cloth", .004)
    for q in (-.44, .44):
        m.box((.05 + q, -.05, .053), (.05, 1.8, .004), GOLD, "Cloth", .001)
    y, c = -.62, (.24, .46, .44)  # The armchair
    m.box((-.05, y, .27), (.58, .62, .20), c, "Cloth", .06)
    m.box((.02, y, .40), (.52, .46, .13), (.30, .54, .51), "Cloth", .055)
    m.box((-.32, y, .58), (.17, .64, .66), c, "Cloth", .075, rot=(0, -9, 0))
    for s in (-1, 1):
        m.box((-.04, y + s * .33, .42), (.60, .14, .30), c, "Cloth", .065)
        for x in (-.26, .18):
            m.cyl((x, y + s * .27, .04), (x, y + s * .27, .18), .018, .028, WALNUT, "Wood", 12)
    m.box((-.17, y + .05, .57), (.11, .30, .28), GOLD, "Cloth", .05, rot=(0, -20, 0))
    m.hull((-.08, y, .45), (.72, .80, .90))
    y = .12  # The lamp
    m.lathe((-.35, y, .04), [(0, 0), (.15, 0), (.15, .02), (.03, .045), (.014, .08), (.014, 1.30)], BRASS, "Metal", 24)
    m.lathe((-.35, y, 1.27), [(.21, 0), (.15, .27), (.146, .27), (.205, .0)], (1, .88, .66), "Lamp", 28, .8)
    m.hull((-.35, y, .8), (.30, .30, 1.6))
    y = .84  # The scratching post, with a bed on top
    m.box((-.10, y, .07), (.52, .52, .06), (.72, .62, .50), "Cloth", .02)
    m.cyl((-.10, y, .10), (-.10, y, .92), .062, colour=(.78, .66, .44), slot="Cloth", seg=18)
    for k in range(26):
        m.lathe((-.10, y, .105 + k * .031), [(.062, 0), (.069, .008), (.069, .020), (.062, .028)], (.80, .68, .46), "Cloth", 18)
    m.lathe((-.10, y, .92), [(0, .0), (.24, 0), (.27, .06), (.25, .13), (.21, .13), (.19, .06), (0, .05)], (.72, .62, .50), "Cloth", 30)
    m.cyl((.10, y + .18, .94), (.12, y + .19, .66), .003, colour=CREAM, slot="Cloth", seg=6)
    m.ball((.12, y + .19, .63), .036, CORAL, "Cloth", 14)
    m.hull((-.10, y, .55), (.44, .44, 1.1))
    hanging_sign(m, .92, 0, 1.66, (.42, .56, .40), .70)
    m.box((.944, 0, 1.63), (.006, .32, .075), CORAL, "Trim", .003)
    m.box((.944, 0, 1.695), (.006, .27, .085), CORAL, "Trim", .003)
    for s in (-1, 1):
        m.box((.945, s * .165, 1.655), (.007, .05, .11), (.72, .22, .16), "Trim", .003)


def night_stall(m, r):
    """A stall of the night market: lanterns, and a little of everything."""
    W, D, T = 2.2, 1.6, 2.14
    stall(m, W, D, T, ((.28, .18, .34), CORAL, CREAM), .84)
    for k in range(6):  # Paper lanterns along the front edge
        y = -1.02 + k * .408
        z, c = T - .30 - (.05 if k % 2 else 0), ((1, .60, .30), (1, .80, .42), (1, .46, .42))[k % 3]
        m.cyl((.98, y, z + .13), (.98, y, T - .06), .003, colour=DARK, seg=6)
        m.lathe((.98, y, z - .11), [(.035, 0), (.075, .03), (.098, .08), (.102, .11), (.098, .14), (.075, .19), (.035, .22)], c, "Lamp", 24, 1.0)
        for q in (-.115, .112):
            m.cyl((.98, y, z + q), (.98, y, z + q + .012), .040, colour=DARK, slot="Trim", seg=16)
        m.cyl((.98, y, z - .115), (.98, y, z - .19), .009, .004, CORAL, "Cloth", 8)
    for k in range(4):  # Skewers on a grill
        m.box((.48, -.80 + k * .115, .915), (.30, .028, .022), (.60, .30, .14), "Cloth", .008)
        m.cyl((.28, -.80 + k * .115, .915), (.74, -.80 + k * .115, .915), .0045, colour=WOOD, slot="Wood", seg=6)
    m.box((.46, -.63, .87), (.34, .52, .05), DARK, "Metal", .012)
    m.box((.46, -.63, .885), (.30, .48, .03), (1, .34, .08), "Lamp", .004, glow=.9)
    for a in range(3):  # Fish-shaped buns in rows
        for b in range(4):
            x, y = .30 + a * .13, -.18 + b * .125
            m.ball((x, y, .875), (.052, .036, .022), (.80, .52, .22), "Cloth", 14)
            m.cyl((x - .045, y, .875), (x - .078, y, .875), .010, .028, (.80, .52, .22), "Cloth", 10)
    m.box((.43, .0, .850), (.44, .52, .012), CREAM, "Wood", .004)
    for k in range(5):  # Pinwheels, stuck in a pot
        y, z, c = .52 + (k % 3) * .10, 1.18 + (k % 2) * .13, (PINK, SKY, GOLD, TEAL, CORAL)[k]
        m.cyl((.40, .62, .92), (.44, y, z), .005, colour=WOOD, slot="Wood", seg=6)
        for q in range(4):
            t = q * math.pi / 2 + k
            m.ball((.46, y + .042 * math.cos(t), z + .042 * math.sin(t)), (.006, .034, .022), c if q % 2 else CREAM, "Paint", 10)
    m.lathe((.40, .62, .84), [(0, 0), (.08, 0), (.10, .16), (.085, .16), (.07, .03)], TEAL, "Paint", 20)
    for k in range(4):  # Masks on the back wall
        y, c = -.72 + k * .48, (CREAM, CORAL, GOLD, SKY)[k]
        m.ball((-.68, y, 1.42), (.040, .13, .115), c, "Paint", 22)
        for s in (-1, 1):
            m.cyl((-.68, y + s * .085, 1.49), (-.67, y + s * .115, 1.60), .042, .004, c, "Paint", 12)
            m.ball((-.643, y + s * .048, 1.435), (.008, .024, .012), DARK, "Trim", 12)
        m.ball((-.640, y, 1.405), (.008, .012, .009), PINK if k else CORAL, "Trim", 10)
    m.box((-.725, 0, 1.30), (.03, W - .14, .90), (.24, .16, .28), "Wood", .006)


def mirror(m, r):
    """A standing mirror. The pane faces +X."""
    for s in (-1, 1):
        m.box((0, s * .31, .86), (.05, .05, 1.60), WALNUT, "Wood", .014)
        m.box((0, s * .31, .035), (.38, .055, .05), WALNUT, "Wood", .014)
        m.ball((0, s * .31, 1.68), .035, BRASS, "Metal", 14)
    m.box((0, 0, .94), (.035, .54, 1.36), WALNUT, "Wood", .02, rot=(0, -5, 0))
    m.box((.020, 0, .94), (.010, .47, 1.29), (.86, .93, .95), "Glass", .003, rot=(0, -5, 0))
    m.box((.017, 0, .94), (.008, .47, 1.29), (.74, .82, .86), "Metal", .002, rot=(0, -5, 0))
    m.hull((0, 0, .85), (.36, .66, 1.7))


POSTERS = (
    ("LOST", ("ONE SOCK.", "GREY. WARM.", "NO QUESTIONS."), GOLD, "sock"), ("GIG", ("THE HAIRBALLS", "SAT 21:00", "BRING EARPLUGS"), CORAL, "note"), ("NAP CLUB", ("DAILY 13 TO 17", "BE THERE", "OR BE ASLEEP"), SKY, "moon"),
    ("WANTED", ("FOR CRIMES", "AGAINST", "CURTAINS"), CREAM, "cat"), ("FISH", ("FRESH AT 6", "GONE AT 6:05", "MABEL"), TEAL, "fish"), ("VOTE?", ("FOR WHOM?", "THERE IS", "ONLY A DOG"), PINK, "bone"))


def poster(m, r, i):
    """Pasted on a wall for years. The origin is at its middle, and it faces +X."""
    title, lines, c, sign = POSTERS[i]
    tilt = r.uniform(-3, 3)
    m.box((.004, 0, 0), (.006, .52, .74), tuple(q * .92 for q in c), "Trim", .001, rot=(tilt, 0, 0))
    m.box((.0075, 0, 0), (.003, .47, .69), tuple(min(1, q * 1.04) for q in CREAM) if c is not CREAM else (.80, .70, .50), "Trim", .001, rot=(tilt, 0, 0))
    m.text(title, (.010, 0, .245), .135 if len(title) < 6 else .092, DARK, "Trim", .002)
    for k, s in enumerate(lines):
        m.text(s, (.010, 0, -.165 - k * .062), .046, DARK, "Trim", .0015)
    ink = tuple(q * .55 for q in c) if c is not CREAM else (.30, .24, .22)
    d = lambda y, z, a, b: m.ball((.010, y, z + .045), (.003, a, b), ink, "Trim", 22)
    if sign == "cat":
        d(0, 0, .092, .080)
        for s in (-1, 1):
            m.add([(.011, s * .085, .075), (.011, s * .020, .118), (.011, s * .075, .185)], [(0, 1, 2) if s < 0 else (0, 2, 1)], ink, "Trim")
            m.ball((.013, s * .034, .055), (.002, .016, .010), GOLD, "Trim", 14)
    elif sign == "fish":
        d(-.02, 0, .105, .048)
        m.add([(.011, .070, .045), (.011, .145, .100), (.011, .145, -.010)], [(0, 2, 1)], ink, "Trim")
        m.ball((.013, -.085, .055), (.002, .010, .010), CREAM, "Trim", 12)
    elif sign == "moon":
        d(0, 0, .085, .085)
        m.ball((.0125, .040, .065), (.002, .072, .072), CREAM, "Trim", 24)
    elif sign == "bone":
        m.box((.010, 0, .045), (.004, .15, .034), ink, "Trim", .001)
        for y in (-.08, .08):
            for z in (-.020, .020):
                d(y, z, .026, .026)
    elif sign == "note":
        d(-.045, -.045, .034, .026)
        d(.050, -.030, .034, .026)
        for y, z in ((-.016, .055), (.079, .070)):
            m.box((.010, y, z), (.004, .009, .125), ink, "Trim", .001)
        m.box((.010, .031, .125), (.004, .104, .024), ink, "Trim", .001, rot=(9, 0, 0))
    else:
        m.box((.010, -.020, .085), (.004, .070, .110), ink, "Trim", .001)
        d(.010, -.030, .068, .036)
    for y, z in ((-.23, .34), (.23, -.34)):  # Tape
        m.box((.010, y, z), (.003, .10, .032), (.86, .80, .60), "Trim", .001, rot=(45, 0, 0))


def paws(m, r):
    """Somebody walked through paint. Two and a half metres of prints along +X."""
    c = (.80, .78, .72)
    for k in range(9):
        x, y = -1.2 + k * .30, (.07 if k % 2 else -.07) + r.uniform(-.015, .015)
        w = 1 - k * .055
        m.cyl((x, y, 0), (x, y, .003), .034 * w, colour=tuple(q * (1 - k * .05) for q in c), slot="Trim", seg=14)
        for q in range(4):
            a = (q - 1.5) * .52
            m.cyl((x + .052 * math.cos(a), y + .052 * math.sin(a), 0), (x + .052 * math.cos(a), y + .052 * math.sin(a), .003), .0135 * w, colour=tuple(q2 * (1 - k * .05) for q2 in c), slot="Trim", seg=10)


def chalk(m, r, i):
    """Drawn on the pavement: a hopscotch, or a sun and a fish."""
    def line(x0, y0, x1, y1, c, w=.022):
        L = math.hypot(x1 - x0, y1 - y0)
        n = max(2, round(L / .07))
        for k in range(n):
            if r.random() < .12:
                continue
            t = (k + .5) / n
            m.box((x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, .0015), (L / n + .012, w * r.uniform(.7, 1.15), .003), tuple(q * r.uniform(.86, 1) for q in c), "Trim", .0005, yaw=math.degrees(math.atan2(y1 - y0, x1 - x0)))

    def ring(x, y, q, c, n=18, a0=0, a1=math.tau):
        for k in range(n):
            a, b = a0 + (a1 - a0) * k / n, a0 + (a1 - a0) * (k + 1) / n
            line(x + q * math.cos(a), y + q * math.sin(a), x + q * math.cos(b), y + q * math.sin(b), c)
    if i == 0:
        cells = [(0, 0), (1, 0), (2, -.5), (2, .5), (3, 0), (4, -.5), (4, .5), (5, 0)]
        for k, (a, b) in enumerate(cells):
            x, y, c = -1.1 + a * .40, b * .40, (WHITE, PINK, SKY, GOLD)[k % 4]
            for q in ((-.19, -.19, .19, -.19), (.19, -.19, .19, .19), (.19, .19, -.19, .19), (-.19, .19, -.19, -.19)):
                line(x + q[0], y + q[1], x + q[2], y + q[3], c)
            m.cyl((x, y, 0), (x, y, .003), .045, colour=c, slot="Trim", seg=14)
    else:
        ring(-.55, -.25, .20, GOLD)
        for k in range(9):
            a = k * math.tau / 9
            line(-.55 + .26 * math.cos(a), -.25 + .26 * math.sin(a), -.55 + .38 * math.cos(a), -.25 + .38 * math.sin(a), GOLD)
        ring(.35, .15, .34, SKY, 22, .5, math.tau - .5)
        line(.35 + .30, .15 + .16, .92, -.04, SKY)
        line(.35 + .30, .15 - .16, .92, .34, SKY)
        line(.92, -.04, .92, .34, SKY)
        ring(.18, .20, .03, WHITE, 8)
        for k in range(3):
            ring(-.10 + k * .10, .56 + k * .09, .035 + k * .012, WHITE, 9)


KIT = {**{f"Poster{i}": (lambda m, r, i=i: poster(m, r, i)) for i in range(6)}, "PawTrail": paws, "Chalk0": lambda m, r: chalk(m, r, 0), "Chalk1": lambda m, r: chalk(m, r, 1), "SmithStall": smith, "RecordStall": records, "FurnitureStall": furniture, "NightStall": night_stall, "Mirror": mirror, "Vending": vending, "Phone": phone, "Piano": piano, "CatFlap": cat_flap, "NoticeBoard": notice_board, "Fiddle": fiddle, "BusStop": bus_stop, "Parcel": parcel, "CoinCup": coin_cup}
