"""Writes data/landmarks/96-towers-world.txt, the ordinary high-rises of the Americas, Russia, Africa and Europe.

    py -3 tools/towers/make_towers_world.py            writes the file of the game
    py -3 tools/towers/make_towers_world.py OUT.txt    writes to another file

Uses the helpers of kit.py. Change a tower here and not in the text file: the next run would undo it.
A: walls, B: roofs and accents, C: the windows' light (colours come from the lines of data/architecture.txt).
"""
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True

from kit import OUT, ALL, SEEN, GLASSY, aerial, bands, block, face, grid, lights, line, piers, plane, shape, tank

PALE = "D8D2C4"
DARK = "34363A"
STEEL = "9AA0A6"


def both(y0, y1, hx, hz, col, x, z, mat=""):
    """the same box on both sides of z"""
    block(y0, y1, hx, hz, col, x, z, mat)
    block(y0, y1, hx, hz, col, x, -z, mat)


def parapet(y, hx, hz, col="A:0.82", x=0.0, z=0.0, h=0.7, out=0.2):
    block(y, y + h, hx + out, hz + out, col, x, z)


def house(y, hx, hz, h, col, x=0.0, z=0.0, lid="A:0.7"):
    """a lift machine house with a lid and a door"""
    block(y, y + h, hx, hz, col, x, z)
    block(y + h, y + h + 0.3, hx + 0.2, hz + 0.2, lid, x, z)
    face("+x", x + hx + 0.05, z - 0.5, z + 0.5, y, y + 1.9, DARK, "")


def dish(x, y, z):
    block(y, y + 0.9, 0.08, 0.08, DARK, x, z)
    line("cyl", x, y + 0.9, z, 0.2, 0.9, 0.35, 8, "E4E6E8")


def frame(y, hx, hz, h, col, x=0.0, z=0.0):
    """an open frame on the roof: four posts and a ring of beams"""
    for sx in (-1, 1):
        for sz in (-1, 1):
            block(y, y + h, 0.18, 0.18, col, x + sx * hx, z + sz * hz)
    for s in (-1, 1):
        block(y + h - 0.35, y + h, hx + 0.18, 0.18, col, x, z + s * hz)
        block(y + h - 0.35, y + h, 0.18, hz + 0.18, col, x + s * hx, z)


def slabs(y0, n, storey, hx, hz, col, h=0.22, x=0.0, z=0.0):
    """a slab or parapet round the whole floor, n storeys"""
    line("repeat", n, 0, storey, 0)
    line("box", x, y0 + h / 2, z, hx, h / 2, hz, col)


def balconies(f, y0, n, storey, hx, hz, mid, half, col, depth=0.55, h=1.0, x=0.0, z=0.0):
    """a stack of balconies on the face f, centred mid along it"""
    at, u0, u1 = plane(f, x, z, hx, hz, 0.0)
    s = 1 if f[0] == "+" else -1
    line("repeat", n, 0, storey, 0)
    if f[1] == "x":
        line("box", at + s * depth, y0 + h / 2, (u0 + u1) / 2 + mid, depth, h / 2, half, col)
    else:
        line("box", (u0 + u1) / 2 + mid, y0 + h / 2, at + s * depth, half, h / 2, depth, col)


def lobby(hx, hz, col="3A3C40", top=4.6, x=0.0, z=0.0):
    """the foot: a plinth flat to the pavement"""
    block(0, top, hx, hz, col, x, z)
    block(top, top + 0.5, hx + 0.15, hz + 0.15, "A:0.75", x, z)


# ---- United States ------------------------------------------------------------------------------------------------

