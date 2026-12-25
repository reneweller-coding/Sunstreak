"""Writes data/landmarks/96-towers-asia.txt, the ordinary high-rises of the lands of Asia.

    py -3 tools/towers/make_towers_asia.py            writes the file of the game
    py -3 tools/towers/make_towers_asia.py OUT.txt    writes to another file

None of them copies a known building. kit.py holds the helpers. Change a tower here and not in the text file.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True

from kit import *

DARK = "3A4650"
STEEL = "8A9098"
PALE = "E8E6E0"

HEAD = """# The ordinary high-rises of the lands of Asia (data/architecture.txt says where they stand; the rules of the language
# are in 00-language.txt). A: walls, B: roofs and accents, C: the windows' light. Below 4.2 m the front (+x) is plain.
# Written by tools/towers/make_towers_asia.py: change a tower there, not here."""


def win(rows, storey, hx, hz, spacing=3.0, ww=1.7, wh=1.8, lit=0.13, wall="A", y0=5.4, x=0.0, z=0.0, faces=ALL,
        col=GLASSY):
    """a wall of windows on the given faces"""
    grid(y0, rows, storey, hx, hz, spacing, ww, wh, lit, x=x, z=z, faces=faces, wall=wall, col=col)


def base(hx, hz, col, x=0.0, z=0.0, h=4.8):
    """the foot of a tower: a plinth a little wider than the shaft, plain towards the road"""
    block(0, h, hx + 0.02, hz + 0.3, col, x, z)


def parapet(y, hx, hz, col, x=0.0, z=0.0):
    block(y, y + 0.7, hx + 0.15, hz + 0.15, col, x, z)


def post(x, y0, y1, z, col, r=0.22):
    block(y0, y1, r, r, col, x, z)


def frame(y, h, hx, hz, col, x=0.0, z=0.0, across=1):
    """an open frame on a roof: posts and a ring of beams"""
    zs = [-hz + 2 * hz * i / (across + 1) for i in range(across + 2)]
    for zz in zs:
        for sx in (-1, 1):
            post(x + sx * hx, y, y + h, z + zz, col)
    for sx in (-1, 1):
        block(y + h, y + h + 0.5, 0.3, hz + 0.3, col, x + sx * hx, z)
    for zz in zs:
        block(y + h + 0.05, y + h + 0.45, hx, 0.22, col, x, z + zz)


def balcony(s, x, z, half, out, y, storey, rows, col, h=1.0):
    """the fronts of a stack of balconies, chamfered in plan, on the face at x looking to s (1 or -1)"""
    a, b, c, d = z - half, z - half * 0.55, z + half * 0.55, z + half
    x0, x1 = x * s, (x + out) * s
    for p, q in (((x0, a), (x1, b)), ((x1, b), (x1, c)), ((x1, c), (x0, d))):
        p, q = (p, q) if s > 0 else (q, p)
        line("repeat", rows, 0, storey, 0)
        line("quad", q[0], y, q[1], p[0], y, p[1], p[0], y + h, p[1], q[0], y + h, q[1], col)


