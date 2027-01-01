"""Writes Content/Data/dress.json: how every house in the district is put together and painted.

Run it with any Python 3, and again after district.json has changed. The game keeps its plain houses if the packs from Fab are missing.
A house is a bare body (make_city.py) with pieces round it: walls, windows and roofs from house_kit.py ("K:"), shopfronts from
Downtown West (no letter), fire escapes from the Modular Building Set ("M:") and rooftop machinery from SKYLINE ("S:").
A piece is placed as [x, y, z, yaw, scale x, y, z, pitch] in centimetres. Houses look along +X, with the front wall at x = 0.
Roofs that a sardine, a walkway, a billboard or a mission needs stay flat. All others get slopes, which cats can climb and walk on.
"""
import collections
import json
import math
import os
import random

here = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(here, "..", "Content", "Data")
ROOTS = {"": "/Game/Downtown_West/Assets/", "K": "/Game/City/Kit/SM_H_", "T": "/Game/City/Kit/SM_", "M": "/Game/ModularBuildingSet/Meshes/", "S": "/Game/SKYLINE/Meshes/SM_SKY_"}

A = "building_a/SM_build_cafe_a_mod_"
B = "building_b/SM_build_b_mod_"
D = "building_d/SM_build_d_mod_"
E = "building_e/SM_build_e_mod_"
GF, FL, WALL = 380, 310, 280  # The same as in house_kit.py, in centimetres

# Model: width and height of one shopfront or upper front
SIZE = {
    A + "wall_b": (500, 600), A + "windows_long_a": (500, 600), A + "lvl2_windows_a": (500, 600), A + "lvl2_windows_b": (500, 600), A + "lvl2_windows_c": (500, 600),
    B + "lvl1_storefront_a_5m": (500, 397), B + "lvl1_storefront_b_wall5m": (500, 430), B + "lvl1_doubleblackdoor": (396, 398),
    B + "lvl2_doublewindow": (500, 600), B + "lvl2_widewindow": (500, 600), B + "lvl3_doublewindow": (500, 600),
    D + "lvl1_window": (500, 450), D + "wall_lvl2_window": (500, 600),
    E + "lvl1_window_a": (400, 300), E + "lvl1_door_b": (400, 300), E + "wall_lvl2_window": (400, 600)}
SHOP, DOOR, OLD, OLD_DOOR, TALL = B + "lvl1_storefront_b_wall5m", B + "lvl1_doubleblackdoor", E + "lvl1_window_a", E + "lvl1_door_b", D + "lvl1_window"
UPPER = {"house": [A + "lvl2_windows_b", A + "lvl2_windows_c", E + "wall_lvl2_window", A + "lvl2_windows_a"],
         "brick": [B + "lvl2_doublewindow", B + "lvl2_widewindow", B + "lvl3_doublewindow"],
         "deco": [D + "wall_lvl2_window", A + "lvl2_windows_a"], "office": [D + "wall_lvl2_window", B + "lvl2_widewindow", B + "lvl3_doublewindow"]}

# House: width, depth in metres, floors, family, and whether it has a room behind its own ground floor
HOUSES = {
    "HouseCoral": (10, 11, 3, "house"), "HouseMint": (10, 11, 4, "house"), "HouseSky": (8, 11, 3, "house"), "HouseSand": (12, 11, 3, "house"),
    "BrickLow": (10, 11, 2, "brick"), "BrickMid": (12, 12, 4, "brick"), "BrickTall": (14, 12, 6, "brick"),
    "DecoPink": (14, 12, 4, "deco"), "DecoTeal": (12, 12, 5, "deco"), "DecoGold": (10, 12, 4, "deco"),
    "OfficeA": (14, 14, 7, "office"), "OfficeB": (12, 14, 9, "office"),
    "Home": (12, 11, 3, "house"), "MilkBar": (14, 12, 2, "house"), "Arcade": (14, 12, 3, "deco"), "Garage": (16, 13, 2, "brick")}
ROOMS = ("Home", "MilkBar", "Arcade", "Garage")

