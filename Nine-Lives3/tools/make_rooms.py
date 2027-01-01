"""Says what stands where in the rooms the player walks into, and how each room is lit: Content/Data/rooms.json.

Runs in any Python, needs no import or build afterwards: the game reads the file when it starts (ACity::Furnish).

Positions are (in, side, up) in centimetres from the middle of the front door: "in" goes into the building, "side" to the right when
you look out. Yaw 0 faces the street, 90 faces the right wall, 180 the back. A plain name is one of our own models, made by
make_room_models.py. K and D are the free packs from Fab. A room whose `needs` are missing shows its old furniture instead.
"""
import json
import math
import os
import random
import sys

K, D = "/Game/StylizedKitchen/Meshes/SM_", "/Game/Diner/Meshes/"
WARM, AMBER, FIRE, SUN = (1, .72, .42), (1, .58, .26), (1, .42, .12), (1, .80, .56)
WHITE, COOL, PINK, CYAN, VIOLET = (1, .93, .82), (.72, .86, 1), (1, .30, .60), (.25, .85, 1), (.55, .30, 1)
OUT = {}


class Room:
    def __init__(self, name, *needs, up=0):
        self.up, self.set, self.data = up, {}, dict(needs=list(needs), lights=[], set=[], boxes=[])
        OUT[name] = self.data

    def put(self, mesh, *at, cull=5200, solid=False, shadow=True, tint=None):
        """at: (in, side, up, yaw, scale, pitch, roll). Scale may be one number or three."""
        rows = []
        for a in at:
            i, s, z, yaw, k, pitch, roll = (*a, *(0, 0, 0, 0, 1, 0, 0)[len(a):])
            k = list(k) if isinstance(k, tuple) else [k, k, k]
            rows.append([-i, s, z + self.up, yaw, *k, pitch, roll])
        key = (mesh, cull, solid, shadow, str(tint))
        if key not in self.set:
            self.set[key] = dict(mesh=mesh, at=[], cull=cull, **(dict(solid=True) if solid else {}), **({} if shadow else dict(shadow=False)), **(dict(tint=tint) if tint else {}))
            self.data["set"].append(self.set[key])
        self.set[key]["at"] += rows

    def box(self, i0, i1, s0, s1, z0, z1, yaw=0):
        self.data["boxes"].append([-(i0 + i1) / 2, (s0 + s1) / 2, (z0 + z1) / 2 + self.up, i1 - i0, s1 - s0, z1 - z0, yaw])

    def light(self, i, s, z, colour, power, reach=700, **more):
        self.data["lights"].append(dict(at=[-i, s, z + self.up], colour=list(colour), power=power, reach=reach, **more))