def china():
    shape("TWR_CN_PAIR", "Two slender towers of flats joined by their stair core, under one open frame of concrete on the",
          "roof, as the new quarters of China are built.")
    block(0, 4.8, 5.2, 11.2, "A:0.72")
    for z in (-6.4, 6.4):
        block(4.8, 60, 4.8, 4.4, "A", 0, z)
        win(18, 3.0, 4.8, 4.4, spacing=2.6, ww=1.6, wh=1.7, lit=0.14, z=z, faces=("+x", "-x"))
        win(18, 3.0, 4.8, 4.4, spacing=4.0, ww=1.5, wh=1.7, lit=0.14, z=z,
            faces=("+z",) if z > 0 else ("-z",))
        face("+x", 4.95, z - 0.45, z + 0.45, 4.8, 60, "B")
        face("-x", -4.95, z - 0.45, z + 0.45, 4.8, 60, "B")
        parapet(60, 4.8, 4.4, "B", 0, z)
        block(60, 62.6, 2.0, 2.0, "A:0.9", 0, z)
    block(4.8, 56, 2.4, 2.1, "A:0.8")
    for f, s in (("+x", 1), ("-x", -1)):
        face(f, 2.45 * s, -0.7, 0.7, 6, 55, "4A6478", "glass")
    frame(60.7, 4.4, 4.4, 10.4, "A:0.95", across=3)

    shape("TWR_CN_BRICK_SLAB", "A broad slab of brick-red tiles with white frames round the windows and raised stair",
          "towers under small roofs: the flats of the northern cities.")
    brick = "A8553E"
    base(5, 13, "8E8A84")
    block(4.8, 39, 5, 13, brick)
    for f, s in (("+x", 1), ("-x", -1)):
        for i in range(8):
            z = -11.7 + i * 3.35
            face(f, 5.03 * s, z - 0.95, z + 0.95, 5.2, 38.4, "E8E2D4")
    for f, s in (("+z", 1), ("-z", -1)):
        for x in (-2.4, 2.4):
            face(f, 13.03 * s, x - 0.9, x + 0.9, 5.2, 38.4, "E8E2D4")
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 5, 13, 0.06)
        us = [-11.7 + i * 3.35 for i in range(8)] if f[1] == "x" else [-2.4, 2.4]
        for u in us:
            face(f, at, u - 0.68, u + 0.68, 5.6, 38.0, GLASSY, "glass")
        top, v0, v1 = plane(f, 0, 0, 5, 13, 0.1)
        face(f, top, v0 + 0.02, v1 - 0.02, 7.4, 8.6, brick, rep=(11, 0, 3.0, 0))
        mid, _, _ = plane(f, 0, 0, 5, 13, 0.085)
        if f != "-x":
            for u, r in random.sample([(u, r) for u in us for r in range(11)], len(us) * 2):
                face(f, mid, u - 0.65, u + 0.65, 5.6 + 3.0 * r, 7.4 + 3.0 * r, "C", "lit")
    parapet(39, 5, 13, "E8E2D4")
    for z in (-8.5, 0.0, 8.5):
        block(39.7, 43, 3.6, 2.2, brick, 0, z)
        for f, s in (("+x", 1), ("-x", -1)):
            face(f, 3.65 * s, z - 0.6, z + 0.6, 40.4, 42.2, GLASSY, "glass")
        line("hip", 0, 43, z, 3.6, 2.2, 1.6, 0.4, "B")

    shape("TWR_CN_HAT_OFFICE", "An office of the nineties: a broad shaft, a narrower one on it, and over that a flat roof",
          "on posts like a hat.")
    block(0, 5, 7.2, 10.4, "7C7670")
    block(5, 42, 6.8, 9.6, "A")
    block(42, 58, 5.2, 7.4, "A")
    for y0, y1, hx, hz in ((5.6, 41, 6.8, 9.6), (43, 57, 5.2, 7.4)):
        bands(y0, y1, 3.5, 2.0, hx, hz, "3C5A74", inset=0.8)
        piers(y0 - 0.6, y1 + 1, hx, hz, 4, 0.8, "A:0.9", faces=ALL)
        lights(y0, y1, 3.5, 2.0, hx, hz, int((y1 - y0) * 0.8), w=(1.6, 3.2))
    parapet(42, 6.8, 9.6, "A:0.82")
    parapet(58, 5.2, 7.4, "A:0.82")
    for sx in (-1, 1):
        for sz in (-1, 0, 1):
            post(sx * 4.2, 58.7, 62, sz * 6.2, "A:0.9", 0.35)
    block(62, 63.2, 7.4, 10, "B")
    block(63.2, 64, 6.2, 8.6, "B:0.8")
    block(64, 67, 2.4, 3, "A")
    aerial(0, 67, 0, 9, 0.16)

    shape("TWR_CN_WHITE_TILE", "A block of white tiles with blue glass down the middle of every side and a stepped top under",
          "a blue pyramid, as the nineties built them.")
    white, blue = "E6E8E4", "2F6A9C"
    base(7, 7, "9A948C")
    block(4.8, 46, 7, 7, white)
    win(13, 3.1, 7, 7, spacing=2.6, ww=1.3, wh=1.5, lit=0.12, wall=white, col="3A5A78")
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 7, 7, 0.16)
        face(f, at, -2.1, 2.1, 5.4, 49.5, blue, "glass")
        top = plane(f, 0, 0, 7, 7, 0.2)[0]
        face(f, top, -2.1, 2.1, 8.0, 8.3, white, rep=(13, 0, 3.1, 0))
        lit = plane(f, 0, 0, 7, 7, 0.19)[0]
        if f != "-x":
            for r in random.sample(range(13), 4):
                face(f, lit, -1.9, 0.0 if r % 2 else 1.9, 6.0 + 3.1 * r, 7.8 + 3.1 * r, "C", "lit")
    parapet(46, 7, 7, "B")
    block(46.7, 50, 5, 5, white)
    block(50, 50.6, 5.3, 5.3, "B")
    block(50.6, 53, 3.4, 3.4, white)
    line("hip", 0, 53, 0, 3.4, 3.4, 4.6, 0.3, blue)
    aerial(0, 57.4, 0, 8, 0.12)

    shape("TWR_CN_BALCONY", "A slab of flats with rounded balconies storey on storey, a round stair drum at one end and a",
          "curved sunshade frame on the roof.")
    base(5, 11.5, "8C8680")
    block(4.8, 49, 5, 11.5, "A")
    win(14, 3.1, 5, 11.5, spacing=3.1, ww=1.5, wh=1.7, lit=0.13)
    for f, s in (("+x", 1), ("-x", -1)):
        for z in (-7.0, 0.0, 7.0):
            if f == "-x" and z == 0.0:
                continue
            balcony(s, 5.1, z, 2.2, 1.2, 5.2, 3.1, 14, "B")
    parapet(49, 5, 11.5, "B:0.85")
    block(4.8, 52, 2.6, 1.6, "A:0.88", 0, 12.6)
    face("+z", 14.25, -0.8, 0.8, 6, 50, "4A6A80", "glass")
    for x in (-3.5, 3.5):
        for z in (-9, 9):
            post(x, 49.7, 52.2, z, PALE, 0.18)
        line("tube", x, 52.2, -9.5, x, 54.0, -3, 0.25, 4, PALE)
        line("tube", x, 54.0, -3, x, 54.0, 3, 0.25, 4, PALE)
        line("tube", x, 54.0, 3, x, 52.2, 9.5, 0.25, 4, PALE)
        post(x, 52.2, 53.9, -3, PALE, 0.15)
        post(x, 52.2, 53.9, 3, PALE, 0.15)
    for z in (-3, 3):
        block(53.85, 54.15, 3.5, 0.18, PALE, 0, z)

    shape("TWR_CN_GABLE", "A square tower of flats whose top is a small house: a storey set back under a tiled roof with",
          "wide eaves, and low roofs over the two wings.")
    base(5.5, 9.5, "847E78")
    block(4.8, 47, 5.5, 5.5, "A")
    win(13, 3.2, 5.5, 5.5, spacing=2.9, ww=1.6, wh=1.8, lit=0.15, faces=("+x", "-x"))
    for z in (-7.4, 7.4):
        block(4.8, 40.5, 4.2, 2.0, "A:0.9", 0, z)
        win(11, 3.2, 4.2, 2.0, spacing=2.8, ww=1.4, wh=1.8, lit=0.15, wall="A:0.9", z=z,
            faces=("+x", "-x", "+z" if z > 0 else "-z"))
        block(40.5, 41.1, 4.6, 2.3, "B:0.8", 0, z)
        line("hip", 0, 41.1, z, 4.2, 2.0, 2.0, 0.6, "B")
    for y in (17.9, 30.7):
        block(y, y + 0.45, 5.75, 5.75, "B:0.85")
    block(47, 48, 6.3, 6.3, "B:0.8")
    block(48, 52, 3.8, 3.8, "A")
    for f, s in (("+x", 1), ("-x", -1), ("+z", 1), ("-z", -1)):
        face(f, 3.86 * s, -2.6, 2.6, 49, 51.2, GLASSY, "glass")
    face("+x", 3.9, -2.4, -0.4, 49.2, 51.0, "C", "lit")
    line("hip", 0, 52, 0, 3.8, 3.8, 3.8, 1.6, "B")
    block(55.6, 57.2, 0.2, 0.2, "B:0.7")

    shape("TWR_CN_DRUM_HOTEL", "A wide hotel with a round turning restaurant standing high on its lift tower.")
    base(6, 12, "7A746C")
    block(4.8, 44, 6, 12, "A")
    win(12, 3.2, 6, 12, spacing=2.7, ww=1.7, wh=1.8, lit=0.18)
    parapet(44, 6, 12, "B")
    block(44.7, 47, 4.5, 9, "A:0.9")
    block(47, 52, 2.6, 2.6, "A:0.85")
    face("+x", 2.66, -1.0, 1.0, 45, 51.5, "4A6478", "glass")
    line("cyl", 0, 52, 0, 3.0, 6.6, 1.8, 12, "A:0.9")
    line("cyl", 0, 53.8, 0, 6.6, 6.6, 2.6, 12, "FFD890", "lit")
    line("cyl", 0, 56.4, 0, 7.0, 7.0, 0.6, 12, "B")
    line("cyl", 0, 57.0, 0, 6.0, 2.0, 2.0, 12, "B:0.85")
    line("ring", 12, 6.62, 15)
    line("box", 0, 55.1, 0, 0.12, 1.3, 0.12, "A:0.9")
    aerial(0, 58.8, 0, 9, 0.18)

    shape("TWR_CN_SOUTH_SLIM", "A slender tower of the south coast: bay windows and deep balconies, roof gardens and an",
          "arched crown that lets the sea wind through.")
    base(5.4, 7.6, "8A847C")
    block(4.8, 66, 4.4, 6.4, "A")
    win(20, 3.0, 4.4, 6.4, spacing=3.0, ww=1.5, wh=1.8, lit=0.1, col="2E5A58")
    for z in (-4.9, 4.9):
        for f, s in (("+x", 1), ("-x", -1)):
            block(4.8, 63, 0.6, 1.35, "A:0.92", 5.0 * s, z)
            face(f, 5.65 * s, z - 1.0, z + 1.0, 6.0, 7.9, "2E5A58", "glass", rep=(19, 0, 3.0, 0))
            for r in random.sample(range(19), 4):
                face(f, 5.68 * s, z - 1.0, z + 1.0, 6.0 + 3 * r, 7.9 + 3 * r, "C", "lit")
    for f, s in (("+z", 1), ("-z", -1)):
        face(f, 6.46 * s, -2.4, 2.4, 4.9, 5.7, "B", rep=(20, 0, 3.0, 0))
    parapet(66, 4.4, 6.4, "B")
    for x, z in ((-2.6, -4),):
        line("blob", x, 67.6, z, 1.1, 1.0, 1.1, "4E8040", "leafy")
    for z in (-5.6, 5.6):
        for x in (-3.6, 3.6):
            post(x, 66.7, 71, z, "A", 0.3)
        line("arch", 0, 71, z, 7.2, 3.6, 0.3, 6, "A")
    for x in (-3.6, 3.6):
        block(70.7, 71.3, 0.25, 5.6, "A", x, 0)

    shape("TWR_CN_NW_SOLAR", "A sturdy slab of the dry north-west: ochre walls, small deep windows and rows of solar water",
          "heaters on the flat roof.")
    base(5, 12, "9A8064")
    block(4.8, 36, 5, 12, "A")
    win(10, 3.1, 5, 12, spacing=2.9, ww=1.2, wh=1.6, lit=0.14)
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 5, 12, 0.14)
        face(f, at, u0 + 0.02, u1 - 0.02, 16.3, 17.0, "B")
        face(f, at, u0 + 0.02, u1 - 0.02, 34.6, 35.3, "B")
    parapet(36, 5, 12, "A:0.82")
    block(36.7, 39.8, 3, 2.4, "A", 0, -8.4)
    block(39.8, 40.3, 3.3, 2.7, "B", 0, -8.4)
    for k in range(5):
        z = -4.4 + 3.4 * k
        for x in (-2.0, 2.4):
            post(x - 0.6, 36.7, 38.3, z - 0.9, STEEL, 0.08)
            post(x - 0.6, 36.7, 38.3, z + 0.9, STEEL, 0.08)
            line("quad", x + 1.2, 36.75, z - 1.1, x - 0.6, 38.2, z - 1.1, x - 0.6, 38.2, z + 1.1, x + 1.2, 36.75,
                 z + 1.1, "28344A", "shiny")
            line("tube", x - 0.7, 38.45, z - 1.2, x - 0.7, 38.45, z + 1.2, 0.38, 6, "D8DCE0", "shiny")


