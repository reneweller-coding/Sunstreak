import math

from kit import *


def ring(sides, rx, rz, phase=0.0, x=0.0, z=0.0):
    """the corners of a polygon in plan; the first edge's middle looks to the road when phase is half a side"""
    return [(x + rx * math.cos(phase + 2 * math.pi * i / sides), z + rz * math.sin(phase + 2 * math.pi * i / sides))
            for i in range(sides)]


def wall(p0, p1, y0, y1, col, mat="", q0=None, q1=None):
    """one side of a prism from the edge p0-p1 up to the edge q0-q1 (the same, when not given); seen from outside"""
    q0, q1 = q0 or p0, q1 or p1
    line("quad", p1[0], y0, p1[1], p0[0], y0, p0[1], q0[0], y1, q0[1], q1[0], y1, q1[1], col, mat)


def prism(bottom, top, y0, y1, col, mat=""):
    n = len(bottom)
    for i in range(n):
        j = (i + 1) % n
        wall(bottom[i], bottom[j], y0, y1, col, mat, top[i], top[j])


def cap(pts, y, col, mat=""):
    for i in range(1, len(pts) - 1):
        line("tri", pts[0][0], y, pts[0][1], pts[i + 1][0], y, pts[i + 1][1], pts[i][0], y, pts[i][1], col, mat)


def grow(pts, d):
    """the polygon pushed out from the y axis by d"""
    out = []
    for x, z in pts:
        r = math.hypot(x, z) or 1.0
        out.append((x * (1 + d / r), z * (1 + d / r)))
    return out


