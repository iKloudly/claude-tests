"""Draws the shapes and icons of the interface into Content/Data/UI/shapes.png.

Needs only NumPy, which Blender brings along:
  blender -b --python tools/make_ui.py
NLPaint.cpp reads the cells by number, so keep their order in step with EIcon in NLHud.h.
"""
import os
import struct
import zlib

import numpy as np

CELL, GRID, FINE = 128, 8, 6
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Content", "Data", "UI")

N = CELL * FINE
line = (np.arange(N) + .5) / N * 2 - 1
X, Y = np.meshgrid(line, line)  # -1 to 1, y points down


def disc(x, y, r):
    return (X - x) ** 2 + (Y - y) ** 2 < r * r


def oval(x, y, a, b, turn=0):
    c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
    U, V = (X - x) * c + (Y - y) * s, (Y - y) * c - (X - x) * s
    return (U / a) ** 2 + (V / b) ** 2 < 1


def box(x0, y0, x1, y1, r=.08):
    cx, cy, hx, hy = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2 - r, (y1 - y0) / 2 - r
    dx, dy = np.maximum(np.abs(X - cx) - hx, 0), np.maximum(np.abs(Y - cy) - hy, 0)
    return dx * dx + dy * dy < r * r


def bar(x0, y0, x1, y1, w=.09):
    dx, dy = x1 - x0, y1 - y0
    t = np.clip(((X - x0) * dx + (Y - y0) * dy) / (dx * dx + dy * dy + 1e-9), 0, 1)
    return (X - x0 - t * dx) ** 2 + (Y - y0 - t * dy) ** 2 < w * w


def path(points, w=.09, shut=False):
    m = np.zeros_like(X, bool)
    for a, b in zip(points, points[1:] + (points[:1] if shut else [])):
        m |= bar(*a, *b, w)
    return m


def shape(points, r=0):
    m = np.zeros_like(X, bool)
    for (x0, y0), (x1, y1) in zip(points, points[1:] + points[:1]):
        if y0 != y1:
            m ^= ((Y < y0) != (Y < y1)) & (X < (x1 - x0) * (Y - y0) / (y1 - y0) + x0)
    return m | path(points, r, True) if r else m


def drop(x, y, r, px, py):
    """A disc drawn out to a point."""
    d, a = np.hypot(px - x, py - y), np.arctan2(py - y, px - x)
    q = np.arccos(r / d)
    return disc(x, y, r) | shape([(px, py)] + [(x + r * np.cos(a + s * q), y + r * np.sin(a + s * q)) for s in (1, -1)])


def arc(x, y, r, w, a0, a1):
    """From a0 to a1 degrees, clockwise from the top."""
    a = np.degrees(np.arctan2(X - x, -(Y - y))) % 360
    inside = ((a - a0) % 360) <= (a1 - a0)
    d = np.hypot(X - x, Y - y)
    m = inside & (np.abs(d - r) < w)
    for q in (a0, a1):
        m |= disc(x + r * np.sin(np.radians(q)), y - r * np.cos(np.radians(q)), w)
    return m


def ring(x, y, r, w):
    return np.abs(np.hypot(X - x, Y - y) - r) < w


def star(n, r0, r1, turn=0):
    return [((r0 if i % 2 == 0 else r1) * np.sin(np.pi * i / n + turn), -(r0 if i % 2 == 0 else r1) * np.cos(np.pi * i / n + turn)) for i in range(2 * n)]


R = np.hypot(X, Y)
EDGE = 60 / 64  # Round shapes stop short of the cell, so nothing bleeds in from next door
smooth = lambda t: np.clip(t, 0, 1) ** 2 * (3 - 2 * np.clip(t, 0, 1))
paw = oval(0, .34, .50, .42) | oval(-.62, -.10, .19, .25, -20) | oval(.62, -.10, .19, .25, 20) | oval(-.24, -.52, .20, .27, -6) | oval(.24, -.52, .20, .27, 6)
fish = (oval(-.12, 0, .62, .38) | shape([(.36, 0), (.86, -.42), (.74, 0), (.86, .42)], .05)) & ~disc(-.42, -.08, .085)
heart = drop(-.38, -.22, .42, 0, .78) | drop(.38, -.22, .42, 0, .78) | shape([(-.3, 0), (.3, 0), (0, .74)])
house = shape([(0, -.78), (-.84, -.06), (.84, -.06)], .06) | box(-.58, -.12, .58, .74, .08)
gear = disc(0, 0, .56)
for k in range(8):
    q = k * np.pi / 4
    gear |= bar(.5 * np.cos(q), .5 * np.sin(q), .70 * np.cos(q), .70 * np.sin(q), .14)
