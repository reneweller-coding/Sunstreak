"""Writes data/landmarks/97-cities-west.txt: town houses, high-rises and a bus stop of more towns of the west.

    py -3 tools/towers/cities_west.py

Change a shape here and not in the text file: the next run would undo it.
"""
import math
import os
import random

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = []

HEAD = """# Town houses, high-rises and a bus stop of more towns of Europe, Russia, the Americas and Australia
# (data/architecture.txt says where they stand; the rules of the language are in 00-language.txt).
# A: walls, B: roofs, shutters or accents, C: the windows' light. Below 4.2 m the front (+x) is plain.
# Written by tools/towers/cities_west.py: change a shape there, not here."""


def fmt(v):
    s = ("%.2f" % v).rstrip("0").rstrip(".")
    return "0" if s == "-0" else s


def line(*w):
    OUT.append("    " + " ".join(fmt(x) if isinstance(x, (int, float)) else x for x in w if x != ""))


def shape(name, *comment):
    OUT.append("")
    OUT.append("shape " + name)
    for c in comment:
        OUT.append("    # " + c)
    random.seed(name)


def box(x, y, z, hx, hy, hz, col, mat=""):
    line("box", x, y, z, hx, hy, hz, col, mat)


def rep(n, dx, dy, dz):
    line("repeat", n, dx, dy, dz)


def front(x, y0, y1, z0, z1, cols, rows, w, h, frame, *extra):
    """framed windows on a face towards the road at x, from z0 to z1 and y0 to y1"""
    line("casements", x, y0, z0, 0, 1, z1 - z0, y1 - y0, cols, rows, w, h, frame, "lit", 0.35, *extra)


def pane(x, y0, y1, z0, z1, col, mat=""):
    """a flat face towards the road"""
    line("quad", x, y0, z0, x, y0, z1, x, y1, z1, x, y1, z0, col, mat)


def rest(hz, top):
    """the windows of the back and of the two ends, seen from the cross streets"""
    n = top - 4.6
    line("windows", -6, 4, hz, 0, -1, 2 * hz, n)
    line("windows", 4, 4, hz, -1, 0, 8, n, 0.2)
    line("windows", -4, 4, -hz, 1, 0, 8, n, 0.2)


def body(h, hz, col="A"):
    box(0, h / 2, 0, 6, h / 2, hz, col)


def cornice(y, hz, col, out=0.25, t=0.14):
    box(6 + out - 0.05, y, 0, out, t, hz, col)


def balcony(y, z0, z1, iron="23252A", slab="E4DCC8", depth=0.75, bars=10):
    box(6 + depth / 2, y, (z0 + z1) / 2, depth / 2, 0.07, (z1 - z0) / 2, slab)
    line("railing", 6 + depth - 0.04, y + 0.07, z0 + 0.03, 0, 1, z1 - z0 - 0.06, 0.95, iron, bars)


def roof(y, hz, rise, col="B", over=0.35, ridge=0.0):
    """a roof with its ridge along the street: two slopes and the gable ends"""
    line("quad", 6 + over, y, hz, 6 + over, y, -hz, ridge, y + rise, -hz, ridge, y + rise, hz, col)
    line("quad", ridge, y + rise, -hz, -6, y, -hz, -6, y, hz, ridge, y + rise, hz, col + ":0.82")
    line("tri", -6, y, -hz, ridge, y + rise, -hz, 6, y, -hz, "A:0.9")
    line("tri", -6, y, hz, 6, y, hz, ridge, y + rise, hz, "A:0.9")


def mansard(y, hz, h, col="B", inset=1.4, top=0.9):
    line("tbox", 0, y, 0, 6, hz, 0, y + h, 0, 6 - inset, hz, col)
    line("tbox", 0, y + h, 0, 6 - inset, hz, 0, y + h + top, 0, 1.2, hz, col + ":0.82")


def dormer(y, z, frame, col="B", x=5.0):
    box(x, y + 0.65, z, 0.55, 0.65, 0.55, frame)
    box(x + 0.57, y + 0.65, z, 0.02, 0.42, 0.34, "C", "lit")
    line("tri", x + 0.6, y + 1.3, z + 0.7, x + 0.6, y + 1.3, z - 0.7, x + 0.6, y + 1.85, z, col)
    line("quad", x + 0.6, y + 1.3, z + 0.7, x + 0.6, y + 1.85, z, x - 0.9, y + 1.85, z, x - 0.9, y + 1.3, z + 0.7, col)
    line("quad", x + 0.6, y + 1.85, z, x + 0.6, y + 1.3, z - 0.7, x - 0.9, y + 1.3, z - 0.7, x - 0.9, y + 1.85, z, col)


def chimney(x, y, z, col="A:0.85"):
    box(x, y, z, 0.35, 0.8, 0.3, col)


def arch(x, y, z, r, col, seg=5):
    """a filled half round on the front, on the springing line y"""
    for i in range(seg):
        a, b = math.pi * i / seg, math.pi * (i + 1) / seg
        line("tri", x, y, z, x, y + r * math.sin(a), z + r * math.cos(a), x, y + r * math.sin(b), z + r * math.cos(b), col)


def lantern(y, z):
    box(6.28, y + 0.28, z, 0.28, 0.03, 0.03, "1E1E20")
    box(6.55, y, z, 0.14, 0.22, 0.14, "F0C060", "lit")
    box(6.55, y + 0.27, z, 0.19, 0.05, 0.19, "1E1E20")


# --- Europe -------------------------------------------------------------------------------------------------------------