# Paint
CREAM, CHALK, SANDY = (.93, .85, .70), (.88, .85, .79), (.80, .70, .54)
FLINT, HONEY, ROSY, MOSSY, BASALT, UMBER = (.58, .61, .63), (.84, .64, .38), (.80, .56, .45), (.60, .64, .50), (.36, .38, .41), (.52, .38, .28)  # More stone, so that ground floors differ
PINE, OXBLOOD, NAVY, TEAL, MUSTARD, COCOA, IVORY = (.09, .24, .18), (.36, .08, .07), (.09, .14, .26), (.08, .34, .34), (.80, .50, .12), (.20, .12, .08), (.90, .85, .74)
CLAY, RUST, OCHRE, SLATE, INK, COPPER = (.74, .32, .19), (.56, .22, .14), (.80, .46, .26), (.33, .39, .46), (.20, .23, .29), (.32, .58, .50)
# Name: wall, woodwork, stonework, awning, roof, door
PAINTS = {
    "rose": ((.86, .50, .46), IVORY, FLINT, TEAL, CLAY, TEAL), "apricot": ((.92, .60, .38), TEAL, SANDY, OXBLOOD, RUST, TEAL), "butter": ((.93, .76, .44), PINE, HONEY, PINE, CLAY, OXBLOOD),
    "sage": ((.52, .66, .48), IVORY, MOSSY, MUSTARD, RUST, OXBLOOD), "duck": ((.42, .64, .70), IVORY, FLINT, OXBLOOD, CLAY, MUSTARD), "chalk": ((.90, .86, .78), TEAL, SANDY, TEAL, CLAY, NAVY),
    "terra": ((.78, .37, .25), IVORY, HONEY, PINE, OCHRE, PINE), "ochre": ((.84, .56, .22), OXBLOOD, UMBER, OXBLOOD, RUST, NAVY), "lilac": ((.62, .54, .72), IVORY, BASALT, NAVY, SLATE, MUSTARD),
    "sea": ((.24, .50, .50), IVORY, ROSY, MUSTARD, OCHRE, OXBLOOD), "blush": ((.92, .72, .64), PINE, ROSY, PINE, CLAY, PINE), "harbour": ((.36, .50, .66), IVORY, BASALT, MUSTARD, RUST, OXBLOOD),
    "red": ((.58, .22, .15), IVORY, SANDY, PINE, SLATE, PINE), "umber": ((.44, .25, .17), IVORY, FLINT, MUSTARD, INK, TEAL), "buff": ((.80, .62, .40), PINE, UMBER, PINE, CLAY, OXBLOOD),
    "plum": ((.44, .20, .22), IVORY, BASALT, TEAL, SLATE, MUSTARD), "ash": ((.60, .57, .54), OXBLOOD, ROSY, OXBLOOD, RUST, OXBLOOD), "kiln": ((.70, .32, .18), NAVY, BASALT, NAVY, INK, NAVY),
    "stone": ((.80, .72, .60), PINE, MOSSY, PINE, COPPER, OXBLOOD), "smoke": ((.52, .56, .62), IVORY, FLINT, NAVY, INK, MUSTARD), "honey": ((.86, .66, .42), COCOA, UMBER, OXBLOOD, SLATE, TEAL),
    "olive": ((.95, .52, .48), IVORY, CHALK, (.40, .20, .46), CLAY, TEAL), "milk": ((.94, .66, .66), IVORY, CHALK, TEAL, CLAY, TEAL), "night": ((.34, .20, .46), MUSTARD, (.78, .70, .80), TEAL, INK, MUSTARD),
    "wrench": ((.34, .46, .48), MUSTARD, CREAM, MUSTARD, RUST, MUSTARD)}
CHOICE = {"house": ["rose", "apricot", "butter", "sage", "duck", "chalk", "terra", "ochre", "lilac", "sea", "blush", "harbour"], "brick": ["red", "umber", "buff", "plum", "ash", "kiln"],
          "deco": ["rose", "sea", "butter", "blush", "duck", "chalk", "apricot", "lilac"], "office": ["stone", "smoke", "honey", "ash", "chalk"]}
RING = ["terra", "sage", "duck", "sea", "ochre", "blush", "red", "harbour"]  # Added for the outer ring, which has only four designs
# What each design has always looked like, for the first one of its kind
FIRST = {"HouseCoral": "terra", "HouseMint": "sage", "HouseSky": "duck", "HouseSand": "butter", "BrickLow": "red", "BrickMid": "kiln", "BrickTall": "umber", "DecoPink": "rose", "DecoTeal": "sea",
         "DecoGold": "ochre", "OfficeA": "smoke", "OfficeB": "stone", "Home": "olive", "MilkBar": "milk", "Arcade": "night", "Garage": "wrench"}
ADS, painted = ["AdTonic", "AdSardine", "AdSoap", "AdMilk"], []  # The adverts on side walls, and where adverts and neon signs are already
SIGNS = {"BrickLow": 0, "HouseSand": 1, "HouseMint": 2, "HouseSky": 3, "BrickTall": 4, "DecoPink": 5, "DecoTeal": 6, "DecoGold": 7, "OfficeA": 8}
NEON = {n: len(n) for n in ("ARCADE", "CINEMA", "JAZZ", "MEOWTEL", "MILK", "NAPS", "PURR", "ROOMS", "SUSHI", "TUNA")}

# Street furniture: the finer model turned and sized to stand where the plain one stood
SWAPS = {
    "Bench": ["props/prop_bench_wood/SM_bench_wood_a", -5, 0, 0, 90, .56],
    "Hydrant": ["props/prop_fire_hydrant/SM_prop_hydrant_trim", 0, 0, 0, 0, .78],
    "Bush": ["foliage/bush/SM_bush_a", 0, 0, 0, 0, .8],
    "TreeGreen": ["foliage/tree_narrowleaf/SM_tree_narrowleaf_b", 0, 0, -5, 0, .5]}