book = shape([(-.02, -.50), (-.80, -.66), (-.80, .50), (-.02, .66)], .05) | shape([(.02, -.50), (.80, -.66), (.80, .50), (.02, .66)], .05)
cup = box(-.62, -.28, .36, .66, .20) | (ring(.40, .10, .28, .08) & (X > .30)) | bar(-.34, -.48, -.34, -.72, .06) | bar(-.08, -.48, -.08, -.80, .06) | bar(.16, -.48, .16, -.72, .06)
mouse = box(-.46, -.80, .46, .80, .44)
line_l = bar(-.44, -.10, .44, -.10, .04) | bar(0, -.78, 0, -.10, .04)
half_l, half_r = mouse & (X < -.04) & (Y < -.14), mouse & (X > .04) & (Y < -.14)
shell = mouse & ~box(-.36, -.70, .36, .70, .34)
car = box(-.86, -.08, .86, .42, .16) | shape([(-.46, -.50), (.36, -.50), (.60, -.02), (-.66, -.02)], .08)
car = (car & ~shape([(-.40, -.40), (-.06, -.40), (-.06, -.10), (-.52, -.10)]) & ~shape([(.06, -.40), (.30, -.40), (.46, -.10), (.06, -.10)]) & ~disc(-.46, .42, .27) & ~disc(.46, .42, .27)) | disc(-.46, .42, .19) | disc(.46, .42, .19)
yarn = disc(0, 0, .72) & ~arc(-.5, -.5, .62, .035, 90, 180) & ~arc(-.5, -.5, .88, .035, 90, 180) & ~arc(-.5, -.5, 1.14, .035, 90, 180) & ~arc(.6, .6, .5, .035, 270, 360) | bar(.5, .55, .86, .74, .06)