# ---------------------------------------------------------------- Olive's rooms
def home():
    r, g = Room("Home", "HomeShell", K + "Stove_A"), random.Random(4)
    WARM = (1, .77, .52)
    r.put("HomeShell", (0, 0), cull=9000)
    r.put("HomeWindow", (32, 366, 0, 180), (32, -366, 0, 180))
    r.put("Shaft", (40, 366, 0, 180), shadow=False)
    # The kitchen, along the right wall
    y = -526
    r.put(K + "Kitchen_Countertop_B", (277, y, 70.5, 90, .8))
    r.put(K + "Stove_A", (525, y, 48, 0, .8))
    r.put(K + "Fridge", (646, -518, 9, 0, .8))
    r.put("KitchenWall", (300, -566, 0, 90))
    r.put("Kettle", (547, -512, 90.5, 40))
    r.put(K + "Pot01", (505, -538, 90, 20, .62))
    r.put(K + "Toaster", (430, -535, 90, 75, .72), cull=2600)
    r.put(K + "Radio", (118, -540, 90, 12, .85))
    r.put(K + "Kitchen_Props_B_Cookie_Jar", (388, -542, 90, 0, .8), cull=2600)
    r.put(K + "Mug_A", (150, -505, 90, 30, .75), (166, -512, 90, 200, .75), (360, -505, 90, 100, .75), cull=2000)
    r.put(K + "Wood_Bowl_A", (190, -520, 95, 0, 1.0), cull=2600)
    r.put(K + "Food_SM_Orange", (186, -524, 95, 0, .8), (196, -517, 95, 40, .8), cull=2000)
    r.put(K + "Food_SM_Pear", (192, -527, 97, 60, .8), cull=2000)
    r.put(K + "Food_SM_Banana", (188, -514, 100, 30, .9), cull=2000)
    r.put(K + "Cutting_Board", (345, -515, 92, 80, .8), cull=2600)
    r.put(K + "Bread", (343, -514, 93.5, 30, 1), cull=2000)
    r.put(K + "Spoon_Jar", (455, -548, 90, 0, .85), cull=2600)
    r.put(K + "Trash_Can", (72, -200, 8, 90, .8), cull=2600)
    r.put(K + "Broom", (712, -555, 82, 90, .9, 0, 8), cull=2600)
    r.put(K + "Picture_01", (665, -563, 226, 0, 1.0), cull=3000)
    r.put(K + "Cereal_Box", (630, -520, 198, 60, .8), cull=2600)
    r.put(K + "Glass_Jar_A", (655, -530, 198, 0, .7), cull=2600)
    # Breakfast by the window
    r.put(K + "Vintage_Dining_Table", (188, 382, 8.5, 0, .8))
    r.put(K + "Vintage_Chair", (188, 268, 8, 180, .76), (292, 398, 8, 82, .76))
    r.put(K + "Placemat", (190, 335, 90.5, 0, .7), (212, 420, 90.5, 90, .7), cull=2200, shadow=False)
    r.put(K + "Plate_Mug_Plate_A", (190, 335, 92, 0, .75), (212, 420, 92, 0, .75), cull=2200)
    r.put(K + "Food_SM_Waffle", (190, 335, 95, 24, .75), cull=2200)
    r.put(K + "Food_SM_Egg", (212, 420, 94.5, 24, .85), cull=2200)
    r.put(K + "Mug_A", (170, 356, 91, 120, .75), (190, 440, 91, 220, .75), cull=2200)
    r.put(K + "Cereal_Box_B", (160, 400, 91, -30, .75), cull=2200)
    r.put("PlantSmall", (176, 384, 82, 0, .72), cull=3000)
    # Her end of the room
    r.put("HomeRug", (790, 60))
    r.put(K + "Carpet_02", (360, 40, 8.3, 8, 1.0), shadow=False)
    r.put("Fireplace", (823, -566, 0, 90))
    r.put("WingChair", (650, 152, 0, -14))
    r.put("SideTable", (668, 244))
    r.put("FloorLamp", (738, 196))
    r.put("YarnBasket", (610, 226, 0, 20))
    r.put("KnitPile", (760, -120, 0, 12))
    r.put("LowTable", (868, 78, 0, 4))
    r.put("OldSofa", (1010, 62))
    r.put("PhotoWall", (1064, 40, 208, 0), cull=4000)
    r.put("BookCase", (1048, 312))
    r.put("PlantTall", (1022, 460, 0, 0, 1.15), (62, 190, 0, 90, .8))
    r.put("Gramophone", (1032, -150, 0, 8))
    r.put("DayBed", (1018, -352))
    r.put("CatBed", (846, -402, 0, 30))
    r.put("Wardrobe", (905, 536, 0, -90))
    r.put("RoofLadder", (560, 514))
    r.put("CoatRack", (96, 172, 0, 40, .95))
    r.put("PlantStand", (420, 512, 0, 0, 1.0), (62, -520, 0, 60, 1.0))
    r.put("HangingPlant", (105, 300, 366, 0, 1.0), (420, -420, 340, 50, .9), (1000, 212, 366, 90, 1.0))
    r.put("HomePendant", (300, -40, 340), (800, 60, 340, 30))
    r.put("TableLamp", (118, -510, 90, 0, .9), (1040, 290, 229.5, 0, .9))
    for i, s, z, yaw, n, k in ((330, 560, 200, 180, "Picture_02", 1.2), (390, 560, 176, 180, "Picture_04", 1.1), (376, 560, 226, 180, "Picture_01", 1.0), (732, 560, 200, 180, "Picture_03", 1.3)):
        r.put(K + n, (i, s, z, yaw, k), cull=3000)
    r.put(K + "Clock", (454, -562, 246, 0, .9), cull=4000)
    # Solid things. The cat can jump on most of them.
    r.box(88, 583, -568, -482, 0, 90)
    r.box(586, 706, -568, -470, 0, 196)
    r.box(706, 940, -568, -520, 0, 366)
    r.box(706, 940, -520, -474, 0, 14)
    r.box(30, 84, 222, 510, 0, 58)
    r.box(30, 84, -510, -222, 0, 58)
    r.box(128, 248, 299, 465, 0, 90)
    r.box(614, 690, 108, 196, 0, 62)
    r.box(672, 698, 112, 196, 62, 130)
    r.box(642, 694, 218, 270, 0, 63)
    r.box(832, 904, 14, 142, 0, 49)
    r.box(970, 1056, -54, 178, 0, 58)
    r.box(1030, 1060, -44, 168, 58, 116)
    r.box(1028, 1068, 222, 402, 0, 229)
    r.box(976, 1062, -456, -248, 0, 62)
    r.box(1008, 1056, -178, -122, 0, 97)
    r.box(830, 980, 506, 568, 0, 230)
    for k in range(4):
        r.box(470 + k * 46, 516 + k * 46, 466, 562, 0, 60 + k * 90)
    # Light: late sun through one window, the fire, and lamps
    r.light(30, 372, 250, SUN, 120, 1300, spot=[-30, 200, 38], size=30, day=.06, shadow=True)
    r.light(60, -366, 230, SUN, 26, 800, spot=[-26, 172, 50], size=40, day=.08)
    r.light(520, 0, 300, WARM, 13, 1000, size=70)
    r.light(820, -440, 62, FIRE, 40, 720, size=26, flicker=.30)
    r.light(738, 196, 172, WARM, 24, 620, size=18, shadow=True)
    r.light(300, -40, 232, WARM, 18, 560, size=24)
    r.light(800, 60, 226, WARM, 16, 560, size=24)
    r.light(330, -480, 206, AMBER, 11, 380, size=10)
    r.light(1010, 262, 262, WARM, 10, 420, size=12)
    r.light(1000, -330, 190, AMBER, 7, 420, size=20)
    r.light(560, 480, 330, WHITE, 9, 420, size=20, day=.3)