class House:
    """One lot: where it stands, what is next to it and the pieces it is made of."""

    def __init__(self, name, lot, x, y, yaw):
        self.name, self.lot, self.x, self.y, self.yaw = name, lot, x, y, yaw
        w, d, self.floors, self.family = HOUSES[name]
        self.w, self.d, self.top = w * 100, d * 100, GF + FL * (self.floors - 1)
        self.bare = {side: [] for side in "rlb"}  # Ground floor wall with nothing on it
        self.rng = random.Random(f"{name}{lot}{round(x / 100)}")
        self.parts = collections.defaultdict(list)
        self.uses, self.gap, self.edge, self.advert = set(), {}, False, None

    def world(self, x, y):
        a = math.radians(self.yaw)
        return self.x + x * math.cos(a) - y * math.sin(a), self.y + x * math.sin(a) + y * math.cos(a)

    def put(self, piece, x, y, z, yaw=0, *scale, pitch=0):
        s = [round(v, 3) for v in scale] or [1]
        if pitch:
            s = (s * 3)[:3] + [pitch]
        at = [round(x, 1), round(y, 1), round(z, 1), round(yaw, 1) % 360]
        self.parts[piece].append(at if s == [1] else at + s)

    def side(self, side):
        """Length of a wall, and a way to place things on it: along the wall, up it and out from it."""
        if side in "fb":
            back = side == "b"
            return self.w, lambda p, s, z, out=0, *k, turn=0: self.put(p, -self.d - out if back else out, -s if back else s, z, (180 if back else 0) + turn, *k)
        k0 = 1 if side == "r" else -1
        return self.d, lambda p, s, z, out=0, *k, turn=0: self.put(p, -self.d / 2 - k0 * s, k0 * (self.w / 2 + out), z, 90 * k0 + turn, *k)


def load():
    with open(os.path.join(DATA, "district.json")) as f:
        city = json.load(f)
    count, lots = collections.Counter(), []
    for p in city["placements"]:
        if p[0] in HOUSES:
            lots.append(House(p[0], count[p[0]], p[1], p[2], p[4]))
            count[p[0]] += 1
    at = [(r["x"], r["y"], r["w"] / 2, r["d"] / 2) for r in city["roofs"]]
    for h in lots:
        cx, cy = h.world(-h.d / 2, 0)
        h.edge = not any(abs(x - cx) < 60 and abs(y - cy) < 60 for x, y, _, _ in at)  # Beyond the last road, only to be looked at

        def on(x, y, more=0):
            return abs(x - cx) < (h.w if abs(math.sin(math.radians(h.yaw))) > .5 else h.d) / 2 + more and abs(y - cy) < (h.d if abs(math.sin(math.radians(h.yaw))) > .5 else h.w) / 2 + more
        for x, y, z in city["sardines"]:
            if z > 400 and on(x, y):
                h.uses.add("sardine")
        for p in city["placements"]:
            if p[0] == "Billboard" and on(p[1], p[2]):
                h.uses.add("board")
            if p[0] == "Beam":
                a = math.radians(p[4])
                if any(on(p[1] + math.cos(a) * L, p[2] + math.sin(a) * L) for L in range(-920, 921, 40)):
                    h.uses.add("beam")
        for side, k in (("r", 1), ("l", -1)):  # How far to the next house
            best = (99999, None)
            for o in lots:
                if o is not h and abs(o.yaw - h.yaw) < 1:
                    a = math.radians(h.yaw)
                    dx, dy = o.x - h.x, o.y - h.y
                    along, off = -dx * math.sin(a) + dy * math.cos(a), dx * math.cos(a) + dy * math.sin(a)
                    if abs(off) < 400 and along * k > 0:
                        best = min(best, (abs(along) - (h.w + o.w) / 2, o), key=lambda q: q[0])
            h.gap[side] = best
    return lots


def row(h, pieces, width, z, height):
    """Fills one storey of the front with pieces, side by side, stretched to fit exactly."""
    total, y = sum(SIZE[p][0] for p in pieces), -width / 2
    for p in pieces:
        w = SIZE[p][0] * width / total
        h.put(p, -2, y + w / 2, z, 0, 1, w / SIZE[p][0], height / SIZE[p][1])
        y += w


def rarest(h, names):
    """The one of these signs that is seen least around this house."""
    name = min(h.rng.sample(names, len(names)), key=lambda a: sum(max(0, 9000 - math.hypot(x - h.x, y - h.y)) for q, x, y in painted if q == a))
    painted.append((name, h.x, h.y))
    return name


def openings(r, n, much):
    """Which columns of a wall have windows."""
    if n < 3:
        return [r.random() < much for _ in range(n)]
    return r.choice([[1] * n, [i % 2 for i in range(n)], [1 - i % 2 for i in range(n)], [0 < i < n - 1 for i in range(n)]] if much < .8 else [[1] * n, [1] * n, [0 < i < n - 1 for i in range(n)]])


