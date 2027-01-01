"""Writes Content/Data/scatter.json: paving, plants, market goods, boats and clutter, and where each one stands.

Run it with any Python 3 after make_city.py, whose layout it reads. Nothing here blocks the way unless it is marked
solid, and the lists below keep the spots clear where people stand, cars park and scenes are played.
Positions are in metres here and in centimetres in the file. Yaw 0 looks along +X. Y points south.
"""
import json
import math
import os
import random

DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "Data")
PX, PY, BX, BY, ROAD, WALK, NX, NY = 64, 56, 44, 36, 14, 3, 5, 4  # The same as in make_city.py
X0, Y0 = -PX * NX / 2, -PY * NY / 2
X1, Y1 = -X0, -Y0
R = ROAD / 2
SEA = Y1 + R + 4
WATER = -1.25
EAST = X0 + 2 * PX + R  # West of this is the old town, with cobbled streets
with open(os.path.join(DATA, "district.json")) as f:
    city = json.load(f)
place = {k: (p["x"] / 100, p["y"] / 100, p["yaw"]) for k, p in city["places"].items()}
r = random.Random(8)

# Model: cull distance in metres, and anything else that differs. No distance means always drawn
CULL = {"Turf": 34, "Weeds": 26, "Fallen": 30, "Crack": 34, "Bowl": 30, "Shells": 30, "Meadow": 55, "Drain": 45, "Manhole": 60, "Patch": 60, "Box": 48, "Basket": 45, "Bags": 60, "Churn": 50, "Sacks": 55,
        "RopeCoil": 55, "Buoy": 60, "Gull": 70, "LobsterPot": 60, "Mooring": 70, "TreePit": 60, "PotPlant": 60, "Chalkboard": 60, "Bike": 80, "Pallet": 60, "Sign": 90, "Towel": 90, "Deckchair": 90, "Reeds": 80, "Pads": 60,
        "Shrub": 110, "Lemon": 100, "Trailer": 90, "Rug": 80, "Barrel": 80, "Hay": 70, "Woodpile": 70, "NetPile": 80, "NetRack": 100, "Laundry": 110, "Festoon": 150, "Bunting": 130, "Wires": 130, "Verge": 130, "Hedge": 120,
        "Driftwood": 70, "BirdHouse": 60, "LifeRing": 90, "FlowerCart": 110, "PawTrail": 40, "Chalk0": 45, "Chalk1": 45, "CatFlap": 40}
FLAT = ("Setts", "Gutter", "Walk", "Plaza", "Turf", "Fallen", "Crack", "Patch", "Manhole", "Drain", "Shells", "TreePit", "Weeds", "Wires", "Pads", "Mosaic", "PawTrail", "Chalk0", "Chalk1")  # Nobody misses their shadows
# Nobody walks through these where they stand on the ground. Cars knock most of them over, see ACity::Knock
SOLID = ("Barrel", "Bike", "Churn", "Chalkboard", "Pallet", "Hedge", "Lemon", "PotPlant", "Sacks", "Bags", "Box", "Shrub", "BirdHouse", "Deckchair", "Driftwood", "LobsterPot", "Mooring", "NetPile", "NetRack", "Rock", "RowBoat", "Basket",
         "Hay", "Woodpile", "Cypress")
sets = {}


def put(model, x, y, z=.15, yaw=0.0, s=1.0, tilt=None, **more):
    """tilt is (pitch, roll). s may be one number or three. more: solid, cull, tint, other (used when the model is missing)."""
    root, name = model.split(":") if ":" in model else ("Kit", model)
    if name.startswith(SOLID) and z < .45:
        more.setdefault("solid", 1)
    nine = tilt is not None or hasattr(s, "__len__")
    key = (root, name, nine, tuple(sorted((k, tuple(v) if isinstance(v, (list, tuple)) else v) for k, v in more.items())))
    at = sets.setdefault(key, [])
    head = [round(x * 100, 1), round(y * 100, 1), round(z * 100, 1), round(yaw % 360, 1)]
    if nine:
        q = list(s) if hasattr(s, "__len__") else [s, s, s]
        at += head + [round(t, 1) for t in (tilt or (0, 0))] + [round(k, 3) for k in q]
    else:
        at += head + [round(s, 3)]


def any_of(name, n):
    return f"{name}{r.randrange(n)}"


# ---------------------------------------------------------------- what is there already
solid = []  # x, y, reach of everything in the layout that stands on the ground
trees = []
for name, x, y, z, yaw, s in city["placements"]:
    x, y = x / 100, y / 100
    if name in ("TreeGreen", "TreePink", "Bush"):
        trees.append((name, x, y, yaw, s))
    if z < 100:
        reach = {"Lamp": .4, "Bench": 1.0, "Planter": 1.0, "Stall": 1.7, "Dumpster": 1.3, "Fence": 1.6, "TreeGreen": .5, "TreePink": .5, "Palm": .5, "Vending": .7, "Fountain": 3.4, "Crate": .7, "Bin": .5, "Mailbox": .5}.get(name, .5)
        if reach and name not in ("Bank", "VaultDoor") and not any(name.startswith(k) for k in ("House", "Brick", "Deco", "Office", "Home", "Milk", "Garage", "Arcade", "Beam", "Bill")):
            solid.append((x, y, reach))
houses = []  # middle of the front, +1 if it faces south, width, depth, name
for h in city["roofs"]:
    x, y, w, d = h["x"] / 100, h["y"] / 100, h["w"] / 100, h["d"] / 100
    j = min(range(NY), key=lambda j: abs(Y0 + (j + .5) * PY - y))
    out = 1 if y > Y0 + (j + .5) * PY else -1
    houses.append((x, y + out * d / 2, out, w, d, h["mesh"], h["z"] / 100))

# Nothing tall here: doors, neighbours at their posts (see Quests.cpp), and spots from NLGame.cpp and Story.cpp
clear = []


def outside(name, out, along, reach):
    """From a front door: into the street, and to its right, in metres. As ANLStory::Outside."""
    x, y, yaw = place[name]
    a = math.radians(yaw)
    clear.append((x + math.cos(a) * out - math.sin(a) * along, y + math.sin(a) * out + math.cos(a) * along, reach))