# ---------------------------------------------------------------- Mabel's milk bar
def milk_bar():
    r = Room("MilkBar", "MilkShell")
    r.put("MilkShell", (0, 0), cull=9000)
    r.put("MilkCounter", (955, 0))
    r.put("BackBar", (1132, 0))
    r.put("Stool", *[(858, -375 + i * 107, 0, i * 31) for i in range(8)])
    r.put("Booth", *[(260 + i * 236, k * 598, 0, 0 if k > 0 else 180) for i in range(3) for k in (-1, 1) if not (i == 0 and k < 0)])
    r.put("Jukebox", (84, -520, 0, 158, 1.1))
    r.put("Gumball", (72, 196, 0, 180), (72, 236, 0, 180, .92))
    r.put("MilkSign", (1162, 0, 268))
    r.put("DinerLamp", *[(908, -360 + i * 144, 366) for i in range(6)], *[(260 + i * 236, k * 560, 366) for i in range(3) for k in (-1, 1)])
    r.put("PlantTall", (72, 588, 0, 0, 1.0))
    r.put(D + "Props/SM_NapkinHolder", *[(260 + i * 236 - 20, k * 640, 79, 90) for i in range(3) for k in (-1, 1) if not (i == 0 and k < 0)], cull=2000)
    r.box(905, 1006, -452, 452, 0, 114)
    r.box(1100, 1168, -452, 452, 0, 100)
    for i in range(3):
        for k in (-1, 1):
            if i == 0 and k < 0:
                continue
            for e in (-84, 84):
                r.box(260 + i * 236 + e - 32, 260 + i * 236 + e + 32, *sorted((k * 536, k * 662)), 0, 56)
                q = e + math.copysign(24, e)
                r.box(260 + i * 236 + q - 9, 260 + i * 236 + q + 9, *sorted((k * 536, k * 662)), 56, 122)
            r.box(260 + i * 236 - 36, 260 + i * 236 + 36, *sorted((k * 538, k * 656)), 72, 80)
    r.box(50, 118, -574, -466, 0, 168, 158)
    r.box(50, 94, 172, 260, 0, 120)
    r.light(500, 0, 330, WHITE, 26, 1100, size=80)
    r.light(908, -216, 268, WARM, 26, 620, size=20)
    r.light(908, 216, 268, WARM, 26, 620, size=20)
    r.light(1080, -255, 235, WARM, 10, 420, size=30)
    r.light(1080, 255, 235, WARM, 10, 420, size=30)
    for k, c in ((-1, PINK), (1, PINK)):
        r.light(496, k * 540, 256, WARM, 16, 520, size=24)
        r.light(600, k * 540, 325, c, 6, 700, size=40)
    r.light(130, -480, 120, (1, .45, .25), 14, 380, size=20, flicker=.12)
    r.light(20, 0, 240, SUN, 40, 1000, spot=[-24, 180, 46], size=60, day=.05)