def india():
    shape("TWR_IN_NORTH", "Flats of the north-west: cream walls banded with red sandstone, two wings, deep balconies and",
          "black water tanks on the roof.")
    red, cream = "A85A44", "E4CFA8"
    base(5.2, 11, red)
    for z in (-6.2, 6.2):
        block(4.8, 40, 5, 4.4, "A", 0, z)
        win(11, 3.1, 5, 4.4, spacing=2.8, ww=1.3, wh=1.8, lit=0.14, z=z, faces=("+x", "-x", "+z" if z > 0 else "-z"))
        for s in (1, -1):
            balcony(s, 5.05, z, 2.6, 1.0, 5.1, 3.1, 11, "B", 1.1)
        parapet(40, 5, 4.4, "B", 0, z)
        for x in (-2, 2):
            post(x, 40.7, 41.9, z, "6A6660", 0.5)
            line("cyl", x, 41.9, z, 1.1, 1.1, 1.8, 8, "26262A")
    block(4.8, 43, 3.0, 1.9, "B")
    for f, s in (("+x", 1), ("-x", -1)):
        face(f, 3.06 * s, -0.6, 0.6, 6, 42, GLASSY, "glass")
    block(43, 43.5, 3.6, 2.5, cream)
    for x in (-2.4, 2.4):
        for z in (-1.4, 1.4):
            post(x, 43.5, 46, z, cream, 0.18)
    block(46, 46.4, 3.2, 2.2, cream)
    line("dome", 0, 46.4, 0, 1.9, 1.7, "B")

    shape("TWR_IN_PLAIN", "An office of the Ganges plain in bare and painted concrete: a sunshade slab round every floor,",
          "upright fins and a water tower on the roof.")
    base(6, 10, "8A8078")
    block(4.8, 36, 5.6, 9.6, "A:0.9")
    bands(5.8, 35, 3.3, 2.0, 5.6, 9.6, DARK, inset=0.4)
    lights(5.8, 35, 3.3, 2.0, 5.6, 9.6, 30)
    for k in range(9):
        block(8.3 + 3.3 * k, 8.65 + 3.3 * k, 6.5, 10.5, "A")
    piers(4.8, 37.4, 5.6, 9.6, 6, 0.4, "B", faces=ALL, off=0.95)
    block(36, 37.6, 6.6, 10.6, "A")
    block(37.6, 41, 2.6, 3, "A:0.92", 0, -4)
    for x in (-1.8, 1.8):
        for z in (3.2, 6.4):
            post(x, 37.6, 41, z, "A:0.8", 0.25)
    block(41, 44, 2.4, 2.2, "B", 0, 4.8)
    aerial(0, 41, -4, 8, 0.14)

    shape("TWR_IN_SOUTH", "A white tower of flats of the south with rounded balconies at the corners, a coloured upright and",
          "a shady pergola on top.")
    base(5.4, 9, "9C968C")
    block(4.8, 46, 5, 8, "A")
    win(13, 3.1, 5, 8, spacing=3.1, ww=1.5, wh=1.8, lit=0.13)
    for side in (1, -1):
        for z in (-6.4, 6.4):
            balcony(side, 5.05, z, 2.3, 1.5, 5.0, 3.1, 13, "A:0.92", 1.1)
    for f, s in (("+x", 1), ("-x", -1)):
        face(f, 5.16 * s, -0.8, 0.8, 4.8, 49, "B")
    parapet(46, 5, 8, "B")
    block(46.7, 50, 2.4, 2.4, "A", 0, -4.5)
    for x in (-4, 4):
        for z in (0, 3.4, 6.8):
            post(x, 46.7, 49.6, z, PALE, 0.2)
    for k in range(9):
        block(49.6, 49.9, 4.5, 0.18, PALE, 0, -0.2 + 0.9 * k)
    for x in (-4, 4):
        block(49.3, 49.6, 0.2, 3.9, PALE, x, 3.4)
    line("blob", 0, 47.6, 3.4, 1.1, 1.0, 1.1, "4E8040", "leafy")

    shape("TWR_IN_EAST", "An older block of the east: ochre walls, long shaded verandas, green shutters, a stair house and",
          "round tanks on the flat roof.")
    green = "3C6E50"
    base(5.4, 11.5, "9A5A44")
    block(4.8, 31, 5, 11.5, "A")
    for f, s in (("+x", 1), ("-x", -1)):
        face(f, 5.04 * s, -10.6, 3.0, 5.6, 7.9, "4A4038", rep=(8, 0, 3.2, 0))
        face(f, 5.9 * s, -10.8, 3.2, 5.0, 6.1, "B", rep=(8, 0, 3.2, 0))
        line("repeat", 8, 0, 3.2, 0)
        line("box", 5.45 * s, 4.95, -3.8, 0.55, 0.14, 7.1, "A:0.85")
        for z in (-10.8, -6.2, -1.6, 3.2):
            post(5.85 * s, 4.8, 30.6, z, "E8DCC0", 0.14)
        for z in (6.0, 9.2):
            face(f, 5.05 * s, z - 0.6, z + 0.6, 5.8, 7.8, GLASSY, "glass", rep=(8, 0, 3.2, 0))
            for off in (-0.95, 0.95):
                face(f, 5.09 * s, z + off - 0.3, z + off + 0.3, 5.8, 7.8, green, rep=(8, 0, 3.2, 0))
        for z, r in ((-8.5, 1), (-3.9, 4), (0.7, 2), (-8.5, 6), (6.0, 3), (9.2, 5), (0.7, 7)):
            face(f, 5.08 * s, z - 0.55, z + 0.55, 5.9 + 3.2 * r, 7.7 + 3.2 * r, "C", "lit")
    win(8, 3.2, 5, 11.5, spacing=3.0, ww=1.2, wh=1.9, lit=0.15, faces=("+z", "-z"), col=green)
    parapet(31, 5, 11.5, "B")
    block(31.7, 35, 2.8, 2.6, "A", 0, 6)
    block(35, 35.4, 3.1, 2.9, "B", 0, 6)
    for z in (-7, -2.5):
        post(0, 31.7, 33, z, "6A6660", 0.7)
        line("cyl", 0, 33, z, 1.5, 1.5, 2.2, 10, "B:0.6")