def storeys(h, side, first, last, kind, style, columns, r):
    """Walls and windows of one side, floor by floor."""
    length, on = h.side(side)
    n = max(2, round(length / WALL))
    s = length / n / WALL
    keep, beside, low = None, columns, 1
    if side != "f" and last - first >= 2 and not h.edge and (h.gap.get(side, (0,))[0] > 500 or side == "b") and r.random() < .42 and n >= 4 and h.name != "Home" and not h.advert:
        keep = h.advert = rarest(h, ADS)
        low = 2 if last > 3 else 1
        beside = [i in (0, n - 1) for i in range(n)] if n > 4 else [False] * (n - 1) + [True]
        middle = 0 if n > 4 else -length / n / 2
        on(f"K:{keep}", middle, GF + 45 + FL * (low - 1), 1.4 if kind == "Brick" else .6, 1, min(1, (n - 2 if n > 4 else n - 1) * length / n / 540))
    for f in range(first, last):
        z, here = GF + FL * (f - 1), beside if low <= f < low + 2 else columns  # An advert is two storeys high
        for i in range(n):
            y, open_ = (i + .5) * length / n - length / 2, bool(here[i]) and r.random() < .95
            on(f"K:Wall{kind}{'H' if open_ else ''}", y, z, 0, 1, s, 1)
            if not open_:
                if kind == "PlasterWorn" and not keep and r.random() < .16:
                    on("K:Patch" + r.choice("AB"), y, z + r.uniform(90, 220), .4, 1, r.uniform(.8, 1.3))
                continue
            k = r.random()
            if side != "f" and k < .10:
                on("K:WinSmall", y, z + 80, 0, 1, s, 1)
            elif k < (.10 if side == "f" else .20):
                on("K:WinClosed", y, z + 80, 0, 1, s, 1)
            else:
                on(f"K:Win{style}{'b' if r.random() < .42 else 'a'}", y, z + 80, 0, 1, s, 1)
                if side == "f":
                    continue
                k = r.random()
                if k < .20:
                    on("K:Flowers" + r.choice("ABC"), y, z + 80, 4, 1, .95)
                elif k < .30:
                    on("K:AirCon", y, z + 12, 2)
    if side == "f" and h.top - GF > FL:
        return
    if first == 1:
        for i in range(n):
            on("K:Band", (i + .5) * length / n - length / 2, GF, 0, 1, s, 1)


def ground(h, side, kind, r):
    """The ground floor of a side or the back."""
    length, on = h.side(side)
    n = max(2, round(length / WALL))
    s, door = length / n / WALL, None
    if side == "b" or (h.gap[side][0] > 500 and r.random() < .5):
        door = n // 2
    for i in range(n):
        y = (i + .5) * length / n - length / 2
        open_ = h.name not in ROOMS and i != door and r.random() < (.75 if side != "b" and h.gap[side][0] > 500 else .4)
        on(f"K:Wall{kind}G{'H' if open_ else ''}", y, 0, 0, 1, s, 1)
        if kind != "Stone" and i != door:
            on("K:Base", y, 0, 0, 1, s, 1)
        if open_:
            on("K:WinGrate" if r.random() < .6 else "K:WinBricka", y, 115, 0, 1, s, 1)
        elif i == door:
            on("K:Door", y, 0, 0)
            on("K:WallLamp", y + 108, 235, 0)
        elif r.random() < .3:
            on("K:Vent", y, r.uniform(180, 250), 0)
        else:
            h.bare[side].append(y)


def posters(h, side, pipe):
    """Paper on the walls that have no window, door or ivy. Dice of its own, so that the rest of the town stays as it was."""
    r, (_, on) = random.Random(f"paper{h.name}{h.lot}{round(h.x)}{side}"), h.side(side)
    ivy = [p[1] if side == "b" else p[0] + h.d / 2 for p in h.parts.get("K:IvyWall", ()) if side == "b" or abs(abs(p[1]) - h.w / 2) < 40]
    for y in h.bare[side]:
        if r.random() < .45 or any(abs(abs(i) - abs(y)) < 260 for i in ivy):
            continue
        first, n = r.randrange(6), r.choice((1, 2, 2, 3))
        for k in range(n):
            at = y + (k - (n - 1) / 2) * 62 + r.uniform(-4, 4)
            if abs(at - pipe) > 48:
                on(f"T:Poster{(first + k) % 6}", at, r.uniform(138, 156), 5)