def usa():
    shape("TWR_US_NE_CROSS", "North-east: a brick tower of flats on a cross plan, stone bands, a bulkhead and a tank.")
    lobby(7.6, 10.6, "B8B0A0")
    block(5.1, 62, 5, 10, "A")
    block(5.1, 58, 7.4, 4.6, "A")
    grid(7.0, 17, 3.2, 5, 10, 2.9, 1.3, 1.8, 0.12, faces=("+z", "-z"), wall="A")
    grid(7.0, 15, 3.2, 7.4, 4.6, 2.9, 1.3, 1.8, 0.14, faces=("+x", "-x"), wall="A")
    for f in ("+x", "-x"):
        at, _, _ = plane(f, 0, 0, 5, 10, 0.05)
        for c in (-7.3, 7.3):
            face(f, at, c - 0.7, c + 0.7, 7.0, 60.0, GLASSY, "glass")
            face(f, at + (0.05 if f == "+x" else -0.05), c - 0.8, c + 0.8, 8.8, 10.2, "A", "", rep=(16, 0, 3.2, 0))
    block(58, 58.7, 7.6, 4.8, "D8CCB0")
    block(62, 62.7, 5.2, 10.2, "D8CCB0")
    house(62.7, 2.4, 2.8, 4.5, "A:0.9", -1, -4)
    tank(-1, 62.7, 5, 1.7)

    shape("TWR_US_MW_BLOCK", "Mid-west: a broad old office block of tan brick, three-part windows, a deep cornice.")
    block(0, 4.6, 8, 11.5, "8A8074")
    block(4.6, 46, 7.8, 11.3, "A")
    for y in (4.6, 12.0, 40.4):
        block(y, y + 0.6, 8.05, 11.55, "A:1.15")
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 7.8, 11.3, 0.05)
        n = 4 if f[1] == "x" else 3
        step = (u1 - u0) / n
        along = (0, step) if f[1] == "x" else (step, 0)
        face(f, at, u0 + 0.6, u0 + step - 0.6, 6.0, 43.6, GLASSY, "glass", rep=(n, along[0], 0, along[1]))
        at2, _, _ = plane(f, 0, 0, 7.8, 11.3, 0.1)
        face(f, at2, u0 + 0.3, u1 - 0.3, 8.3, 9.4, "A", "", rep=(10, 0, 3.5, 0))
    piers(5.2, 43.6, 7.8, 11.3, 13, 0.14, "A:0.85", faces=("+x",), off=0.14)
    lights(9.4, 43, 3.5, 2.4, 7.8, 11.3, 34, w=(1.4, 2.6), off=0.17)
    block(44.4, 46.6, 8.7, 12.2, "A:1.1")
    block(46.6, 47.4, 8.2, 11.7, "B")
    tank(-3, 47.4, -5, 2.0)
    house(47.4, 2.5, 3, 3.5, "A", -2, 5)

    shape("TWR_US_MW_BRONZE", "Mid-west: a dark steel and glass box on columns, a solid machine floor, cooling towers.")
    block(0, 4.6, 4.8, 8.0, "2A2420", mat="glass")
    for x in (-6.4, 0, 6.4):
        both(0, 4.6, 0.35, 0.35, "A", x, 10.2)
    for z in (-3.4, 3.4):
        block(0, 4.6, 0.35, 0.35, "A", 6.4, z)
        block(0, 4.6, 0.35, 0.35, "A", -6.4, z)
    block(4.6, 72, 6.8, 10.6, "201C18", mat="glass")
    bands(7.0, 70, 3.8, 0.9, 6.8, 10.6, "A", inset=0.0, mat="")
    piers(4.6, 72, 6.8, 10.6, 9, 0.28, "A:0.8", faces=ALL, off=0.16)
    lights(8.4, 70, 3.8, 2.3, 6.8, 10.6, 60, w=(1.6, 3.6), off=0.12)
    block(72, 76.5, 6.9, 10.7, "A:0.85")
    for z in (-4, 0, 4):
        line("cyl", -1, 76.5, z, 1.5, 1.2, 1.8, 8, STEEL)
    aerial(3, 76.5, 8, 9)

    shape("TWR_US_SOUTH_CROWN", "South: a granite office tower of the 1980s, notched corners, a steep metal roof.")
    block(0, 5.0, 7.6, 9.6, "6A5450")
    block(5, 66, 7, 7, "A")
    block(5, 60, 5, 9, "A")
    block(5, 60, 8.4, 4.4, "A")
    grid(7.0, 13, 3.8, 5, 9, 2.4, 1.3, 2.4, 0.13, faces=("+z", "-z"))
    grid(7.0, 13, 3.8, 8.4, 4.4, 2.3, 1.3, 2.4, 0.13, faces=("+x", "-x"))
    for y in (60,):
        parapet(y, 5, 9, "B:0.9")
        parapet(y, 8.4, 4.4, "B:0.9")
    for f in ALL:
        at, _, _ = plane(f, 0, 0, 7, 7, 0.06)
        for c in (-3, 0, 3):
            face(f, at, c - 0.9, c + 0.9, 61.4, 64.4, GLASSY, "glass")
            line("tri", *_pointed(f, at, c))
    parapet(66, 7, 7, "A:1.12", h=1.0, out=0.35)
    line("tbox", 0, 67, 0, 6.8, 6.8, 0, 79, 0, 0.6, 0.6, "B")
    mast_top(0, 79, 0, 7)

    shape("TWR_US_TX_PRISM", "Texas and south-west: a mirrored glass prism with cut corners and a slanted top.")
    block(0, 4.6, 7.4, 10.4, "8C7A66")
    block(4.6, 84, 4.6, 10, "A", mat="shiny")
    block(4.6, 84, 6.8, 7.4, "A:0.82", mat="shiny")
    bands(6.0, 83, 3.7, 0.35, 4.6, 10, "D8D4CC", faces=("+z", "-z"), inset=0.0, mat="")
    bands(6.0, 83, 3.7, 0.35, 6.8, 7.4, "D8D4CC", faces=("+x", "-x"), inset=0.0, mat="")
    lights(6.6, 82, 3.7, 2.6, 6.8, 7.4, 36, faces=("+x",), w=(1.4, 3.4))
    lights(6.6, 82, 3.7, 2.6, 4.6, 10, 24, faces=("+z", "-z"), w=(1.0, 2.4))
    line("tbox", 0, 84, 0, 4.6, 10, -3, 96, 0, 1.6, 10, "A")
    line("tbox", 0, 84, 0, 4.7, 10.1, -0.3, 85, 0, 4.4, 10.1, "B")
    aerial(-3, 96, 6, 8)

    shape("TWR_US_MTN_SHAFT", "Mountain west: a sandstone-brown office shaft, deep upright piers, a flat hooded top.")
    block(0, 4.8, 7.4, 9.4, "5A4A3E")
    block(4.8, 58, 6.6, 8.6, "2C3038", mat="glass")
    bands(7.4, 57, 3.6, 1.1, 6.6, 8.6, "A:0.85", inset=0.0, mat="")
    lights(8.6, 56, 3.6, 2.3, 6.6, 8.6, 45, w=(1.2, 2.4))
    piers(4.8, 58, 6.6, 8.6, 6, 0.75, "A", faces=ALL, off=0.3)
    block(58, 62, 7.1, 9.1, "A")
    face("+x", 7.16, -8, 8, 59.2, 60.4, DARK, "")
    block(62, 62.8, 7.5, 9.5, "B")
    house(62.8, 3, 4, 3, "A:0.9")
    aerial(0, 66.1, 0, 7)

    shape("TWR_US_CA_BALCONY", "California: a pale tower of flats with balcony bands, a rounded end and a roof screen.")
    lobby(7.6, 11, "B8AC98")
    block(5.1, 52, 5.8, 8.2, "A")
    block(5.1, 52, 4.2, 1.5, "A", z=9.6)
    grid(6.4, 14, 3.2, 5.8, 8.2, 3.0, 2.1, 2.2, 0.14, faces=("+x", "-z", "-x"), wall="A")
    grid(6.4, 14, 3.2, 4.2, 1.5, 2.6, 1.8, 2.2, 0.14, z=9.6, faces=("+z",), wall="A")
    slabs(8.4, 14, 3.2, 6.7, 9.0, "A:1.1", z=-0.4)
    slabs(8.4, 14, 3.2, 5.0, 1.8, "A:1.1", z=10.0)
    block(52, 53, 6.3, 8.6, "B")
    block(52, 53, 4.7, 1.8, "B", z=9.9)
    frame(53, 3.6, 5, 3.6, "A:0.85", 0, -1)
    block(53, 55.4, 2, 3, "A:0.9", 0, -1)

    shape("TWR_US_NW_GLASS", "Pacific north-west: a slim green glass tower with a cedar-brown spine and roof trees.")
    lobby(7.4, 10, "6A5A4A")
    block(5.1, 13, 7, 9.4, "8A5A3A")
    bands(6.0, 13, 3.4, 2.2, 7, 9.4, GLASSY, inset=0.8)
    parapet(13, 7, 9.4, "6A4A34", h=0.5)
    block(13.5, 76, 4.8, 6, "6E9A94", z=-1, mat="glass")
    block(13.5, 82, 3, 1.6, "8A5A3A", z=5.8)
    bands(14, 75, 3.1, 0.35, 4.8, 6, "D8E0DC", z=-1, inset=0.0, mat="")
    lights(14.6, 74, 3.1, 2.3, 4.8, 6, 48, z=-1, w=(1.3, 3.0))
    face("+x", 3.06, 4.9, 6.7, 15, 80, GLASSY, "glass")
    face("+x", 3.1, 4.8, 6.8, 17.4, 18.1, "8A5A3A", "", rep=(20, 0, 3.1, 0))
    block(76, 79.5, 3.4, 4.2, "7FAAA4", z=-1.6, mat="glass")
    block(79.5, 80, 3.8, 4.6, "D8E0DC", z=-1.6)
    for x, z in ((3.6, -5.6), (3.7, 2.8), (-3.6, -5.6)):
        line("blob", x, 77.0, z, 1.0, 1.2, 1.0, "3E6A3A")
    aerial(-1, 80, -2, 6)

    shape("TWR_US_FL_CONDO", "Florida: a pastel slab of condominiums, long balconies to both sides, two barrel hats.")
    lobby(7.6, 11.4, "E8E0D0")
    block(5.1, 48, 4.8, 11, "A")
    grid(6.2, 13, 3.1, 4.8, 11, 3.2, 2.3, 2.3, 0.13, faces=("+x", "-x"), wall="A")
    grid(6.2, 13, 3.1, 4.8, 11, 2.6, 1.2, 1.7, 0.12, faces=("+z", "-z"), wall="A")
    for f in ("+x", "-x"):
        balconies(f, 8.0, 13, 3.1, 4.8, 11, 0, 9.6, "F6F4EE", depth=0.7, h=0.9)
    for f in ("+x", "-x"):
        at, _, _ = plane(f, 0, 0, 4.8, 11, 1.5)
        for c in (-9.8, -3.3, 3.3, 9.8):
            face(f, at, c - 0.3, c + 0.3, 6.2, 48, "B", "")
            block(6.2, 48, 0.72, 0.3, "A", 5.5 if f == "+x" else -5.5, c)
    parapet(48, 4.8, 11, "F6F4EE", h=0.8)
    for z in (-5.5, 5.5):
        block(48.8, 52, 3, 2.8, "A", z=z)
        line("gable", 0, 52, z, 3.2, 3.0, 2.2, 0.2, "B", "A")