def japan_korea():
    shape("TWR_JP_TILE", "A block of tiled flats of Japan: balconies along the front, an open corridor behind and a top",
          "that steps back for the neighbours' daylight.")
    base(5, 10, "6A625C")
    block(4.8, 30, 5, 10, "A")
    block(30, 36, 5, 7, "A", 0, -3)
    block(36, 42, 4, 5, "A", -1, -5)
    for y0, n, hz, z, x in ((5.2, 8, 10, 0, 5.0), (30.6, 2, 7, -3, 5.0)):
        face("+x", x + 0.04, z - hz + 0.3, z + hz - 0.3, y0 + 0.2, y0 + 2.5, "3C4248", rep=(n, 0, 3.0, 0))
        line("repeat", n, 0, 3.0, 0)
        line("box", x + 0.6, y0 + 0.45, z, 0.6, 0.55, hz - 0.1, "B")
        for r in range(n):
            u = z - hz + 1.0 + random.randrange(int(hz / 1.6)) * 3.0
            face("+x", x + 0.09, u, min(u + 2.0, z + hz - 0.5), y0 + 1.1 + 3 * r, y0 + 2.4 + 3 * r, "C", "lit")
        face("-x", -x - 0.04, z - hz + 0.3, z + hz - 0.3, y0 + 1.0, y0 + 2.4, "3C4248", rep=(n, 0, 3.0, 0))
        line("repeat", n, 0, 3.0, 0)
        line("box", -x - 0.45, y0 + 0.4, z, 0.45, 0.5, hz - 0.1, "A:0.85")
    bands(36.6, 41.5, 3.0, 1.6, 4, 5, x=-1, z=-5, inset=0.6)
    lights(36.6, 41.5, 3.0, 1.6, 4, 5, 4, x=-1, z=-5)
    win(8, 3.0, 5, 10, spacing=3.0, ww=1.1, wh=1.4, lit=0.12, y0=5.8, faces=("+z", "-z"))
    win(2, 3.0, 5, 7, spacing=3.0, ww=1.1, wh=1.4, lit=0.12, y0=31.2, z=-3, faces=("+z", "-z"))
    for hx, hz, x, z, y in ((5, 1.5, 0, 8.5, 30), (5, 1.5, 0, 2.5, 36)):
        line("box", x, y + 0.5, z, hx, 0.5, hz, "A:0.8")
    block(42, 42.6, 4.2, 5.2, "A:0.8", -1, -5)
    line("cyl", -1, 42.6, -6.5, 1.2, 1.2, 1.8, 8, "C8C4BC")
    block(42.6, 44.4, 1.2, 1.4, "8A8884", -1, -3)

    shape("TWR_JP_HOTEL", "A narrow business hotel: row on row of small windows, a dark band down one side and on the roof a",
          "steel rack with an empty lit board.")
    base(4.4, 6, "5A5450")
    block(4.8, 44, 4.4, 6, "A")
    win(14, 2.8, 4.4, 6, spacing=2.0, ww=0.9, wh=1.3, lit=0.3)
    face("+x", 4.56, 3.9, 5.6, 4.8, 45.5, "B")
    face("-x", -4.56, -5.6, -3.9, 4.8, 45.5, "B")
    parapet(44, 4.4, 6, "B")
    block(44.7, 47, 2.4, 2.2, "A:0.9", -1, -3)
    for z in (-1.5, 1.7, 4.9):
        post(3.4, 44.7, 50.5, z, STEEL, 0.12)
        line("tube", 1.2, 44.7, z, 3.4, 49.0, z, 0.1, 3, STEEL)
    block(46.2, 51, 0.15, 3.9, "D8E4EC", 3.6, 1.7)
    for x, f in ((3.79, "+x"), (3.41, "-x")):
        face(f, x, -1.8, 5.2, 46.6, 50.6, "B:1.1", "lit")
        face(f, x + (0.02 if f == "+x" else -0.02), -0.6, 4.0, 47.8, 49.4, "F4F4EC", "lit")
    aerial(-1, 47, -3, 5, 0.1)

    shape("TWR_KR_OFFICETEL", "An office and flats in one of Korea: dark stone with a fine grid of glass, a notch up the front",
          "and a lit frame round the top.")
    base(6, 8.5, "4A4644")
    block(4.8, 56, 6, 8.5, "A")
    win(16, 3.1, 6, 8.5, spacing=2.1, ww=1.5, wh=2.0, lit=0.2, col="3A5668")
    face("+x", 6.16, -1.2, 1.2, 4.8, 57, "B")
    face("-x", -6.16, -1.2, 1.2, 4.8, 57, "B")
    parapet(56, 6, 8.5, "B")
    for x in (-5.6, 5.6):
        for z in (-8.1, 8.1):
            post(x, 56.7, 61, z, "A", 0.4)
    for x in (-5.6, 5.6):
        block(61, 61.7, 0.45, 8.5, "A", x, 0)
        block(60.4, 61, 0.35, 7.7, "F0E0B0", x, 0, "lit")
    for z in (-8.1, 8.1):
        block(61, 61.7, 5.2, 0.45, "A", 0, z)
    block(56.7, 59, 3, 4, "A:0.85")
    aerial(0, 59, 0, 7, 0.12)

    shape("TWR_KR_CROWN", "A tower of flats of Korea in three wings of different height, white with coloured edges and a",
          "curved cap on each.")
    block(0, 4.8, 5.4, 11.4, "8A8680")
    for x, z, hx, hz, n in ((0.6, -7.2, 4.4, 4.0, 17), (-0.6, 0.0, 4.4, 3.4, 21), (0.6, 7.2, 4.4, 4.0, 15)):
        h = 4.8 + 3.0 * n + 0.4
        block(4.8, h, hx, hz, "A", x, z)
        face_list = ("+x", "-x", "+z" if z > 0 else "-z") if z else ("+x", "-x", "+z", "-z")
        win(n, 3.0, hx, hz, spacing=2.7, ww=1.9, wh=1.6, lit=0.13, x=x, z=z, faces=face_list)
        face("+x", x + hx + 0.16, z - hz + 0.05, z - hz + 0.55, 4.8, h, "B")
        face("-x", x - hx - 0.16, z + hz - 0.55, z + hz - 0.05, 4.8, h, "B")
        block(h, h + 0.7, hx + 0.2, hz + 0.2, "B", x, z)
        line("tbox", x, h + 0.7, z, hx - 0.4, hz - 0.4, x, h + 2.4, z, hx - 1.8, hz - 0.8, "A")
        line("tbox", x, h + 2.4, z, hx - 1.8, hz - 0.8, x, h + 3.6, z, 0.5, hz - 2.2, "B")