def around(h, r):
    """Sides and back."""
    kind = {"house": r.choice(["PlasterWorn", "PlasterWorn", "Plaster", "Board", "Brick"]), "brick": "Brick", "deco": r.choice(["Plaster", "PlasterWorn"]), "office": r.choice(["Brick", "PlasterWorn"])}[h.family]
    if h.name == "Home":
        kind = "PlasterWorn"
    foot = r.choice(["Stone", "Brick"]) if kind != "Board" else "Stone"
    style = {"Brick": r.choice(["Brick", "Sash", "Arch"]), "Board": r.choice(["Casement", "Shutter"])}.get(kind, r.choice(["Shutter", "Sash", "Casement", "Arch"]))
    if h.edge:  # Only what rises over the neighbours can be seen
        for side in "rl":
            gap, other = h.gap[side]
            low = other.floors if other and gap < 300 else 1
            if h.floors > low:
                storeys(h, side, low, h.floors, kind, style, openings(r, round(h.d / WALL), .7), r)
        return kind, style
    for side in "rlb":
        length, on = h.side(side)
        n = max(2, round(length / WALL))
        free = side == "b" or h.gap[side][0] > 500
        ground(h, side, foot, r)
        storeys(h, side, 1, h.floors, kind, style, openings(r, n, .85 if free else .6), r)
        # Things that people have added over the years
        pipe = r.choice((-1, 1)) * (length / 2 - 75)
        for f in range(h.floors):
            on("K:Pipe", pipe, 0 if f == 0 else GF + FL * (f - 1), 0, 1, 1, GF / FL if f == 0 else 1)
        on("K:PipeHead", pipe, h.top - 32, 0)
        if r.random() < (.55 if free else .3):
            on("K:Wires", r.uniform(-.2, .2) * length, GF + 40 + FL * r.randrange(max(1, min(3, h.floors - 1))), 1, 1, 1.5, 1)
        if free and h.floors >= 3 and h.family in ("brick", "office", "house") and h.name != "Home" and r.random() < (.75 if h.family == "brick" else .3):
            c = (r.randrange(1, n - 1) + .5) * length / n - length / 2
            for f in range(1, min(h.floors, 7)):
                z = GF + FL * (f - 1) + 12
                on("M:Upper_Deco/deco_fire_escape_balcony", c, z, 2, 1, 1, .886)
                if f < min(h.floors, 7) - 1:
                    on("M:Upper_Deco/deco_fire_escape_ladder", c, z, 2, 1, 1, .886)
        elif free and h.family != "brick" and h.floors > 2 and r.random() < .6:
            f = r.randrange(1, h.floors - 1)
            on("K:Balcony", (r.randrange(n) + .5) * length / n - length / 2, GF + FL * f + 8, 0)
        if free and r.random() < .42 or h.name in ("Home", "MilkBar") and side != "b":
            # Further out where there is a room behind, or its leaves come through the wall
            on("K:IvyWall", r.choice((-1, 1)) * length * r.uniform(.22, .32), 0, 20 if h.name in ("Home", "MilkBar", "Garage", "Arcade") else 2, 1, r.uniform(1, 1.5), min(1.6, r.uniform(.75, 1.05) * h.top / 640))
        posters(h, side, pipe)
        gap, other = h.gap.get(side, (0, None))
        if side == "r" and other and 150 < gap < 400:  # Washing between the houses
            for f in range(1, min(h.floors, other.floors)):
                if r.random() < .7:
                    along = r.uniform(-.36, .36) * length
                    x, y = -h.d / 2 - along, h.w / 2
                    h.put("K:Laundry", x, y, GF + FL * (f - 1) + 215, 90, gap / 290, 1, 1)
    if h.family in ("house", "deco", "office") or r.random() < .4:
        for f in range(0 if foot != "Stone" else 1, h.floors):
            for x, y, yaw in ((0, -h.w / 2, 0), (0, h.w / 2, 90), (-h.d, h.w / 2, 180), (-h.d, -h.w / 2, 270)):
                if h.name == "Home" and x == 0 and y < 0:
                    continue  # Ivy grows here, and pale stones would shine through it
                h.put("K:Quoin", x, y, 0 if f == 0 else GF + FL * (f - 1), yaw, 1, 1, GF / FL if f == 0 else 1)
    return kind, style