def _pointed(f, at, c):
    """the point over a window of the south tower, as a tri on the face f"""
    y0, y1 = 64.4, 65.6
    if f == "+x":
        return (at, y0, c - 0.9, at, y0, c + 0.9, at, y1, c, GLASSY, "glass")
    if f == "-x":
        return (at, y0, c + 0.9, at, y0, c - 0.9, at, y1, c, GLASSY, "glass")
    if f == "+z":
        return (c + 0.9, y0, at, c - 0.9, y0, at, c, y1, at, GLASSY, "glass")
    return (c - 0.9, y0, at, c + 0.9, y0, at, c, y1, at, GLASSY, "glass")


def mast_top(x, y, z, h):
    line("cyl", x, y, z, 0.35, 0.08, h, 6, "C8D0DA", "shiny")


# ---- Canada -------------------------------------------------------------------------------------------------------

def canada():
    shape("TWR_CA_CONDO", "Ontario and Quebec: a glass point tower of flats on a brick podium, staggered slabs.")
    lobby(8, 11, "8A4434")
    block(5.1, 14, 7.8, 10.8, "9A4A38")
    grid(6.2, 2, 3.6, 7.8, 10.8, 3.0, 1.6, 2.4, 0.2, wall="9A4A38")
    parapet(14, 7.8, 10.8, "C8C4BA", h=0.6)
    block(14.6, 86, 5, 6.4, "A", mat="glass")
    bands(15, 85, 3.0, 0.3, 5, 6.4, "E4E6E8", inset=0.0, mat="")
    line("repeat", 12, 0, 6.0, 0)
    line("box", 1.4, 17.6, 4.4, 4.4, 0.12, 2.9, "E4E6E8")
    line("repeat", 11, 0, 6.0, 0)
    line("box", -1.4, 20.6, -4.4, 4.4, 0.12, 2.9, "E4E6E8")
    piers(14.6, 86, 5, 6.4, 3, 0.45, "E4E6E8", faces=ALL, off=0.12)
    lights(15.4, 84, 3.0, 2.3, 5, 6.4, 60, w=(1.2, 3.0))
    block(86, 91, 3.4, 4.6, "E4E6E8", x=-0.6)
    face("+x", 2.86, -4, 4, 87, 89.6, "7A8086", "", )
    block(91, 91.5, 4, 5.2, "B", x=-0.6)
    aerial(-1, 91.5, 2, 5)

    shape("TWR_CA_PRAIRIE", "Prairies: a brown stone office tower, square windows, a chamfered cap for the snow.")
    block(0, 5.6, 7.8, 9.8, "4A3A34")
    block(5.6, 6.4, 8.3, 10.3, "B")
    block(6.4, 60, 7.2, 9.2, "A")
    grid(8.0, 14, 3.5, 7.2, 9.2, 2.3, 1.5, 1.9, 0.14, wall="A")
    block(60, 61, 7.6, 9.6, "A:0.8")
    line("tbox", 0, 61, 0, 7.2, 9.2, 0, 67, 0, 4.4, 6.4, "A:0.92")
    for f, at in (("+x", 5.9), ("-x", -5.9)):
        face(f, at, -5, 5, 62.6, 63.4, GLASSY, "glass")
    block(67, 68, 4.7, 6.7, "B")
    house(68, 2, 3, 3, "A:0.9")


# ---- Mexico -------------------------------------------------------------------------------------------------------

def mexico():
    shape("TWR_MX_HIGHLAND", "Highlands: a concrete office tower with deep upright fins and one coloured blind wall.")
    lobby(7.4, 10, "6A5A50")
    block(5.1, 50, 6, 9, "C8C0B0")
    grid(6.6, 12, 3.5, 6, 9, 2.6, 2.0, 2.4, 0.13, faces=("+x", "-x", "-z"), wall="C8C0B0")
    piers(5.1, 51.5, 6, 9, 8, 0.28, "D8D2C4", faces=("+x",), off=0.55)
    for k in range(8):
        block(5.1, 51.5, 0.28, 0.14, "D8D2C4", 6.27, -8.84 + k * 2.53)
    piers(5.1, 51.5, 6, 9, 8, 0.28, "D8D2C4", faces=("-x",), off=0.55)
    for k in range(8):
        block(5.1, 51.5, 0.28, 0.14, "D8D2C4", -6.27, -8.84 + k * 2.53)
    block(5.1, 55, 6.4, 0.9, "B", z=9.6)
    face("+z", 10.55, -1, 1, 7, 52, GLASSY, "glass")
    face("+z", 10.6, -1.1, 1.1, 8.8, 10.4, "B", "", rep=(12, 0, 3.5, 0))
    block(50, 51.5, 6.2, 9, "D8D2C4")
    house(51.5, 2.6, 3, 3.2, "B", -1, -3)
    for z in (2, 5):
        line("cyl", 2, 51.5, z, 1.1, 1.0, 2.0, 8, "2A2C30")

    shape("TWR_MX_COAST", "Coast: a white hotel tower stepping back in terraces, a thatched crown on top.")
    lobby(7.8, 11, "F0E8D8")
    steps = ((5.1, 23, 7.2, 10.4), (23, 37, 5.8, 8.2), (37, 49, 4.6, 6))
    for y0, y1, hx, hz in steps:
        block(y0, y1, hx, hz, "A")
        n = int((y1 - y0) / 3.4)
        grid(y0 + 0.9, n, 3.4, hx, hz, 3.0, 2.0, 2.2, 0.15, wall="A")
        slabs(y0 + 0.4, n, 3.4, hx + 0.6, hz + 0.6, "F6F4EE", h=0.35)
        parapet(y1, hx, hz, "B", h=0.6)
    for x, z in ((6.4, 9.4), (6.4, -9.4), (5, 7.2), (5, -7.2)):
        y = 23.6 if abs(z) > 8 else 37.6
        line("blob", x, y + 0.6, z, 0.8, 0.9, 0.8, "3E7A3A")
    for x in (-2.6, 2.6):
        both(49.6, 52.6, 0.16, 0.16, "7A5A38", x, 3.4)
    line("tbox", 0, 52.6, 0, 3.8, 4.8, 0, 56, 0, 0.4, 1.2, "A8884C")