CELLS = [
    # 0: shapes the panels are cut from
    R < EDGE,                                              # Disc
    (R < EDGE) & (R > EDGE - .115),                        # Ring
    smooth(1 - R) ** 1.0,                                  # Glow
    smooth((1 - X) / 2),                                   # Fade, solid on the left
    smooth((R - .35) / 1.05),                              # Vignette
    paw, heart,
    # 7
    (R < .80) & ~ring(0, 0, .60, .05) & ~(oval(0, .12, .20, .17) | oval(-.24, -.06, .08, .10) | oval(.24, -.06, .08, .10) | oval(-.09, -.20, .08, .11) | oval(.09, -.20, .08, .11)),  # Coin
    fish,
    drop(0, -.24, .56, 0, .88) & ~disc(0, -.24, .22),  # Pin
    shape(star(5, .82, .38), .07),                         # Star
    shape([(.16, -.86), (-.56, .12), (-.06, .12), (-.18, .86), (.56, -.16), (.06, -.16)], .06),  # Bolt
    ring(0, 0, .70, .09) | path([(0, -.40), (0, .02), (.28, .20)], .08),  # Clock
    (shape([(-.80, -.56), (-.28, -.74), (.28, -.56), (.80, -.74), (.80, .56), (.28, .74), (-.28, .56), (-.80, .74)], .05)) & ~bar(-.28, -.80, -.28, .62, .035) & ~bar(.28, -.62, .28, .80, .035),  # Map
    box(-.62, -.80, .62, .80, .14) & ~bar(-.14, -.38, .36, -.38, .06) & ~bar(-.14, 0, .36, 0, .06) & ~bar(-.14, .38, .36, .38, .06) & ~disc(-.38, -.38, .08) & ~disc(-.38, 0, .08) & ~disc(-.38, .38, .08),  # List
    (box(-.84, -.42, .84, .66, .16) | box(-.34, -.66, .34, -.2, .12)) & ~ring(0, .12, .34, .07) & ~disc(.62, -.18, .07),  # Camera
    # 16
    book & ~bar(0, -.6, 0, .8, .035),                      # Book
    gear & ~disc(0, 0, .24),                               # Gear
    shape([(-.44, -.62), (-.44, .62), (.64, 0)], .12),     # Play
    (box(-.72, -.76, .20, .76, .12) & ~box(-.52, -.56, .30, .56, .03)) | bar(-.20, 0, .70, 0, .09) | path([(.44, -.28), (.74, 0), (.44, .28)], .09),  # Leave
    path([(-.24, -.50), (.28, 0), (-.24, .50)], .13),      # Next
    path([(.24, -.50), (-.28, 0), (.24, .50)], .13),       # Back
    path([(-.56, .04), (-.16, .44), (.60, -.42)], .14),    # Tick
    box(-.56, -.10, .56, .74, .14) | (arc(0, -.12, .36, .09, 270, 450) & (Y < 0)),  # Lock
    # 24
    cup,
    path([(0, -.20), (-.80, .42), (.80, .42)], .08, True) | bar(0, -.20, 0, -.40, .08) | arc(0, -.58, .18, .07, 270, 540),  # Hanger
    (bar(-.52, .52, .22, -.22, .17) | disc(.36, -.36, .42)) & ~disc(.52, -.52, .20) & ~shape([(.38, -.62), (.62, -.38), (1.1, -.86), (.86, -1.1)]) & ~disc(-.50, .50, .07),  # Wrench
    house & ~box(-.18, .20, .18, .90, .04),                # House
    disc(-.52, .46, .16) | arc(-.52, .46, .52, .08, 0, 90) | arc(-.52, .46, .90, .08, 0, 90),  # Radio
    oval(-.38, .54, .26, .20, -15) | oval(.46, .38, .26, .20, -15) | bar(-.17, .50, -.17, -.52, .07) | bar(.67, .34, .67, -.68, .07) | shape([(-.17, -.56), (.67, -.72), (.67, -.42), (-.17, -.26)], .05),  # Note
    (box(-.84, -.66, .84, .40, .12) & ~box(-.70, -.52, .70, .26, .05)) | box(-.12, .40, .12, .66, .02) | bar(-.36, .70, .36, .70, .07),  # Screen
    (ring(0, 0, .74, .07) | (np.abs(np.hypot(X / .42, Y / .74) - 1) < .13) | bar(-.70, 0, .70, 0, .055) | bar(-.60, -.38, .60, -.38, .05) | bar(-.60, .38, .60, .38, .05)) & (R < .81),  # Globe
    # 32
    path([(-.44, -.70), (-.30, -.18), (0, .08), (.30, -.18), (.44, -.70)], .11) | bar(0, .08, 0, .76, .13) | path([(-.44, -.62), (0, -.30), (.44, -.62)], .045),  # Slingshot
    (disc(0, .06, .56) | bar(-.46, -.2, -.74, -.46, .05) | bar(-.1, -.4, -.22, -.80, .05) | bar(.3, -.36, .52, -.74, .05) | bar(.5, .1, .84, 0, .05) | bar(.4, .4, .68, .64, .05) | bar(-.2, .56, -.32, .84, .05) | bar(-.5, .2, -.82, .28, .05)),  # Hairball
    yarn,                                                  # Yarn
    disc(0, 0, .24) | (ring(0, 0, .52, .05)) | bar(0, -.86, 0, -.70, .05) | bar(0, .86, 0, .70, .05) | bar(-.86, 0, -.70, 0, .05) | bar(.86, 0, .70, 0, .05),  # Laser
    car,
    arc(0, -.34, .36, .13, 270, 490) | path([(.276, -.11), (0, .10), (0, .22)], .13) | disc(0, .64, .15),  # Question
    bar(0, -.68, 0, .18, .15) | disc(0, .62, .16),         # Exclaim
    bar(-.52, -.78, -.52, .80, .08) | shape([(-.46, -.72), (.66, -.40), (-.46, .02)], .07),  # Flag
    # 40
    disc(-.05, .05, .70) & ~disc(.28, -.22, .60),          # Moon
    disc(0, 0, .38) | np.any([bar(.60 * np.cos(a), .60 * np.sin(a), .78 * np.cos(a), .78 * np.sin(a), .075) for a in np.arange(8) * np.pi / 4], axis=0),  # Sun
    shell | half_l | (line_l & mouse),                     # Left click
    shell | half_r | (line_l & mouse),                     # Right click
    (shape([(0, -.84), (-.62, .70), (0, .34), (.62, .70)], .05)),  # Arrow, for the player on the map
    box(-.78, -.16, .78, .50, .14) | box(-.60, -.56, .60, .1, .18) | bar(-.56, .54, -.56, .74, .07) | bar(.56, .54, .56, .74, .07),  # Sofa
    (box(-.80, -.20, .80, .72, .08) | box(-.88, -.44, .88, -.14, .08) | arc(-.22, -.58, .20, .07, 180, 450) | arc(.22, -.58, .20, .07, 270, 540)) & ~bar(0, -.44, 0, .72, .06),  # Present
    (disc(-.30, -.30, .30) | shape([(-.86, .60), (-.76, .20), (-.30, .06), (.16, .20), (.26, .60)], .06)) | disc(.40, -.24, .24) | shape([(.36, .50), (.32, .16), (.44, .06), (.76, .18), (.86, .50)], .06),  # Friends
    # 48
    shape([(-.70, -.24), (-.36, -.24), (.02, -.60), (.02, .60), (-.36, .24), (-.70, .24)], .07) | arc(.08, 0, .34, .07, 45, 135) | arc(.08, 0, .62, .07, 45, 135),  # Speaker
    (np.abs(np.hypot(X / .84, Y / .50) - 1) < .15) | disc(0, 0, .26),  # Eye
    box(-.84, -.50, .84, .56, .30) & ~bar(-.62, .02, -.26, .02, .07) & ~bar(-.44, -.16, -.44, .20, .07) & ~disc(.36, .14, .10) & ~disc(.58, -.10, .10),  # Pad
    (shape([(0, -.84), (-.66, -.58), (-.60, .22), (0, .84), (.60, .22), (.66, -.58)], .05)) & ~(drop(-.18, -.10, .20, 0, .40) | drop(.18, -.10, .20, 0, .40)),  # Shield with a heart
]