def front(h, kind, style, r):
    width, wide = h.w - 26, h.w / 100
    first = h.lot == 0
    # Shop windows and a door
    if h.name not in ROOMS:
        sets = {8: [[OLD, OLD_DOOR], [SHOP, DOOR]], 10: [[SHOP, SHOP], [OLD, OLD_DOOR, OLD], [TALL, TALL], [SHOP, DOOR]], 12: [[SHOP, DOOR, SHOP], [TALL, DOOR, TALL], [OLD, OLD_DOOR, OLD]], 14: [[SHOP, DOOR, SHOP], [TALL, DOOR, TALL], [OLD, OLD_DOOR, OLD, OLD]]}[round(wide)]
        shops = r.choice(sets)
        row(h, shops, width, 0, GF)
        total, y, awn = sum(SIZE[p][0] for p in shops), -width / 2, r.choice("abKK")
        for p in shops:
            w = SIZE[p][0] * width / total
            if "oor" not in p.split("mod_")[-1] and h.family != "office":
                if awn == "K":
                    piece, size = ("AwningLong", 460) if w > 430 else ("Awning", 300)
                    h.put("K:" + piece, 12, y + w / 2, 262, 0, 1, min(1.15, w * .94 / size), 1)
                else:
                    h.put(f"awnings/SM_building_awning_{awn}", 14, y + w / 2, 322, 0, 1, min(1.15, w * .9 / {"a": 202, "b": 401}[awn]), 1)
            y += w
        n = max(1, round(width / 500))
        for i in range(n):  # A moulding between the shop and the floors above
            h.put(D + "trim_lvl2_a", 0, (i + .5) * width / n - width / 2, GF - 26, 0, .45, width / n / 500, .32)
        sign = SIGNS.get(h.name) if first else r.randrange(9, 24)
        if sign is not None:
            h.put(f"K:Sign{sign}", 24, 0, GF + 8)
        if r.random() < .7 and not h.edge:
            h.put("K:Hang" + r.choice(["Fish", "Cup", "Yarn", "Bone", "Anchor", "Moon"]), 4, r.choice((-1, 1)) * (h.w / 2 - 38), 232)
    # The floors above
    own = h.name not in ROOMS and r.random() < (.45 if h.edge else {"house": .55, "brick": .40, "deco": .25, "office": .15}[h.family])
    if h.name == "Home":  # Bricks that each have their own shade, where the scanned wall is one flat pink in the sun
        kind, style, own = "Brick", "Sash", True
    if h.name == "Home":  # Thickens the ivy on the corner
        h.put("K:IvyWall", 6, -h.w / 2 + 34, 0, 0, 1, .55, 1.62)
    if own:
        n = max(3, round(h.w / 270))
        s = h.w / n / WALL
        storeys(h, "f", 1, h.floors, {"PlasterWorn": "Plaster"}.get(kind, kind), style, [1] * n, r)
        mid, plan = (n - 1) / 2, r.choice(["flowers", "balconies", "middle"]) if h.name != "Home" else "flowers"
        for f in range(1, h.floors):
            z = GF + FL * (f - 1)
            for i in range(n):
                y = (i + .5) * h.w / n - h.w / 2
                if plan == "flowers" and f > 1 and r.random() < .75 or plan != "flowers" and abs(i - mid) > .6 and f > 1 and r.random() < .3:
                    h.put("K:Flowers" + r.choice("ABC"), 4, y, z + 80, 0, 1, .95, 1)
                if f > 1 and (plan == "balconies" and (i + f) % 2 == 0 or plan == "middle" and abs(i - mid) < .3):
                    h.put("K:Balcony", 0, y, z + 6)
        if h.floors > 2:
            for i in range(n):
                for f in range(2, h.floors):
                    h.put("K:Band", 0, (i + .5) * h.w / n - h.w / 2, GF + FL * (f - 1), 0, .7, s, .7)
    else:
        rows = max(1, round((h.floors - 1) * FL / 480))
        high, pick = (h.top - GF) / rows, r.choice(UPPER[h.family]) if h.name != "Home" else UPPER["house"][0]
        other = r.choice(UPPER[h.family]) if rows > 1 and r.random() < .4 else pick
        for i in range(rows):
            p = other if i == rows - 1 else pick
            n = max(1, round(width / (SIZE[p][0] * max(.75, high / SIZE[p][1]))))
            row(h, [p] * n, width, GF + i * high, high)
        if h.name not in ROOMS and h.family != "office" and not h.edge:
            n = max(2, round(h.w / 420))
            for i in range(n):
                if r.random() < .5:
                    h.put("K:Flowers" + r.choice("ABC"), 14, (i + .5) * width / n - width / 2, GF + 62, 0, 1.1)
    # Bays, a corner tower and neon
    if h.floors >= 4 and h.name not in ROOMS and h.family in ("house", "brick") and "beam" not in h.uses and r.random() < .6 and not h.edge:
        for k in r.choice([(0,), (-1, 1)]) if h.w >= 1200 else (0,):
            y = k * h.w * .27
            for f in range(2, h.floors - 1):
                h.put("K:Bay", 0, y, GF + FL * (f - 1))
            h.put("K:BayFoot", 0, y, GF + FL)
            h.put("K:BayTop", 0, y, GF + FL * (h.floors - 2))
    corner = [k for side, k in (("r", 1), ("l", -1)) if h.gap[side][0] > 900]
    if corner and h.floors >= 3 and h.name not in ROOMS and not h.edge and not h.uses & {"beam"} and r.random() < .55:
        x, y = -30, corner[0] * (h.w / 2 - 30)
        for f in range(1, h.floors + 1):
            h.put("K:Turret", x, y, GF + FL * (f - 1), 15)
        h.put("K:TurretFoot", x, y, GF)
        h.put("K:TurretRoof", x, y, GF + FL * h.floors)
        h.uses.add("tower")
    elif h.family == "deco" or h.name == "MilkBar" or h.family == "brick" and h.name != "Garage" and r.random() < .25 and not h.edge:
        name = {"DecoPink": "MEOWTEL", "DecoTeal": "PURR", "DecoGold": "SUSHI", "Arcade": "ARCADE", "MilkBar": "MILK"}.get(h.name) if first else None
        name = name or rarest(h, sorted(NEON)[1:])
        high = 60 * NEON[name] + 50
        h.put("K:Neon" + name, 4, h.w / 2 - 70, max(GF + 70, min(GF + FL * .9, h.top - high - 40)))