# ---- Brazil and Argentina ------------------------------------------------------------------------------------------

def brazil():
    shape("TWR_BR_SUL", "South of Brazil: tiled brick flats with bay windows, barbecue flues and a tall tank house.")
    lobby(7.6, 10, "8A8478")
    block(5.1, 50, 6, 9.4, "A")
    for z in (-5, 5):
        for x in (6.6, -6.6):
            block(8, 50, 0.7, 2.2, "A:0.9", x, z)
            face("+x" if x > 0 else "-x", x + (0.75 if x > 0 else -0.75), z - 1.7, z + 1.7, 9.0, 10.8, GLASSY, "glass",
                 rep=(14, 0, 3.0, 0))
            face("+x" if x > 0 else "-x", x + (0.8 if x > 0 else -0.8), z - 2.3, z + 2.3, 8.15, 8.55, PALE, "",
                 rep=(14, 0, 3.0, 0))
    for f in ("+x", "-x"):
        face(f, 6.05 if f == "+x" else -6.05, -1.4, 1.4, 9.0, 10.6, GLASSY, "glass", rep=(14, 0, 3.0, 0))
    grid(8.0, 14, 3.0, 6, 9.4, 3.0, 1.3, 1.7, 0.14, faces=("+z", "-z"), wall="A")
    lights(9.0, 49, 3.0, 1.8, 7.36, 7.2, 22, faces=("+x",), inset=0.2, w=(1.4, 2.4))
    parapet(50, 6, 9.4, PALE, h=1.1)
    block(51.1, 58, 3, 3.2, "A", -1)
    face("+x", 2.05, -2, 2, 53, 54.6, GLASSY, "glass")
    block(58, 58.5, 3.3, 3.5, PALE, -1)
    for z in (-7.4, -6.0, 6.0, 7.4):
        block(51, 54.5, 0.35, 0.35, "9C5034", -3.5, z)
        block(54.5, 54.9, 0.55, 0.55, DARK, -3.5, z)

    shape("TWR_BR_SUDESTE", "South-east: a slab clad in small tiles, ribbon windows, standing on round columns.")
    block(0, 4.6, 3.4, 8, "B:0.8")
    for z in (-10, -3.4, 3.4, 10):
        for x in (-4.8, 4.8):
            line("cyl", x, 0, z, 0.55, 0.55, 4.8, 8, "C8C4BA")
    block(4.8, 5.8, 5.9, 11.4, PALE)
    block(5.8, 54, 5.4, 11, "A")
    bands(7.6, 53, 3.0, 1.5, 5.4, 11, GLASSY, inset=0.7)
    lights(7.6, 53, 3.0, 1.5, 5.4, 11, 54, w=(1.4, 4.4), inset=0.7)
    for z in (-7.4, 0, 7.4):
        block(5.8, 55, 5.65, 0.3, "B", z=z)
    block(54, 55, 5.6, 11.2, PALE)
    block(55, 60.5, 3, 4, "A", -1, 3)
    bands(56.4, 60, 2.6, 0.8, 3, 4, GLASSY, x=-1, z=3)
    block(60.5, 61, 3.4, 4.4, "B", -1, 3)
    aerial(-1, 61, 5, 8)
    house(55, 1.8, 2.4, 2.6, PALE, 0, -6)

    shape("TWR_BR_NORDESTE", "North-east: a slim white tower of beach flats, balconies all round, a coloured stripe.")
    lobby(6.8, 8.6, "D8CCB4")
    block(5.1, 74, 4.6, 6.2, "A")
    grid(6.2, 22, 3.05, 4.6, 6.2, 2.8, 1.9, 2.0, 0.09, wall="A")
    slabs(8.0, 22, 3.05, 5.3, 6.7, "F4F2EC", h=0.85)
    for x in (4.9, -4.9):
        block(5.1, 76, 0.35, 0.9, "B", x * 1.1)
    parapet(74, 4.6, 6.2, "F4F2EC", h=1.0)
    block(75, 79, 3, 3.6, "A")
    block(79, 79.6, 3.4, 4, "B")
    line("cyl", 0, 79.6, 0, 1.8, 1.8, 2.6, 10, "F4F2EC")
    aerial(0, 82.2, 0, 5)

    shape("TWR_BR_NORTE", "Amazon: a tower shaded by a deep slab on every floor, a wide hovering roof against rain.")
    lobby(7, 9, "7A6A58")
    block(5.1, 44, 5, 7.6, "A")
    grid(6.0, 11, 3.4, 5, 7.6, 2.5, 1.7, 2.2, 0.15, wall="A")
    slabs(8.4, 11, 3.4, 6.5, 9.1, "B", h=0.3)
    piers(5.1, 44, 5, 7.6, 3, 0.5, "A:1.1", faces=ALL, off=0.3)
    for x in (-4.2, 4.2):
        both(44, 48, 0.25, 0.25, "A:0.9", x, 6.6)
    block(44, 47, 3, 4, "A:0.9")
    line("tbox", 0, 48, 0, 7.4, 10, 0, 49.6, 0, 6, 8.6, "B:0.85")
    line("cyl", 0, 49.6, 0, 1.8, 1.8, 3, 10, "3A78A8")

    shape("TWR_BR_CENTRO", "Centre-west: a sand-coloured tower, green glass balconies, an open pergola on top.")
    lobby(7.6, 9.6, "A89070")
    block(5.1, 66, 5.8, 8, "A")
    for f in ("+x", "-x"):
        at, _, _ = plane(f, 0, 0, 5.8, 8, 0.05)
        face(f, at, -5.4, 5.4, 6, 65, GLASSY, "glass")
        face(f, at + (0.04 if f == "+x" else -0.04), -5.5, 5.5, 8.4, 9.4, "A", "", rep=(18, 0, 3.2, 0))
        balconies(f, 8.4, 18, 3.2, 5.8, 8, 0, 3.4, "5A9A80", depth=0.6, h=1.0)
    lights(9.4, 64, 3.2, 2.0, 5.8, 8, 30, faces=("+x",), w=(1.4, 1.8), inset=0.4)
    grid(6.4, 18, 3.2, 5.8, 8, 2.8, 1.3, 1.8, 0.1, faces=("+z", "-z"), wall="A")
    for z in (-7.4, 7.4):
        block(5.1, 69, 6.1, 0.8, "B", z=z)
    block(66, 67, 6, 8.2, "A:1.12")
    frame(67, 4.6, 5.4, 4.2, "F0ECE4")
    for z in (-2.6, 0, 2.6):
        block(70.9, 71.2, 4.7, 0.25, "F0ECE4", z=z)
    block(67, 69.6, 2, 2.6, "A")

    shape("TWR_AR_TERRAZA", "Argentina: a cream tower with tall French windows, iron balconies and stepped terraces.")
    lobby(7.6, 10, "6A6460")
    block(5.1, 42, 6.4, 9, "A")
    block(42, 49, 5, 7, "A")
    block(49, 54, 3.4, 4.6, "A")
    grid(6.0, 11, 3.2, 6.4, 9, 2.7, 1.2, 2.5, 0.13, wall="A")
    grid(42.8, 2, 3.0, 5, 7, 2.7, 1.2, 2.4, 0.2, wall="A")
    grid(49.6, 1, 3.0, 3.4, 4.6, 2.4, 1.2, 2.4, 0.3, wall="A")
    for f in ("+x", "+z", "-z"):
        at, u0, u1 = plane(f, 0, 0, 6.4, 9, 0.12)
        for y in (12.2, 28.2):
            if y > 20 and f != "+x":
                continue
            if f == "+x":
                block(y, y + 0.16, 0.5, 8.4, PALE, 6.8)
                line("railing", 7.28, y + 0.15, -8.4, 0, 1, 16.8, 0.9, "26282C", 8)
            else:
                block(y, y + 0.16, 5.8, 0.5, PALE, z=9.4 if f == "+z" else -9.4)
                line("railing", -5.8, y + 0.15, 9.88 if f == "+z" else -9.88, 1, 0, 11.6, 0.9, "26282C", 6)
    for y, hx, hz in ((37.6, 6.4, 9), (42, 6.4, 9), (49, 5, 7), (54, 3.4, 4.6)):
        parapet(y, hx, hz, PALE, h=0.5, out=0.3)
    line("tbox", 0, 54.5, 0, 3, 4.2, 0, 58, 0, 1.4, 2.4, "B")
    house(42.5, 0.7, 0.7, 2, "A:0.85", 5.6, -7.8)
    aerial(0, 58, 0, 5)