for name in place:
    if name not in ("Market", "Bank", "BankLobby", "Vault", "Park", "Pier", "Beach"):
        outside(name, -.8, 0, 1.5)
        outside(name, 1.2, 0, 1.3)
for name, along in (("HouseSky", 2.6), ("DecoTeal", -2.4), ("BrickLow", -2.4), ("HouseSand", 2.4), ("OfficeB", 3.0), ("Arcade", -3.3), ("DecoPink", -2.6), ("Arcade", 3.3), ("DecoTeal", 2.6), ("HouseCoral", 2.4), ("MilkBar", 3.0), ("HouseMint", 2.4), ("MilkBar", -1.5)):
    outside(name, 1.2, along, 1.5)
outside("DecoPink", .85, 2.3, 1.5)  # The clothes rack
outside("DecoPink", 1.75, 2.3, 1.3)
hx, hy, _ = place["Home"]
mx, my, _ = place["Market"]
bx, by, _ = place["MilkBar"]
gx, gy, _ = place["Garage"]
clear += [(hx + 2.3, hy + .9, 1.6), (hx - 3.6, hy + .9, 1.6), (hx - 5.6, hy + 1.1, 1.4), (hx + 6.2, hy + 5.6, 2), (hx + 9, hy + 2.5, 3.4), (hx - 1.8, hy + .6, 1.6), (hx, hy + 2.3, 2.2)]
clear += [(bx - 3.6, by - .9, 1.6), (bx + 4.2, by + .6, 1.8), (gx + 5.2, gy + .6, 2.2), (gx - 4.8, gy + .4, 2), (gx - 6.2, gy + .9, 1.6), (6, -2.45, 4), (place["Arcade"][0] - 3.6, place["Arcade"][1] + .9, 1.6)]
clear += [(place["OfficeA"][0], place["OfficeA"][1] - 1.5, 1.6)]
kerbside = [(X0 + i * PX + 19 + (k * 733) % 2300 / 100, Y0 + j * PY + R - 1.05) for k, (i, j) in enumerate((i, j) for i in range(5) for j in range(4))]  # Parked cars, see ATown::Open
kerbside += [(place[n][0], place[n][1] + (2.45 if place[n][2] > 0 else -2.45)) for n in place if n not in ("Market", "Bank", "BankLobby", "Vault", "Park", "Pier", "Beach")] + [(hx + 9, hy + 2.45), (6, -2.45)]


def free(x, y, reach=.4, people=True):
    return all(math.hypot(x - a, y - b) > reach + c for a, b, c in solid) and (not people or all(math.hypot(x - a, y - b) > reach * .5 + c for a, b, c in clear))


def centre(i, j):
    return X0 + (i + .5) * PX, Y0 + (j + .5) * PY