def prism_lights(pts, y0, storey, rows, h, count, col="C"):
    edges = [i for i in range(len(pts)) if pts[i][0] + pts[(i + 1) % len(pts)][0] > -2]
    big = grow(pts, 0.12)
    for k in range(count):
        i = edges[k % len(edges)]
        a, b = big[i], big[(i + 1) % len(pts)]
        u = random.uniform(0.05, 0.6)
        v = u + random.uniform(0.2, 0.35)
        y = y0 + random.randrange(rows) * storey
        lerp = lambda t: (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
        wall(lerp(u), lerp(v), y + 0.15, y + h - 0.15, col, "lit")


def skin_lights(lo, hi, y0, h, count):
    """lit panes lying on the slanting sides of a prism that twists, a little proud of them"""
    n = len(lo)
    big_lo, big_hi = grow(lo, 0.45), grow(hi, 0.45)
    edges = [i for i in range(n) if big_lo[i][0] + big_lo[(i + 1) % n][0] > -2]
    for i in random.sample(edges, min(count, len(edges))):
        j = (i + 1) % n
        u = random.uniform(0.15, 0.55)

        def at(t, v):
            a = [big_lo[i][c] + (big_lo[j][c] - big_lo[i][c]) * t for c in (0, 1)]
            b = [big_hi[i][c] + (big_hi[j][c] - big_hi[i][c]) * t for c in (0, 1)]
            return a[0] + (b[0] - a[0]) * v, y0 + h * v, a[1] + (b[1] - a[1]) * v

        line("quad", *at(u + 0.28, 0.3), *at(u, 0.3), *at(u, 0.65), *at(u + 0.28, 0.65), "C", "lit")


def china():
    shape("TWR_SHANGHAI_LOTUS", "An office tower of Shanghai: an eight-sided glass shaft with light bands and a crown of",
          "petals that opens to the sky like a lotus.")
    block(0, 5, 9, 9, "C4C0B8")
    base = ring(8, 8.5, 8.5, math.pi / 8)
    top = ring(8, 7.0, 7.0, math.pi / 8)
    prism(base, top, 5, 110, "6C90AC", "glass")
    for k in range(12):
        t = (k + 1) / 13.0
        r = 8.5 - 1.5 * t + 0.12
        pts = ring(8, r, r, math.pi / 8)
        prism(pts, pts, 5 + 105 * t, 5 + 105 * t + 1.0, "D0D8E0" if k % 4 != 3 else "70E0F0", "" if k % 4 != 3 else "lit")
    prism_lights(ring(8, 7.8, 7.8, math.pi / 8), 9, 4.0, 24, 2.4, 50)
    cap(top, 110, "8890A0")
    petals = ring(8, 7.0, 7.0, math.pi / 8)
    tips = ring(8, 10.5, 10.5, math.pi / 4)
    for i in range(8):
        a, b = petals[i], petals[(i + 1) % 8]
        tip = tips[i]
        line("tri", b[0], 110, b[1], a[0], 110, a[1], tip[0], 126, tip[1], "E8ECF0", "shiny")
        line("tri", a[0], 110, a[1], b[0], 110, b[1], tip[0], 126, tip[1], "F0B8D0", "lit")
    mast(0, 110, 0, 30, 1.6)

    shape("TWR_SHANGHAI_OPENING", "A tapering blade of glass with a great opening near its top, the edges lit.")
    block(0, 5, 8, 10, "B8BCC0")
    line("tbox", 0, 5, 0, 7, 9.5, 0, 100, 0, 5, 7.5, "5C84A8", "glass")
    for sz in (-1, 1):
        line("tbox", 0, 100, sz * 5.6, 5, 1.9, 0, 124, sz * 4.6, 3.6, 1.2, "5C84A8", "glass")
        for x, w in ((7.1, 0.35),):
            line("quad", x, 5, sz * 9.5 - 0.3, x, 5, sz * 9.5 + 0.3, 5.1, 100, sz * 7.5 + 0.3, 5.1, 100,
                 sz * 7.5 - 0.3, "90F0FF", "lit")
    block(124, 127, 3.8, 6.2, "D0D6DE")
    for k in range(10):
        y = 12 + 8.6 * k
        t = (y - 5) / 95.0
        hx, hz = 7 - 2 * t, 9.5 - 2 * t
        face("+x", hx + 0.08, -hz + 0.4, hz - 0.4, y, y + 0.7, "C8D4DC")
        face("+z", hz + 0.08, -hx + 0.4, hx - 0.4, y, y + 0.7, "C8D4DC")
        face("-z", -hz - 0.08, -hx + 0.4, hx - 0.4, y, y + 0.7, "C8D4DC")
        for i in range(5):
            u = random.uniform(-hz + 1.5, hz - 4.5)
            h = y + random.choice((1.8, 4.6))
            face("+x", hx - 0.1 + 0.3, u, u + random.uniform(1.8, 3.4), h, h + 1.6, "C", "lit")
    aerial(0, 127, -5, 9, 0.15)

    shape("TWR_SHANGHAI_NEEDLE", "A tower in steps of silver and glass ending in a needle, rings of light at every step.")
    block(0, 5, 9, 9, "C4C0B8")
    y = 5.0
    for r, h in ((8.0, 46), (6.6, 30), (5.0, 22), (3.4, 14)):
        pts = ring(8, r, r, math.pi / 8)
        prism(pts, pts, y, y + h, "7898B0", "glass")
        for i in range(8):
            a = grow(pts, 0.14)[i]
            line("tube", a[0], y, a[1], a[0], y + h, a[1], 0.28, 3, "D8DEE4", "shiny")
        for k in range(1, int(h / 4.4)):
            big = grow(pts, 0.08)
            prism(big, big, y + 4.4 * k, y + 4.4 * k + 0.5, "B8C4CC")
        prism_lights(pts, y + 1.0, 4.4, int(h / 4.4), 2.4, int(h / 3.2))
        big = grow(pts, 0.4)
        prism(big, big, y + h - 0.6, y + h + 0.6, "F8D880", "lit")
        cap(big, y + h + 0.6, "A0A8B0")
        y += h
    line("spire", 0, y, 0, 2.6, 16, 8, "C8D0DA", "shiny")
    mast(0, y + 8, 0, 26, 0.6)

    shape("TWR_BEIJING_BROAD", "A broad block of Beijing: pale walls, window bands, red uprights at the entrance, and on",
          "the roof pavilions with curved tiled eaves.")
    block(0, 36, 7, 13, "A")
    grid(5.6, 9, 3.3, 7, 13, 3.0, 1.6, 1.9, 0.14, wall="A")
    block(4.4, 5.2, 7.25, 13.25, "A:0.78")
    block(35.4, 36.4, 7.3, 13.3, "A:0.82")

    def roof(y, x, z, hx, hz, h):
        block(y, y + h, hx, hz, "983828", x, z)
        face("+x", x + hx + 0.06, z - hz + 0.6, z + hz - 0.6, y + 0.5, y + h - 0.6, "C", "lit")
        line("hip", x, y + h, z, hx, hz, 2.6, 1.4, "B")
        for sx in (-1, 1):
            for sz in (-1, 1):
                line("tri", x + sx * (hx + 0.6), y + h - 0.1, z + sz * (hz + 1.4), x + sx * (hx + 1.4), y + h - 0.1,
                     z + sz * (hz + 0.6), x + sx * (hx + 1.8), y + h + 1.0, z + sz * (hz + 1.8), "B")

    roof(36.4, 0, 0, 4, 5, 3.6)
    roof(36.4, 0, -9.6, 3, 2.2, 2.4)
    roof(36.4, 0, 9.6, 3, 2.2, 2.4)
    line("spire", 0, 42.6, 0, 0.6, 3, 6, "D8B040", "shiny")


def seoul():
    for name, number, floors, hz in (("TWR_SEOUL_APT", "104", 18, 11), ("TWR_SEOUL_APT_TALL", "207", 25, 8.5)):
        h = 5 + 2.9 * floors
        shape(name, "A slab of flats of Korea: white, a coloured stripe up the end and along the top, a big number.")
        block(0, h, 5, hz, "A")
        grid(5.4, floors, 2.9, 5, hz, 3.3, 2.2, 1.5, 0.14, wall="A", faces=("+x", "-x"))
        # the end walls: the stripe and the number
        for f, at in (("+z", hz), ("-z", -hz)):
            s = 1 if at > 0 else -1
            face(f, at + 0.06 * s, 0.4, 3.6, 4.4, h, "B")
            face(f, at + 0.1 * s, -0.8, 0.0, 4.4, h, "B:0.7")
        for f, at in (("+x", 5.0),):
            face(f, at + 0.16, -hz + 0.05, hz - 0.05, h - 2.6, h - 0.4, "B")
            for z in (-hz + 0.35, 0.0, hz - 0.35):
                face(f, at + 0.2, z - 0.3, z + 0.3, 4.4, h, "F4F4F0")
        cap_height, half = (3.0, 3.5) if hz > 10 else (2.2, 2.9)
        # the narrow slab has room for one number only
        for z in ((-hz * 0.5, hz * 0.5) if hz > 10 else (0.0,)):
            face("+x", 5.24, z - half, z + half, h - 8.6, h - 4.4, "F4F4F0")
            line("text", 5.3, h - 6.5, z, cap_height, "30343C", number)
        block(h, h + 0.8, 5.1, hz + 0.1, "D8D8D4")
        for z in (-hz * 0.55, hz * 0.55):
            block(h + 0.8, h + 4.2, 3, 2.2, "A", 0, z)
            block(h + 4.2, h + 5.0, 3.2, 2.4, "B", 0, z)
        aerial(0, h + 5, hz * 0.55, 4, 0.08)

    shape("TWR_SEOUL_GOLD", "An office of gold glass with a slanted top, as they shine along the avenues of Seoul.")
    block(0, 5, 8, 10, "5A5450")
    block(5, 74, 6.5, 8.5, "B8904C", mat="glass")
    line("quad", 6.5, 74, -8.5, 6.5, 74, 8.5, -6.5, 84, 8.5, -6.5, 84, -8.5, "C8A460", "glass")
    line("tri", -6.5, 74, 8.5, 6.5, 74, 8.5, -6.5, 84, 8.5, "B8904C", "glass")
    line("tri", 6.5, 74, -8.5, -6.5, 74, -8.5, -6.5, 84, -8.5, "B8904C", "glass")
    face("-x", -6.5, -8.5, 8.5, 74, 84, "B8904C", "glass")
    bands(8.0, 73, 3.8, 0.45, 6.5, 8.5, "6A5434", inset=0.0, mat="")
    piers(5, 74, 6.5, 8.5, 5, 0.25, "E0C890", faces=SEEN, off=0.14)
    lights(9.0, 72, 3.8, 2.4, 6.5, 8.5, 50, w=(1.8, 3.6))
    aerial(-5, 84, 0, 8, 0.15)


def southeast():
    shape("TWR_SG_HDB", "A housing block of Singapore: open corridors in bands, a coloured gable at each end of the",
          "roof, two sky gardens, the lift shaft in colour.")
    block(0, 4.6, 6, 12, "C8C4BC")
    block(4.6, 56, 5.5, 12, "A")
    for k in range(16):
        y = 5.2 + 3.2 * k
        if k in (5, 11):
            face("+x", 5.56, -11.4, 11.4, y, y + 3.0, "2A3028")
            for z in (-8.5, -3.0, 3.0, 8.5):
                line("blob", 5.6, y + 1.0, z, 0.6, 0.9, 1.5, "3E8438", 0.5)
            continue
        face("+x", 5.58, -11.4, 11.4, y + 1.1, y + 2.7, "46525C", "glass")
        for i in range(2):
            z = random.uniform(-11, 8)
            face("+x", 5.63, z, z + random.uniform(1.4, 3), y + 1.2, y + 2.6, "C", "lit")
        block(y, y + 0.9, 0.3, 12, "F0ECE4" if k % 5 else "B", x=5.7)
    bands(6.3, 55, 3.2, 1.3, 5.5, 12, "46525C", faces=("+z", "-z", "-x"), inset=1.4)
    lights(6.3, 55, 3.2, 1.3, 5.5, 12, 8, faces=("+z", "-z"), inset=1.4, w=(1.2, 2.4))
    block(4.6, 60, 1.0, 1.6, "B", x=6.0, z=0)
    for z in (-12, -4, 4):
        line("tri", 5.62, 56, z, 5.62, 56, z + 8, 5.62, 61.5, z + 4, "B")
        line("quad", 5.5, 56, z + 8, -5.5, 56, z + 8, -5.5, 61.5, z + 4, 5.5, 61.5, z + 4, "B:0.8")
        line("quad", -5.5, 56, z, 5.5, 56, z, 5.5, 61.5, z + 4, -5.5, 61.5, z + 4, "B:0.7")
        line("tri", -5.5, 56, z + 8, -5.5, 56, z, -5.5, 61.5, z + 4, "B:0.8")

    shape("TWR_SG_GREEN", "A green tower of the tropics: white curved floors, gardens hanging on every third one.")
    block(0, 5, 8, 9, "C8C4BC")
    pts = ring(10, 6.5, 8.0, math.pi / 10)
    prism(pts, pts, 5, 74, "567888", "glass")
    for k in range(17):
        y = 5 + 4.0 * k
        big = grow(pts, 0.5 if k % 2 else 0.9)
        prism(big, big, y, y + 0.7, "F0EEE6")
        if k % 3 == 2:
            green = grow(pts, 1.0)
            for i in (9, 0, 2, 4):
                a, b = green[i], green[(i + 1) % 10]
                wall(a, b, y + 0.7, y + 2.0, random.choice(("3E8A38", "56A044", "2E7440")))
                wall(a, b, y - random.uniform(0.6, 2.2), y, "3E8A38")
    prism_lights(pts, 6.0, 4.0, 17, 2.6, 40)
    cap(grow(pts, 0.9), 74, "8A9A78")
    for x, z, r in ((2, -3, 2.0), (-1, 3, 2.4), (3, 4, 1.6)):
        line("blob", x, 75.5, z, r, r, r, "3E8438", 0.5)
    block(74, 80, 1.6, 2.4, "E0DED6", -2.5, 0)

    shape("TWR_BKK_CONDO", "A condominium of Bangkok or Jakarta: white, set back in terraces near the top, plants on",
          "the terraces, rows of balconies.")
    block(0, 4.6, 8, 11, "C8C0B0")
    steps = ((4.6, 52, 6.5, 10.0, 0.0), (52, 62, 6.0, 7.5, -1.8), (62, 70, 5.5, 5.0, -3.2), (70, 76, 5.0, 3.0, -4.0))
    for y0, y1, hx, hz, z in steps:
        block(y0, y1, hx, hz, "A", 0, z)
        for k in range(int((y1 - y0 - 1) / 3.3)):
            y = y0 + 0.8 + 3.3 * k
            face("+x", hx + 0.05, z - hz + 0.5, z + hz - 0.5, y + 0.9, y + 2.5, "46586A", "glass")
            block(y, y + 0.9, 0.45, hz - 0.3, "F4F2EC", hx + 0.45, z)
            if random.random() < 0.6:
                u = z + random.uniform(-hz + 0.6, hz - 3.2)
                face("+x", hx + 0.09, u, u + random.uniform(1.4, 2.8), y + 1.0, y + 2.4, "C", "lit")
        bands(y0 + 1.6, y1 - 0.5, 3.3, 1.5, hx, hz, "46586A", z=z, faces=("+z", "-z"), inset=1.0)
        lights(y0 + 1.6, y1 - 0.5, 3.3, 1.5, hx, hz, 5, z=z, faces=("+z", "-z"), inset=1.0, w=(1.2, 2.2))
        block(y1, y1 + 0.6, hx + 0.2, hz + 0.2, "B", 0, z)
        for i in range(3):
            line("blob", random.uniform(1, hx - 1), y1 + 1.2, z + hz - 0.8 - 0.3 * i, 0.7, 0.9, 0.8, "3E8A38", 0.5)
    for z in (-6.8, 0.2, 6.8):
        face("+x", 6.62 + 0.3, z - 0.35, z + 0.35, 4.6, 52, "A:0.9")
    mast(0, 76.6, -4, 8, 0.4)

    shape("TWR_BKK_CROWN", "A tall tower crowned like a temple: tiers of gilded gables narrowing to a golden point.")
    block(0, 5, 8, 8, "C8BCA0")
    block(5, 80, 6, 6, "A")
    grid(6.0, 19, 3.8, 6, 6, 3.0, 1.8, 2.3, 0.13, wall="A")
    for u in (-5.8, 5.4):
        face("+x", 6.2, u, u + 0.4, 5, 80, "B")
    y = 80.0
    for r in (6.6, 5.0, 3.6, 2.4):
        block(y, y + 0.8, r, r, "D8B048", mat="shiny")
        block(y + 0.8, y + 4.2, r * 0.68, r * 0.68, "A")
        face("+x", r * 0.68 + 0.05, -r * 0.4, r * 0.4, y + 1.2, y + 3.6, "FFD070", "lit")
        for s in (-1, 1):
            line("tri", s * r, y + 0.8, -r * 0.7, s * r, y + 0.8, r * 0.7, s * r * 0.82, y + 5.2, 0, "B")
            line("tri", -r * 0.7, y + 0.8, s * r, r * 0.7, y + 0.8, s * r, 0, y + 5.2, s * r * 0.82, "B")
            for t in (-1, 1):
                line("spire", s * r, y + 0.8, t * r, 0.3, 2.6, 4, "E8C058", "shiny")
        y += 4.2
    line("spire", 0, y, 0, 1.8, 16, 8, "E8C058", "shiny")

    shape("TWR_KL_STAR", "A tower of Kuala Lumpur on an eight-pointed star, bands of steel, a pointed crown with a",
          "pinnacle: the geometry of Islamic patterns.")

    def star(r):
        return [((r if i % 2 == 0 else r * 0.76) * math.cos(i * math.pi / 8),
                 (r if i % 2 == 0 else r * 0.76) * math.sin(i * math.pi / 8)) for i in range(16)]

    block(0, 5, 9, 9, "C4C0B4")
    y = 5.0
    for r, h in ((8.6, 60), (7.0, 22), (5.2, 14)):
        pts = star(r)
        prism(pts, pts, y, y + h, "7C98A8", "glass")
        for k in range(int(h / 4.6) + 1):
            big = grow(pts, 0.25)
            yy = y + min(h - 0.8, 4.6 * k)
            prism(big, big, yy, yy + 0.8, "C8CED4", "shiny")
        cap(grow(pts, 0.25), y + h, "98A0A8")
        prism_lights(pts, y + 1.2, 4.6, max(1, int(h / 4.6) - 1), 2.6, int(h / 2.6))
        y += h
    line("cyl", 0, y, 0, 4.0, 3.4, 4, 8, "C8CED4", "shiny")
    line("dome", 0, y + 4, 0, 3.4, 4.4, "4C8C80")
    line("cyl", 0, y + 4, 0, 3.55, 3.55, 0.8, 8, "F0D890", "lit")
    mast(0, y + 8, 0, 20, 0.8)


def india():
    shape("TWR_INDIA_GLASS", "A new office of an Indian city: a glass box held in a sandstone frame, sun fins.")
    block(0, 4.6, 7, 11, "B08868")
    block(4.6, 48, 5.6, 10, "5C8890", mat="glass")
    for z in (-10.4, 10.4):
        block(4.6, 53, 6.2, 0.8, "A", 0, z)
    block(50, 53, 6.2, 11.2, "A")
    bands(7.5, 47, 3.8, 0.5, 5.6, 10, "D8D4CC", faces=("+x", "-x"), inset=0.0, mat="")
    for i in range(9):
        z = -8.0 + 2.0 * i
        block(5.6, 46, 0.45, 0.09, "E8E4DC", 6.05, z)
    lights(8.4, 46, 3.8, 2.4, 5.6, 10, 34, faces=("+x", "-x"), inset=1.0, w=(1.4, 2.8))
    block(48, 50, 3, 4, "8A8680", -1, -2)
    line("cyl", -2, 53, 4, 1.4, 1.4, 1.8, 8, "2A2A2E")


def gulf():
    shape("TWR_GULF_SAIL", "A tower like a full sail: a curved glass belly between two white masts.")
    block(0, 4.8, 9, 10, "D8CCB0")
    n = 9
    prev = None
    for i in range(n + 1):
        t = i / n
        y = 4.8 + 118 * t
        hz = 9.0 * math.cos(t * 1.38) ** 0.7
        x = 5.0 - 2.0 * t + 3.0 * math.sin(math.pi * min(1.0, t * 1.15))
        cur = (y, hz, x, -9.0)
        if prev:
            y0, h0, x0, _ = prev
            line("quad", x0, y0, -9, x0, y0, -9 + 2 * h0, x, y, -9 + 2 * hz, x, y, -9, "5C90B4", "glass")
            line("quad", x0, y0, -9 + 2 * h0, -5, y0, -9 + 2 * h0, -5, y, -9 + 2 * hz, x, y, -9 + 2 * hz, "F0EEE8")
            line("quad", -5, y0, -9, x0, y0, -9, x, y, -9, -5, y, -9, "F0EEE8")
            line("quad", -5, y0, -9 + 2 * h0, -5, y0, -9, -5, y, -9, -5, y, -9 + 2 * hz, "7CA0B8", "glass")
            line("quad", x0 + 0.12, y0, -9, x0 + 0.12, y0, -9 + 2 * h0, x0 + 0.12, y0 + 0.7, -9 + 2 * h0, x0 + 0.12,
                 y0 + 0.7, -9, "F0EEE8")
            for k in range(5):
                u = random.uniform(-8.4, -9 + 2 * hz - 2.6)
                v = random.uniform(0.15, 0.75)
                xx = x0 + (x - x0) * v + 0.15
                if u > -8.5:
                    face("+x", xx, u, u + random.uniform(1.4, 2.6), y0 + (y - y0) * v, y0 + (y - y0) * v + 1.8, "C", "lit")
        prev = cur
    block(4.8, 130, 0.5, 0.5, "F0EEE8", -5, -9.2)
    block(4.8, 112, 0.4, 0.4, "F0EEE8", -5, -4)
    mast(-5, 130, -9.2, 16, 0.5)

    shape("TWR_GULF_TWIST", "A tower that turns a quarter round on its way up, floor by floor.")
    block(0, 4.8, 9, 9, "D8CCB0")
    steps = 14
    for k in range(steps):
        y = 4.8 + 7.4 * k
        a0, a1 = math.pi / 4 + k * math.pi / 2 / steps, math.pi / 4 + (k + 1) * math.pi / 2 / steps
        r = 8.6 - 0.12 * k
        lo, hi = ring(4, r, r, a0), ring(4, r - 0.12, r - 0.12, a1)
        prism(lo, hi, y, y + 6.6, "6890A8", "glass")
        rim = grow(hi, 0.3)
        prism(rim, rim, y + 6.6, y + 7.4, "A")
        skin_lights(lo, hi, y, 6.6, 2)
    top = ring(4, 7.2, 7.2, math.pi * 3 / 4)
    cap(grow(top, 0.3), 4.8 + 7.4 * steps, "B8A878")
    mast(0, 4.8 + 7.4 * steps, 0, 14, 0.6)

    shape("TWR_GULF_NEEDLE", "A slim sand-white shaft with a pointed arch of glass, a gold crown and a long needle.")
    block(0, 5, 8, 8, "D8C8A4")
    block(5, 92, 5.5, 5.5, "A")
    for f, at in (("+x", 5.56), ("+z", 5.56), ("-z", -5.56)):
        face(f, at, -3.2, 3.2, 6, 80, "4C7494", "glass")
        s = 1 if at > 0 else -1
        if f == "+x":
            line("tri", at, 80, -3.2, at, 80, 3.2, at, 90, 0, "4C7494", "glass")
        elif f == "+z":
            line("tri", 3.2, 80, at, -3.2, 80, at, 0, 90, at, "4C7494", "glass")
        else:
            line("tri", -3.2, 80, at, 3.2, 80, at, 0, 90, at, "4C7494", "glass")
        for k in range(18):
            y = 8 + 4.0 * k
            face(f, at + 0.05 * s, -3.2, 3.2, y, y + 0.35, "A:0.9")
            if random.random() < 0.65:
                u = random.uniform(-3.0, 0.6)
                face(f, at + 0.09 * s, u, u + 2.2, y + 0.8, y + 3.2, "C", "lit")
    for x in (-5.4, 5.4):
        for z in (-5.4, 5.4):
            line("cyl", x, 5, z, 0.9, 0.9, 92, 6, "A:0.92")
            line("spire", x, 97, z, 1.0, 9, 6, "B", "shiny")
    block(92, 94, 6.3, 6.3, "B", mat="shiny")
    line("cyl", 0, 94, 0, 4.4, 3.6, 8, 8, "A")
    line("cyl", 0, 96, 0, 4.5, 4.3, 2.4, 8, "FFD890", "lit")
    line("dome", 0, 102, 0, 3.6, 5.5, "B", "shiny")
    mast(0, 107, 0, 34, 0.9)


def middle_east():
    shape("TWR_SAND_BLOCK", "A block of flats of the Middle East: sandy stone, deep arched loggias, a flat roof with",
          "water tanks and dishes.")
    block(0, 30, 6, 10, "A")
    for k in range(7):
        y = 5.2 + 3.4 * k
        for z in (-6.6, 0.0, 6.6):
            face("+x", 6.05, z - 2.2, z + 2.2, y + 0.2, y + 2.2, "4A3C34")
            line("tri", 6.05, y + 2.2, z - 2.2, 6.05, y + 2.2, z + 2.2, 6.05, y + 3.0, z, "4A3C34")
            if random.random() < 0.3:
                face("+x", 6.09, z - 0.9, z + 0.9, y + 0.4, y + 2.0, "C", "lit")
            block(y, y + 1.0, 0.35, 2.4, "A:0.88", 6.35, z)
    bands(6.0, 29, 3.4, 1.5, 6, 10, "4A3C34", faces=("+z", "-z", "-x"), inset=1.8, mat="")
    lights(6.0, 29, 3.4, 1.5, 6, 10, 8, faces=("+z", "-z"), inset=1.8, w=(1.2, 2.0))
    block(29.4, 30.8, 6.3, 10.3, "B")
    block(30.8, 33.4, 2.4, 3, "A:0.9", -2, -3)
    line("cyl", -2, 33.4, -3, 1.0, 1.0, 1.8, 8, "D8D8D0")
    line("cyl", 1, 30.8, 5, 1.2, 1.2, 2.0, 8, "D8D8D0")
    for z in (-7, 2):
        line("dome", 3.5, 31.5, z, 0.8, 0.35, "E8E8E4")

    shape("TWR_ASTANA_DOME", "A tower of the steppe capital: blue glass in white ribs under a golden glass dome.")
    block(0, 5, 9, 9, "D8D4C8")
    pts = ring(12, 7.0, 7.0, math.pi / 12)
    prism(pts, pts, 5, 68, "3C74B0", "glass")
    for i in range(12):
        a = grow(pts, 0.2)[i]
        line("tube", a[0], 5, a[1], a[0], 70, a[1], 0.35, 4, "F0ECE0")
    for k in range(1, 15):
        big = grow(pts, 0.08)
        prism(big, big, 5 + 4.2 * k, 5 + 4.2 * k + 0.4, "D0D8E0")
    prism_lights(pts, 6.4, 4.2, 14, 2.6, 40)
    ledge = grow(pts, 0.9)
    prism(ledge, ledge, 68, 70, "F0ECE0")
    cap(ledge, 70, "C8C4B8")
    line("cyl", 0, 70, 0, 5.6, 5.6, 4, 12, "F0ECE0")
    line("cyl", 0, 71, 0, 5.7, 5.7, 2, 12, "FFE0A0", "lit")
    line("dome", 0, 74, 0, 6.2, 8.5, "B", "shiny")
    line("spire", 0, 82, 0, 0.9, 10, 8, "D8B048", "shiny")


def europe():
    shape("TWR_EURO_OFFICE", "A moderate office block of Europe: pale stone floors and long windows, a recessed top.")
    block(0, 4.6, 6.5, 11, "9A968C")
    block(4.6, 40, 6.5, 11, "A")
    bands(5.8, 39.5, 3.5, 1.9, 6.5, 11, "41586C", inset=0.4)
    for f in ("+x",):
        piers(5.8, 39.7, 6.5, 11, 8, 0.3, "A", faces=(f,), off=0.12)
    lights(5.8, 39.5, 3.5, 1.9, 6.5, 11, 34, w=(1.8, 4.2))
    block(40, 40.7, 6.7, 11.2, "A:0.8")
    block(40.7, 44, 4.5, 8, "6C8496", mat="glass")
    block(44, 44.6, 5, 8.6, "E0DED6")
    block(44.6, 47, 2, 2.5, "8A8C90", -1, -4)
    aerial(-1, 47, -4, 4, 0.08)

    shape("TWR_LONDON_BRICK", "A block of council flats of London: brown brick, long white access balconies, a stair",
          "tower standing beside it, a lift room on top.")
    block(0, 38, 5, 10, "A")
    for k in range(11):
        y = 5.0 + 3.0 * k
        block(y, y + 1.05, 0.55, 10, "E4E0D4", 5.5)
        face("+x", 5.05, -9.6, 9.6, y + 1.2, y + 2.5, "34404C", "glass")
        for i in range(5):
            z = -9.0 + 3.8 * i + random.uniform(0, 0.6)
            face("+x", 5.1, z, z + 0.9, y + 1.1, y + 2.55, random.choice(("2860A0", "A83830", "E4E0D4", "2860A0")))
            if random.random() < 0.2:
                face("+x", 5.1, z + 1.2, z + 2.6, y + 1.3, y + 2.4, "C", "lit")
    grid(5.0, 11, 3.0, 5, 10, 3.4, 1.4, 1.4, 0.12, wall="A", faces=("-x",), col="34404C")
    block(0, 43, 2.2, 2.0, "A:0.82", 2.6, 11.6)
    for k in range(10):
        face("+x", 4.86, 11.1, 12.1, 6.4 + 3.6 * k, 8.4 + 3.6 * k, "FFE0A8" if k % 3 else "34404C",
             "lit" if k % 3 else "glass")
    block(38, 39, 5.2, 10.2, "D0CCC0")
    block(39, 42.5, 3, 3.5, "A:0.9", -1, -3)
    aerial(-1, 42.5, -3, 4, 0.08)

    shape("TWR_PLATTE", "A Plattenbau of Berlin: panels with joints, balconies in bright colours, flat roof.")
    block(0, 36, 5.5, 13, "A")
    grid(5.4, 10, 3.0, 5.5, 13, 3.2, 1.6, 1.6, 0.13, wall="A")
    for z, col in ((-8.6, "B"), (0.0, "B:0.75"), (8.6, "B")):
        for k in range(10):
            y = 5.2 + 3.0 * k
            block(y, y + 1.1, 0.6, 1.7, col if k % 3 else "F0ECE0", 6.1, z)
        block(35.2, 36.8, 0.7, 1.9, "A:0.8", 6.1, z)
    for z in (-6.5, 6.5):
        block(36, 39, 2.5, 2.2, "A:0.8", -0.5, z)
    block(36, 36.6, 5.6, 13.1, "6A6A68")

    shape("TWR_MED_AWNING", "A block of flats on the Mediterranean: white, a balcony along every floor, striped awnings",
          "pulled down at many of them.")
    block(0, 30, 5.5, 10, "A")
    awnings = ("2878A8", "D86830", "308860", "C83838", "E8B830")
    pick = random.choice(awnings)
    for k in range(8):
        y = 4.8 + 3.1 * k
        block(y, y + 0.16, 0.7, 10, "D8D4C8", 6.2)
        line("railing", 6.9, y + 0.16, -10, 0, 1, 20, 0.95, "4A4C50", 24)
        face("+x", 5.54, -9.4, 9.4, y + 0.3, y + 2.4, "3E4C58", "glass")
        for i in range(5):
            z = -9.6 + 4.0 * i
            if random.random() < 0.5:
                col = pick if random.random() < 0.7 else random.choice(awnings)
                line("quad", 5.6, y + 2.9, z, 5.6, y + 2.9, z + 3.0, 6.9, y + 1.9, z + 3.0, 6.9, y + 1.9, z, col)
                line("quad", 6.9, y + 1.9, z, 6.9, y + 1.9, z + 3.0, 5.6, y + 2.9, z + 3.0, 5.6, y + 2.9, z, col)
            elif random.random() < 0.35:
                face("+x", 5.6, z + 0.4, z + 2.4, y + 0.5, y + 2.3, "C", "lit")
    bands(5.6, 29, 3.1, 1.4, 5.5, 10, "3E4C58", faces=("+z", "-z", "-x"), inset=1.6)
    lights(5.6, 29, 3.1, 1.4, 5.5, 10, 8, faces=("+z", "-z"), inset=1.6, w=(1.2, 2.0))
    block(29.6, 30.6, 5.7, 10.2, "A:0.9")
    block(30.6, 33, 3, 4, "A", -1.5, -4)
    for z in (1, 6):
        line("quad", 4, 31.6, z, 4, 31.6, z + 3, 2.4, 33, z + 3, 2.4, 33, z, "2A3848")


def latin_africa():
    shape("TWR_LATIN_BLOCK", "A block of flats of a Latin American city: strong colours between pale floor slabs, a",
          "rounded stair bay, a penthouse with a terrace.")
    block(0, 42, 6, 9, "A")
    for k in range(11):
        y = 4.8 + 3.3 * k
        block(y, y + 0.35, 6.25, 9.25, "E8E4D8")
        face("+x", 6.05, -8.4, -2.2, y + 1.0, y + 2.7, "3A4A58", "glass")
        face("+x", 6.05, 2.2, 8.4, y + 1.0, y + 2.7, "3A4A58", "glass")
        block(y + 0.35, y + 1.25, 0.5, 2.6, "B", 6.5, 5.3)
        for z in (-8.0, -5.0, 2.4, 5.6):
            if random.random() < 0.2:
                face("+x", 6.09, z, z + 2.2, y + 1.3, y + 2.6, "C", "lit")
    line("cyl", 5.4, 4.6, 0, 1.9, 1.9, 40, 10, "B")
    for k in range(11):
        line("cyl", 5.4, 6.2 + 3.3 * k, 0, 1.95, 1.95, 1.0, 10, "384450", "glass")
    bands(5.8, 41, 3.3, 1.5, 6, 9, "3A4A58", faces=("+z", "-z", "-x"), inset=1.4)
    lights(5.8, 41, 3.3, 1.5, 6, 9, 10, faces=("+z", "-z"), inset=1.4, w=(1.2, 2.2))
    block(42, 45.4, 4, 5.5, "A", -1, -1)
    block(45.4, 46, 4.6, 6.2, "E8E4D8", -0.6, -1)
    line("cyl", -2, 46, -3, 1.3, 1.3, 2.6, 8, "8A8C90")
    aerial(-1, 46, 2, 5, 0.1)

    shape("TWR_AFRICA_FINS", "A tower of Lagos or Nairobi: pale concrete, deep upright sun fins over dark glass, a wide",
          "roof slab on posts.")
    block(0, 4.8, 8, 11, "B8AC98")
    block(4.8, 58, 5.6, 9, "46606C", mat="glass")
    for i in range(10):
        z = -9.0 + 2.0 * i
        block(4.8, 59, 0.8, 0.22, "A", 6.0, z)
    for k in range(15):
        block(4.8 + 3.6 * k, 5.6 + 3.6 * k, 5.75, 9.15, "A:0.85")
    lights(6.6, 56, 3.6, 2.2, 5.6, 9, 36, inset=0.6, w=(1.2, 1.7))
    block(4.8, 62, 2.2, 2, "B", -2, -10)
    for x in (-4, 4):
        for z in (-7, 7):
            block(58, 62, 0.3, 0.3, "A", x, z)
    block(62, 63, 6.8, 10.4, "A")
    aerial(-2, 63, 4, 9, 0.15)

    shape("TWR_AFRICA_ROUND", "A round tower of Johannesburg: concrete rings over dark glass, a wider drum on top.")
    block(0, 5, 9, 9, "A8A090")
    pts = ring(14, 7.0, 7.0, math.pi / 14)
    prism(pts, pts, 5, 80, "3A4854", "glass")
    for k in range(20):
        big = grow(pts, 0.6)
        prism(big, big, 5 + 3.8 * k, 5 + 3.8 * k + 1.3, "A")
    prism_lights(pts, 6.4, 3.8, 19, 2.3, 44)
    top = grow(pts, 1.8)
    prism(grow(pts, 0.6), top, 80, 82, "A:0.85")
    prism(top, top, 82, 88, "B", "lit")
    for k in range(3):
        rim = grow(pts, 1.95)
        prism(rim, rim, 82 + 2.6 * k, 82.8 + 2.6 * k, "A")
    cap(grow(pts, 1.95), 88, "8A8478")
    block(88, 92, 2.4, 2.4, "A:0.8")
    aerial(0, 92, 0, 14, 0.2)


def seaside_vegas_coast():
    for name, h, hz, waves in (("TWR_SEASIDE", 66, 9.5, False), ("TWR_SEASIDE_WAVE", 90, 8, True)):
        shape(name, "A white tower by the sea: a curved balcony on every floor, blue glass behind, a crown on top.")
        block(0, 4.6, 7, hz + 1, "D8D0C0")
        block(4.6, h, 4.5, hz, "A")
        k, y = 0, 5.0
        while y < h - 2:
            b = 2.4 + (0.9 * math.sin(k * 0.6) if waves else 0.0)
            pts = [(4.5, -hz), (4.5 + b * 0.7, -hz * 0.6), (4.5 + b, 0), (4.5 + b * 0.7, hz * 0.6), (4.5, hz)]
            for a, c in zip(pts, pts[1:]):
                wall(c, a, y, y + 1.0, "F8F6F0")
                wall(c, a, y + 1.0, y + 2.9, "4A90B8", "glass", (4.5, c[1]), (4.5, a[1]))
            if random.random() < 0.8:
                z = random.uniform(-hz * 0.55, hz * 0.3)
                face("+x", 4.5 + b * 0.8, z, z + random.uniform(1.6, 3.2), y + 1.2, y + 2.4, "C", "lit")
            y += 3.3
            k += 1
        bands(6.0, h - 1, 3.3, 1.6, 4.5, hz, "4A90B8", faces=("+z", "-z", "-x"), inset=0.9)
        lights(6.0, h - 1, 3.3, 1.6, 4.5, hz, 12, faces=("+z", "-z"), inset=0.9, w=(1.4, 2.4))
        block(h, h + 1, 5.2, hz + 0.3, "F8F6F0")
        block(h + 1, h + 4.5, 3, hz * 0.55, "A", -0.5)
        line("quad", 4.5, h + 6.5, -hz * 0.7, 4.5, h + 6.5, hz * 0.7, -3.5, h + 4.6, hz * 0.7, -3.5, h + 4.6,
             -hz * 0.7, "B")
        line("quad", -3.5, h + 4.6, -hz * 0.7, -3.5, h + 4.6, hz * 0.7, 4.5, h + 6.5, hz * 0.7, 4.5, h + 6.5,
             -hz * 0.7, "B")
        aerial(-2, h + 4.5, 0, 7, 0.1)

    shape("TWR_VEGAS_GOLD", "A hotel tower of Las Vegas: a broad curved front of golden glass, bands of coloured light,",
          "a lit crown.")
    block(0, 5, 9, 14, "D8C8A8")
    front = [(2.0, -13.5), (4.6, -7.0), (5.6, 0.0), (4.6, 7.0), (2.0, 13.5)]
    for a, b in zip(front, front[1:]):
        wall(b, a, 5, 86, "C89C48", "glass")
        a2, b2 = (a[0] + 0.12, a[1]), (b[0] + 0.12, b[1])
        for k in range(20):
            wall(b2, a2, 5 + 4.0 * k, 5.45 + 4.0 * k, "F0DCA0")
        for i in range(12):
            u = random.uniform(0.05, 0.6)
            y = 7 + 4.0 * random.randrange(19)
            lerp = lambda t: (a2[0] + (b2[0] - a2[0]) * t + 0.05, a2[1] + (b2[1] - a2[1]) * t)
            wall(lerp(u + 0.3), lerp(u), y, y + 2.2, "C", "lit")
        for y, col in ((30, "FF4090"), (58, "40D8FF"), (84, "FF4090")):
            wall((b2[0] + 0.1, b2[1]), (a2[0] + 0.1, a2[1]), y, y + 1.6, col, "lit")
        wall(b, a, 86, 92, "F8E0A0", "lit", (b[0] - 0.8, b[1]), (a[0] - 0.8, a[1]))
    for z in (-13.5, 13.5):
        block(5, 92, 3.5, 0.6, "A", -1.5, z)
    face("-x", -5.0, -13.5, 13.5, 5, 92, "A")
    line("quad", -5, 92, -13.5, -5, 92, 13.5, 4.0, 92, 8, 4.0, 92, -8, "8A7860")
    block(92, 97, 2, 5, "A", -2)
    line("dome", -2, 97, 0, 3.4, 3.4, "F0C850", "shiny")
    mast(-2, 100, 0, 12, 0.4)

    for name, glass, h, note in (("TWR_GLASS_GREEN", "5C9C94", 78, "green-tinted"),
                                 ("TWR_GLASS_BLUE", "4C7CB4", 100, "blue-tinted")):
        shape(name, "A %s glass office of the western coast and the north: cut corners, thin floor lines, a set-back" % note,
              "top with a lit edge.")
        block(0, 4.6, 8, 9, "B8BAB8")
        pts = [(7, -5.5), (7, 5.5), (4.5, 8), (-4.5, 8), (-7, 5.5), (-7, -5.5), (-4.5, -8), (4.5, -8)]
        prism(pts, pts, 4.6, h, glass, "glass")
        rows = int((h - 6) / 3.9)
        for k in range(rows):
            big = grow(pts, 0.07)
            prism(big, big, 7.6 + 3.9 * k, 7.95 + 3.9 * k, "C8D4D8", "shiny")
        prism_lights(pts, 8.4, 3.9, rows - 1, 2.6, int(h * 0.6))
        cap(pts, h, "8A9498")
        inner = [(x * 0.72, z * 0.72) for x, z in pts]
        prism(inner, inner, h, h + 7, glass, "glass")
        edge = grow(inner, 0.12)
        prism(edge, edge, h + 6, h + 7, "E0F4FF", "lit")
        cap(inner, h + 7, "8A9498")
        block(h + 7, h + 9.5, 2, 3, "8A9094", -1)
        aerial(-1, h + 9.5, 1, 8, 0.15)


def supertalls():
    shape("TWR_SUPER_DECO", "A supertall of New York: stone setbacks, a stainless crown of sunbursts and a needle.")
    y = 0.0
    for hx, hz, h, st in ((13, 14, 60, 0), (10, 11, 80, 1), (8, 8.5, 90, 1), (5.5, 6, 40, 1)):
        block(y, y + h, hx, hz, "C4BCAC")
        grid(y + 6, int((h - 8) / 7.6), 7.6, hx, hz, 4.2, 2.0, 5.4, 0.1, faces=SEEN, wall="C4BCAC")
        block(y + h, y + h + 1.5, hx + 0.4, hz + 0.4, "A8A294")
        y += h + 1.5
    for r, h in ((4.8, 9), (3.8, 8), (2.8, 7), (1.9, 6)):
        line("cyl", 0, y, 0, r, r * 0.82, h, 8, "D0D8E0", "shiny")
        for f, at in (("+x", r * 0.93), ("+z", r * 0.93), ("-z", -r * 0.93)):
            s = 1 if at > 0 else -1
            if f == "+x":
                line("tri", at + 0.2, y + 0.5, -r * 0.5, at + 0.2, y + 0.5, r * 0.5, at, y + h, 0, "FFE8B0", "lit")
            elif s > 0:
                line("tri", r * 0.5, y + 0.5, at + 0.2, -r * 0.5, y + 0.5, at + 0.2, 0, y + h, at, "FFE8B0", "lit")
            else:
                line("tri", -r * 0.5, y + 0.5, at - 0.2, r * 0.5, y + 0.5, at - 0.2, 0, y + h, at, "FFE8B0", "lit")
        y += h
    mast(0, y, 0, 60, 1.6)

    shape("TWR_SUPER_NEEDLE", "The tallest of the desert: three wings that end one after the other round a core, up to a",
          "needle.")
    block(0, 6, 14, 14, "D8CCB0")
    core = ring(6, 5.5, 5.5, 0)
    prism(core, core, 6, 300, "98B0C4", "glass")
    for i, (a, high) in enumerate(((0.0, 150), (2.094, 200), (4.189, 250))):
        for reach, top in ((13.5, high - 60), (10.5, high), (7.5, high + 40)):
            c, s = math.cos(a), math.sin(a)
            w = 3.6
            p = [(reach * c + w * s, reach * s - w * c), (reach * c - w * s, reach * s + w * c),
                 (-w * s, w * c), (w * s, -w * c)]
            y0 = 6 if reach == 13.5 else (high - 60 if reach == 10.5 else high)
            prism(p, p, y0, top, "8CA8C0", "glass")
            cap(p, top, "D0D4D8")
            for k in range(int((top - y0) / 12)):
                big = [(x + 0.1 * c, z + 0.1 * s) for x, z in p]
                wall(big[0], big[1], y0 + 12 * k, y0 + 12 * k + 1.6, "E0E4E8", "shiny")
                if random.random() < 0.7:
                    wall(big[0], big[1], y0 + 12 * k + 4, y0 + 12 * k + 8, "C", "lit")
    for y in range(20, 296, 14):
        big = grow(core, 0.2)
        prism(big, big, y, y + 1.6, "E0E4E8")
    cap(core, 300, "D0D4D8")
    line("cyl", 0, 300, 0, 3.4, 2.0, 30, 6, "B8C8D8", "glass")
    line("cyl", 0, 306, 0, 3.6, 3.4, 5, 6, "FFE8C0", "lit")
    mast(0, 330, 0, 80, 1.8)

    shape("TWR_SUPER_ASIA", "A supertall of the Far East: stacked storeys that flare like a pagoda, one above the other,",
          "lit at every joint.")
    block(0, 6, 13, 13, "B8B4AC")
    y, r = 6.0, 11.5
    for k in range(9):
        lo, hi = ring(4, (r - 1.6) * 1.41, (r - 1.6) * 1.41, math.pi / 4), ring(4, r * 1.41, r * 1.41, math.pi / 4)
        prism(lo, hi, y, y + 28, "68A09C", "glass")
        prism(grow(hi, 0.5), grow(hi, 0.5), y + 28, y + 29.6, "F8E0A0", "lit")
        cap(grow(hi, 0.5), y + 29.6, "A8B0B0")
        for q in (0.35, 0.68):
            mid = grow(ring(4, (r - 1.6 * (1 - q)) * 1.41, (r - 1.6 * (1 - q)) * 1.41, math.pi / 4), 0.12)
            prism(mid, mid, y + 28 * q, y + 28 * q + 1.2, "D8E0E0")
        prism_lights(ring(4, (r - 0.8) * 1.41, (r - 0.8) * 1.41, math.pi / 4), y + 4, 6.0, 4, 3.0, 6)
        y += 29.6
        r -= 0.7
    block(y, y + 12, 3, 3, "C8D0D8")
    mast(0, y + 12, 0, 50, 1.2)

    shape("TWR_SUPER_TWIST", "A supertall of glass that twists as it rises and ends in a slanted crown.")
    block(0, 6, 13, 13, "B8BCC0")
    n = 16
    for k in range(n):
        y = 6 + 18.0 * k
        a0, a1 = math.pi / 4 + k * 1.7 / n, math.pi / 4 + (k + 1) * 1.7 / n
        r0, r1 = 15.0 - 0.42 * k, 15.0 - 0.42 * (k + 1)
        lo, hi = ring(5, r0 * 0.9, r0 * 0.9, a0), ring(5, r1 * 0.9, r1 * 0.9, a1)
        prism(lo, hi, y, y + 18, "5C88B8", "glass")
        prism(grow(hi, 0.3), grow(hi, 0.3), y + 17, y + 18, "D0DCE8", "shiny")
        skin_lights(lo, hi, y, 17, 3)
    top = ring(5, 8.28 * 0.9, 8.28 * 0.9, math.pi / 4 + 1.7)
    for i in range(5):
        a, b = top[i], top[(i + 1) % 5]
        line("tri", b[0], 294, b[1], a[0], 294, a[1], a[0] * 0.5, 318 + 5 * i, a[1] * 0.5, "E0ECF8", "lit")
    cap(top, 294, "8890A0")
    mast(0, 294, 0, 56, 1.2)

    shape("TWR_SUPER_BUNDLE", "A supertall of bundled square tubes of dark glass, ending at different heights (the",
          "plain tall one of the other towns).")
    block(0, 6, 13, 13, "9A9CA0")
    tubes = ((4.0, -4.0, 260), (-4.0, 4.0, 300), (4.0, 4.0, 215), (-4.0, -4.0, 170))
    for x, z, h in tubes:
        block(6, h, 3.95, 3.95, "33404E", x, z, mat="glass")
        for k in range(int((h - 10) / 10)):
            block(14 + 10 * k, 15.4 + 10 * k, 4.05, 4.05, "7A8894", x, z)
        for i in range(7):
            y = 18 + 10 * random.randrange(int((h - 24) / 10))
            u = random.uniform(-3.2, 0.2)
            if x > 0:
                face("+x", x + 4.1, z + u, z + u + 3, y, y + 4.5, "C", "lit")
            else:
                face("+z" if z > 0 else "-z", z + (4.1 if z > 0 else -4.1), x + u, x + u + 3, y, y + 4.5, "C", "lit")
        block(h, h + 1.6, 4.1, 4.1, "C0C8D0", x, z)
    aerial(-4, 301.6, 4, 40, 0.5)
    aerial(4, 261.6, -4, 24, 0.4)


def build():
    china()
    seoul()
    southeast()
    india()
    gulf()
    middle_east()
    europe()
    latin_africa()
    seaside_vegas_coast()
    supertalls()