# ---- Russia --------------------------------------------------------------------------------------------------------

def russia():
    shape("TWR_RU_NORTHWEST", "North-west: a long pale panel house with blue-tiled stair towers standing proud of it.")
    block(0, 4.4, 5.6, 12, "8A8C90")
    block(4.4, 38, 5.2, 12, "A")
    bands(5.8, 37, 2.9, 1.5, 5.2, 12, GLASSY, inset=0.4)
    piers(4.4, 38, 5.2, 12, 10, 0.55, "A", faces=("+x", "-x"), off=0.12)
    lights(5.8, 37, 2.9, 1.5, 5.2, 12, 40, w=(1.2, 1.9), off=0.16)
    for x in (5.7, -5.7):
        for z in (-6, 6):
            block(0, 43, 0.9, 1.7, "B", x, z)
            face("+x" if x > 0 else "-x", x + (0.95 if x > 0 else -0.95), z - 0.5, z + 0.5, 6, 41, GLASSY, "glass")
            face("+x" if x > 0 else "-x", x + (1.0 if x > 0 else -1.0), z - 0.55, z + 0.55, 7.6, 8.5, "B", "",
                 rep=(11, 0, 2.9, 0))
            block(43, 43.4, 1.1, 1.9, "A:0.7", x, z)
    parapet(38, 5.2, 12, "A:0.75", h=0.6, out=0.15)
    for z in (-10, 0, 10):
        house(38.6, 1.4, 1.4, 1.8, "A:0.9", -1.5, z)

    shape("TWR_RU_CENTRE", "Centre: a point house of white panel and red brick in big checks, a stepped head.")
    lobby(7.2, 8.6, "7A6A66")
    block(5.1, 57, 6, 7.6, "A")
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 6, 7.6, 0.05)
        for k in range(5):
            a, b = (u0 + 0.02, u0 + (u1 - u0) * 0.36) if k % 2 == 0 else (u1 - (u1 - u0) * 0.36, u1 - 0.02)
            face(f, at, a, b, 5.1 + k * 10.38, 5.1 + (k + 1) * 10.38, "B", "")
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 6, 7.6, 0.1)
        step = (u1 - u0) / 4
        along = (0, step) if f[1] == "x" else (step, 0)
        face(f, at, u0 + 0.6, u0 + step - 0.6, 6.4, 8.1, GLASSY, "glass", rep=(4, along[0], 0, along[1]))
        for r in range(1, 17):
            face(f, at, u0 + 0.6, u0 + step - 0.6, 6.4 + r * 3.0, 8.1 + r * 3.0, GLASSY, "glass",
                 rep=(4, along[0], 0, along[1]))
    lights(6.4, 56, 3.0, 1.7, 6, 7.6, 40, w=(1.2, 1.6), off=0.14, inset=0.6)
    parapet(57, 6, 7.6, "E4E0D8", h=0.6)
    block(57.6, 62, 4.4, 5.6, "B")
    face("+x", 4.45, -4, 4, 59, 60.6, GLASSY, "glass")
    block(62, 66, 2.8, 3.6, "A")
    block(66, 66.6, 3.2, 4, "B")
    aerial(0, 66.6, 0, 8)

    shape("TWR_RU_VOLGA", "Volga: a yellow brick house of loggia stacks with red trim and a little metal attic.")
    block(0, 4.6, 6.4, 11, "8A5A48")
    block(4.6, 40, 5.6, 10.6, "A")
    grid(5.8, 11, 3.0, 5.6, 10.6, 3.0, 1.3, 1.6, 0.14, wall="A")
    for f in ("+x", "-x"):
        s = 1 if f == "+x" else -1
        for z in (-5.4, 5.4):
            block(7.4, 40, 0.55, 2.0, "E4E0D8", s * 6.05, z)
            face(f, s * 6.65, z - 1.8, z + 1.8, 8.6, 10.2, GLASSY, "glass", rep=(11, 0, 2.9, 0))
            block(7.0, 7.4, 0.75, 2.2, "B", s * 6.05, z)
            block(40, 40.6, 0.75, 2.2, "B", s * 6.05, z)
    for y in (16.6, 28.4):
        block(y, y + 0.35, 5.7, 10.7, "9C4432")
    block(40, 40.7, 5.9, 10.9, "9C4432")
    line("tbox", 0, 40.7, 0, 5.8, 10.8, 0, 44.5, 0, 2.6, 8.4, "B")
    for z in (-4, 4):
        house(44.5, 1.2, 1.2, 1.6, "A", 0, z)

    shape("TWR_RU_URALS", "Urals: a tower of dark brick, corner shafts and a stepped crown under a metal pyramid.")
    block(0, 5.2, 7.6, 9.6, "5A5654")
    block(5.2, 48, 5.6, 7.6, "A")
    grid(6.6, 13, 3.1, 5.6, 7.6, 2.8, 1.4, 1.8, 0.13, wall="A")
    for x in (-5.4, 5.4):
        both(5.2, 54, 1.1, 1.1, "A:0.82", x, 7.4)
        both(54, 54.5, 1.35, 1.35, "D8CCB4", x, 7.4)
        both(54.5, 57, 0.8, 0.8, "B", x, 7.4)
    parapet(48, 5.6, 7.6, "D8CCB4", h=0.6)
    block(48.6, 56, 4.2, 5.8, "A")
    grid(49.4, 2, 3.0, 4.2, 5.8, 2.6, 1.2, 2.0, 0.2, wall="A")
    block(56, 56.6, 4.6, 6.2, "D8CCB4")
    line("tbox", 0, 56.6, 0, 4.2, 5.8, 0, 66, 0, 0.3, 0.3, "B")
    aerial(0, 66, 0, 6)

    shape("TWR_RU_SIBERIA", "Siberia: a heavy panel house, painted end walls and bright upright stripes for winter.")
    block(0, 4.2, 6, 11.6, "6A6660")
    block(4.2, 34, 5.4, 11.2, "A")
    grid(5.6, 10, 2.8, 5.4, 11.2, 2.8, 1.3, 1.5, 0.15, faces=("+x", "-x"), wall="A")
    for f in ("+x", "-x"):
        at, _, _ = plane(f, 0, 0, 5.4, 11.2, 0.14)
        for z in (-8.4, 0, 8.4):
            face(f, at, z - 0.55, z + 0.55, 4.2, 34, "B", "")
    for s in (-1, 1):
        block(4.2, 37, 4.2, 0.5, "B", z=s * 11.6)
        f = "+z" if s > 0 else "-z"
        face(f, s * 12.15, -2.6, -1.2, 6, 32, GLASSY, "glass")
        face(f, s * 12.15, 1.2, 2.6, 6, 32, GLASSY, "glass")
        face(f, s * 12.2, -2.7, 2.7, 7.6, 8.8, "B", "", rep=(9, 0, 2.8, 0))
        face(f, s * 12.25, -4.2, 4.2, 33, 34.4, "F4F2EC", "")
        face(f, s * 12.25, -4.2, 4.2, 35, 36.4, "F4F2EC", "")
    parapet(34, 5.4, 11.2, "A:0.7", h=0.5, out=0.1)
    for z in (-6, 6):
        house(34.5, 2, 2, 2.6, "A:0.85", 0, z)
    for z in (-2.4, 0, 2.4):
        block(34.5, 36.6, 0.3, 0.3, "8A8E92", -2.5, z)

    shape("TWR_RU_FAREAST", "Far East: a narrow hill tower with angled bays, white floor bands and a little turret.")
    block(0, 6, 7.2, 8, "7A7470")
    block(6, 6.6, 7.5, 8.3, "A:0.8")
    block(6.6, 52, 4.4, 7, "A")
    for x, z in ((4.4, -3.4), (4.4, 3.4), (-4.4, -3.4), (-4.4, 3.4)):
        sx = 1 if x > 0 else -1
        block(6.6, 48.6, 1.5, 1.7, "A", x + sx * 0.4, z)
        f = "+x" if x > 0 else "-x"
        face(f, x + sx * 1.95, z - 1.2, z + 1.2, 8.0, 47.0, GLASSY, "glass")
        face(f, x + sx * 2.0, z - 1.3, z + 1.3, 9.6, 11.2, "A", "", rep=(12, 0, 3.2, 0))
    for z in (-7, 7):
        for s in ("+z", "-z"):
            if (s == "+z") == (z > 0):
                face(s, z + (0.05 if z > 0 else -0.05), -2.8, -0.6, 8, 9.6, GLASSY, "glass", rep=(13, 0, 3.2, 0))
                face(s, z + (0.05 if z > 0 else -0.05), 0.6, 2.8, 8, 9.6, GLASSY, "glass", rep=(13, 0, 3.2, 0))
    lights(8, 46, 3.2, 1.6, 4.4, 7, 22, faces=("+z", "-z"), w=(1.2, 1.8))
    lights(8, 46, 3.2, 1.6, 4.4, 7, 14, faces=("+x",), w=(1.0, 1.2), inset=5.6, off=0.12)
    slabs(10.4, 4, 9.6, 4.7, 7.3, "F4F0E8", h=0.4)
    parapet(52, 4.4, 7, "F4F0E8", h=0.8)
    for x, z in ((4.4, -3.4), (-4.4, 3.4)):
        line("spire", x + (0.4 if x > 0 else -0.4), 48.6, z, 2.3, 2.8, 4, "B")
    line("cyl", 0, 52.8, 0, 2.6, 2.6, 5, 8, "A")
    line("spire", 0, 57.8, 0, 3.0, 5, 8, "B")