def png(name, a):
    h, w = a.shape[:2]
    raw = np.concatenate([np.zeros((h, 1), np.uint8), a.reshape(h, -1)], axis=1).tobytes()
    part = lambda tag, d: struct.pack(">I", len(d)) + tag + d + struct.pack(">I", zlib.crc32(tag + d))
    with open(os.path.join(OUT, name), "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + part(b"IDAT", zlib.compress(raw, 9)) + part(b"IEND", b""))


sheet = np.full((CELL * GRID, CELL * GRID, 4), 255, np.uint8)
sheet[..., 3] = 0
for i, m in enumerate(CELLS):
    a = m.astype(np.float64).reshape(CELL, FINE, CELL, FINE).mean(axis=(1, 3))
    y, x = i // GRID * CELL, i % GRID * CELL
    sheet[y:y + CELL, x:x + CELL, 3] = np.round(a * 255)
os.makedirs(OUT, exist_ok=True)
png("shapes.png", sheet)
print("UI", len(CELLS), "cells")


# ------------------------------------------------------------- things to buy, in colour: goods.png, eight to a row
# NLPaint.cpp calls them by number, see FGood and FUpgrade in Shops.cpp.
def grow(m, r):
    out, steps = m.copy(), max(1, round(r * N / 2))
    for a in np.arange(16) * np.pi / 8:
        for k in (steps, steps * 3 // 5):
            out |= np.roll(m, (round(np.sin(a) * k), round(np.cos(a) * k)), (0, 1))
    return out


def good(*layers):
    """Each layer is a shape and a colour. A dark edge goes round the whole, and light falls from the top left."""
    whole = np.any([m for m, _ in layers], axis=0)
    a = np.zeros((N, N, 4))
    a[grow(whole, .05)] = (*[c / 255 for c in (0x1C, 0x15, 0x26)], 1)
    for m, colour in layers:
        rgb = np.array([int(colour[i:i + 2], 16) for i in (0, 2, 4)]) / 255
        light = np.clip(1.04 - .16 * (X + Y) / 2, 0, 1.2)[..., None]
        a[m] = np.concatenate([np.clip(rgb * light, 0, 1), np.ones((N, N, 1))], axis=2)[m]
    return a


def cup(body, foam, extra=()):
    glass = shape([(-.44, -.42), (.44, -.42), (.34, .78), (-.34, .78)], .05)
    return good((bar(.10, -.40, .26, -.88, .05), "EF5F47"), (glass, "DCEBF0"), (glass & (Y > -.22) & (np.abs(X) < .42), body), (glass & (Y > -.22) & (Y < -.02), foam), *extra, (box(-.52, -.52, .52, -.38, .05), "FFF3DF"), (bar(-.30, -.10, -.25, .56, .035), "FFFFFF"))


def can(body, band, mark):
    return good((box(-.40, -.72, .40, .76, .14), body), (box(-.40, -.30, .40, .36, .02), band), (box(-.34, -.80, .34, -.64, .06), "C9D2D8"), (box(-.34, .68, .34, .82, .06), "C9D2D8"), mark, (bar(-.28, -.50, -.28, .54, .04), "FFFFFF"))


def paw_of(x, y, s):
    return oval(x, y + .16 * s, .30 * s, .25 * s) | disc(x - .32 * s, y - .10 * s, .11 * s) | disc(x - .12 * s, y - .28 * s, .12 * s) | disc(x + .12 * s, y - .28 * s, .12 * s) | disc(x + .32 * s, y - .10 * s, .11 * s)


def ice(x, y, turn):
    c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
    return np.maximum(np.abs((X - x) * c + (Y - y) * s), np.abs((Y - y) * c - (X - x) * s)) < .13


def record():
    return good((disc(0, 0, .82), "2A2233"), (np.any([ring(0, 0, r, .012) for r in (.70, .60, .50, .42)], axis=0), "4A3F58"), (disc(0, 0, .30), "EF5F47"), (disc(0, 0, .22), "F9BC45"), (disc(0, 0, .05), "1C1526"))


bottle = shape([(-.22, -.80), (.22, -.80), (.22, -.52), (.38, -.26), (.38, .80), (-.38, .80), (-.38, -.26), (-.22, -.52)], .05)
fishy = oval(-.10, 0, .60, .32) | shape([(.40, 0), (.84, -.32), (.76, 0), (.84, .32)], .04)
fist = disc(0, .10, .52) | disc(-.40, -.30, .20) | disc(-.14, -.46, .21) | disc(.16, -.46, .21) | disc(.42, -.28, .20)
GOODS = [
    cup("5A3420", "8A5A38", [(ice(-.16, .12, 20), "B58A6A"), (ice(.14, .02, -15), "B58A6A")]),  # Iced americano
    cup("8DB255", "F4F0DA"),  # Matcha latte
    good((bar(.30, -.30, .74, -.86, .04), "B07B4E"), (bar(.16, -.30, .52, -.90, .04), "B07B4E"), (oval(0, -.06, .78, .26), "FBEBD0"), (oval(0, -.10, .68, .20), "C8321E"),
         (bar(-.44, -.16, -.10, -.06, .075) | bar(-.02, -.20, .34, -.14, .075) | bar(.02, -.02, .40, -.04, .075), "F07A50"), ((np.hypot(X / .78, (Y + .02) / .72) < 1) & (Y > .02), "F5D9B0"), (box(-.32, .62, .32, .74, .04), "E0B98A")),  # Tteokbokki
    good((bottle, "F6FAFB"), (bottle & (Y > -.40), "FFFFFF"), (box(-.38, .02, .38, .46, .02), "5C9CCB"), (paw_of(0, .22, .52), "FFFFFF"), (box(-.27, -.92, .27, -.74, .05), "5C9CCB")),  # Pint of milk
    good((shape([(-.42, -.36), (.42, -.36), (.42, .80), (-.42, .80)], .04), "F7A8B8"), (shape([(-.42, -.36), (.42, -.36), (.24, -.70), (-.24, -.70)], .04), "FFF3DF"), (box(-.26, -.86, .26, -.68, .03), "F7A8B8"),
         (drop(0, .16, .25, 0, .62), "E23F55"), (shape([(-.18, -.04), (0, -.20), (.18, -.04), (0, .04)], .03), "6FA84E"), (disc(-.10, .16, .03) | disc(.10, .14, .03) | disc(0, .30, .03), "FFE9A8")),  # Strawberry milk
    can("6B4028", "F9BC45", (oval(0, .03, .20, .26, 30) & ~bar(-.10, .20, .10, -.14, .03), "4A2A18")),  # Canned coffee
    good((shape([(0, -.66), (.72, .60), (-.72, .60)], .16), "FFFDF6"), (box(-.36, .10, .36, .78, .03), "24402F"), (disc(0, -.20, .13), "F0987A")),  # Rice ball
    good((bar(0, -.94, 0, .94, .045), "C99A62"), (bar(-.34, -.56, .34, -.62, .17), "F2C98A"), (bar(-.34, -.10, .34, -.16, .17), "E9B66E"), (bar(-.34, .36, .34, .30, .17), "F2C98A")),  # Fish cake skewer
    good((bar(-.52, .42, .52, -.42, .24), "F08A78"), (bar(-.36, .40, .52, -.32, .05), "F9B8A8"), (disc(-.70, .57, .12) | disc(.70, -.57, .12), "D9A441")),  # Fish sausage
    good((shape([(-.46, 0), (-.90, -.30), (-.90, .30)], .04) | shape([(.46, 0), (.90, -.30), (.90, .30)], .04), "F9BC45"), (disc(0, 0, .46), "EF5F47"), (bar(-.28, .30, .10, -.40, .07) | bar(-.02, .40, .34, -.24, .07), "FFF3DF")),  # Candy
    can("9AA3AC", "E9E4D8", (arc(0, -.06, .15, .055, 270, 490) | bar(0, .10, 0, .14, .055) | disc(0, .26, .06), "1C1526")),  # Mystery can
    good((box(-.58, -.80, .58, .80, .05), "FFF8E8"), (np.any([bar(-.44, y, .44, y, .014) for y in (-.52, -.40, -.28, .12, .24, .36)], axis=0), "8A7C92"), (disc(-.22, -.30, .09) | disc(.20, -.42, .09) | disc(-.02, .34, .09) | bar(-.14, -.30, -.14, -.62, .03) | bar(.28, -.42, .28, -.72, .03) | bar(.06, .34, .06, .02, .03), "1C1526")),  # Sheet music
    good((disc(-.32, .28, .40), "5C9CCB"), (disc(.40, .34, .34), "EF5F47"), (disc(.06, -.36, .38), "83D6BF"), (arc(-.32, .28, .20, .06, 20, 200) | arc(.06, -.36, .18, .06, 200, 380) | arc(.40, .34, .16, .05, 90, 270), "FFF3DF"), (disc(-.46, .10, .06) | disc(-.08, -.52, .06) | disc(.28, .20, .05), "FFFFFF")),  # Marbles
    good((CELLS[33], "B98757"), (disc(0, .06, .46), "D8A670"), (arc(0, .06, .28, .04, 30, 260) | arc(.06, .10, .14, .035, 180, 420), "8A5A38")),  # Hairballs
    good((disc(0, .10, .66), "EF5F47"), (arc(-.10, .20, .46, .04, 300, 440) | arc(.10, .02, .40, .04, 120, 260) | arc(0, .10, .22, .04, 20, 200), "B8382A"), (bar(.36, -.48, .56, -.74, .05), "C99A62"), (disc(.62, -.80, .13), "F9BC45"), (disc(.62, -.80, .06), "FFFFFF")),  # Yarn bombs
    good((path([(-.52, -.74), (-.30, -.10), (0, .16), (.30, -.10), (.52, -.74)], .13) | bar(0, .10, 0, .82, .14), "A66A3C"), (path([(-.52, -.66), (0, -.16), (.52, -.66)], .045), "EF5F47"), (box(-.14, -.26, .14, -.04, .05), "5A3420")),  # Slingshot
    good((bar(-.60, .56, .22, -.26, .17), "5C5470"), (bar(-.42, .22, -.30, .10, .05), "EF5F47"), (bar(.16, -.20, .30, -.34, .15), "C9D2D8"), (disc(.60, -.64, .20), "FF5A4A"), (disc(.60, -.64, .10), "FFFFFF")),  # Laser pointer
    good((np.any([shape([(x - .13, -.10), (x + .13, -.10), (x + .20, .30), (x - .04, .84)], .05) for x in (-.50, 0, .50)], axis=0), "E8EEF2"), (box(-.76, -.62, .76, -.04, .20), "E08A3C"), (bar(-.56, -.44, .30, -.44, .05), "F7B878")),  # Sharper claws
    good((fist, "E08A3C"), (oval(0, .22, .26, .21), "F58BA5"), (bar(-.82, -.68, -.68, -.54, .05) | bar(.82, -.68, .68, -.54, .05) | bar(0, -.86, 0, -.80, .05), "F9BC45")),  # Heavy paws
    good((shape([(-.36, -.50), (.06, -.50), (.12, .12), (.70, .30), (.74, .56), (-.36, .56)], .08), "2E9E95"), (box(-.44, .50, .80, .68, .05), "FFF3DF"), (shape([(-.36, -.30), (-.90, -.52), (-.74, -.16), (-.86, .06), (-.36, .06)], .03), "F9BC45")),  # Quick feet
    good((np.abs(np.hypot(X / .70, (Y + .14) / .50) - 1) < .22, "8A3B4B"), (disc(0, .52, .24), "F9BC45"), (bar(-.12, .56, .12, .56, .03) | disc(0, .64, .05), "7A5210")),  # Padded collar
    good((box(-.62, -.40, .62, .74, .16), "5C8FC4"), (oval(-.20, -.50, .30, .20, -20) | disc(.26, -.52, .20), "F0987A"), (box(-.62, -.20, .62, .74, .16), "6FA0D2"), (path([(-.50, -.08), (.50, -.08)], .02), "FFF3DF"), (paw_of(0, .30, .56), "FFF3DF")),  # Pocket snacks
    good(((np.abs(np.hypot(X / .74, Y / .46) - 1) < .20), "EF5F47"), ((np.abs(np.hypot(X / .74, (Y + .04) / .46) - 1) < .05), "F9A08F")),  # Rubber band
    good((disc(-.12, .20, .56), "3A3346"), (box(-.02, -.50, .30, -.22, .05), "5C5470"), (path([(.16, -.48), (.30, -.72), (.56, -.66)], .05), "C99A62"), (disc(.68, -.62, .17), "F9BC45"), (disc(.68, -.62, .08), "FFFFFF"), (disc(-.34, -.02, .10), "8A7C9C")),  # Bigger bang
    good((drop(0, .26, .56, 0, .86), "B98757"), (bar(-.26, -.30, .26, -.30, .08), "EF5F47"), (paw_of(0, .30, .62), "FBEBD0")),  # Bigger pouch
    record(),
    good((fishy, "7FB2D0"), (fishy & (Y > .06), "DCEBF0"), (disc(-.44, -.06, .07), "1C1526"), (arc(-.18, 0, .20, .025, 50, 130), "4A7F9E")),  # A fish
    good((CELLS[6], "EF5F47"), (paw_of(0, .02, .66), "FFF3DF")),  # A spare life
    good((box(-.74, -.20, .74, .74, .08), "F58BA5"), (box(-.84, -.42, .84, -.12, .08), "F7A8B8"), (box(-.12, -.42, .12, .74, .02), "F9BC45"), (arc(-.22, -.58, .20, .07, 180, 450) | arc(.22, -.58, .20, .07, 270, 540), "F9BC45")),  # Something kept
]
SIDE = 192
goods = np.zeros((SIDE * 4, SIDE * GRID, 4), np.uint8)
for i, a in enumerate(GOODS):
    q = np.concatenate([a[..., :3] * a[..., 3:], a[..., 3:]], axis=2).reshape(SIDE, N // SIDE, SIDE, N // SIDE, 4).mean(axis=(1, 3))
    q[..., :3] /= np.maximum(q[..., 3:], 1e-6)  # Clear pixels must not darken the edge
    y, x = i // GRID * SIDE, i % GRID * SIDE
    goods[y:y + SIDE, x:x + SIDE] = np.round(np.clip(q, 0, 1) * 255)
png("goods.png", goods)
print("goods", len(GOODS))