# ---------------------------------------------------------------- Wrench's garage
def garage():
    r, g = Room("Garage", "GarageShell"), random.Random(2)
    r.put("GarageShell", (0, 0), cull=9000)
    r.put("WorkBench", (1222, 0))
    r.put("WrenchSign", (1262, -470, 252, 0, .78))
    r.put("CarLift", (840, 420))
    r.put("/Game/VehicleVarietyPack/Meshes/SM_Pickup", (840, 420, 160, 180), cull=6000)
    r.put("EngineHoist", (930, -330, 0, 24))
    r.put("TyreRack", (560, -738, 0, 90))
    r.put("TyreStack", (1160, -690), (1120, -625, 0, 40, .92), (170, 700, 0, 20))
    r.put("ToolChest", (400, -722, 0, 90), (1180, 470, 0, 0))
    r.put("OilDrums", (1130, 650, 0, 200))
    r.put("Compressor", (760, -712, 0, 90))
    r.put("GasPump", (104, -690, 0, 180))
    r.put("GarageLamp", (600, -300, 366), (600, 60, 366), (1120, -200, 366), (1120, 200, 366))
    r.put("TubeLight", (400, -520, 366, 0), (400, 420, 366, 0), (840, -520, 366, 0))
    r.box(1185, 1268, -325, 325, 0, 104)
    for s in (420 - 155, 420 + 155):
        r.box(815, 865, s - 26, s + 26, 0, 366)
    r.box(640, 1040, 326, 514, 168, 330)
    r.box(870, 1000, -400, -270, 0, 170, 24)
    r.box(1105, 1210, -740, -590, 0, 105)
    r.box(130, 210, 660, 740, 0, 105)
    r.box(345, 455, -768, -690, 0, 125)
    r.box(1150, 1215, 415, 525, 0, 125)
    r.box(1060, 1200, 575, 720, 0, 100)
    r.box(690, 830, -765, -665, 0, 125)
    r.box(70, 138, -728, -652, 0, 200)
    r.light(500, 0, 340, WHITE, 22, 1300, size=90)
    r.light(600, -300, 285, WARM, 30, 700, size=16, shadow=True)
    r.light(600, 60, 285, WARM, 26, 640, size=16)
    r.light(1110, -200, 280, WARM, 26, 520, size=16)
    r.light(1110, 200, 280, WARM, 26, 520, size=16)
    r.light(1200, -470, 260, (1, .50, .18), 12, 520, size=60)
    r.light(400, 420, 330, COOL, 22, 720, size=60)
    r.light(840, 420, 130, COOL, 16, 460, size=30)
    r.light(780, -540, 330, COOL, 18, 640, size=60, flicker=.10)
    r.light(130, -640, 200, (1, .82, .5), 9, 340, size=20)