# ---- Africa -------------------------------------------------------------------------------------------------------

def africa():
    shape("TWR_NG_LAGOS", "Lagos: a cream office tower, sun hoods on every floor, water tanks and dishes on the roof.")
    lobby(7.6, 10, "5A5650")
    block(5.1, 48, 5.8, 8.8, "A")
    bands(6.6, 47, 3.4, 2.0, 5.8, 8.8, GLASSY, inset=0.3)
    lights(6.6, 47, 3.4, 2.0, 5.8, 8.8, 32, w=(1.4, 2.6))
    slabs(8.75, 12, 3.4, 6.7, 9.7, "A:1.12", h=0.3)
    piers(5.1, 48, 5.8, 8.8, 5, 0.35, "A:0.9", faces=ALL, off=0.75)
    for z in (-8.8, -4.4, 0, 4.4, 8.8):
        for x in (6.4, -6.4):
            block(5.1, 48, 0.3, 0.17, "A:0.9", x, z)
    block(48, 50, 6.7, 9.7, "B")
    for z in (-5.5, -2.5):
        for x in (-2.2, 2.2):
            block(50, 51.4, 0.15, 0.15, DARK, x, z)
        line("cyl", 0, 51.2, z, 1.35, 1.35, 2.4, 10, "1E1E20")
    block(51.2, 51.4, 2.4, 0.2, DARK, z=-5.5)
    block(51.2, 51.4, 2.4, 0.2, DARK, z=-2.5)
    house(50, 2.4, 2.6, 3.6, "A", -1, 4.5)
    dish(3.5, 50, 7)
    dish(3.5, 50, 1.5)
    aerial(-2, 53.9, 5, 9)

    shape("TWR_NG_NORTH", "North and capital: a broad sand-coloured block, deep window slots, a shading roof.")
    block(0, 4.6, 7, 11, "8A6A4A")
    block(4.6, 30, 6.2, 11, "A")
    grid(6.0, 7, 3.4, 6.2, 11, 2.4, 0.9, 2.2, 0.18, wall="A")
    for y in (13.0, 23.2):
        block(y, y + 0.5, 6.4, 11.2, "B")
    for z in (-11, -3.7, 3.7, 11):
        for x in (6.4, -6.4):
            block(4.6, 33, 0.45, 0.45, "A:0.86", x, z)
            line("spire", x, 33, z, 0.55, 1.4, 4, "B")
    block(30, 30.8, 6.5, 11.3, "A:0.9")
    for x in (-4, 4):
        for z in (-7, 0, 7):
            block(30.8, 33.4, 0.18, 0.18, STEEL, x, z)
    block(33.4, 33.9, 5.6, 9.4, "B:0.9")

    shape("TWR_ZA_HIGHVELD", "Highveld: a brown concrete tower of ribbon windows with a taller service core.")
    block(0, 5, 7.6, 10, "5A4238")
    block(5, 58, 5.6, 8.4, "2E343C", mat="glass")
    bands(6.0, 57, 3.6, 1.7, 5.6, 8.4, "A", inset=0.0, mat="")
    for f in ALL:
        at, _, _ = plane(f, 0, 0, 5.6, 8.4, 0.3)
    slabs(6.0, 14, 3.6, 6.0, 8.8, "A", h=1.2)
    lights(7.9, 55, 3.6, 1.5, 6.0, 8.8, 46, w=(1.4, 3.4), off=0.12)
    block(5, 67, 2.2, 2.4, "A:0.85", z=9.4)
    face("+z", 11.85, -0.7, 0.7, 8, 64, GLASSY, "glass")
    face("+x", 2.25, 8.7, 10.1, 8, 64, GLASSY, "glass")
    block(67, 68.5, 2.8, 3, "A", z=9.4)
    block(58, 59.6, 6.2, 9, "A:0.9")
    line("cyl", 0, 59.6, -3, 3.4, 3.4, 2.8, 12, "A")
    line("cyl", 0, 62.4, -3, 3.9, 3.9, 0.5, 12, "B")
    aerial(0, 68.5, 9.4, 8)

    shape("TWR_ZA_COAST", "Cape and Natal coast: white flats with wrapped corner balconies and a curved top floor.")
    lobby(7.4, 10.4, "C8BCA8")
    block(5.1, 40, 5.2, 9, "A")
    grid(6.0, 9, 3.75, 5.2, 9, 2.8, 2.0, 2.4, 0.12, wall="A")
    for z in (-9, 9):
        line("repeat", 9, 0, 3.75, 0)
        line("cyl", 5.2, 8.4, z, 1.8, 1.8, 0.9, 6, "F6F4EE")
    balconies("+x", 8.4, 9, 3.75, 5.2, 9, 0, 9, "F6F4EE", depth=0.6, h=0.9)
    parapet(40, 5.2, 9, "B", h=0.7)
    block(40.7, 43.6, 3.4, 5, "A")
    line("cyl", 0, 40.7, 5, 3.4, 3.4, 2.9, 12, "A")
    face("+x", 3.45, -4, 4, 41.6, 43, GLASSY, "glass")
    block(43.6, 44.2, 3.9, 5.2, "B")
    line("cyl", 0, 43.6, 5, 3.9, 3.9, 0.6, 12, "B")
    house(44.2, 1.6, 1.6, 2.4, "A", -0.5, -2.5)

    shape("TWR_MA_BLOCK", "Maghreb: a white block with shuttered windows, a balcony floor, dishes on a flat roof.")
    lobby(7.6, 11, "C8B89C")
    block(5.1, 34, 6, 10.6, "A")
    grid(6.2, 9, 3.0, 6, 10.6, 2.9, 1.1, 1.8, 0.14, wall="A")
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 6, 10.6, 0.09)
        n = max(1, int((u1 - u0 - 0.6) / 2.9 + 0.5))
        step = (u1 - u0) / n
        along = (0, step) if f[1] == "x" else (step, 0)
        for r in (1, 4, 7):
            face(f, at, u0 + step / 2 - 1.05, u0 + step / 2 - 0.55, 6.2 + r * 3.0, 8.0 + r * 3.0, "B", "",
                 rep=(n, along[0], 0, along[1]))
            face(f, at, u0 + step / 2 + 0.55, u0 + step / 2 + 1.05, 6.2 + r * 3.0, 8.0 + r * 3.0, "B", "",
                 rep=(n, along[0], 0, along[1]))
    for f in ("+x", "-x"):
        balconies(f, 8.8, 3, 9.0, 6, 10.6, 0, 9.8, "A:1.08", depth=0.6, h=1.0)
    parapet(34, 6, 10.6, "B", h=0.3, out=0.3)
    block(34.3, 35.6, 6, 10.6, "A")
    house(35.6, 2.4, 2.8, 3, "A", -2, -4)
    for x, z in ((3, 2), (3, 6), (-2, 7), (4, -8)):
        dish(x, 35.6, z)