def edge(h, kind, sides, z=0):
    """A cornice round a flat roof."""
    post = r_ = h.rng
    for side in sides:
        length, on = h.side(side)
        length += 36
        n = max(2, round(length / WALL))
        for i in range(n):
            on("K:" + kind, (i + .5) * length / n - length / 2, h.top + (.4 if side in "rl" else 0), 0, 1, length / n / WALL, 1)
    for x, y, yaw in ((0, -h.w / 2, 0), (0, h.w / 2, 90), (-h.d, h.w / 2, 180), (-h.d, -h.w / 2, 270)):
        if x == 0 and "f" not in sides:
            continue
        h.put("K:CornerPost", x, y, h.top, yaw)


def deck(h, r):
    """A flat roof that people use."""
    kind = {"house": r.choice(["Cornice", "Balustrade"]), "brick": r.choice(["CorniceBrick", "Cornice"]), "deco": "CorniceDeco", "office": r.choice(["Balustrade", "Cornice"])}[h.family]
    skirt = h.family != "office" and h.name not in ROOMS and not h.uses & {"beam", "tower"} and r.random() < .75
    edge(h, kind, "rlb" if skirt else "frlb")
    if skirt:
        w = min((8, 10, 12, 14), key=lambda q: abs(q * 100 - h.w))
        h.put(f"K:RoofSkirt{w}", 0, 0, h.top, 0, 1, h.w / w / 100, 1)
    else:
        top = r.choice(["Urn", "Ball"])
        for k in (-1, 1):
            h.put("K:Post" + top, 4, k * (h.w / 2 + 4), h.top + 76)
        if h.family == "deco" or h.name in ("Home", "MilkBar", "Garage"):
            h.put("K:Pediment", 0, 0, h.top)
    z = h.top + 3
    hang = [s for s in "rl" if h.gap[s][0] > 500] + ["b"]
    for s in hang:
        if r.random() < .6:
            length, on = h.side(s)
            on("K:IvyHang", r.uniform(-.3, .3) * length, h.top + 50, 20)
    # The stair hut stands where the plain house has it, because the story counts on the room around it
    huts = {"Home": (-770, 264), "MilkBar": (-864, -350), "Garage": (-364, 432), "Arcade": (-864, -350)}
    spots = [(-h.d * .30, -h.w * .27), (-h.d * .72, h.w * .25), (-h.d * .72, -h.w * .25), (-h.d * .30, h.w * .28)]
    if h.name in huts:
        x, y = huts[h.name]
        h.put("K:StairHut", x, y, z)
        if h.name == "Home":
            return
        spots = [s for s in spots if math.hypot(s[0] - x, s[1] - y) > 380 and abs(s[0] + 380) + abs(s[1]) > 420]
    else:
        r.shuffle(spots)
        h.put("K:StairHut", *spots.pop(), z, r.choice((0, 0, 90, 270)) if "board" not in h.uses else 0)
    if h.uses & {"board"}:
        spots = [s for s in spots if abs(s[1]) > h.w * .2]
    grand = {"house": ["Pergola", "Greenhouse", "Pergola", "Skylight"], "brick": ["WaterTower", "WaterTower", "Skylight", "Pergola"], "deco": ["Pergola", "Skylight", "WaterTower"], "office": ["WaterTower", "Skylight"]}[h.family]
    if spots:
        x, y = spots.pop()
        h.put("K:" + r.choice(grand), x, y, z, r.choice((0, 90)))
    for x, y in spots:
        k = r.random()
        if k < .35:
            for e in (-1, 1):
                h.put("S:ACUnit_" + r.choice(["Large", "Medium"]), x + e * 45, y, z, 90)
            h.put("S:VentStack_Mushroom", x + 10, y + 120, z)
        elif k < .7:
            for e in (-1, 0, 1)[:r.choice((2, 3))]:
                h.put("K:RoofBed", x + e * 105, y, z)
            h.put("K:Aerial", x + 40, y + 150, z, r.randrange(360))
        else:
            h.put("K:ChimneyA", x, y, z, r.choice((0, 90)))
            h.put("S:SatDish_Ballast", x + 130, y - 40, z, r.randrange(360))