# ---------------------------------------------------------------- Nine Bit arcade
def arcade():
    r = Room("Arcade", "ArcadeShell")
    r.put("ArcadeShell", (0, 0), cull=9000)
    row = [230 + i * 93.4 for i in range(8)]
    plan = {}
    for i, x in enumerate(row):  # Sardine Drop has to be at 510 on the left
        for k in (-1, 1):
            n = 0 if k > 0 and i == 3 else 1 + (i * 2 + (k > 0)) % 5
            plan.setdefault(n, []).append((x, k * 612, 0, -90 * k))
    for n, at in plan.items():
        r.put(f"Cabinet{n}", *at)
    r.put("AirHockey", (800, -190, 0, 0))
    r.put("Pinball", *[(780, s, 0, 0) for s in (130, 232, 334)])
    r.put("Claw", (96, -570, 0, 180), (96, -440, 0, 180))
    r.put("ChangeMachine", (68, 190, 0, 180))
    r.put("PrizeCounter", (1062, 0))
    r.put("NineSign", (1158, 0, 318))
    r.box(196, 926, -662, -565, 0, 192)
    r.box(196, 926, 565, 662, 0, 192)
    r.box(690, 910, -250, -130, 0, 90)
    r.box(710, 850, 94, 370, 0, 105)
    r.box(40, 150, -626, -384, 0, 210)
    r.box(44, 92, 158, 222, 0, 176)
    r.box(1020, 1104, -236, 236, 0, 112)
    r.light(500, 0, 330, VIOLET, 24, 1200, size=90)
    r.light(500, 520, 240, PINK, 24, 700, size=60)
    r.light(500, -520, 240, CYAN, 24, 700, size=60)
    r.light(850, 520, 240, CYAN, 16, 620, size=60)
    r.light(850, -520, 240, PINK, 16, 620, size=60)
    r.light(1020, 0, 280, (1, .62, .85), 30, 700, size=60, shadow=True)
    r.light(800, -190, 230, WHITE, 14, 420, size=30)
    r.light(130, -505, 190, WARM, 18, 420, size=30)
    r.light(240, 0, 300, (1, .60, .32), 16, 700, size=50)