# ---- Europe -------------------------------------------------------------------------------------------------------

def europe():
    shape("TWR_DE_HOCHHAUS", "Germany: a white tower of flats of the seventies, staggered halves, coloured loggias.")
    block(0, 4.6, 6.6, 10, "6A6C70")
    block(4.6, 44, 5, 5.2, "A", 0.9, -4.6)
    block(4.6, 50, 5, 5.2, "A", -0.9, 4.6)
    for x, z, top, rows in ((0.9, -4.6, 44, 13), (-0.9, 4.6, 50, 15)):
        grid(5.8, rows, 2.9, 5, 5.2, 2.6, 1.5, 1.5, 0.12, x=x, z=z, faces=("+x", "-x"), wall="A")
        for f in ("+x", "-x") if z > 0 else ("+x",):
            balconies(f, 8.4, rows - 1, 2.9, 5, 5.2, 2.6 if z > 0 else -2.6, 1.7, "B", depth=0.45, h=1.1, x=x, z=z)
        parapet(top, 5, 5.2, "5A5E64", x=x, z=z, h=0.8, out=0.15)
    grid(5.8, 13, 2.9, 5, 5.2, 2.6, 1.2, 1.5, 0.12, x=0.9, z=-4.6, faces=("-z",), wall="A")
    grid(5.8, 15, 2.9, 5, 5.2, 2.6, 1.2, 1.5, 0.12, x=-0.9, z=4.6, faces=("+z",), wall="A")
    house(50.8, 2, 2.4, 3.4, "8A8E94", -0.9, 4.6)
    aerial(-0.9, 54.5, 4.6, 6)
    house(44.8, 1.8, 2, 2, "8A8E94", 0.9, -5)

    shape("TWR_ES_LADRILLO", "Spain: a red brick block of flats, white terraces, green awnings and a set-back attic.")
    lobby(7.4, 10.4, "B8B0A4")
    block(5.1, 36, 5.6, 9.8, "A")
    grid(6.0, 10, 3.0, 5.6, 9.8, 3.1, 1.6, 2.2, 0.14, faces=("+z", "-z", "-x"), wall="A")
    grid(6.0, 10, 3.0, 5.6, 9.8, 3.1, 2.2, 2.3, 0.14, faces=("+x",), wall="A")
    for mid in (-5.6, 5.6):
        balconies("+x", 8.4, 9, 3.0, 5.6, 9.8, mid, 3.2, "F0ECE4", depth=0.7, h=0.95)
        for r in (0, 2, 3, 6, 8):
            if (r + (mid > 0)) % 3:
                line("quad", 5.66, 11.1 + r * 3.0, mid - 2.2, 7.1, 10.3 + r * 3.0, mid - 2.2, 7.1, 10.3 + r * 3.0,
                     mid + 0.8, 5.66, 11.1 + r * 3.0, mid + 0.8, "B", "")
    balconies("-x", 8.4, 9, 3.0, 5.6, 9.8, 0, 3, "F0ECE4", depth=0.6, h=0.95)
    block(36, 36.6, 6, 10.2, "F0ECE4")
    block(36.6, 39.8, 3.8, 7.6, "A", -0.8)
    face("+x", 3.05, -6.8, 6.8, 37.2, 39, GLASSY, "glass")
    block(39.8, 40.3, 4.8, 8.4, "F0ECE4", -0.2)
    for z in (-5, 0, 5):
        block(40.3, 41.8, 0.5, 0.5, "A:0.8", -2, z)
    aerial(-3, 40.3, 7, 4)

    shape("TWR_GB_SLAB", "Britain: a concrete council tower of the sixties with coloured panels under the windows.")
    block(0, 4.6, 6.4, 9, "6A6864")
    block(4.6, 56, 5.6, 8.4, "A")
    bands(6.6, 55, 2.9, 1.3, 5.6, 8.4, GLASSY, inset=0.4)
    bands(5.5, 55, 2.9, 1.0, 5.6, 8.4, "B", inset=2.0, mat="")
    lights(6.6, 55, 2.9, 1.3, 5.6, 8.4, 40, w=(1.2, 2.2))
    piers(4.6, 56, 5.6, 8.4, 3, 0.7, "A:1.08", faces=ALL, off=0.3)
    for x in (-5.6, 5.6):
        both(4.6, 56, 0.5, 0.5, "A:0.82", x, 8.4)
    block(56, 57, 6.2, 9, "A:0.8")
    block(57, 61, 3.4, 4.4, "A")
    face("+x", 3.45, -3.6, 3.6, 58, 60, DARK, "")
    block(61, 61.5, 3.8, 4.8, "A:0.8")
    for z in (-6, 6):
        block(57, 59.4, 0.1, 0.1, STEEL, 2, z)
    aerial(0, 61.5, 2, 6)

    shape("TWR_PL_BLOK", "Poland: an eleven-storey block freshly painted in broad pastel fields, roof vents.")
    block(0, 4.4, 5.8, 11.8, "8A8680")
    block(4.4, 36, 5.4, 11.6, "A")
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 5.4, 11.6, 0.05)
        w = u1 - u0
        face(f, at, u0 + 0.02, u0 + w * 0.3, 4.4, 27.2, "B", "")
        face(f, at, u0 + w * 0.62, u1 - 0.02, 15.8, 36, "B", "")
        face(f, at, u0 + w * 0.3, u0 + w * 0.62, 4.4, 10.1, "A:0.75", "")
    for f in ALL:
        at, u0, u1 = plane(f, 0, 0, 5.4, 11.6, 0.1)
        n = 7 if f[1] == "x" else 3
        step = (u1 - u0) / n
        along = (0, step) if f[1] == "x" else (step, 0)
        for r in range(11):
            face(f, at, u0 + 0.6, u0 + step - 0.6, 5.4 + r * 2.8, 6.9 + r * 2.8, GLASSY, "glass",
                 rep=(n, along[0], 0, along[1]))
    lights(5.4, 35, 2.8, 1.5, 5.4, 11.6, 36, w=(1.4, 1.8), off=0.14, inset=0.6)
    parapet(36, 5.4, 11.6, "F0ECE4", h=0.5, out=0.15)
    for z in (-7.5, 0, 7.5):
        house(36.5, 1.6, 1.6, 2.2, "A:0.9", -1, z)
    for z in (-10, -4, 4, 10):
        block(36.5, 37.8, 0.35, 0.35, "9A9690", 2.5, z)

    shape("TWR_IT_CONDOMINIO", "Italy: an ochre condominium, long balconies, roller shutters and a tiled attic.")
    lobby(7.4, 10.6, "9A9288")
    block(5.1, 30, 5.6, 10, "A")
    grid(6.0, 8, 3.0, 5.6, 10, 2.9, 1.3, 2.2, 0.1, wall="A")
    for f in ("+x", "-x"):
        balconies(f, 8.6, 8, 3.0, 5.6, 10, 0, 9, "E8E0D0", depth=0.65, h=0.25)
        s = 1 if f == "+x" else -1
        line("repeat", 8, 0, 3.0, 0)
        line("box", s * 6.86, 9.75, 0, 0.04, 0.05, 9, "3A4A40")
        for z in (-9, -3, 3, 9):
            block(8.6, 30, 0.04, 0.04, "3A4A40", s * 6.86, z)
    for f in ("+z", "-z"):
        balconies(f, 8.6, 8, 3.0, 5.6, 10, 0, 2.6, "E8E0D0", depth=0.5, h=1.0)
    block(30, 30.5, 6.4, 10.8, "E8E0D0")
    block(30.5, 33, 4.4, 8.6, "A")
    face("+x", 4.45, -7.6, 7.6, 30.8, 32.4, GLASSY, "glass")
    line("hip", 0, 33, 0, 5, 9.2, 2.2, 0.3, "B")
    for z in (-4, 3):
        block(33.4, 36.4, 0.4, 0.4, "A:0.85", -1.6, z)


def build():
    usa()
    canada()
    mexico()
    brazil()
    russia()
    africa()
    europe()


HEAD = """# Ordinary high-rises of the Americas, Russia, Africa and Europe (data/architecture.txt, "Skylines World", says where
# they stand). A: walls, B: roofs and accents, C: the windows' light. Below 4.2 m the front (+x) is plain: shops are
# baked there. Written by tools/towers/make_towers_world.py: change a tower there, not here."""


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "..", "data", "landmarks",
                                                              "96-towers-world.txt")
    build()
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(HEAD + "\n" + "\n".join(OUT) + "\n")


if __name__ == "__main__":
    main()