def europe():
    shape("LISBON_BALCONIES", "A Lisbon front in pastel plaster: tall doors to an iron balcony at every window, stone",
          "frames, a red hipped roof with two dormers, lanterns on the wall.")
    body(17.0, 2.5)
    front(6, 4.5, 16.4, -2.5, 2.5, 2, 4, 1.05, 2.35, "EDE8DA", "bar", "head", "EDE8DA")
    for i in range(4):
        y = 4.45 + i * 2.975 + 0.18
        for z in (-1.25, 1.25):
            balcony(y, z - 0.85, z + 0.85, "1E2426", depth=0.55, bars=7)
    cornice(16.8, 2.5, "EDE8DA")
    box(6.06, 10.5, -2.4, 0.06, 6.3, 0.1, "EDE8DA")
    box(6.06, 10.5, 2.4, 0.06, 6.3, 0.1, "EDE8DA")
    roof(16.95, 2.5, 3.2, over=0.45)
    dormer(17.5, -1.2, "EDE8DA")
    dormer(17.5, 1.2, "EDE8DA")
    chimney(-1.5, 20.0, 1.9, "EDE8DA")
    lantern(4.45, 0)
    rest(2.5, 16.6)

    shape("VALLETTA_TALL", "A taller house of Valletta: honey limestone, a long closed wooden balcony across the",
          "second floor and single ones above, painted, on stone brackets.")
    body(18.6, 5)
    front(6, 4.5, 17.8, -5, 5, 4, 4, 0.95, 2.0, "E8DCC0", "head", "A:1.1", "sill", "A:1.1")
    for z, hz, y in ((0.0, 4.3, 8.0), (-2.5, 1.1, 11.4), (2.5, 1.1, 11.4), (0.0, 1.3, 14.7)):
        box(6.5, y + 1.25, z, 0.5, 1.25, hz, "B")
        n = max(2, int(hz * 2 / 0.75))
        front(7.0, y + 0.9, y + 2.3, z - hz + 0.1, z + hz - 0.1, n, 1, 0.5, 1.1, "B:1.2")
        box(6.55, y + 2.6, z, 0.62, 0.1, hz + 0.08, "B:0.7")
        box(6.55, y - 0.02, z, 0.6, 0.08, hz + 0.05, "A:0.9")
        for bz in (-hz + 0.3, hz - 0.3):
            line("tri", 6, y - 0.1, z + bz, 6.55, y - 0.1, z + bz, 6, y - 0.8, z + bz, "A:0.8")
    cornice(18.2, 5, "A:1.12")
    box(5.85, 19.0, 0, 0.2, 0.55, 5, "A")
    box(-2, 19.5, 2, 1.4, 1.1, 1.4, "A:0.92")
    rest(5, 18)

    shape("VALENCIA_MIRADOR", "A front of Valencia's extension: white glazed bays stacked beside iron balconies,",
          "bands of coloured tiles between the floors, a curved gable with a ceramic medallion.")
    body(19.0, 5)
    front(6, 4.6, 18.0, -1.9, 1.9, 2, 4, 1.1, 2.35, "F4F0E4", "bar", "head", "F4F0E4")
    for z in (-3.3, 3.3):
        box(6.4, 11.3, z, 0.42, 6.6, 1.35, "F6F6F2")
        front(6.83, 4.9, 17.6, z - 1.25, z + 1.25, 3, 4, 0.62, 2.2, "FFFFFF", "bar")
        for i in range(5):
            box(6.45, 4.7 + i * 3.3, z, 0.48, 0.1, 1.42, "FFFFFF")
    for i in range(3):
        balcony(7.88 + i * 3.35, -1.85, 1.85, depth=0.7, bars=14)
    for i, c in enumerate(("2C6CA8", "D8A030", "2C8C6C", "2C6CA8")):
        pane(6.03, 7.3 + i * 3.35, 7.6 + i * 3.35, -1.9, 1.9, c)
    cornice(18.3, 5, "F4F0E4", 0.35, 0.18)
    box(5.8, 19.5, 0, 0.2, 0.5, 5, "A")
    arch(6.02, 19.9, 0, 2.4, "A", 7)
    arch(6.05, 20.3, 0, 1.0, "2C6CA8")
    box(6.05, 19.8, 0, 0.08, 0.1, 2.6, "F4F0E4")
    for z in (-4.6, 4.6):
        line("spire", 5.8, 20.0, z, 0.35, 1.2, 6, "2C8C6C")
    rest(5, 18)

    shape("VALENCIA_MODERNISTA", "A narrower modernist front of Valencia: coloured plaster with white garland frames, one",
          "white bay above the door, a stepped parapet with green and blue tiles.")
    body(16.0, 5)
    front(6, 4.6, 15.2, -5, -1.6, 1, 3, 1.3, 2.3, "F4F0E4", "head", "F4F0E4", "sill", "F4F0E4")
    front(6, 4.6, 15.2, 1.6, 5, 1, 3, 1.3, 2.3, "F4F0E4", "head", "F4F0E4", "sill", "F4F0E4")
    box(6.45, 10.0, 0, 0.45, 5.3, 1.5, "F6F6F2")
    front(6.91, 4.9, 15.0, -1.4, 1.4, 3, 3, 0.7, 2.3, "FFFFFF", "bar")
    for z in (-3.3, 3.3):
        for i in range(3):
            balcony(4.85 + i * 3.53, z - 1.1, z + 1.1, depth=0.6, bars=9)
            arch(6.04, 8.0 + i * 3.53, z, 0.55, "D8A030", 4)
    pane(6.03, 15.35, 15.95, -5, 5, "2C6CA8")
    for z, h in ((0.0, 1.5), (-3.3, 0.7), (3.3, 0.7)):
        box(5.85, 16.0 + h / 2, z, 0.2, h / 2, 1.3, "A")
        box(5.9, 16.05 + h, z, 0.3, 0.08, 1.4, "2C8C6C")
    rest(5, 15.5)

    shape("PISA_PALAZZO", "A palazzo on the Arno: yellow or ochre plaster, few tall windows with dark green shutters,",
          "stone string courses, very wide eaves on rafters under a low tiled roof.")
    body(15.4, 5)
    for i, (h, y) in enumerate(((2.45, 4.7), (2.2, 8.5), (1.5, 12.2))):
        front(6, y, y + h + 0.4, -5, 5, 4, 1, 1.05, h, "DCD2BC", "bar", "shutters", "2E5038", "sill", "DCD2BC")
    for y in (4.35, 8.1, 11.85):
        cornice(y, 5, "DCD2BC", 0.1, 0.09)
    cornice(15.1, 5, "A:1.1", 0.1, 0.12)
    box(6.55, 15.35, 0, 0.65, 0.06, 5, "5A3E2C")
    rep(9, 0, 0, 1.2)
    box(6.5, 15.2, -4.8, 0.55, 0.09, 0.09, "4A3020")
    roof(15.4, 5, 2.4, over=1.25)
    chimney(-2, 17.8, -2.5)
    chimney(1.5, 17.6, 3.0)
    rest(5, 15)

    shape("VATICAN_PALAZZO", "A palazzo of the Borgo: a rusticated travertine base, ochre storeys with pedimented",
          "windows, travertine quoins and a heavy cornice on brackets.")
    body(19.4, 5)
    for y in (4.35, 5.0, 5.65):
        box(6.04, y + 0.25, 0, 0.04, 0.25, 5, "D8CCB0")
    front(6, 6.5, 18.0, -5, 5, 4, 3, 1.15, 2.2, "E4D8BC", "bar", "head", "E4D8BC", "sill", "E4D8BC")
    for c in range(4):
        z = -3.75 + c * 2.5
        line("tri", 6.14, 9.55, z + 0.95, 6.14, 9.55, z - 0.95, 6.14, 10.15, z, "E4D8BC")
        arch(6.14, 13.4, z, 0.85, "E4D8BC", 4)
    for y in (6.35, 10.3, 14.15):
        cornice(y, 5, "E4D8BC", 0.18, 0.12)
    for z in (-4.75, 4.75):
        rep(14, 0, 0.9, 0)
        box(6.08, 6.8, z, 0.08, 0.32, 0.25, "E4D8BC")
    rep(10, 0, 0, 1.05)
    box(6.3, 18.6, -4.73, 0.3, 0.3, 0.16, "D8CCB0")
    cornice(19.1, 5, "E4D8BC", 0.6, 0.25)
    box(5.85, 19.9, 0, 0.18, 0.55, 5, "A:1.05")
    roof(19.4, 5, 1.6, over=-0.4)
    rest(5, 18.5)

    shape("MONACO_BELLE", "Belle Epoque on the Cote: cream stucco, striped awnings, white balconies with garlands under",
          "them, and a round corner tower with a slate dome.")
    body(17.4, 5)
    front(6, 4.6, 16.4, -5, 2.0, 3, 4, 1.05, 2.15, "FBF7EC", "bar")
    for i in range(3):
        y = 7.55 + i * 2.95
        balcony(y, -4.9, 1.9, "4A4E52", "F4EEE0", 0.7, 12)
        for z in (-3.83, -1.5, 0.83):
            line("quad", 6.04, y - 0.1, z - 0.45, 6.04, y - 0.1, z + 0.45, 6.55, y - 0.45, z + 0.3, 6.55, y - 0.45, z - 0.3, "E0D4B8")
    for i in (0, 2):
        for z in (-3.83, -1.5, 0.83):
            y = 6.75 + i * 2.95
            line("quad", 6.05, y + 0.45, z - 0.65, 6.05, y + 0.45, z + 0.65, 6.75, y, z + 0.65, 6.75, y, z - 0.65, "B")
    line("cyl", 5.4, 4.3, 3.6, 1.35, 1.35, 15.2, 8, "A:1.05")
    for i in range(4):
        y = 5.2 + i * 3.1
        rep(3, 0, 0, 0.75)
        box(6.73, y + 1.0, 2.85, 0.05, 0.9, 0.24, "C", "lit")
        line("cyl", 5.4, y - 0.45, 3.6, 1.4, 1.4, 0.18, 8, "FBF7EC")
    line("cyl", 5.4, 19.5, 3.6, 1.38, 1.38, 0.3, 8, "FBF7EC")
    line("dome", 5.4, 19.8, 3.6, 1.38, 2.0, "4E6470")
    line("spire", 5.4, 21.7, 3.6, 0.2, 1.4, 6, "D8B050")
    cornice(17.1, 5, "FBF7EC", 0.35, 0.16)
    mansard(17.4, 5, 2.2, "5A646E", 1.2, 0.6)
    dormer(17.7, -1.8, "FBF7EC", "5A646E", 5.1)
    rest(5, 16.6)

    shape("COLOGNE_POSTWAR", "A narrow front of the rebuilt city: plain pale plaster, wide flat windows one above the",
          "other, a thin concrete ledge, a low shallow roof.")
    body(14.6, 2.5)
    front(6, 4.8, 13.8, -2.5, 2.5, 2, 3, 1.6, 1.5, "F2F0EA", "bar", "sill", "A:1.15")
    box(6.3, 4.45, 0, 0.3, 0.07, 2.5, "B4B0A8")
    box(6.1, 14.55, 0, 0.14, 0.14, 2.5, "B4B0A8")
    roof(14.6, 2.5, 2.2, "B", 0.15)
    chimney(0.5, 16.8, -1)
    rest(2.5, 14)

    shape("LUX_MANSARD", "A house of Luxembourg: pale plaster, red-brown sandstone frames and quoins, a steep slate",
          "mansard with stone dormers.")
    body(14.6, 5)
    front(6, 4.6, 14.0, -5, 5, 4, 3, 1.05, 2.05, "B87C66", "bar", "head", "B87C66", "sill", "B87C66")
    for y in (4.35, 14.4):
        cornice(y, 5, "B87C66", 0.22, 0.14)
    for z in (-4.82, 4.82):
        rep(11, 0, 0.9, 0)
        box(6.04, 4.9, z, 0.04, 0.3, 0.18, "B87C66")
    mansard(14.6, 5, 3.4, "4C525C", 1.5, 1.0)
    for z in (-3.0, 0.0, 3.0):
        dormer(15.0, z, "C89078", "4C525C", 5.0)
    chimney(-1, 19.2, -4.5, "A:0.9")
    chimney(-1, 19.2, 4.5, "A:0.9")
    rest(5, 14)

    shape("STOCKHOLM_FLAT", "A tall flat front of Stockholm in ochre or rust: rows of white windows flush with the",
          "plaster, a black sheet-metal roof with hatches, snow rails and chimneys.")
    body(17.8, 5)
    front(6, 4.6, 17.0, -5, 5, 4, 4, 1.15, 1.85, "F2EEE2", "bar")
    cornice(17.6, 5, "F2EEE2", 0.3, 0.16)
    roof(17.8, 5, 3.0, "B", 0.45)
    for z in (-2.8, 1.4):
        box(3.6, 19.45, z, 0.5, 0.35, 0.45, "B:0.7")
        box(4.12, 19.45, z, 0.02, 0.22, 0.3, "C", "lit")
    line("tube", 5.2, 18.75, -5, 5.2, 18.75, 5, 0.05, 3, "1E2022")
    for z in (-4.0, -0.6, 3.6):
        box(-0.3, 21.2, z, 0.5, 0.7, 0.35, "2A2A2C")
    rest(5, 17)

    shape("HELSINKI_JUGEND", "Helsinki's Jugend: a rough granite base, pale plaster, a round corner bay that ends in a",
          "tall pointed cap, a broad gable with a round window.")
    body(17.0, 5)
    for i in range(7):
        box(6.03, 4.55 + (i % 2) * 0.12, -4.3 + i * 1.43, 0.03, 0.55, 0.68, ("8E8A84", "7C7872")[i % 2])
    front(6, 5.8, 16.4, -5, 1.8, 3, 3, 1.15, 2.1, "E8E4D8", "bar")
    line("cyl", 5.6, 5.2, 3.4, 1.45, 1.45, 13.4, 10, "A:0.95")
    for i in range(3):
        y = 6.4 + i * 3.6
        rep(3, 0, 0, 0.8)
        box(7.03, y + 1.0, 2.6, 0.05, 0.95, 0.27, "C", "lit")
        line("cyl", 5.6, y - 0.55, 3.4, 1.5, 1.5, 0.2, 10, "8E8A84")
    line("cyl", 5.6, 18.6, 3.4, 1.55, 1.55, 0.3, 10, "8E8A84")
    line("spire", 5.6, 18.9, 3.4, 1.5, 4.6, 10, "B")
    line("tri", 6.02, 17.0, 1.7, 6.02, 17.0, -4.6, 6.02, 21.0, -1.45, "A")
    line("cyl", 6.04, 18.3, -1.45, 0.02, 0.02, 0.02, 3, "A")
    arch(6.06, 18.6, -1.45, 0.75, "E8E4D8", 4)
    arch(6.08, 18.6, -1.45, 0.5, "C", 4)
    line("quad", 6.1, 17.0, 1.9, 6.1, 21.15, -1.45, -1, 21.15, -1.45, -1, 17.0, 1.9, "B")
    line("quad", 6.1, 21.15, -1.45, 6.1, 17.0, -4.9, -1, 17.0, -4.9, -1, 21.15, -1.45, "B:0.85")
    mansard(17.0, 5, 2.0, "B", 2.2, 0.3)
    chimney(-2, 20.0, 2.5)
    rest(5, 16.5)