# ---------------------------------------------------------------- things to use, before anything else takes the room
def kerb(i, j, s, reach, near=0.0):
    """The free place on the kerb of a block's north or south side that is closest to where it is wanted."""
    cx, cy = centre(i, j)
    y = cy + s * (BY / 2 + WALK - .80)
    for k in range(200):
        x = cx + near + (k // 2) * .25 * (1 if k % 2 else -1)
        if abs(x - cx) < BX / 2 - reach and free(x, y, reach, False) and all(math.hypot(x - a, y - b) > reach + 1.0 for a, b, _ in clear):
            solid.append((x, y, reach))
            clear.append((x, y - s * 1.2, 1.2))
            return x, y
    raise SystemExit(f"no room on the kerb of {i},{j}")


for i, j, s, near in ((0, 1, 1, 8), (1, 1, -1, 0), (3, 1, 1, -14), (2, 2, 1, 9), (1, 3, 1, 14), (4, 2, -1, 0)):
    x, y = kerb(i, j, s, 1.75, near)
    put("BusStop", x, y, .15, 90 * s, 1, solid=1)
for i, j, s, near in ((0, 1, 1, -15), (2, 1, 1, 14), (1, 3, 1, -13), (3, 2, -1, 6)):
    x, y = kerb(i, j, s, .75, near)
    put("Phone", x, y, .15, -90 * s, 1, solid=1)  # The open side looks at the houses
for i, j, s, near in ((1, 1, 1, 6), (2, 2, -1, 5), (3, 3, 1, -8)):
    x, y = kerb(i, j, s, .95, near)
    put("NoticeBoard", x, y, .15, -90 * s, 1, solid=1)
x, y = centre(2, 2)
put("Piano", x + 4.6, y + 5.9, .155, -128, 1, solid=1)
solid.append((x + 4.6, y + 5.9, 1.5))
for name in ("HouseSky", "HouseMint", "BrickMid", "HouseSand", "BrickLow"):
    x, y, yaw = place[name]
    s = 1 if yaw > 0 else -1
    put("CatFlap", x, y - s * 1.57, .16, yaw)

# ---------------------------------------------------------------- paving
def turned():
    return r.choice((0, 180))


ROWS = [(k + .5) * ROAD / 3 - R for k in range(3)]  # Three widths of cobbles, five metres each before scaling
WIDE = ROAD / 15
SPAN = (PX - ROAD - 6.8, PY - ROAD - 6.8)  # The stretch between crossings that has parking strips
for i in range(NX + 1):
    for j in range(NY + 1):
        x, y = X0 + i * PX, Y0 + j * PY
        old = x < EAST and j < NY
        if old:
            for a in ROWS:
                for b in ROWS:
                    put(any_of("Setts", 3), x + a, y + b, 0, 0, (WIDE, WIDE, 1))
        for along in (0, 1):
            if (i if along == 0 else j) == (NX if along == 0 else NY):
                continue
            L = (PX if along == 0 else PY) - ROAD
            cobbled = old and (along == 1 or i < 2)
            if cobbled:
                n = round(L / 5)
                for k in range(n):
                    for side in ROWS:
                        t = R + (k + .5) * L / n
                        px_, py_ = (x + t, y + side) if along == 0 else (x + side, y + t)
                        put(any_of("Setts", 3), px_, py_, 0, 0 if along == 0 else 90, (L / n / 5, WIDE, 1))
            else:
                n = round(SPAN[along] / 5)
                for k in range(n):
                    for side in (1.05 - R, R - 1.05):
                        t = R + 3.4 + (k + .5) * SPAN[along] / n
                        px_, py_ = (x + t, y + side) if along == 0 else (x + side, y + t)
                        put("Gutter1" if k else "Gutter0", px_, py_, .0, 0 if along == 0 else 90, (SPAN[along] / n / 5, 1, 1))


def pavement(xa, ya, xb, yb, face):
    """Paves one straight side of a block. face is the yaw of the direction from the houses to the road."""
    L = math.hypot(xb - xa, yb - ya)
    n = max(1, round(L / 5))
    for k in range(n):
        t = (k + .5) / n
        put(any_of("Walk", 3), xa + (xb - xa) * t, ya + (yb - ya) * t, .15, face - 90, (L / n / 5, 1, 1))


for i in range(NX):
    for j in range(NY):
        cx, cy = centre(i, j)
        for s in (-1, 1):
            e = BY / 2 + 1.5
            pavement(cx - BX / 2, cy + s * e, cx + BX / 2, cy + s * e, 90 * s)
            e = BX / 2 + 1.5
            pavement(cx + s * e, cy - BY / 2, cx + s * e, cy + BY / 2, 0 if s > 0 else 180)
        for sx, sy, yaw in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
            put("WalkCorner", cx + sx * (BX / 2 + 1.5), cy + sy * (BY / 2 + 1.5), .15, yaw)
for k in range(NX):  # Round the outside of the district
    a = X0 + k * PX
    pavement(a, Y0 - R - 1.5, a + PX, Y0 - R - 1.5, 90)
for s in (-1, 1):
    for j in range(NY):
        a = Y0 + j * PY
        pavement(s * (X1 + R + 1.5), a, s * (X1 + R + 1.5), a + PY, 180 if s > 0 else 0)
for k in range(-50, 50):  # The promenade
    put("PlazaPale" if k % 4 == 0 else any_of("Plaza", 2), k * 4 + 2, SEA - 2.02, .15, r.choice((0, 180)))
for (i, j), kind in (((1, 1), "Plaza"), ((3, 1), "PlazaPale")):
    cx, cy = centre(i, j)
    for a in range(11):
        for b in range(9):
            x, y = cx - 20 + a * 4, cy - 16 + b * 4
            if kind == "PlazaPale" and abs(x - cx) < 9 and y < cy + 2:
                continue  # The bank stands here
            put(any_of(kind, 2) if kind == "Plaza" else kind, x, y, .15, r.randrange(4) * 90)

# Mends, drains and lids in the roads
for i in range(NX + 1):
    for j in range(NY):
        x, y = X0 + i * PX, Y0 + j * PY
        for along in (0, 1):
            if along == 0 and i == NX:
                continue
            L = PX if along == 0 else PY
            at = lambda t, c: (x + t, y + c) if along == 0 else (x + c, y + t)
            for t in (L * .28, L * .72):
                for side in (-1, 1):
                    put("Drain", *at(t + r.uniform(-1, 1), side * (R - .26)), .004, 0 if along == 0 else 90)
            put("Manhole", *at(r.uniform(14, L - 14), r.choice((-3.4, 3.3))), .003, r.randrange(360))
            if x > EAST or (along == 0 and i >= 2):
                for _ in range(3):
                    put(any_of("Patch", 3), *at(r.uniform(9, L - 9), r.uniform(-3.8, 3.8)), .002, r.choice((0, 90)) + r.uniform(-6, 6))
                for _ in range(6):
                    put(any_of("Crack", 3), *at(r.uniform(9, L - 9), r.uniform(-4, 4)), .003, r.randrange(360))
for k in range(24):
    x = X0 + r.uniform(8, NX * PX - 8)
    put(any_of("Crack", 3) if k % 3 else any_of("Patch", 3), x, Y1 + r.uniform(-2, 2), .003, r.randrange(360))

# ---------------------------------------------------------------- trees
OAK = dict(other="Kit:Plane0")
mkt, bank, park = centre(1, 1), centre(3, 1), centre(2, 2)
for n, (name, x, y, yaw, s) in enumerate(trees):
    in_park = abs(x - park[0]) < BX / 2 and abs(y - park[1]) < BY / 2
    if name == "Bush":
        put(any_of("Shrub", 3), x, y, .16, yaw, s * 1.15)
        put(any_of("Meadow", 3), x + r.uniform(-1, 1), y + r.uniform(-1, 1), .16, yaw, 1)
        continue
    if name == "TreePink":
        put(any_of("Blossom", 2), x, y, .15, yaw, s * .95)
        put("Fallen1", x, y, .17 if not in_park else .20, yaw, s * 1.4)
        put("Fallen1", x + r.uniform(-1.5, 1.5), y + r.uniform(-1.5, 1.5), .17 if not in_park else .20, yaw + 70, s * 1.2)
    elif in_park:
        put(r.choice(["Plane0", "Plane1", "Lime", "Lime", "StonePine0"]), x, y, .15, yaw, s * r.uniform(.98, 1.12))
        put("Fallen0", x, y, .20, yaw, 1.5)
    else:
        square = abs(x - mkt[0]) < 23 and abs(y - mkt[1]) < 19
        kind = r.choice(["OliveTree0", "OliveTree1", "Plane0"]) if square else r.choice(["Plane0", "Plane1", "Lime", "Lime", "OliveTree0"] if x < EAST else ["Plane0", "Plane1", "Lime", "Lime"])
        put(kind, x, y, .15, yaw, s * r.uniform(.92, 1.04))
        put("TreePit", x, y, .155, 0)
        put("Fallen0", x + r.uniform(-.5, .5), y + r.uniform(-.5, .5), .165, yaw, r.uniform(1, 1.4))
    if not in_park and name == "TreePink":
        put("TreePit", x, y, .155, 0)

# ---------------------------------------------------------------- along the houses
CLIMB = 0
SHOPS = {"HouseCoral": "BoxOrange", "HouseMint": "BoxTomato", "HouseSand": "BoxBread", "BrickLow": "BoxFish", "BrickMid": "BoxAubergine", "HouseSky": "BoxLemons", "DecoGold": "BoxApple"}
for n, (x, y, out, w, d, mesh, top) in enumerate(houses):
    old = x < EAST
    q = 4 if old else 2
    place_ = lambda along, off: (x + along, y + out * off)
    for k in range(int(w / 1.7)):  # Weeds in the crack between wall and pavement
        a = -w / 2 + .9 + k * 1.7
        if r.random() < (.62 if old else .3) and abs(a) > 1.4:
            put("Weeds", *place_(a, .06), .155, 0 if out > 0 else 180, r.uniform(.8, 1.2))
    for _ in range(q):
        a = r.choice((-1, 1)) * r.uniform(1.9, w / 2 - 1.5)
        gx_, gy_ = place_(a, .55)
        if not free(gx_, gy_, .5):
            continue
        solid.append((gx_, gy_, .65))
        what = r.choice(["pots", "pots", "pots", "bike", "crates", "lemon", "barrel", "bench", "shrub"] if old else ["pots", "bike", "lemon", "shrub", "pots"])
        face = 90 * out
        if what == "pots":
            for k in range(r.randint(2, 4)):
                put(any_of("PotPlant", 3), gx_ + (k - 1.3) * .48, gy_ + out * r.uniform(-.14, .12), .155, r.randrange(360), r.uniform(.8, 1.25))
        elif what == "bike":
            put(any_of("Bike", 2), gx_, gy_ - out * .22, .155, r.choice((0, 180)))
        elif what == "crates":
            box = SHOPS.get(mesh, "BoxPotatoes")
            for k in range(3):
                put(box if k != 1 else r.choice(["BoxPlum", "BoxPepper", "BoxCarrot", "BoxCabbage"]), gx_ + (k - 1) * .62, gy_, .155 if k != 1 else .36, face + r.uniform(-8, 8), 1.0, (0, 0))
            put("BoxPotatoes", gx_, gy_, .155, face)
        elif what == "lemon":
            put("Lemon", gx_, gy_, .155, r.randrange(360), r.uniform(1.0, 1.2))
            put(any_of("PotPlant", 3), gx_ + .55, gy_ + out * .08, .155, r.randrange(360), .9)
        elif what == "barrel":
            put("Barrel", gx_, gy_, .155, r.randrange(360))
            put("PotPlant0" if r.random() < .5 else "Basket0", gx_, gy_, .955, r.randrange(360), .9)
            put(any_of("Sacks", 2), gx_ + 1.0, gy_ + out * .05, .155, face - 90, .8)
        elif what == "bench":
            put("Fab:props/prop_bench_wood/SM_bench_wood_a", gx_, gy_ + out * .05, .155, 0 if out < 0 else 180, .5)
            put(any_of("PotPlant", 3), gx_ + 1.15, gy_, .155, r.randrange(360), 1.1)
        else:
            put(any_of("Shrub", 3), gx_, gy_ + out * .02, .06, r.randrange(360), .8)
    if mesh != "Home" and r.random() < (.55 if old else .2):  # Climbers at one end of the front
        a = r.choice((-1, 1)) * (w / 2 - 1.05)
        put(f"Climber{CLIMB % 2}", *place_(a, .03), .15, 90 * out, (1, r.uniform(.62, .80), r.uniform(.85, 1.2)))
        CLIMB += 1
    if old or r.random() < .5:
        a = r.choice((-1, 1)) * w * r.uniform(.16, .30)
        put(any_of("Sign", 4), *place_(a, .02), 3.35, 90 * out, 1.05)
    if old and r.random() < .5:
        put("Bowl", *place_(r.choice((-1.5, 1.5)), .32), .155)

# Prints and chalk on the pavement
for n, (x, y, out, w, d, mesh, top) in enumerate(houses):
    if r.random() < .16:
        put("PawTrail", x + r.uniform(-w / 3, w / 3), y + out * 1.5, .172, r.choice((0, 180)) + r.uniform(-14, 14))
    elif x < EAST and r.random() < .12:
        put(f"Chalk{n % 2}", x + r.uniform(-w / 4, w / 4), y + out * 1.55, .172, r.choice((0, 180)))

# ---------------------------------------------------------------- at the kerb
for (x, y, _) in [(p[1] / 100, p[2] / 100, 0) for p in city["placements"] if p[0] == "Bin"]:
    if r.random() < .4:
        put(any_of("Bags", 2), x + .8, y + .1, .155, r.randrange(360), .9)
for i in range(NX):
    for j in range(NY):
        cx, cy = centre(i, j)
        for s in (-1, 1):
            for along in (0, 1):
                half = (BX if along == 0 else BY) / 2
                line = (BY if along == 0 else BX) / 2 + WALK
                at = lambda t, off: (cx + t, cy + s * (line + off)) if along == 0 else (cx + s * (line + off), cy + t)
                turn = (90 if s > 0 else -90) if along == 0 else (0 if s > 0 else 180)
                # Green beds that push into the parking strip. The road stays wide enough for two lanes
                for t in ((-13.2, 4.6) if along == 0 else (-9.5, 7.5)):
                    t += r.uniform(-1.2, 1.2)
                    x, y = at(t, .96)
                    if all(math.hypot(x - a, y - b) > 6.0 for a, b in kerbside) and r.random() < .8:
                        put(any_of("Verge", 3), x, y, .0, turn - 90)
                        kerbside.append((x, y))
                for _ in range(3):
                    t = r.uniform(-half + 1, half - 1)
                    x, y = at(t, -.62)
                    if not free(x, y, .55):
                        continue
                    solid.append((x, y, .8))
                    what = r.choice(["bike", "bike", "board", "pots", "sacks"] if cx < EAST else ["bike", "board", "pots"])
                    if what == "bike":
                        put(any_of("Bike", 2), x, y, .155, turn + 90 + r.uniform(-6, 6))
                    elif what == "board":
                        put("Chalkboard", x, y, .155, turn + 90 + r.uniform(-20, 20))
                    elif what == "pots":
                        put(any_of("PotPlant", 3), x, y, .155, r.randrange(360), 1.35)
                    else:
                        put(any_of("Sacks", 2), x, y, .155, turn, .8)

# ---------------------------------------------------------------- overhead: only where houses face each other across the road
for i in range(NX):
    for j in range(1, NY):
        if (i, j) in ((1, 1), (3, 1), (2, 2)) or (i, j - 1) in ((1, 1), (3, 1), (2, 2)):
            continue
        x, y = X0 + i * PX + 8, Y0 + j * PY
        olives = (i, j) == (0, 2)
        t, k = 4.0, 0
        while t < BX - 2:
            what = ("Bunting0", "Festoon", "Bunting1", "Festoon")[k % 4] if i < 2 else ("Wires", "Festoon")[k % 2]
            put(what, x + t, y, 6.35 + r.uniform(-.25, .35), 90 + r.uniform(-5, 5), ((ROAD + 6) / 16, 1, 1))
            t += r.uniform(4.6, 6.2) if olives else r.uniform(8, 13) if i < 2 else r.uniform(13, 18)
            k += 1

# ---------------------------------------------------------------- yards behind the houses
for i in range(NX):
    for j in range(NY):
        if (i, j) in ((1, 1), (3, 1), (2, 2)):
            continue
        cx, cy = centre(i, j)
        rows = {s: [h for h in houses if abs(h[0] - cx) < BX / 2 and h[2] == s and abs(h[1] - cy - s * BY / 2) < 2] for s in (-1, 1)}
        for s, row in rows.items():
            for h in row:
                back = h[1] - s * h[4]
                for _ in range(3):
                    x, y = h[0] + r.uniform(-h[3] / 2 + 1, h[3] / 2 - 1), back - s * .55
                    if free(x, y, .6, False):
                        solid.append((x, y, .9))
                        what = r.choice(["Bags", "Bags", "Pallet", "Woodpile", "Barrel", "Shrub", "Sacks", "PotPlant", "Churn", "Bike"])
                        n = {"Bags": 2, "Shrub": 3, "Sacks": 2, "PotPlant": 3, "Bike": 2}.get(what)
                        if what == "Pallet":
                            put("Pallet", x, y + s * .28, .74, 0, 1, (0, 78 * s))
                        else:
                            put(any_of(what, n) if n else what, x, y, .16, r.choice((0, 180)) if what == "Bike" else 90 * -s, r.uniform(.9, 1.15))
                put(any_of("Climber", 2) if r.random() < .5 else "Climber1", h[0] + r.uniform(-h[3] / 3, h[3] / 3), back - s * .04, .15, -90 * s, (1, r.uniform(.8, 1.2), r.uniform(1.0, 1.5)))
                for k in range(int(h[3] / 2.2)):
                    put("Weeds", h[0] - h[3] / 2 + 1 + k * 2.2, back - s * .06, .16, 0 if s < 0 else 180, r.uniform(1, 1.5))
                if r.random() < .75:
                    put(any_of("Laundry", 2), h[0] + r.uniform(-1.5, 1.5), back - s * r.uniform(.9, 1.6), r.uniform(3.0, 4.6), r.uniform(-5, 5), 1.1)
        for t in (-20.6, 20.6):  # A tree or two that looks over the roofs of the low houses
            if free(cx + t, cy, .8, False):
                put(any_of("Cypress", 2) if i < 2 else "Lime", cx + t, cy + r.uniform(-1, 1), .15, r.randrange(360), r.uniform(1.0, 1.25))
        for _ in range(3):
            put("Fallen0", cx + r.uniform(-19, 19), cy + r.uniform(-3, 3), .165, r.randrange(360), 1.4)

# ---------------------------------------------------------------- the market
cx, cy = mkt
open_ = [(cx, cy, 3.4), (cx - 11.5, cy, 2.4), (cx - 9, cy, 2.0), (cx - 10, cy + 2.5, 1.4), (cx - 10, cy - 2.5, 1.4), (cx + 1.5, cy + 1, 1.5), (cx - 1.2, cy + 2.6, 1.5)]


def market_free(x, y, reach):
    return free(x, y, reach) and all(math.hypot(x - a, y - b) > reach + c for a, b, c in open_)


for a in range(4):  # A second stall beside each of the breakable ones, back to back with nothing in the lanes
    for b in range(3):
        x, y = cx - 15 + a * 10, cy - 11 + b * 11
        yaw = 90 if (a + b) % 2 else -90
        side = 3.15 * (1 if b != 1 or a > 1 else -1)
        if b == 1 and a in (1, 2):
            continue
        x2 = x + side
        put(f"Booth{1 + (a + b * 2) % 3}", x2, y, .15, yaw, 1, solid=1)
        solid.append((x2, y, 1.7))
        f = 1 if yaw > 0 else -1
        for k in range(5):  # Goods on the ground around both
            u = r.uniform(-1.5, 4.6) * (1 if side > 0 else -1)
            v = f * r.choice((-1.45, -1.6, 1.75))
            if market_free(x + u, y + v, .12) or v * f < 0:
                put("Box" + r.choice(["Tomato", "Orange", "Lemons", "Apple", "Plum", "Aubergine", "Pepper", "Carrot", "Potatoes", "Cabbage", "Fish", "Bread"]), x + u, y + v, .155, yaw + r.uniform(-15, 15), 1.05)
        put(any_of("Sacks", 2), x + side * .5, y - f * 1.5, .155, yaw + 180, .95)
        put(any_of("Basket", 2), x + side * .5 + .4, y + f * 1.55, .155, r.randrange(360), 1.1)
# The other things that fill a market: carts, hay, barrels, a carpet seller
for what, x, y, yaw in (("FlowerCart", -5.4, 5.4, 25), ("FlowerCart", 9.6, -5.6, 200), ("Hay", 19.6, 5.6, 80), ("Hay", 19.8, 6.7, 95), ("Hay", 19.7, 6.1, 90), ("Barrel", 20.2, -5, 0), ("Barrel", 20.7, -4.3, 0), ("Barrel", -20.4, 5.2, 0), ("Barrel", -20.6, 4.5, 0),
                        ("Rug0", 4.8, 5.6, 8), ("Rug1", 7.4, 5.4, -6), ("Rug2", 3.9, -5.7, 95), ("Pallet", -20, -5.6, 10), ("Churn", -19.6, -6.6, 0), ("Churn", -19.2, -6.3, 0), ("Woodpile", 20.5, 11.8, 0), ("Lemon", 2.2, 5.9, 0), ("Lemon", 10.2, 6.0, 0)):
    z = .155 + (.46 if (what, x) == ("Hay", 19.7) else 0) + (.02 if what.startswith("Rug") else 0)
    put(what, cx + x, cy + y, z, yaw, 1.0, **(dict(solid=1) if what in ("Barrel", "FlowerCart", "Hay") else {}))
masts = [(-20.5, -16), (-10, -16.4), (0, -13.6), (10, -16.4), (20.5, -16), (-20.5, 0.2), (20.5, 1.2), (-20.5, 16), (-10, 16.4), (0, 13.6), (10, 16.4), (20.5, 16), (-10.2, -5.5), (10.2, -4.4), (10.2, 6.6)]
for x, y in masts:
    put("Mast", cx + x, cy + y, .15, 0, 1, solid=1)
for k, (x, y, z, yaw) in enumerate(((-4.6, -5.8, 3.9, 0), (5.1, -5.6, 4.0, 90), (14.9, -5.4, 3.9, 0), (5.6, 5.9, 3.95, 0), (15.3, 5.7, 3.85, 90), (-15.4, -5.6, 3.9, 90), (0.2, -10.8, 4.1, 0), (10.1, -11.2, 3.9, 0), (10.0, 11.2, 4.0, 90), (18.2, 0, 4.0, 90))):
    put(f"Sail{k % 3}", cx + x, cy + y, z, yaw + r.uniform(-7, 7), r.uniform(.92, 1.08))
for (x, y, yaw, s) in ((-15, -16.2, 0, .66), (-5, -15, 14, .64), (5, -15, -14, .64), (15, -16.2, 0, .66), (15.3, 1.0, 0, .64), (15.3, 11, -60, .70), (5.1, 10, 70, .60), (-20.5, -8, 90, 1.0), (20.5, -7.5, 90, 1.05), (20.5, 8.6, 90, .92), (-15.3, -10.7, 45, .9), (5, 15, 14, .64), (-5, 15, -14, .64)):
    put("Festoon", cx + x, cy + y, 4.35, yaw, (s, 1, .8))
for x, y, yaw, s in ((-15, -2.4, 30, .8), (0, -9.4, 0, 1.25), (10.2, 1.0, 90, .7)):
    put("Bunting0", cx + x, cy + y, 4.5, yaw, (s, 1, .8))

# The middle: a star in the pavement, which stays free for the scenes, and the old market cross behind it
put("Mosaic", cx, cy, .163)
put("MarketCross", cx, cy - 5.5, .15, 120, 1, solid=1)
for x, y in ((-1.9, -7.1), (1.9, -7.1), (-2.2, -4.4), (2.2, -4.4)):
    put("Lemon" if x > 0 and y < -5 else "PotPlant0", cx + x, cy + y, .155, x * 90, 1.0 if x > 0 and y < -5 else 1.6)
for k, (x, y) in enumerate(((-10.2, -5.5), (10.2, -4.4), (10.2, 6.6), (0, -13.6), (0, 13.6), (-10, 16.4), (10, 16.4))):  # Flowers round the foot of the masts
    for q in range(5):
        a = q * math.tau / 5 + k
        put(f"PotPlant{(q + k) % 3}", cx + x + .46 * math.cos(a), cy + y + .46 * math.sin(a), .155, q * 77, (1.15, .95, 1.3, 1.0, 1.2)[q])
for what, x, y, yaw in (("Barrel", -11.6, -6.5, 0), ("Basket0", -11.6, -6.5, 40), ("Churn", -11.0, -7.0, 0), ("Sacks0", -9.1, -6.6, 200), ("Chalkboard", -8.9, -4.9, 150), ("Hay", -12.6, -5.8, 70), ("Bike0", 11.9, -5.2, 80),
                        ("BoxLemons", -10.3, -6.6, 10), ("BoxTomato", -10.3, -7.1, 4), ("BoxOrange", -10.3, -6.85, 8), ("Basket1", 9.0, -5.3, 0), ("BoxApple", 9.2, 7.6, 20), ("BoxPlum", 9.8, 7.8, -8),
                        ("Bowl", 1.3, -3.4, 0), ("Gull0", 2.7, 2.3, 200), ("Gull1", 3.3, 1.7, 160), ("Gull0", -2.9, -2.6, 40), ("Gull1", -7.6, -4.4, 300), ("Gull0", -8.2, -3.8, 20)):
    put(what, cx + x, cy + y, {"Basket0": .955, "BoxOrange": .37}.get(what, .155), yaw, 1.0, **(dict(solid=1) if what in ("Barrel", "Hay") else {}))

# ---------------------------------------------------------------- the park
cx, cy = park
LAMPS = [(p[1] / 100, p[2] / 100) for p in city["placements"] if p[0] == "Lamp"]


def on_path(x, y, room=0.0):
    e = math.hypot(x / 14.6, y / 11.4)
    ring = abs(e - 1) * 13
    return abs(x) < 1.3 + room or abs(y) < 1.3 + room or ring < 1.0 + room or math.hypot(x, y) < 6.6 + room


for a in range(24):
    for b in range(20):
        x, y = -BX / 2 + 1 + a * 1.88, -BY / 2 + 1 + b * 1.86
        if abs(x) < BX / 2 - .9 and abs(y) < BY / 2 - .9 and not on_path(x, y, .75):
            put(r.choice(["Turf0", "Turf1", "Turf1", "Turf2"]), cx + x, cy + y, .155, r.randrange(4) * 90, 1, cull=46)
        elif not on_path(x, y, .25):
            for _ in range(2):  # Smaller squares up to the edge of the path
                u, v = x + r.uniform(-.5, .5), y + r.uniform(-.5, .5)
                if not on_path(u, v, .5) and abs(u) < BX / 2 - .5 and abs(v) < BY / 2 - .5:
                    put("Turf1", cx + u, cy + v, .155, r.randrange(360), .5, cull=46)
for s in (-1, 1):  # Hedges round the outside, open at the paths and corners
    for k in range(9):
        t = 3.4 + k * 1.98
        for q in (-1, 1):
            if t < BX / 2 - 2:
                put("Hedge", cx + q * t, cy + s * (BY / 2 - .55), .15, 0, (1.0, 1, .95))
            if t < BY / 2 - 2:
                put("Hedge", cx + s * (BX / 2 - .55), cy + q * t, .15, 90, (1.0, 1, .95))
for k in range(46):  # Drifts of flowers along the inside of the ring path
    a = k * math.tau / 46 + r.uniform(-.04, .04)
    for q in (.865, 1.135):
        x, y = 14.6 * q * math.cos(a), 11.4 * q * math.sin(a)
        if not on_path(x, y, .35) and r.random() < .75:
            put(f"Meadow{(k // 5 + (q > 1)) % 3}", cx + x, cy + y, .155, math.degrees(a) + 90, r.uniform(.9, 1.25))
for k in range(16):
    a, q = k * math.tau / 16 + .2, r.uniform(8.0, 10.2)
    x, y = q * math.cos(a), q * .86 * math.sin(a)
    if not on_path(x, y, .9):
        put(any_of("Shrub", 3), cx + x, cy + y, .15, r.randrange(360), r.uniform(.85, 1.2))
for x, y, yaw in ((-18.2, 0, 0), (18.2, 0, 0)):
    put("Pergola", cx + x, cy + y, .15, yaw, 1, solid=1)
for x, y in ((-11, 14.6), (12, -14.4), (-13, -14.2), (13.5, 14.2)):  # Evergreens for the skyline
    put(any_of("Cypress", 2), cx + x, cy + y, .15, r.randrange(360), r.uniform(1.0, 1.2))
    put(any_of("Cypress", 2), cx + x + 1.4, cy + y + .5, .15, r.randrange(360), r.uniform(.8, .95))
# A pond in the south-west lawn
qx, qy = cx - 8.6, cy + 6.0
for k in range(15):
    a = k * math.tau / 15
    put(any_of("Rock", 3), qx + 2.15 * math.cos(a), qy + 1.55 * math.sin(a), .02, r.randrange(360), r.uniform(.22, .40))
put("PondWater", qx, qy, .20, 0)
put("Pads", qx - .5, qy + .2, .235, 30, .9)
put("Pads", qx + .9, qy - .4, .235, 200, .7)
for a in (2.4, 3.0, 3.7, 5.6):
    put("Reeds", qx + 1.9 * math.cos(a), qy + 1.35 * math.sin(a), .12, r.randrange(360), r.uniform(.75, 1.0))
put("BirdHouse", cx + 9.4, cy + 6.6, .15, 200)
for k in range(5):
    put(any_of("Gull", 2), cx + r.uniform(3.9, 5.6) * r.choice((-1, 1)), cy + r.uniform(-4, 4), .19, r.randrange(360))
for s in (-1, 1):
    for q in (-1, 1):
        put(any_of("PotPlant", 3), cx + s * 1.9, cy + q * (BY / 2 - .6), .155, 0, 1.6)
        put("Lemon", cx + s * 6.9, cy + q * 1.7, .16, 0, 1.15)

# ---------------------------------------------------------------- the bank's square
cx, cy = bank
for s in (-1, 1):
    for k in range(4):
        x, y = cx + s * (10.8 + k * 2.9), cy + 16.6
        if free(x, y, .4):
            put("PotPlant2", x, y, .155, 0, 1.7)
    for k in range(5):
        put("Hedge", cx + s * 20.8, cy - 15 + k * 5.4, .15, 90, (1, 1, .9))
        put(any_of("Cypress", 2), cx + s * 20.8, cy - 12.4 + k * 5.4, .15, r.randrange(360), r.uniform(.8, .95))
    for y in (-14, -7, 0, 7):
        put(any_of("Shrub", 3), cx + s * 11.6, cy + y, .12, r.randrange(360), 1.0)

# ---------------------------------------------------------------- the strip, the promenade and the beach
bxx, byy, _ = place["Beach"]
for k in range(20):
    x = X0 + 8 + k * 16
    if k % 3 == 1:
        put(any_of("StonePine", 2), x + 8.6, SEA - 1.5, .15, r.randrange(360), r.uniform(.9, 1.1), solid=1)
        put("TreePit", x + 8.6, SEA - 1.5, .155)
    for q in (3.2, 10.6):
        if r.random() < .7:
            put(r.choice(["PotPlant1", "PotPlant0", "Shrub1", "PotPlant1"]), x + q, SEA - .85, .15, r.randrange(360), 1.3)
    if k % 4 == 2:
        put("LifeRing", x + 2.2, SEA - .75, .15, 90)
    if k % 2 == 0 and abs(x) > 7:
        put("Bunting1" if k % 4 else "Festoon", x + 7.5, SEA - 1.2, 4.6, 0, (.86, 1, .8))
    put(any_of("Gull", 2), x + r.uniform(0, 12), SEA - .15, .57, r.uniform(20, 160))
for name, x, y, z, yaw, s in city["placements"]:
    if name != "Parasol":
        continue
    x, y = x / 100, y / 100
    if math.hypot(x - bxx, y - byy) < 7:
        continue
    sand = lambda y: -.42 - 2.18 * (y - SEA) / 46
    for k in (-1, 1):
        what = r.choice(["Deckchair", "Towel", "Deckchair"])
        put(any_of(what, 2), x + k * 1.05, y + r.uniform(-.2, .7), sand(y) + (.0 if what == "Deckchair" else .03), -90 + r.uniform(-14, 14))
sand = lambda y: -.42 - 2.18 * (y - SEA) / 46
for k in range(70):  # The tide line, about fourteen metres out
    x = X0 - 10 + k * 4.7
    y = SEA + 14.0 + 1.1 * math.sin(k * .9) + r.uniform(-.6, .6)
    if math.hypot(x - bxx, y - byy) > 5 and abs(x) > 4.4:
        put(any_of("Shells", 2), x, y, sand(y) + .02, r.uniform(-20, 20))
        if k % 9 == 4:
            put("Driftwood", x + 1, y - 1, sand(y - 1), r.randrange(360), r.uniform(.8, 1.3))
        if k % 6 == 1:
            put(any_of("Gull", 2), x, y - 2, sand(y - 2), r.randrange(360), 1.05)
for side in (-1, 1):  # Boulders close the beach at both ends, and gather round the foot of the pier
    for k in range(46):
        y = SEA + r.uniform(.5, 34)
        put(any_of("Rock", 3), side * (X1 + 13 + r.uniform(0, 9)), y, sand(y) - .35, r.randrange(360), r.uniform(.8, 2.0))
    for k in range(9):
        y = SEA + r.uniform(12, 27)
        put(any_of("Rock", 3), side * r.uniform(4.6, 7.2), y, sand(y) - .3, r.randrange(360), r.uniform(.4, .95))
for x, y, yaw, m in ((-22, 9.5, 62, 0), (-26.5, 10.2, 75, 1), (17, 10.6, 110, 1), (58, 9.0, 80, 0), (62, 10.4, 96, 1), (98, 10, 70, 0), (-104, 9.6, 100, 1)):  # Rowing boats pulled up on the sand
    put(f"RowBoat{m}", x, SEA + y, sand(SEA + y) - .04, yaw, 1, (0, 9 if m else -8), cull=160)
for x, y, yaw in ((-18, 7.5, 5), (13, 7.2, -8), (66, 7.5, 0), (-99, 7.4, 4)):
    put("NetRack", x, SEA + y, sand(SEA + y) - .05, yaw)
    for k in range(4):
        put(r.choice(["LobsterPot", "RopeCoil", "Buoy0", "Buoy1", "NetPile"]), x + r.uniform(-2.4, 2.4), SEA + y + r.uniform(1.0, 2.2), sand(SEA + y + 1.5), r.randrange(360))

# ---------------------------------------------------------------- the pier and what is moored to it
D = .325  # The top of the boards
for x, y, yaw, m, s in ((7.0, 17, 90, 0, 1.0), (-6.9, 27, -90, 1, 1.0), (-7.2, 47, 90, 0, .95), (24, 40, 160, 1, 1.05), (-48, 44, 20, 0, 1.0), (62, 48, 200, 0, 1.0)):
    put(f"Trawler{m}", x, SEA + y, WATER - .52, yaw + r.uniform(-3, 3), s, (0, r.uniform(-2, 2)))
for x, y, yaw, m in ((5.8, 28.5, 84, 1), (-5.7, 37.5, 95, 0), (13, 33, 30, 0), (-17, 38, 140, 1), (36, 36, 70, 1), (-32, 34, 15, 0)):
    put(f"RowBoat{m}", x, SEA + y, WATER - .16, yaw, 1, (0, r.uniform(-3, 3)), cull=200)
for x, y in ((9.2, 12.5), (9.2, 21.5), (-9.0, 22.5), (-9.0, 31.5), (-9.4, 42.5), (-9.4, 51.5), (6.4, 33), (-6.6, 40.6), (13.4, 27)):
    put("Pile", x, SEA + y, WATER, r.randrange(360))
for k in range(16):
    put(any_of("Buoy", 3), r.uniform(-60, 60), SEA + r.uniform(28, 58), WATER - .16, r.randrange(360), 1.2, (r.uniform(-9, 9), r.uniform(-9, 9)))
for k in range(12):  # Along the rails, leaving the middle and the scenes near the end free
    for s in (-1, 1):
        y = 3.2 + k * 3.1
        x = s * 3.45
        if any(abs(y - (8 + q * 8)) < .7 for q in range(6)) or (k + (s > 0)) % 2 == 0:
            continue
        what = r.choice(["LobsterPot", "RopeCoil", "NetPile", "BoxFish", "Buoy0", "Barrel", "LobsterPot", "Buoy2"])
        if what == "NetPile":
            x = s * 3.2
        put(what, x, SEA + y, D, r.randrange(360) if what != "LobsterPot" else 90)
        if what == "BoxFish":
            put("BoxFish", x, SEA + y + .52, D, 5)
            put("BoxFish", x, SEA + y + .25, D + .215, -8)
for y in (6, 20, 34):
    for s in (-1, 1):
        put("Mooring", s * 3.45, SEA + y, D)
for x, y, yaw in ((-3.95, 12.95, 180), (3.95, 22.5, 10), (-3.95, 36.85, 170), (3.95, 29.7, -20), (3.95, 5.8, 30)):
    put(any_of("Gull", 2), x, SEA + y, D + .94, yaw)
for y in (10, 26):
    put("LifeRing", -3.6, SEA + y, D, 0)
for k in range(5):
    put("Festoon", 0, SEA + 8 + k * 8, 3.6, 0, (.225, 1, .45))

# ---------------------------------------------------------------- write it
out = []
for (root, name, nine, more), at in sets.items():
    more = dict(more)
    kind = name.split("/")[-1].rstrip("0123456789") if root == "Kit" else name
    o = dict(model=f"{root}:{'SM_' if root == 'Kit' else ''}{name}")
    cull = more.pop("cull", next((v for k, v in CULL.items() if root == "Kit" and kind.startswith(k)), 0))
    if cull:
        o["cull"] = cull * 100
    if kind.startswith(FLAT):
        o["shadow"] = 0
    if "other" in more:
        o["or"] = more.pop("other").replace("Kit:", "Kit:SM_")
    if nine:
        o["each"] = 9
    o.update(more)
    o["at"] = at
    out.append(o)
data = dict(roots=dict(Kit="/Game/City/Kit/", Fab="/Game/Downtown_West/Assets/"), hide=["TreeGreen", "TreePink", "Bush"], sets=out)
with open(os.path.join(DATA, "scatter.json"), "w", newline="\n") as f:
    f.write('{"roots": ' + json.dumps(data["roots"]) + ',\n"hide": ' + json.dumps(data["hide"]) + ',\n"sets": [\n' + ",\n".join(json.dumps(o, separators=(",", ":")) for o in out) + "\n]}\n")
print(len(out), "kinds,", sum(len(o["at"]) // o.get("each", 5) for o in out), "things")