def south_east():
    shape("TWR_ID_FLATS", "Tall flats of Indonesia: cream walls, terracotta uprights, sunshade ledges and little tiled roofs",
          "on top.")
    terra = "B4603C"
    base(5.2, 11, "8A7A6C")
    block(4.8, 46, 4.8, 11, "A")
    win(13, 3.1, 4.8, 11, spacing=2.7, ww=1.5, wh=1.5, lit=0.13)
    for f, s in (("+x", 1), ("-x", -1)):
        for z in (-9.4, -3.1, 3.1, 9.4):
            block(4.8, 47.5, 0.35, 0.5, terra, 4.95 * s, z)
        face(f, 4.95 * s, -1.6, 1.6, 4.8, 46, "A:0.82")
        face(f, 5.0 * s, -1.0, 1.0, 5.6, 7.6, GLASSY, "glass", rep=(13, 0, 3.1, 0))
    parapet(46, 4.8, 11, "A:0.85")
    for z, h in ((-7.2, 3.0), (0, 4.6), (7.2, 3.0)):
        block(46.7, 46.7 + h, 3.4, 3.0, "A", 0, z)
        for f, s in (("+x", 1), ("-x", -1)):
            face(f, 3.46 * s, z - 1.6, z + 1.6, 47.4, 46.0 + h, GLASSY, "glass")
        line("hip", 0, 46.7 + h, z, 3.4, 3.0, 2.4, 0.9, "B")

    shape("TWR_VN_FLATS", "A tall narrow block of Vietnam in soft colours: balconies with plants, arched top windows and a",
          "columned pavilion on the roof.")
    base(5, 7.5, "8C8478")
    block(4.8, 42, 4.6, 7, "A")
    win(11, 3.3, 4.6, 7, spacing=2.6, ww=1.4, wh=2.2, lit=0.12, faces=("-x", "+z", "-z"), col="2C5A50")
    face("+x", 4.64, -5.8, -1.0, 5.2, 7.9, "3A4038", rep=(11, 0, 3.3, 0))
    face("+x", 4.64, 1.0, 5.8, 5.2, 7.9, "3A4038", rep=(11, 0, 3.3, 0))
    for z in (-3.4, 3.4):
        line("repeat", 11, 0, 3.3, 0)
        line("box", 5.2, 5.3, z, 0.6, 0.5, 2.7, "F0ECE0")
        for r in (0, 2, 3, 6, 8, 10):
            line("box", 5.6, 6.1 + 3.3 * r, z + (1.6 if r % 3 else -1.4), 0.35, 0.4, 0.8, "4A8448")
        for r in random.sample(range(11), 4):
            face("+x", 4.69, z - 1.4, z + 1.4, 6.0 + 3.3 * r, 7.6 + 3.3 * r, "C", "lit")
    for z in (-7.1, -0.0, 7.1):
        face("+x", 4.7, z - 0.3, z + 0.3, 4.8, 42, "F0ECE0")
    parapet(42, 4.6, 7, "F0ECE0")
    block(42.7, 46.5, 3, 4.6, "A")
    for f, s in (("+x", 1), ("-x", -1)):
        for z in (-2.6, 0, 2.6):
            face(f, 3.06 * s, z - 0.7, z + 0.7, 43.2, 45.0, GLASSY, "glass")
            x = 3.07 * s
            line("tri", x, 45.0, z - 0.7 * s, x, 45.9, z, x, 45.0, z + 0.7 * s, GLASSY, "glass")
    block(46.5, 47.1, 3.5, 5.1, "F0ECE0")
    line("hip", 0, 47.1, 0, 3, 4.6, 2.4, 0.4, "B")

    shape("TWR_TH_CONDO", "A white block of flats of Bangkok: balcony floors that shift in and out, dark glass and a steep",
          "roofed pavilion beside the roof pool.")
    base(5, 10.5, "8A8680")
    block(4.8, 58, 4.4, 9, "A")
    win(17, 3.1, 4.4, 9, spacing=2.2, ww=1.8, wh=2.0, lit=0.14, col="30485C")
    for k in range(17):
        z = 2.4 if (k // 2) % 2 else -2.4
        for s in (-1, 1):
            block(4.9 + 3.1 * k, 5.5 + 3.1 * k, 0.6, 6.4, "A", 4.9 * s, z * s)
    for f, s in (("+z", 1), ("-z", -1)):
        face(f, 9.16 * s, -1.0, 1.0, 4.8, 58, "B")
    block(58, 59.2, 5.6, 10, "A")
    face("+x", 5.66, -7.5, 2.0, 58.4, 58.9, "5AC8E0", "lit")
    for x in (-2.2, 2.2):
        for z in (3.4, 7.8):
            post(x, 59.2, 62, z, "A", 0.2)
    block(62, 62.4, 3.0, 2.9, "A", 0, 5.6)
    line("gable", 0, 62.4, 5.6, 2.6, 2.6, 3.4, 0.6, "B", "A")
    block(59.2, 63, 2.4, 2.6, "A:0.9", 0, -5)
    aerial(0, 63, -5, 6, 0.1)

    shape("TWR_PH_CONDO", "A condominium of the Philippines: bright upright panels, small ledges for the air coolers, a tank",
          "and a steel lattice on the roof.")
    base(5.6, 10, "7E766E")
    block(4.8, 48, 5.4, 9.6, "A")
    win(14, 3.0, 5.4, 9.6, spacing=2.4, ww=1.3, wh=1.5, lit=0.16)
    for f, s in (("+x", 1), ("-x", -1)):
        for z, c in ((-7.2, "B"), (-0.1, "B:0.75"), (7.1, "B")):
            block(4.8, 49.5, 0.3, 0.75, c, 5.55 * s, z)
        for z in (-3.6, 3.6):
            face(f, 5.62 * s, z - 0.6, z + 0.6, 4.9, 5.5, "D0CCC4", rep=(14, 0, 3.0, 0))
    for f, s in (("+z", 1), ("-z", -1)):
        face(f, 9.76 * s, -1.0, 1.0, 4.8, 48, "B")
    parapet(48, 5.4, 9.6, "B")
    tank(0, 48.7, -5.5, 1.7)
    block(48.7, 52, 3, 3, "A", 0, 3)
    for x in (-2, 2):
        for z in (1, 5):
            line("tube", x, 52, z, 0, 60, 3, 0.14, 3, "C03C30")
    block(55.8, 56.1, 0.95, 0.95, STEEL, 0, 3)
    aerial(0, 60, 3, 5, 0.12)

    shape("TWR_MY_FLATS", "Flats of Malaysia: pastel storeys with coloured balcony walls, a lift tower in the middle under a",
          "roof whose ridge sweeps up at both ends.")
    base(5, 12, "8A847A")
    for z in (-7.2, 7.2):
        block(4.8, 44, 4.6, 5, "A", 0, z)
        win(12, 3.2, 4.6, 5, spacing=2.4, ww=1.6, wh=1.6, lit=0.13, z=z, faces=("+x", "-x", "+z" if z > 0 else "-z"))
        for f, s in (("+x", 1), ("-x", -1)):
            face(f, 4.75 * s, z - 4.8, z + 4.8, 5.0, 5.55, "B", rep=(12, 0, 3.2, 0))
        parapet(44, 4.6, 5, "B", 0, z)
    block(4.8, 49, 3.6, 2.2, "F0ECE4")
    for f, s in (("+x", 1), ("-x", -1)):
        face(f, 3.66 * s, -0.8, 0.8, 6, 47, "3C6478", "glass")
    block(49, 49.6, 4.4, 5.4, "B:0.8")
    for k in (-1, 1):
        line("tbox", 0, 49.6, 2.7 * k, 4.4, 2.7, 0, 51.8, 2.9 * k, 0.4, 2.9, "B")
        a, b, c = (0, 51.8, 5.6 * k), (0, 53.4, 7.2 * k), (0, 50.0, 5.0 * k)
        line("tri", *a, *b, *c, "B")
        line("tri", *a, *c, *b, "B")


def west():
    shape("TWR_PK_FLATS", "Flats of Pakistan: brick and cream, pointed arches along the top floor, pierced screens up the",
          "stair and tanks on the roof.")
    brick, cream = "A4603E", "E8DCC0"
    base(5.2, 11, brick)
    block(4.8, 36, 5, 11, "A")
    win(9, 3.3, 5, 11, spacing=3.0, ww=1.4, wh=1.9, lit=0.13)
    for f, s in (("+x", 1), ("-x", -1)):
        for z in (-6, 6):
            face(f, 5.16 * s, z - 0.9, z + 0.9, 4.8, 36, brick)
            face(f, 5.2 * s, z - 0.55, z + 0.55, 6.0, 7.2, "5A3424", rep=(18, 0, 1.65, 0))
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 5, 11, 0.18)
        face(f, at, u0 + 0.02, u1 - 0.02, 34.6, 35.4, brick)
    block(36, 40, 5.1, 11.1, cream)
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 5.1, 11.1, 0.06)
        n = int((u1 - u0) / 3.0)
        for i in range(n):
            u = u0 + (u1 - u0) * (i + 0.5) / n
            face(f, at, u - 0.8, u + 0.8, 36.3, 38.2, GLASSY, "glass")
            s = 1 if f in ("+x", "-z") else -1
            a, b = u - 0.8 * s, u + 0.8 * s
            if f[1] == "x":
                line("tri", at, 38.2, a, at, 39.5, u, at, 38.2, b, GLASSY, "glass")
            else:
                line("tri", a, 38.2, at, u, 39.5, at, b, 38.2, at, GLASSY, "glass")
            if i % 3 == 1 and f != "-x":
                face(f, at + (0.03 if f[0] == "+" else -0.03), u - 0.6, u + 0.6, 36.5, 38.0, "C", "lit")
    parapet(40, 5.1, 11.1, brick)
    block(40.7, 44, 2.6, 2.4, cream, 0, 6.5)
    line("dome", 0, 44, 6.5, 1.8, 1.6, "B")
    for z in (-6.5, -1.5):
        post(0, 40.7, 42, z, "6A6660", 0.7)
        line("cyl", 0, 42, z, 1.4, 1.4, 2.2, 8, "2A3A5A")

    shape("TWR_IR_TOWER", "A tower of flats of Iran in pale stone and tan brick: tall narrow windows between stone uprights,",
          "a band of turquoise tile and a set-back top floor.")
    tan, stone, turq = "BC9468", "E4DCCC", "2C98A0"
    base(5.4, 9.5, "8A7460")
    block(4.8, 44, 5.2, 9, tan)
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 5.2, 9, 0.06)
        n = 5 if f[1] == "x" else 3
        step = (u1 - u0) / n
        for i in range(n):
            u = u0 + (i + 0.5) * step
            face(f, at, u - 0.6, u + 0.6, 5.6, 42, GLASSY, "glass")
            face(f, plane(f, 0, 0, 5.2, 9, 0.1)[0], u - 0.6, u + 0.6, 7.6, 8.8, "A", rep=(11, 0, 3.2, 0))
            if f != "-x":
                for r in random.sample(range(11), 2):
                    face(f, plane(f, 0, 0, 5.2, 9, 0.09)[0], u - 0.55, u + 0.55, 5.6 + 3.2 * r, 7.5 + 3.2 * r,
                         "C", "lit")
        piers(4.8, 44, 5.2, 9, n + 1, 0.55, stone, faces=(f,), off=0.2)
    block(44, 45.4, 5.6, 9.4, turq)
    block(45.4, 45.9, 5.9, 9.7, stone)
    block(45.9, 49.4, 3.6, 6.4, "A")
    bands(46.5, 49, 3.0, 2.0, 3.6, 6.4, inset=0.6)
    lights(46.5, 49, 3.0, 2.0, 3.6, 6.4, 3)
    block(49.4, 50.1, 4.4, 7.2, stone)
    block(50.1, 52.4, 1.8, 2.2, tan, 0, 3)
    for z in (-4.5, -1.8):
        block(50.1, 51.4, 1.0, 0.9, "8A9098", 0, z)

    shape("TWR_TR_APARTMENT", "A tower block of Turkey: pastel render, bay rows standing out up the front, bands of a second",
          "colour and a red tiled roof on top.")
    base(5.4, 9.5, "8A827A")
    block(4.8, 40, 5, 8.6, "A")
    win(11, 3.2, 5, 8.6, spacing=2.9, ww=1.5, wh=1.7, lit=0.14, faces=("+z", "-z"))
    for f, s in (("+x", 1), ("-x", -1)):
        face(f, 5.04 * s, -1.6, 1.6, 6.0, 7.6, GLASSY, "glass", rep=(11, 0, 3.2, 0))
        for z in (-5.4, 5.4):
            block(4.8, 40, 0.65, 2.5, "A:0.93", 5.6 * s, z)
            face(f, 6.3 * s, z - 1.9, z + 1.9, 6.0, 7.7, GLASSY, "glass", rep=(11, 0, 3.2, 0))
            face(f, 6.3 * s, z - 2.45, z + 2.45, 4.9, 5.5, "B:1.15", rep=(11, 0, 3.2, 0))
            for r in random.sample(range(11), 3):
                face(f, 6.33 * s, z - 1.7, z - 0.1, 6.0 + 3.2 * r, 7.7 + 3.2 * r, "C", "lit")
    block(40, 40.6, 6.9, 9.4, "E8E2D8")
    line("hip", 0, 40.6, 0, 6.2, 8.8, 4.2, 0.6, "B")
    for z in (-3.0, 3.2):
        block(42, 45.6, 0.7, 0.7, "A:0.9", 1.0, z)
        block(45.6, 45.9, 0.9, 0.9, "6A625A", 1.0, z)

    shape("TWR_SA_TOWER", "A sand-coloured tower of Arabia: tall narrow bays of dark glass closed by pointed arches, deep",
          "upright fins and a crown of open screens.")
    base(6, 8, "A88C64")
    block(4.8, 52, 6, 7.5, "A")
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 6, 7.5, 0.06)
        n = 4 if f[1] == "x" else 3
        step = (u1 - u0) / n
        for i in range(n):
            u = u0 + (i + 0.5) * step
            face(f, at, u - 0.8, u + 0.8, 6, 47, "34444C", "glass")
            a, b = (u - 0.8, u + 0.8) if f in ("+x", "-z") else (u + 0.8, u - 0.8)
            if f[1] == "x":
                line("tri", at, 47, a, at, 50, u, at, 47, b, "34444C", "glass")
            else:
                line("tri", a, 47, at, u, 50, at, b, 47, at, "34444C", "glass")
            face(f, plane(f, 0, 0, 6, 7.5, 0.1)[0], u - 0.8, u + 0.8, 8.4, 9.4, "A:0.9", rep=(12, 0, 3.3, 0))
            if f != "-x":
                for r in random.sample(range(12), 2):
                    face(f, plane(f, 0, 0, 6, 7.5, 0.09)[0], u - 0.7, u + 0.7, 6.1 + 3.3 * r, 8.2 + 3.3 * r,
                         "C", "lit")
        piers(4.8, 52, 6, 7.5, n + 1, 0.5, "B", faces=(f,), off=0.3)
    block(52, 53, 6.5, 8, "B")
    for x in (-5.6, 5.6):
        for k in range(8):
            block(53, 57.5 if k % 7 else 59, 0.3, 0.3, "A", x, -7 + 2 * k)
        block(56.5, 57.2, 0.35, 7.3, "A", x, 0)
    for z in (-7, 7):
        for k in range(1, 6):
            block(53, 57.5, 0.3, 0.3, "A", -5.6 + 1.87 * k, z)
        block(56.5, 57.2, 5.6, 0.35, "A", 0, z)
    block(53, 55.6, 3, 3.6, "A:0.9")


def build():
    OUT.clear()
    china()
    india()
    japan_korea()
    south_east()
    west()


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "..", "data", "landmarks", "96-towers-asia.txt")
    build()
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(HEAD + "\n" + "\n".join(OUT) + "\n")


if __name__ == "__main__":
    main()