# --- Russia and Ukraine -------------------------------------------------------------------------------------------------

def east():
    shape("KYIV_FRONT", "A post-war front of Kyiv's great street: cream and honey ceramic tiles, giant arches over the",
          "shops, a balcony, heavy cornices and a turret with a green cap and spire on the roof.")
    body(21.0, 5)
    for z in (-2.5, 2.5):
        arch(6.03, 6.2, z, 1.9, "B:0.8", 5)
        pane(6.03, 4.35, 6.2, z - 1.9, z + 1.9, "B:0.8")
        pane(6.06, 4.45, 6.2, z - 1.4, z + 1.4, "C", "lit")
        arch(6.06, 6.2, z, 1.4, "C", 4)
    cornice(8.5, 5, "F0E8D0", 0.35, 0.2)
    front(6, 9.2, 18.4, -5, 5, 4, 3, 1.1, 2.1, "F4EEDC", "head", "F4EEDC")
    for z in (-4.8, 0.0, 4.8):
        box(6.08, 13.7, z, 0.08, 5.0, 0.2, "B")
    balcony(12.1, -2.4, 2.4, "3A3A3C", "F0E8D0", 0.8, 12)
    cornice(18.7, 5, "F0E8D0", 0.6, 0.25)
    front(6, 19.0, 20.9, -5, 5, 4, 1, 0.9, 1.2, "F4EEDC")
    cornice(21.0, 5, "F0E8D0", 0.3, 0.14)
    box(4.6, 22.4, 0, 1.4, 1.3, 1.5, "A")
    arch(6.02, 22.0, 0, 0.65, "B:0.7", 4)
    box(4.6, 23.85, 0, 1.55, 0.15, 1.65, "F0E8D0")
    line("cyl", 4.6, 24.0, 0, 0.9, 0.9, 1.3, 6, "A")
    line("dome", 4.6, 25.3, 0, 0.95, 0.9, "6A8A78")
    line("spire", 4.6, 26.1, 0, 0.12, 1.7, 4, "D8B050")
    for z in (-4.4, 4.4):
        box(5.8, 21.6, z, 0.2, 0.55, 0.45, "A")
        line("spire", 5.8, 22.15, z, 0.3, 0.9, 4, "F0E8D0")
    rest(5, 20.5)

    shape("VOLGOGRAD_ARCADE", "A sand-coloured front of the rebuilt city on the Volga: a colonnade two floors high over",
          "the shops, arched top windows, a balustrade and a crowned middle.")
    body(20.0, 5)
    cornice(4.5, 5, "F0E4C4", 0.4, 0.16)
    for i in range(5):
        z = -4.5 + i * 2.25
        line("cyl", 6.4, 4.65, z, 0.34, 0.28, 6.6, 6, "F4EAD0")
        box(6.4, 11.35, z, 0.42, 0.12, 0.42, "F4EAD0")
    cornice(11.8, 5, "F0E4C4", 0.75, 0.3)
    front(6, 4.9, 11.2, -4.5, 4.5, 4, 2, 1.0, 2.1, "F4EAD0")
    front(6, 12.4, 15.6, -5, 5, 4, 1, 1.2, 2.2, "F4EAD0", "head", "F4EAD0")
    for i in range(4):
        z = -3.75 + i * 2.5
        arch(6.08, 17.8, z, 0.72, "F4EAD0", 4)
        arch(6.1, 17.8, z, 0.52, "C", 3)
        pane(6.04, 16.2, 17.8, z - 0.52, z + 0.52, "C", "lit")
    cornice(19.4, 5, "F0E4C4", 0.55, 0.25)
    rep(8, 0, 0, 1.36)
    box(6.0, 20.4, -4.76, 0.12, 0.4, 0.16, "F4EAD0")
    box(6.0, 20.95, 0, 0.18, 0.12, 5, "F4EAD0")
    box(4.8, 21.6, 0, 1.2, 1.6, 1.8, "A:1.05")
    line("tri", 6.02, 23.2, 2.1, 6.02, 23.2, -2.1, 6.02, 24.6, 0, "F4EAD0")
    arch(6.04, 21.4, 0, 1.0, "B", 4)
    rest(5, 19.5)

    shape("NSK_PANEL", "A nine-floor panel row of Siberia: pale grey slabs, stacks of closed-in balconies with strips",
          "of colour, flat roof with stair heads.")
    body(29.0, 10)
    for y in range(9):
        pane(6.02, 4.3 + y * 2.75, 4.4 + y * 2.75, -10, 10, "8C9096")
    front(6, 4.4, 29.0, -10, -7.4, 1, 9, 1.3, 1.5, "E8E8E4")
    front(6, 4.4, 29.0, 7.4, 10, 1, 9, 1.3, 1.5, "E8E8E4")
    front(6, 4.4, 29.0, -2.2, 2.2, 2, 9, 1.2, 1.5, "E8E8E4")
    for z in (-4.8, 4.8):
        box(6.45, 16.8, z, 0.42, 12.4, 2.4, "D4D6D4")
        for y in range(9):
            pane(6.89, 4.5 + y * 2.75, 5.6 + y * 2.75, z - 2.4, z + 2.4, "B")
            pane(6.89, 5.7 + y * 2.75, 6.95 + y * 2.75, z - 2.25, z + 2.25, "48586A", "glass")
            if random.random() < 0.55:
                pane(6.91, 5.75 + y * 2.75, 6.9 + y * 2.75, z - 2.2 + random.choice((0, 1.5, 3.0)), z - 0.8 + random.choice((1.5, 3.0)), "C", "lit")
    box(0, 29.2, 0, 6.05, 0.2, 10, "8C9096")
    for z in (-5, 5):
        box(-1, 30.4, z, 2.0, 1.2, 1.6, "B")
    rest(10, 28.5)

    shape("NSK_CORNER", "A constructivist house: grey-white plaster, ribbon windows and a rounded stair tower of glass,",
          "a flat roof with a pipe rail.")
    body(17.6, 10)
    for i in range(4):
        y = 5.2 + i * 3.1
        pane(6.02, y, y + 1.6, -9.6, 3.4, "3A4652", "glass")
        for z in range(-9, 3, 3):
            pane(6.04, y, y + 1.6, z, z + 0.12, "E4E4E0")
            if random.random() < 0.5:
                pane(6.035, y + 0.1, y + 1.5, z + 0.15, z + 2.9, "C", "lit")
        box(6.12, y - 0.1, -3.1, 0.14, 0.1, 6.5, "B")
    line("cyl", 5.2, 4.3, 6.6, 2.7, 2.7, 16.6, 12, "A:1.08")
    line("cyl", 5.2, 5.0, 6.6, 2.74, 2.74, 15.0, 12, "3A4652", "glass")
    for i in range(5):
        line("cyl", 5.2, 7.2 + i * 3.1, 6.6, 2.8, 2.8, 0.55, 12, "A:1.08")
    line("cyl", 5.2, 20.9, 6.6, 2.95, 2.95, 0.3, 12, "B")
    box(0, 17.75, -3.6, 6.05, 0.15, 6.4, "B")
    line("tube", 6, 18.9, -10, 6, 18.9, 2.8, 0.06, 3, "303438")
    rep(7, 0, 0, 2.1)
    box(6, 18.4, -10, 0.05, 0.5, 0.05, "303438")
    rest(10, 17)

    shape("VLADI_MERCHANT", "A merchant's house of the Russian Far East: red brick with white arched window heads and",
          "pilasters, a stepped attic with a small spire, a green sheet roof.")
    body(13.2, 5)
    front(6, 4.7, 12.2, -5, 5, 4, 2, 0.95, 2.1, "F0EADC", "bar", "sill", "F0EADC")
    for c in range(4):
        z = -3.75 + c * 2.5
        for y in (7.55, 11.3):
            arch(6.05, y, z, 0.7, "F0EADC", 4)
    for z in (-4.82, -2.5, 0, 2.5, 4.82):
        box(6.08, 8.6, z, 0.08, 4.3, 0.18, "A:1.15")
    cornice(4.4, 5, "F0EADC", 0.15, 0.12)
    cornice(8.45, 5, "A:1.15", 0.15, 0.12)
    rep(12, 0, 0, 0.83)
    box(6.14, 12.75, -4.57, 0.14, 0.22, 0.18, "A:1.2")
    cornice(13.1, 5, "F0EADC", 0.35, 0.14)
    box(5.8, 14.1, 0, 0.2, 0.9, 1.7, "A")
    arch(6.02, 15.0, 0, 1.7, "A", 6)
    arch(6.05, 14.6, 0, 0.6, "F0EADC", 4)
    line("spire", 5.8, 16.6, 0, 0.18, 1.6, 6, "B")
    for z in (-4.5, -1.9, 1.9, 4.5):
        box(5.85, 13.75, z, 0.2, 0.55, 0.3, "A")
    roof(13.2, 5, 2.4, "B", 0.1)
    chimney(-1.5, 15.6, -3.5)
    rest(5, 12.6)

    shape("AMUR_WOOD", "A house of the Amur with its wooden trim: coloured boards, white carved window frames with",
          "pointed heads, carved bargeboards on a tall front gable.")
    body(7.4, 5)
    for i in range(6):
        pane(6.01, 4.3 + i * 0.55, 4.34 + i * 0.55, -5, 5, "A:0.8")
    front(6, 4.5, 6.9, -5, 5, 4, 1, 0.9, 1.5, "F8F6EE", "bar", "shutters", "F8F6EE", "sill", "F8F6EE")
    for c in range(4):
        z = -3.75 + c * 2.5
        line("tri", 6.12, 6.55, z + 0.8, 6.12, 6.55, z - 0.8, 6.12, 7.25, z, "F8F6EE")
    cornice(7.35, 5, "F8F6EE", 0.3, 0.1)
    roof(7.4, 5, 2.6, "B", 0.4)
    line("tri", 6.45, 7.45, 2.4, 6.45, 7.45, -2.4, 6.45, 10.8, 0, "A")
    line("tube", 6.5, 7.45, 2.6, 6.5, 11.0, 0, 0.14, 3, "F8F6EE")
    line("tube", 6.5, 11.0, 0, 6.5, 7.45, -2.6, 0.14, 3, "F8F6EE")
    box(6.48, 8.6, 0, 0.02, 0.6, 0.5, "F8F6EE")
    box(6.52, 8.6, 0, 0.02, 0.45, 0.36, "C", "lit")
    line("quad", 6.5, 7.45, 2.6, 6.5, 11.05, 0, 0.5, 11.05, 0, 3.0, 7.45, 2.6, "B")
    line("quad", 6.5, 11.05, 0, 6.5, 7.45, -2.6, 3.0, 7.45, -2.6, 0.5, 11.05, 0, "B:0.85")
    chimney(-1, 10.2, 3, "9A4434")
    rest(5, 7.2)