def roof(h, r, before):
    """Slopes, for the houses whose roof nobody needs to be flat."""
    w = min((8, 10, 12, 14), key=lambda q: abs(q * 100 - h.w))
    sx, sy = h.d / 1200, h.w / w / 100
    kinds = {"house": ["StepGable", "BellGable", "Gable", "Long", "Hip", "Long"], "brick": ["Mansard", "Long", "StepGable", "Hip"], "deco": ["Mansard", "Hip", "Dome", "BellGable"], "office": ["Mansard", "Hip", "Dome", "Mansard"]}[h.family]
    if h.edge:
        kinds = ["Mansard", "Long", "Hip", "Dome", "StepGable", "BellGable"]
    if h.w > 1250:
        kinds = [k for k in kinds if "Gable" not in k] or ["Long"]
    if "tower" in h.uses:
        kinds = ["Hip", "Mansard"] if h.family != "house" else ["Hip"]
    if h.name in FIRST and h.lot == 0 and h.family == "deco":
        kinds = ["Dome"] if h.name == "DecoPink" else ["Mansard"]
    kind = r.choice([k for k in kinds if k != before] or kinds)
    if kind == "Dome":
        h.put(f"K:RoofMansard{w}", 0, 0, h.top, 0, sx, sy, 1)
        h.put("K:Dome", -h.d / 2, 0, h.top + 270, 0, 1.3 if h.w > 1100 else 1.1)
        return kind
    if "Gable" in kind:
        h.put(f"K:RoofGable{w}", -14 if kind != "Gable" else 0, 0, h.top, 0, sx, sy, 1)
        if kind != "Gable":
            h.put(f"K:{kind}{w}", 0, 0, h.top, 0, 1, sy, 1)
        for i in range(4):
            h.put("K:Band", 0, (i - 1.5) * h.w / 4, h.top - 6, 0, 1, h.w / 4 / WALL, 1)
        return kind
    h.put(f"K:Roof{kind}{w}", 0, 0, h.top, 0, sx, sy, 1)
    if kind == "Mansard":
        z = h.top + 275
        k = r.random()
        if k < .35:
            h.put("K:WaterTower", -h.d * r.uniform(.42, .5), r.uniform(-.1, .1) * h.w, z, r.randrange(4) * 90)
        elif k < .6:
            h.put("K:Skylight", -h.d * .5, 0, z)
            h.put("S:VentStack_Straight", -h.d * .36, h.w * .12, z)
        elif k < .8:
            h.put("S:ACUnit_Large", -h.d * .5, 40, z, 90)
            h.put("S:ACUnit_Large", -h.d * .5 - 70, 40, z, 90)
            h.put("K:Aerial", -h.d * .7, -h.w * .15, z)
        else:
            h.put("K:Aerial", -h.d * .5, -h.w * .1, z, 30)
    return kind


def pavement(h, r):
    """Things that stand against the front: potted plants either side, and tables outside the cafes."""
    w = h.w / 2
    for k in (-1, 1):
        pot, size, high = r.choice([("SM_pot_a", .62, 56), ("SM_pot_b", .85, 60), ("SM_pot_d", 1.1, 46)])
        y = k * (w - 62)
        h.put(f"props/prop_pots/{pot}", 48, y, 0, r.randrange(360), size)
        h.put(*r.choice([("foliage/bush/SM_bush_low", 48, y, high, r.randrange(360), .55), ("foliage/flowers/SM_flowers_flowers_b", 48, y, high - 6, r.randrange(360), 1.5)]))
    if h.name in ("HouseSand", "MilkBar"):
        for y in (-w * .52, w * .52):
            h.put("props/prop_table/SM_prop_dining_table_a", 112, y, 0, 0, .72)
            h.put("props/prop_table/SM_prop_table_umbrella_a", 112, y, 0, 0, .62)
            for k in (-1, 1):
                h.put("props/prop_table/SM_prop_dining_chair_a", 112, y + k * 62, 0, -90 * k, .72)
    if h.name not in ("OfficeA", "OfficeB", "Home", "Arcade", "Garage"):
        h.put("props/prop_store_signs/SM_signs_sign_foldout_sale", 95, w * r.choice((-.22, .22)), 0, 90 + r.randrange(-25, 25), .85)


lots = load()
seen, last = {}, None
for h in sorted(lots, key=lambda q: (q.edge, round(q.yaw), round(q.y / 300) if abs(math.sin(math.radians(q.yaw))) > .5 else round(q.x / 300), q.x, q.y)):
    r, near = h.rng, [o for o in lots if o is not h and hasattr(o, "paint") and math.hypot(o.x - h.x, o.y - h.y) < 2600]
    choice = CHOICE[h.family] + (RING if h.edge else [])
    h.paint = FIRST[h.name] if h.lot == 0 else min(r.sample(choice, len(choice)), key=lambda p: sum((o.paint == p) * 3 + (PAINTS[o.paint][4] == PAINTS[p][4]) * .5 for o in near))
    kind, style = around(h, r)
    front(h, kind, style, r)
    if h.uses & {"sardine", "beam", "board"} or h.name in ROOMS:
        deck(h, r)
        last = "deck"
    else:
        last = roof(h, r, last)
    h.roof = last
    if not h.edge:
        pavement(h, r)

data = {"roots": ROOTS, "needs": A + "wall_b", "swap": SWAPS, "paints": {k: dict(zip(("wall", "trim", "stone", "awning", "roof", "door"), v)) for k, v in PAINTS.items()}}
with open(os.path.join(DATA, "dress.json"), "w", newline="\n") as f:
    f.write("{\n" + ",\n".join(f'"{k}": {json.dumps(v)}' for k, v in data.items()) + ',\n"lots": [\n')
    f.write(",\n".join(json.dumps({"house": h.name, "lot": h.lot, "paint": h.paint, "parts": h.parts}, separators=(",", ":")) for h in lots) + "\n]}\n")
total = collections.Counter(h.roof for h in lots)
print(len(lots), "houses", sum(len(v) for h in lots for v in h.parts.values()), "pieces", dict(total), os.path.getsize(os.path.join(DATA, "dress.json")) // 1024, "KB")
