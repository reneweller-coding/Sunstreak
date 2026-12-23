"""Helpers that write the tower shapes of data/landmarks/96-towers.txt in the shape language."""
import random

OUT = []                      # lines of the file
GLASSY = "2E3A48"             # a dark window band by day


def fmt(v):
    s = ("%.2f" % v).rstrip("0").rstrip(".")
    return "0" if s == "-0" else s


WARM = random.Random(7)


def line(*w):
    # Most places keep a dark window light (C), which hardly shows at night: the greater part of the lit panes is a
    # dull warm tone of its own, quiet by day and bright after dark.
    if len(w) > 2 and w[-2:] == ("C", "lit") and WARM.random() < 0.65:
        w = w[:-2] + (WARM.choice(("7A6440", "7A6440", "66583C")), "lit")
    OUT.append("    " + " ".join(fmt(x) if isinstance(x, (int, float)) else x for x in w if x != ""))


def shape(name, *comment):
    OUT.append("")
    OUT.append("shape " + name)
    for c in comment:
        OUT.append("    # " + c)
    random.seed(name)


def block(y0, y1, hx, hz, col, x=0.0, z=0.0, mat=""):
    """a box from height y0 to y1"""
    line("box", x, (y0 + y1) / 2, z, hx, (y1 - y0) / 2, hz, col, mat)


def face(f, at, u0, u1, y0, y1, col, mat="", rep=None):
    """a flat quad on a face: f is + or - x or z, at its plane, u0..u1 along it"""
    if rep and rep[0] > 1:
        line("repeat", rep[0], rep[1], rep[2], rep[3])
    if f == "+x":
        p = (at, y0, u0, at, y0, u1, at, y1, u1, at, y1, u0)
    elif f == "-x":
        p = (at, y0, u1, at, y0, u0, at, y1, u0, at, y1, u1)
    elif f == "+z":
        p = (u1, y0, at, u0, y0, at, u0, y1, at, u1, y1, at)
    else:
        p = (u0, y0, at, u1, y0, at, u1, y1, at, u0, y1, at)
    line("quad", *p, col, mat)


def plane(f, x, z, hx, hz, off):
    """the plane of a face of a box and its range along it"""
    if f[1] == "x":
        return x + (hx + off) * (1 if f[0] == "+" else -1), z - hz, z + hz
    return z + (hz + off) * (1 if f[0] == "+" else -1), x - hx, x + hx


ALL = ("+x", "+z", "-z", "-x")
SEEN = ("+x", "+z", "-z")


def bands(y0, y1, storey, h, hx, hz, col=GLASSY, x=0.0, z=0.0, faces=ALL, inset=0.5, mat="glass"):
    """a window band per storey on the faces"""
    n = int((y1 - y0 - h) / storey + 1e-6) + 1
    for f in faces:
        at, u0, u1 = plane(f, x, z, hx, hz, 0.05)
        face(f, at, u0 + inset, u1 - inset, y0, y0 + h, col, mat, rep=(n, 0, storey, 0))


def lights(y0, y1, storey, h, hx, hz, count, x=0.0, z=0.0, faces=SEEN, inset=0.5, w=(2.2, 4.0), col="C", off=0.09):
    """lit windows, irregular, on the rows of the bands"""
    n = int((y1 - y0 - h) / storey + 1e-6) + 1
    taken = set()
    for i in range(count):
        f = faces[i % len(faces)]
        at, u0, u1 = plane(f, x, z, hx, hz, off)
        u0 += inset + 0.1
        u1 -= inset + 0.1
        for attempt in range(30):
            r = random.randrange(n)
            ww = min(random.uniform(*w), u1 - u0)
            slots = max(1, int((u1 - u0) / (ww + 0.3)))
            s = random.randrange(slots)
            if (f, r, s) not in taken:
                break
        else:
            continue
        taken.add((f, r, s))
        a = u0 + s * (u1 - u0) / slots
        face(f, at, a, min(u1, a + ww), y0 + r * storey + 0.15, y0 + r * storey + h - 0.15, col, "lit")


def piers(y0, y1, hx, hz, count, width, col, x=0.0, z=0.0, faces=SEEN, off=0.14, mat=""):
    """upright strips spread over the faces, the outer ones at the corners"""
    for f in faces:
        at, u0, u1 = plane(f, x, z, hx, hz, off)
        u0 += 0.02
        u1 -= 0.02 + width
        step = (u1 - u0) / max(1, count - 1)
        face(f, at, u0, u0 + width, y0, y1, col, mat, rep=(count, 0 if f[1] == "x" else step, 0,
                                                             step if f[1] == "x" else 0))


def tank(x, y, z, r=1.4):
    """a wooden water tank on legs, as they stand on the roofs of New York and Mumbai"""
    for sx in (-1, 1):
        line("box", x + sx * r * 0.6, y + 0.8, z, 0.12, 0.8, r * 0.7, "3A3430")
    line("cyl", x, y + 1.6, z, r, r, r * 1.9, 8, "7A5A40")
    line("spire", x, y + 1.6 + r * 1.9, z, r * 1.15, r * 0.8, 8, "4A4440")


def aerial(x, y, z, h, r=0.2):
    line("tube", x, y, z, x, y + h, z, r, 4, "8A9098")
    line("box", x, y + h + 0.3, z, 0.3, 0.3, 0.3, "FF3020", "glow")


def mast(x, y, z, h, r):
    line("cyl", x, y, z, r, 0.12, h, 6, "C8D0DA", "shiny")
    line("box", x, y + h + 0.3, z, 0.3, 0.3, 0.3, "FF3020", "glow")


def grid(y0, rows, storey, hx, hz, spacing, ww, wh, lit, x=0.0, z=0.0, faces=ALL, wall="A:0.96", col=GLASSY):
    """a wall of windows for few triangles: dark upright strips, the wall's bands across them, lit panes between"""
    y1 = y0 + rows * storey
    for f in faces:
        at, u0, u1 = plane(f, x, z, hx, hz, 0.04)
        n = max(1, int((u1 - u0 - 0.6) / spacing + 0.5))
        step = (u1 - u0) / n
        along = (0, step) if f[1] == "x" else (step, 0)
        face(f, at, u0 + (step - ww) / 2, u0 + (step + ww) / 2, y0, y1, col, "glass",
             rep=(n, along[0], 0, along[1]))
        top, v0, v1 = plane(f, x, z, hx, hz, 0.11)
        face(f, top, v0 + 0.02, v1 - 0.02, y0 + wh, y0 + storey, wall, rep=(rows, 0, storey, 0))
        if f == "-x":
            continue
        mid, _, _ = plane(f, x, z, hx, hz, 0.075)
        spots = [(i, r) for i in range(n) for r in range(rows)]
        for i, r in random.sample(spots, int(len(spots) * lit + 0.5)):
            a = u0 + i * step + (step - ww) / 2
            face(f, mid, a, a + ww, y0 + r * storey, y0 + r * storey + wh, "C", "lit")