# --- The Americas -------------------------------------------------------------------------------------------------------

def americas():
    shape("SEATTLE_BRICK", "A warehouse front of the Northwest: red brick over a stone band, very wide dark-framed",
          "windows between piers, a corbelled parapet and a wooden water tank.")
    body(17.0, 5)
    box(6.05, 4.55, 0, 0.05, 0.28, 5, "BCB2A0")
    front(6, 5.3, 15.8, -5, 5, 3, 3, 2.6, 2.5, "2A2E30", "bar", "head", "BCB2A0", "sill", "BCB2A0")
    for z in (-4.82, -1.67, 1.67, 4.82):
        box(6.14, 10.9, z, 0.14, 5.7, 0.18, "A:0.9")
    cornice(16.2, 5, "BCB2A0", 0.3, 0.14)
    rep(12, 0, 0, 0.83)
    box(6.16, 16.55, -4.57, 0.16, 0.24, 0.2, "A:1.12")
    cornice(17.0, 5, "A:0.85", 0.4, 0.2)
    for sx in (-1, 1):
        for sz in (-1, 1):
            box(-1 + sx * 1.0, 18.0, -2 + sz * 1.0, 0.1, 1.0, 0.1, "3A3430")
    line("cyl", -1, 19.0, -2, 1.5, 1.5, 2.4, 10, "7A5A40")
    line("spire", -1, 21.4, -2, 1.7, 1.1, 10, "4A4440")
    rest(5, 16)

    shape("JERSEY_STILTS", "A beach house of the Jersey shore: clapboard on tall posts, two decks one above the other",
          "across the front with white rails, a gable to the road.")
    for x in (-3.6, 0, 3.6):
        for z in (-3.6, 3.6):
            box(x, 1.3, z, 0.15, 1.3, 0.15, "7A6A58")
    box(-0.8, 5.6, 0, 3.6, 3.0, 4.0, "A")
    for i in range(10):
        pane(2.81, 2.7 + i * 0.58, 2.75 + i * 0.58, -4, 4, "A:0.82")
    front(2.8, 3.2, 5.4, -3.8, 3.8, 3, 1, 1.5, 1.8, "FCFCF8", "bar")
    front(2.8, 6.2, 8.2, -3.8, 3.8, 3, 1, 1.2, 1.4, "FCFCF8", "bar", "shutters", "B")
    for y in (2.6, 5.75):
        box(3.9, y, 0, 1.1, 0.09, 4.2, "F4F2EA")
        line("railing", 4.95, y + 0.09, -4.15, 0, 1, 8.3, 0.95, "FCFCF8", 24)
    for z in (-4.05, -1.35, 1.35, 4.05):
        box(4.85, 4.3, z, 0.08, 4.3, 0.08, "FCFCF8")
    line("quad", 5.1, 8.6, 4.3, 5.1, 8.6, -4.3, 2.8, 9.0, -4.3, 2.8, 9.0, 4.3, "B:0.9")
    line("tri", 2.8, 8.6, 4.2, 2.8, 8.6, -4.2, 2.8, 11.6, 0, "A")
    box(2.84, 9.6, 0, 0.02, 0.45, 0.55, "C", "lit")
    line("quad", 3.2, 8.45, 4.5, 3.2, 11.85, 0, -4.6, 11.85, 0, -4.6, 8.45, 4.5, "B")
    line("quad", 3.2, 11.85, 0, 3.2, 8.45, -4.5, -4.6, 8.45, -4.5, -4.6, 11.85, 0, "B:0.85")
    line("tri", -4.4, 8.6, -4, -4.4, 11.6, 0, -4.4, 8.6, 4, "A")
    line("tube", 4.9, 0.1, -4.6, 3.0, 2.6, -4.6, 0.3, 4, "8A7860")
    line("windows", -4.4, 3, 4, 0, -1, 8, 5)

    shape("SHORE_MOTEL", "A two-floor seaside motel: an outside walk with a rail along the upper rooms, coloured doors,",
          "a flat roof with a turquoise fascia and a tall blank sign.")
    body(6.6, 7.5)
    for i in range(5):
        z = -6.0 + i * 3.0
        pane(6.02, 4.3, 6.1, z - 1.0, z - 0.2, "B")
        front(6, 4.7, 5.9, z, z + 1.3, 1, 1, 1.1, 1.0, "FCFCF8")
    box(6.65, 4.2, 0, 0.65, 0.09, 7.5, "E8E4DC")
    line("railing", 7.26, 4.29, -7.45, 0, 1, 14.9, 0.95, "FCFCF8", 34)
    for i in range(6):
        box(7.2, 3.3, -7.4 + i * 2.96, 0.07, 3.3, 0.07, "FCFCF8")
    box(6.6, 6.75, 0, 0.8, 0.25, 7.5, "B")
    box(0, 7.05, 0, 6.1, 0.08, 7.5, "D8D4CC")
    box(6.0, 9.2, -5.6, 0.18, 2.3, 0.18, "8A9098")
    box(6.0, 11.2, -5.6, 0.25, 1.5, 1.4, "B")
    box(6.28, 11.2, -5.6, 0.02, 1.2, 1.1, "F4F0D8", "lit")
    box(6.32, 11.6, -5.6, 0.02, 0.18, 0.8, "E86858")
    box(6.32, 10.9, -5.6, 0.02, 0.18, 0.8, "E86858")
    line("windows", -6, 0.8, 7.5, 0, -1, 15, 5.4)

    shape("GUANAJUATO_CUBE", "A cube of a house from Guanajuato's slopes in a strong colour: deep windows in white",
          "frames, iron balconies, a lantern, flat roof with a parapet and a smaller cube on top.")
    body(11.0, 2.5)
    front(6, 4.6, 10.4, -2.5, 2.5, 2, 2, 0.95, 1.9, "F4EEE0", "bar", "head", "B", "sill", "B")
    balcony(7.6, -2.2, -0.3, "1C1C1E", "D8CCB4", 0.55, 8)
    balcony(7.6, 0.3, 2.2, "1C1C1E", "D8CCB4", 0.55, 8)
    lantern(7.0, 0)
    cornice(10.9, 2.5, "B", 0.15, 0.12)
    box(5.85, 11.4, 0, 0.18, 0.45, 2.5, "A")
    box(-1.5, 12.6, 0.4, 3.0, 1.6, 2.1, "B")
    front(1.5, 11.6, 13.8, -1.4, 2.2, 2, 1, 0.8, 1.2, "F4EEE0")
    box(-1.5, 14.3, 0.4, 3.1, 0.12, 2.15, "A:0.9")
    rest(2.5, 10.6)

    shape("GUANAJUATO_STEP", "A lower Guanajuato house: arched windows on an iron balcony, a roof terrace with pots and a",
          "set-back upper room under a tiled hood.")
    box(0, 4.6, 0, 6, 4.6, 2.5, "A")
    box(-1.2, 11.0, -0.6, 4.8, 1.8, 1.9, "A")
    front(6, 4.6, 8.6, -2.5, 2.5, 2, 1, 1.0, 2.2, "F4EEE0", "bar")
    for z in (-1.25, 1.25):
        arch(6.05, 8.0, z, 0.7, "F4EEE0", 4)
    balcony(4.9, -2.3, 2.3, "1C1C1E", "D8CCB4", 0.65, 16)
    cornice(9.15, 2.5, "B", 0.15, 0.12)
    front(3.6, 9.6, 12.4, -2.4, 1.2, 1, 1, 1.0, 1.7, "F4EEE0", "bar", "head", "B")
    box(3.65, 12.95, -0.6, 0.2, 0.18, 1.95, "B")
    line("quad", 6.0, 9.4, 2.45, 6.0, 9.4, -2.45, 5.0, 9.9, -2.45, 5.0, 9.9, 2.45, "A04830")
    for z in (-1.6, 0.0, 1.6):
        line("cyl", 5.6, 9.8, z, 0.18, 0.28, 0.45, 6, "B06040")
        line("blob", 5.6, 10.5, z, 0.34, 0.34, 0.34, "3E7A3A", 0.3)
    lantern(6.9, 0)
    rest(2.5, 8.8)

    shape("MONTERREY_HOUSE", "A concrete house of Monterrey: two plain floors in pale colours, barred windows, a flat",
          "roof with black and beige water tanks and a stair hut.")
    body(7.4, 5)
    front(6, 4.4, 6.8, -5, 5, 3, 1, 2.0, 1.4, "F8F4EA", "bar", "sill", "B")
    pane(6.02, 4.2, 4.35, -5, 5, "B")
    for c in range(3):
        line("railing", 6.14, 4.9, -4.35 + c * 3.33, 0, 1, 2.0, 1.1, "3A3C40", 7)
    box(6.3, 6.95, 0, 0.3, 0.1, 5, "B")
    box(5.85, 7.75, 0, 0.18, 0.35, 5, "B")
    box(-2.5, 8.6, -2.8, 1.8, 1.2, 1.8, "A:0.9")
    for x, z, c in ((0.5, 1.5, "1E2022"), (2.8, 3.4, "C8B08C")):
        box(x, 7.85, z, 0.6, 0.45, 0.6, "8A8680")
        line("cyl", x, 8.3, z, 0.75, 0.7, 1.4, 10, c)
        line("dome", x, 9.7, z, 0.7, 0.3, c)
    box(4.4, 8.0, -3.6, 0.5, 0.35, 0.7, "C8CCD0")
    rest(5, 7)

    shape("LIMA_BALCONY", "A colonial front of Lima: coloured plaster, great closed balconies of carved dark wood with",
          "lattice and small windows, a flat roof with a moulded parapet.")
    body(12.8, 5)
    for z in (-2.55, 2.55):
        box(6.55, 7.0, z, 0.55, 1.75, 2.0, "B")
        front(7.11, 6.6, 8.3, z - 1.9, z + 1.9, 4, 1, 0.62, 1.4, "B:1.35")
        for i in range(8):
            box(7.12, 5.9, z - 1.75 + i * 0.5, 0.02, 0.45, 0.05, "B:1.35")
        box(6.6, 8.95, z, 0.7, 0.16, 2.12, "B:0.75")
        box(6.6, 5.2, z, 0.64, 0.1, 2.06, "B:0.75")
        for dz in (-1.5, 0, 1.5):
            line("tri", 6, 5.1, z + dz, 6.9, 5.1, z + dz, 6, 4.35, z + dz, "B:0.75")
    front(6, 9.4, 11.9, -5, 5, 4, 1, 1.0, 1.9, "F4EEE0", "bar", "head", "F4EEE0")
    cornice(12.5, 5, "F4EEE0", 0.35, 0.18)
    box(5.85, 13.2, 0, 0.18, 0.5, 5, "A")
    for z in (-4.6, -1.6, 1.6, 4.6):
        box(5.85, 13.9, z, 0.22, 0.25, 0.3, "F4EEE0")
    rest(5, 12)

    shape("LIMA_APARTMENTS", "An apartment house of Miraflores: white and pale walls, long balconies with green glass",
          "fronts, a set-back top floor with a pergola.")
    body(19.0, 5)
    for i in range(5):
        y = 4.3 + i * 2.9
        pane(6.02, y + 0.15, y + 2.4, -4.4, 1.6, "3A4C58", "glass")
        if random.random() < 0.6:
            pane(6.03, y + 0.2, y + 2.35, -4.2 + random.choice((0, 2.0, 3.9)), -2.4 + random.choice((2.0, 3.9)), "C", "lit")
        box(6.55, y, -1.4, 0.55, 0.09, 3.4, "F4F4F0")
        pane(7.08, y + 0.09, y + 1.05, -4.8, 2.0, "8CC0B8", "glass")
        front(6, y + 0.4, y + 2.4, 2.6, 4.8, 1, 1, 1.6, 1.6, "F4F4F0")
    box(6.12, 11.6, 2.3, 0.12, 7.4, 0.25, "B")
    box(-1, 20.4, -0.5, 4.2, 1.4, 4.0, "A:1.05")
    pane(3.22, 19.5, 21.3, -4.2, 3.2, "3A4C58", "glass")
    rep(7, 0, 0, 1.3)
    box(4.4, 21.9, -4.2, 1.6, 0.06, 0.08, "8A6A4A")
    for z in (-4.4, 3.8):
        box(5.9, 20.4, z, 0.06, 1.45, 0.06, "8A6A4A")
    rest(5, 18.5)

    shape("LAPAZ_CHOLET", "A new Andean front of El Alto: bright painted bands and diamonds, mirror glass in green and",
          "orange frames, and a house of its own on the roof.")
    body(19.6, 5)
    for i, y in enumerate((5.0, 8.6, 12.2)):
        pane(6.02, y, y + 2.7, -4.3, -1.7, "2A7A9A", "glass")
        pane(6.02, y, y + 2.7, 1.7, 4.3, "2A7A9A", "glass")
        pane(6.02, y, y + 2.7, -1.0, 1.0, "C8A050", "glass")
        if i != 1:
            pane(6.03, y + 0.2, y + 2.5, -4.1, -1.9, "C", "lit")
        else:
            pane(6.03, y + 0.2, y + 2.5, 1.9, 4.1, "C", "lit")
        for z0, z1 in ((-4.3, -1.7), (1.7, 4.3), (-1.0, 1.0)):
            mid = (z0 + z1) / 2
            for a in (z0, mid, z1):
                box(6.06, y + 1.35, a, 0.06, 1.4, 0.08, "B")
            box(6.07, y + 2.75, mid, 0.07, 0.14, (z1 - z0) / 2 + 0.1, "F0B020")
        pane(6.02, y + 2.95, y + 3.5, -5, 5, "B")
        for z in (-3.0, 0.0, 3.0):
            line("quad", 6.05, y + 3.22, z - 0.55, 6.05, y + 2.97, z, 6.05, y + 3.22, z + 0.55, 6.05, y + 3.48, z, "F0E8D0")
    for z in (-4.75, 4.75):
        box(6.12, 10.2, z, 0.12, 5.9, 0.25, "F07028")
        for y in (6.0, 9.6, 13.2):
            line("quad", 6.26, y, z - 0.25, 6.26, y - 0.6, z, 6.26, y, z + 0.25, 6.26, y + 0.6, z, "28A060")
    arch(6.05, 16.0, 0, 2.6, "F07028", 7)
    arch(6.08, 16.0, 0, 1.9, "28A060", 7)
    arch(6.11, 16.0, 0, 1.2, "F0E8D0", 6)
    cornice(15.85, 5, "F0B020", 0.5, 0.18)
    box(-1.5, 21.4, 0, 3.2, 1.8, 3.6, "B")
    front(1.7, 20.0, 22.6, -3.2, 3.2, 3, 1, 1.3, 1.8, "F0B020", "bar")
    line("tri", 1.9, 23.2, 4.0, 1.9, 23.2, -4.0, 1.9, 25.4, 0, "F07028")
    line("quad", 2.0, 23.1, 4.2, 2.0, 25.55, 0, -4.8, 25.55, 0, -4.8, 23.1, 4.2, "A84030")
    line("quad", 2.0, 25.55, 0, 2.0, 23.1, -4.2, -4.8, 23.1, -4.2, -4.8, 25.55, 0, "883020")
    rest(5, 16)

    shape("CURITIBA_HOUSE", "A neat plaster house of the south of Brazil: a steep tiled roof with its gable to the road,",
          "white windows with wooden shutters, a small dormer.")
    body(7.0, 5)
    front(6, 4.4, 6.6, -5, 5, 3, 1, 1.1, 1.5, "FAF8F0", "bar", "shutters", "6A4430", "sill", "FAF8F0")
    cornice(6.95, 5, "FAF8F0", 0.12, 0.08)
    line("tri", 6.0, 7.0, 5, 6.0, 7.0, -5, 6.0, 12.8, 0, "A")
    line("tri", -6.0, 7.0, -5, -6.0, 7.0, 5, -6.0, 12.8, 0, "A")
    line("quad", 6.4, 7.0, 5, 6.4, 12.95, 0, -6.2, 12.95, 0, -6.2, 7.0, 5, "B")
    line("quad", 6.4, 12.95, 0, 6.4, 7.0, -5, -6.2, 7.0, -5, -6.2, 12.95, 0, "B:0.84")
    line("tube", 6.42, 7.0, 4.95, 6.42, 13.0, 0, 0.1, 3, "FAF8F0")
    line("tube", 6.42, 13.0, 0, 6.42, 7.0, -4.95, 0.1, 3, "FAF8F0")
    front(6.02, 7.6, 9.6, -2.2, 2.2, 2, 1, 1.0, 1.3, "FAF8F0", "bar", "shutters", "6A4430")
    box(6.05, 10.7, 0, 0.02, 0.45, 0.45, "C", "lit")
    chimney(-2.5, 11.2, 2.6)
    line("windows", -6, 4, 5, 0, -1, 10, 2.6)