# ---------------------------------------------------------------- the bank
def bank():
    r, g = Room("Bank", "BankFloor", up=112), random.Random(6)
    cols = [300, 640, 980, 1340, 1675]
    r.put("BankFloor", (0, 0), cull=9000)
    r.put("BankCeiling", (0, 0), cull=9000)
    r.put("BankFront", (175, 0), cull=9000)
    r.put("BankWall", (175, 1150), (1725, -1150, 0, 180), cull=9000)
    r.put("VaultWall", (1725, 0), cull=9000)
    r.put("BankColumn", *[(c, k * 640) for c in cols for k in (-1, 1)], cull=9000)
    r.put("BankWindow", *[(182, k * s, 160, 180) for k in (-1, 1) for s in (440, 860)], cull=9000)
    r.put("TellerCounter", (1150, 655), (1150, -655))  # A guard walks past the end at 1080
    r.put("Chandelier", (520, 0, 672), (1120, 0, 672), cull=9000)
    r.put("QueueRope", *[(i, k * 195) for i in (470, 660, 850) for k in (-1, 1)])
    r.put("BankDesk", (800, 880), (800, -880))
    r.put("BankPalm", (238, 560), (238, -560, 0, 70), (1665, 980, 0, 30), (1665, -980, 0, 120), (560, 1070, 0, 10), (560, -1070, 0, 200))
    r.put("Bust", (1662, 440), (1662, -440))
    for c in cols:
        for k in (-1, 1):
            r.box(c - 42, c + 42, k * 640 - 42, k * 640 + 42, 0, 500)
    for k in (-1, 1):
        r.box(1104, 1196, *sorted((k * 275, k * 1035)), 0, 121)
        r.box(1148, 1162, *sorted((k * 275, k * 1035)), 121, 262)
        for i in (470, 660, 850):
            r.box(i - 90, i + 90, k * 195 - 8, k * 195 + 8, 0, 100)
        r.box(748, 852, k * 880 - 98, k * 880 + 98, 0, 88)
        r.box(210, 266, k * 560 - 28, k * 560 + 28, 0, 90)
        r.box(1630, 1694, k * 440 - 32, k * 440 + 32, 0, 180)
        r.box(1637, 1693, k * 980 - 28, k * 980 + 28, 0, 90)
    # The vault
    r.put("VaultShell", (1775, 0), cull=9000)
    r.put("DepositBoxes", *[(2342, s) for s in (-1010, -770, -530, -290, -50, 190, 430, 670, 910)], *[(i, k * 1138, 0, -90 * k) for i in (1910, 2150) for k in (-1, 1)])
    r.put("Pedestal", (2220, 180))
    r.put("GoldTrolley", (2010, 520, 0, 74), (2060, -520, 0, 100), (2030, 760, 0, 20), (2010, -780, 0, -12))
    r.put("CoinHeap", (2250, 1010), (2240, -1010, 0, 80), (2280, 620, 0, 30, .7), (2280, -480, 0, 130, .62))
    r.put("CashShelf", (1808, 560, 0, 180), (1808, 780, 0, 180), (1808, -560, 0, 180), (1808, -780, 0, 180), (1808, 1000, 0, 180), (1808, -1000, 0, 180))
    r.box(2325, 2355, -1150, 1150, 0, 330)
    r.box(2192, 2248, 152, 208, 0, 76)
    for k in (-1, 1):
        r.box(1780, 1835, *sorted((k * 465, k * 1100)), 0, 215)
        r.box(1950, 2110, *sorted((k * 460, k * 830)), 0, 105)
        r.box(2190, 2320, *sorted((k * 930, k * 1100)), 0, 60)
    # Light. Daylight comes from above, everything below is brass and lamps. Paler than elsewhere, or the marble turns yellow.
    WARM, SUN = (1, .82, .62), (1, .90, .76)
    r.light(520, 0, 470, WARM, 74, 1500, size=70, shadow=True)
    r.light(1120, 0, 470, WARM, 66, 1500, size=70)
    r.light(850, 0, 640, SUN, 60, 1300, size=160, day=.12)
    for k in (-1, 1):
        r.light(480, k * 900, 380, WARM, 26, 900, size=40)
        r.light(1150, k * 850, 330, WARM, 34, 850, size=30)
        r.light(1600, k * 420, 380, AMBER, 14, 600, size=30)
        r.light(2060, k * 640, 330, WARM, 30, 900, size=40)
    r.light(230, 0, 420, SUN, 60, 1300, spot=[-28, 180, 44], size=80, day=.05)
    r.light(1560, 0, 330, WHITE, 22, 600, spot=[-14, 180, 55], size=30)
    r.light(2060, 0, 340, (1, .78, .45), 34, 1000, size=60, shadow=True)
    r.light(2215, 180, 330, (1, .86, .55), 60, 460, spot=[-90, 0, 24], size=6)


for f in (home, milk_bar, garage, arcade, bank):
    f()
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
short = lambda v: round(v, 3) if isinstance(v, float) else [short(q) for q in v] if isinstance(v, (list, tuple)) else {k: short(q) for k, q in v.items()} if isinstance(v, dict) else v
with open(sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "Content", "Data", "rooms.json"), "w", newline="\n") as f:
    f.write("{\n" + ",\n".join(f'"{n}": {{"needs": {json.dumps(d["needs"])},\n"lights": [\n' + ",\n".join(json.dumps(short(l)) for l in d["lights"]) + '],\n"set": [\n' + ",\n".join(json.dumps(short(s)) for s in d["set"]) + '],\n"boxes": ' + json.dumps(short(d["boxes"])) + "}" for n, d in OUT.items()) + "\n}\n")
print({n: (sum(len(s["at"]) for s in d["set"]), len(d["lights"]), len(d["boxes"])) for n, d in OUT.items()})
