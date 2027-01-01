"""Small things that make the streets of Port Clawdia look lived in: gulls and shopping. make_city.py builds them. Sizes in metres, facing +X."""

WHITE, GREY, DARK, BEAK = (.93, .93, .90), (.52, .57, .62), (.05, .05, .06), (.93, .50, .10)


def body(m, z, lean):
    """A gull's body and head. Lean lifts the head above the tail."""
    m.ball((0, 0, z), (.185, .082, .088), WHITE, "Cloth", 20)
    m.ball((.10, 0, z + .02 + lean * .4), (.10, .070, .078), WHITE, "Cloth", 18)
    m.ball((-.02, 0, z + .030), (.165, .070, .068), GREY, "Cloth", 18)  # The back is grey
    m.cyl((-.12, 0, z + .01), (-.27, 0, z - .015), .050, .034, WHITE, "Cloth", 14)
    head = (.175, 0, z + .055 + lean)
    m.cyl((.11, 0, z + .03 + lean * .4), head, .058, .050, WHITE, "Cloth", 16)
    m.ball(head, (.058, .050, .050), WHITE, "Cloth", 18)
    m.cyl((head[0] + .045, 0, head[2] - .004), (head[0] + .125, 0, head[2] - .020), .017, .006, BEAK, "Paint", 14)
    for s in (-1, 1):
        m.ball((head[0] + .022, s * .043, head[2] + .012), .0095, DARK, "Glass", 10)


def sitting(m):
    body(m, .175, .065)
    for s in (-1, 1):  # Folded wings, crossed over the tail
        m.ball((-.03, s * .068, .185), (.165, .024, .058), GREY, "Cloth", 18)
        m.cyl((-.13, s * .055, .185), (-.31, s * .012, .170), .030, .008, DARK, "Cloth", 12)
        m.cyl((.005, s * .032, .105), (.012, s * .034, .006), .0075, colour=BEAK, slot="Paint", seg=8)
        m.box((.030, s * .034, .006), (.062, .040, .008), BEAK, "Paint", .003)


def flying(m):
    body(m, 0, .012)


def wing(m):
    """One wing out along +Y from the shoulder. Closed all round, so that turned over it serves as the other one."""
    rows = [(0, .085, -.075, .020), (.16, .105, -.075, .017), (.34, .075, -.080, .012), (.50, .005, -.085, .008), (.60, -.065, -.095, .004)]
    for (y0, a0, b0, t0), (y1, a1, b1, t1) in zip(rows, rows[1:]):
        p = [(a0, y0, 0), ((a0 + b0) / 2, y0, t0), (b0, y0, 0), ((a0 + b0) / 2, y0, -t0), (a1, y1, 0), ((a1 + b1) / 2, y1, t1), (b1, y1, 0), ((a1 + b1) / 2, y1, -t1)]
        m.add(p, [(i, i + 4, (i + 1) % 4 + 4, (i + 1) % 4) for i in range(4)], DARK if y0 > .4 else GREY, "Cloth", smooth=True)


def bag(m):
    """Shopping, hanging from its handles. The origin is where the teeth go."""
    kraft = (.72, .55, .36)
    m.box((0, 0, -.25), (.13, .20, .25), kraft, "Cloth", .012)
    m.box((0, 0, -.127), (.118, .188, .006), (.30, .21, .13), "Cloth", .002)
    for x in (-.045, .045):
        for s in (-1, 1):
            m.cyl((x, s * .055, -.13), (x * .2, s * .022, -.005), .0055, colour=(.55, .38, .22), slot="Cloth", seg=8)
        m.cyl((x * .2, -.022, -.005), (x * .2, .022, -.005), .0055, colour=(.55, .38, .22), slot="Cloth", seg=8)
    m.cyl((.01, .055, -.22), (.03, .115, .060), .026, .020, (.80, .54, .26), "Cloth", 16)  # A long loaf
    m.ball((.03, .115, .060), (.020, .020, .024), (.72, .44, .18), "Cloth", 12)
    for i in range(3):
        m.cyl((-.02 + i * .018, -.045, -.20), (-.035 + i * .03, -.085 - i * .012, .020 + i * .012), .012, colour=(.90, .92, .82), slot="Cloth", seg=10)
        m.ball((-.040 + i * .034, -.095 - i * .014, .045 + i * .014), (.018, .030, .045), (.24, .46, .16), "Leaf", 10)
    m.ball((.025, .0, -.112), (.034, .034, .032), (.86, .22, .12), "Paint", 16)
    m.ball((-.030, .035, -.115), (.032, .032, .030), (.93, .62, .14), "Paint", 16)


KIT = {"GullSit": sitting, "GullFly": flying, "GullWing": wing, "ShopBag": bag}