# --- High-rises ---------------------------------------------------------------------------------------------------------

def slab(pts, y, t, col):
    """the edge and the top of a balcony slab whose front follows the points (x, z), from a wall at x = pts[0][0]"""
    back = pts[0][0]
    for (x0, z0), (x1, z1) in zip(pts, pts[1:]):
        line("quad", x0, y, z0, x1, y, z1, x1, y + t, z1, x0, y + t, z0, col)
        line("quad", back, y + t, z0, x0, y + t, z0, x1, y + t, z1, back, y + t, z1, col)


def windows_of(hx, hz, y0, h):
    line("boxwindows", 0, y0, 0, hx, hz, h, "lit", 3.1)


def towers():
    shape("TWR_GOLD_WAVE", "A slim white tower of the Gold Coast: blue-green glass, a waving balcony on every floor,",
          "each floor's wave shifted against the one below, a blade crown.")
    box(0, 2.6, 0, 7, 2.6, 8, "D8D4C8")
    box(0, 49, 0, 4.6, 44, 6.6, "5C8CA0", "glass")
    box(-2.6, 50, 0, 2.2, 45, 6.9, "A")
    box(4.62, 49, -6.3, 0.05, 44, 0.35, "A")
    box(4.62, 49, 6.3, 0.05, 44, 0.35, "A")
    for i in range(28):
        y = 6.0 + i * 3.1
        pts = [(4.6, -6.8)] + [(5.7 + 0.9 * math.sin(k * 1.25 + i * 0.55), -5.5 + k * 2.2) for k in range(6)] + [(4.6, 6.8)]
        slab(pts, y, 0.75, "F8F8F4")
        if i % 2:
            z = random.choice((-5.0, -2.2, 0.6, 3.2))
            pane(4.66, y + 1.0, y + 2.7, z, z + 2.0, "C", "lit")
    box(0, 93.8, 0, 3.6, 1.0, 5.6, "F8F8F4")
    line("tbox", -2.0, 94.8, 0, 2.6, 3.5, -2.6, 108, 0, 0.3, 0.6, "F8F8F4")
    line("tube", -2.6, 108, 0, -2.6, 116, 0, 0.15, 4, "C0C8D0")
    box(-2.6, 116.3, 0, 0.3, 0.3, 0.3, "FF3020", "glow")

    shape("TWR_MONACO", "A residential tower over the harbour: cream core, long curved balconies wrapping the front on",
          "every floor, awnings here and there, a set-back penthouse with greenery.")
    box(0, 2.6, 0, 7, 2.6, 11, "D8CCB0")
    box(0, 27, 0, 5, 22, 10, "A")
    for i in range(14):
        y = 5.4 + i * 3.05
        pane(5.03, y + 0.2, y + 2.6, -9.2, 9.2, "486070", "glass")
        pts = [(5.0, -10.4)] + [(5.6 + 1.5 * math.sin(math.pi * k / 6), -10.4 + k * 20.8 / 6) for k in range(1, 6)] + [(5.0, 10.4)]
        slab(pts, y, 0.35, "F6F0E0")
        for (x0, z0), (x1, z1) in zip(pts, pts[1:]):
            line("quad", x0, y + 0.35, z0, x1, y + 0.35, z1, x1, y + 1.2, z1, x0, y + 1.2, z0, "90B8C0", "glass")
        for z in random.sample((-8.0, -4.5, -1.0, 2.5, 6.0), 2):
            pane(5.05, y + 0.3, y + 2.5, z, z + 1.8, "C", "lit")
        if i % 3 == 1:
            z = random.choice((-7.0, -2.0, 3.0))
            line("quad", 5.1, y + 2.8, z, 5.1, y + 2.8, z + 3.0, 6.6, y + 2.1, z + 3.0, 6.6, y + 2.1, z, "B")
    box(-0.6, 49.8, 0, 3.8, 1.5, 7.6, "A")
    pane(3.22, 48.8, 50.8, -7.2, 7.2, "486070", "glass")
    box(-0.4, 51.5, 0, 4.4, 0.2, 8.4, "F6F0E0")
    for z in (-8.6, -5, 5.6, 8.8):
        line("blob", 3.6, 49.4, z, 0.9, 1.0, 0.9, "3C7440", 0.4)
    line("windows", -5.1, 6, 10, 0, -1, 20, 40)

    shape("TWR_LUX_BANK", "A low sleek bank of the Kirchberg: long bands of blue-grey glass between thin steel fins, a",
          "floating flat roof.")
    box(0, 2.5, 0, 6.5, 2.5, 13, "B8B8B4")
    box(0, 20, 0, 6, 15, 13, "54707E", "glass")
    for i in range(9):
        box(0, 5.2 + i * 3.6, 0, 6.3, 0.22, 13.3, "A")
    for i in range(14):
        box(6.45, 20.2, -12.6 + i * 1.94, 0.22, 15.0, 0.05, "D8DCE0", "shiny")
    for i in range(18):
        y = 5.6 + random.randrange(8) * 3.6
        z = -12.0 + random.randrange(10) * 2.3
        pane(6.04, y, y + 2.7, z, z + 2.0, "C" if i % 2 else "7A6440", "lit")
    box(0, 36.0, 0, 3.5, 0.9, 10, "8A9098")
    box(0.6, 37.4, 0, 7.2, 0.25, 14, "E4E6E8")

    shape("TWR_NIAGARA", "A broad hotel slab over the falls: pale stone piers and dark glass, a stepped top with a",
          "crown of light in the night.")
    box(0, 3.0, 0, 7, 3.0, 14, "C4B8A4")
    box(0, 42, 0, 5.5, 36, 12, "A")
    for i in range(7):
        pane(5.55, 8.0, 76.0, -11.0 + i * 3.4, -9.4 + i * 3.4, "3C4C5C", "glass")
    for i in range(45):
        y = 8.3 + random.randrange(21) * 3.2
        z = -11.0 + random.randrange(7) * 3.4
        pane(5.6, y, y + 2.0, z + 0.1, z + 1.5, "C" if i % 3 else "7A6440", "lit")
    for y in range(11, 76, 9):
        box(5.6, y, 0, 0.12, 0.25, 12.1, "B")
    box(0, 81, 0, 4.5, 3, 10, "A")
    pane(4.55, 79, 83, -9, 9, "3C4C5C", "glass")
    box(0, 84.4, 0, 5.0, 0.5, 10.6, "FFD890", "lit")
    for z in (-9, -4.5, 0, 4.5, 9):
        line("tbox", 0, 84.9, z, 3.2, 0.5, 0, 89.5, z, 1.2, 0.2, "B")
        box(3.3, 86.0, z, 0.1, 1.0, 0.12, "FFE8B0", "lit")
    box(0, 90.0, 0, 1.4, 0.35, 9.4, "8CD0FF", "lit")
    line("windows", -5.6, 8, 12, 0, -1, 24, 66)
    line("windows", 4.5, 8, 12.05, -1, 0, 9, 66, 0.2)
    line("windows", -4.5, 8, -12.05, 1, 0, 9, 66, 0.2)

    for name, lattice in (("TWR_BRASILIA_LATTICE", True), ("TWR_BRASILIA_GLASS", False)):
        shape(name, "A six-floor slab of a superquadra on open posts: " +
              ("towards the road a screen of pierced blocks," if lattice else "towards the road one wall of glass,"),
              "plain white ends, a flat roof with the lift heads.")
        for i in range(6):
            for x in (-3.4, 3.4):
                line("cyl", x, 0, -12.5 + i * 5.0, 0.35, 0.35, 4.4, 5, "E8E6E0")
        box(-1.5, 2.2, 0, 1.6, 2.2, 3.0, "A")
        box(0, 14.0, 0, 5, 9.6, 14.5, "A")
        box(0, 4.55, 0, 5.3, 0.18, 14.8, "F0EEE8")
        box(0, 23.7, 0, 5.3, 0.18, 14.8, "F0EEE8")
        if lattice:
            pane(5.04, 5.0, 23.3, -14.0, 14.0, "B")
            for i in range(6):
                pane(5.07, 5.9 + i * 3.1, 7.2 + i * 3.1, -14.0, 14.0, "4A5258")
            for i in range(21):
                box(5.16, 14.15, -14.0 + i * 1.4, 0.1, 9.15, 0.09, "B:1.2")
            for i in range(12):
                box(5.18, 5.0 + i * 1.55 + 0.75, 0, 0.12, 0.08, 14.0, "B:1.2")
        else:
            pane(5.04, 5.0, 23.3, -14.2, 14.2, "4C7488", "glass")
            for i in range(7):
                box(5.1, 4.9 + i * 3.1, 0, 0.1, 0.14, 14.4, "F0EEE8")
            for i in range(15):
                box(5.1, 14.1, -14.2 + i * 2.03, 0.08, 9.2, 0.05, "F0EEE8")
        for i in range(18):
            y = 5.3 + random.randrange(6) * 3.1
            z = -13.6 + random.randrange(13) * 2.05
            pane(5.3 if lattice else 5.08, y + 0.4, y + 1.6, z, z + 1.3, "C" if i % 2 else "7A6440", "lit")
        for z in (-8, 8):
            box(0, 25.0, z, 2.5, 1.2, 2.0, "A:0.92")
        line("windows", -5.05, 5, 14.5, 0, -1, 29, 18.5)


# --- Furniture ----------------------------------------------------------------------------------------------------------

def furniture():
    shape("CURITIBA_TUBE_STOP", "The tube-shaped bus stop: hoops of steel around a glass tube on a raised floor.")
    box(0, 0.35, 0, 1.0, 0.35, 3.4, "6A6E72")
    ring = [(1.35 * math.cos(math.radians(a)), 2.0 + 1.35 * math.sin(math.radians(a))) for a in range(-60, 241, 50)]
    for z in (-3.3, -1.1, 1.1, 3.3):
        for (x0, y0), (x1, y1) in zip(ring, ring[1:]):
            line("tube", x0, y0, z, x1, y1, z, 0.07, 3, "C8CCD0", "shiny")
    for k in (2, 3):
        (x0, y0), (x1, y1) = ring[k], ring[k + 1]
        line("quad", x0, y0, -3.3, x0, y0, 3.3, x1, y1, 3.3, x1, y1, -3.3, "9CC4D0", "glass")
    for x, y in ring:
        line("tube", x, y, -3.3, x, y, 3.3, 0.035, 3, "B8BCC0", "shiny")
    box(0, 3.45, 0, 0.3, 0.05, 1.6, "D83020")


def main():
    europe()
    east()
    americas()
    towers()
    furniture()
    path = os.path.join(HERE, "..", "..", "data", "landmarks", "97-cities-west.txt")
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(HEAD + "\n" + "\n".join(OUT) + "\n")


if __name__ == "__main__":
    main()
