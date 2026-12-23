from kit import *


def ny_stepped(name, comment, high, crown):
    shape(name, *comment)
    s = high
    # three setbacks of pale stone, piers running up between the windows
    t1, t2, t3 = 24 * s, 56 * s, 80 * s
    block(0, t1, 9, 11, "A")
    block(t1, t2, 7, 8.5, "A")
    block(t2, t3, 5, 6, "A")
    for y, hx, hz in ((t1, 9, 11), (t2, 7, 8.5), (t3, 5, 6)):
        block(y, y + 0.9, hx + 0.25, hz + 0.25, "A:0.8")
    grid(5.0, int((t1 - 6.5) / 3.6), 3.6, 9, 11, 3.1, 1.5, 2.3, 0.12)
    grid(t1 + 1.6, int((t2 - t1 - 2.4) / 3.8), 3.8, 7, 8.5, 2.9, 1.4, 2.5, 0.12)
    grid(t2 + 1.6, int((t3 - t2 - 2.4) / 3.8), 3.8, 5, 6, 2.6, 1.3, 2.5, 0.14)
    # stone ears at the corners of each setback
    for y, hx, hz in ((t1, 9, 11), (t2, 7, 8.5)):
        for sx in (-1, 1):
            for sz in (-1, 1):
                block(y, y + 4, 0.8, 0.8, "A:0.92", sx * (hx - 0.8), sz * (hz - 0.8))
    if crown == "copper":
        block(t3 + 0.9, t3 + 6, 3.8, 4.6, "A")
        line("tbox", 0, t3 + 6, 0, 4.4, 5.2, 0, t3 + 17, 0, 0.5, 0.6, "B")
        line("cyl", 0, t3 + 17, 0, 0.5, 0.4, 3, 6, "B:0.8")
        aerial(0, t3 + 20, 0, 6)
        for sz in (-1, 1):
            face("+x", 3.85, sz * 2.6 - 0.9, sz * 2.6 + 0.9, t3 + 2, t3 + 5, "C", "lit")
        tank(-4.5, t2 + 0.9, 6.3, 1.5)
    else:
        # a crown of four narrowing steps with lit arches and a steel needle
        y = t3 + 0.9
        for hx, hz, h in ((3.8, 4.6, 5), (2.9, 3.5, 4), (2.0, 2.4, 3.5), (1.1, 1.3, 3)):
            block(y, y + h, hx, hz, "B")
            face("+x", hx + 0.06, -hz * 0.55, hz * 0.55, y + 0.6, y + h - 0.8, "C", "lit")
            face("+z", hz + 0.06, -hx * 0.55, hx * 0.55, y + 0.6, y + h - 0.8, "C", "lit")
            face("-z", -hz - 0.06, -hx * 0.55, hx * 0.55, y + 0.6, y + h - 0.8, "C", "lit")
            y += h
        mast(0, y, 0, 18, 0.7)
        tank(-4.5, t2 + 0.9, -6.3, 1.5)


def ny():
    ny_stepped("TWR_NY_STEPPED", ["A stone tower of the 1920s: three setbacks, piers, a copper pyramid, a water tank."],
               1.0, "copper")
    ny_stepped("TWR_NY_CROWN", ["The taller sister: the same setbacks under a stepped steel crown with a needle."],
               1.3, "needle")

    shape("TWR_NY_BRICK", "A brick apartment house: wings set back at the top, cornices, two water tanks.")
    block(0, 34, 8, 11, "A")
    block(34, 44, 7, 6, "A")
    block(34, 39, 6.5, 2.2, "A", z=8.6)
    block(44, 49, 4, 3.5, "A:0.92")
    for y, hx, hz in ((4.4, 8, 11), (33.4, 8, 11), (43.4, 7, 6)):
        block(y, y + 0.7, hx + 0.2, hz + 0.2, "D8CCB0")
    grid(6.0, 8, 3.3, 8, 11, 3.1, 1.4, 1.9, 0.14, wall="A")
    grid(35.0, 2, 3.3, 7, 6, 2.8, 1.3, 1.9, 0.15, wall="A", faces=SEEN)
    # the fire escape down the front
    for k in range(9):
        y = 7.6 + 3.3 * k
        if y > 32:
            break
        block(y, y + 0.14, 0.45, 1.7, "26282C", x=8.45, z=-5)
        line("railing", 8.9, y + 0.1, -6.7, 0, 1, 3.4, 0.9, "26282C", 6)
    tank(-2, 49, 0, 1.6)
    tank(1, 34.7, -8.5, 1.5)
    block(44.0, 46.5, 1.2, 1.2, "6A5A52", -4, 3.5)

    shape("TWR_NY_SLAB", "The black slab of steel and glass: a plain tall box, upright mullions, a lit lobby band.")
    block(0, 4.6, 6.5, 10, "3A3C40")
    block(4.6, 6.4, 5.8, 9.3, "1A1C20")
    block(6.4, 104, 7, 11, "1C1E24", mat="glass")
    bands(8.0, 103, 4.0, 2.4, 7, 11, "262C36")
    lights(8.0, 103, 4.0, 2.4, 7, 11, 90, w=(2.0, 5.5), off=0.1)
    piers(6.4, 104, 7, 11, 6, 0.3, "4A4E56", faces=SEEN, off=0.17)
    block(104, 108, 6.2, 10, "26282C")
    block(108, 110.5, 3, 4, "3A3C40", -1)
    aerial(-2, 110.5, 6, 12)
    aerial(-2, 110.5, -4, 7)

    shape("TWR_NY_SLENDER", "A slender glass needle of flats: two shifted shafts, pale floor lines, a lit top.")
    block(0, 4.6, 7, 9, "C8C4BA")
    block(4.6, 132, 5, 5.5, "7C9CB8", z=-1.2, mat="glass")
    block(4.6, 108, 4, 3, "6A88A6", x=0.6, z=5.2, mat="glass")
    bands(8.0, 131, 4.4, 0.5, 5, 5.5, "D8DCE2", z=-1.2, inset=0.0, mat="shiny")
    bands(8.0, 107, 4.4, 0.5, 4, 3, "D8DCE2", x=0.6, z=5.2, faces=("+x", "+z"), inset=0.0, mat="shiny")
    lights(9.2, 130, 4.4, 2.4, 5, 5.5, 55, z=-1.2, w=(1.8, 3.4))
    for y in (50, 92):
        block(y, y + 3.2, 5.1, 5.6, "2A3440", z=-1.2)
    block(132, 137, 5, 5.5, "E8E4D8", z=-1.2)
    face("+x", 5.06, -5.6, 3.2, 133, 136, "FFE8B8", "lit")
    face("-z", -6.76, -4, 4, 133, 136, "FFE8B8", "lit")
    mast(0, 137, -1.2, 9, 0.3)


def tokyo_zakkyo(name, high, sign1, sign2, side):
    shape(name, "A narrow commercial building of a Japanese town: floor by floor another shop window, a tall sign",
          "down the front, an advertising frame on the roof, the lift and stairs behind.")
    block(0, high, 6, 4.6, "A")
    block(0, high + 3, 2, 1.6, "A:0.8", x=-4, z=side * 4)
    n = int((high - 5.0) / 3.4)
    for k in range(n):
        y = 5.0 + 3.4 * k
        face("+x", 6.05, -side * 4.3, side * 2.2 if side > 0 else 4.3, y, y + 2.2, GLASSY, "glass") if side > 0 else \
            face("+x", 6.05, -2.2, 4.3, y, y + 2.2, GLASSY, "glass")
        if random.random() < 0.6:
            u = -side * 4.1 if side > 0 else -2.0
            face("+x", 6.09, u, u + 6.1, y + 0.2, y + 2.0, "C" if k % 2 else "A:1", "lit" if k % 2 else "")
    block(4.4, high + 0.6, 0.12, 0.12, "D8D8D0", x=6.1, z=side * 2.45)
    # the vertical sign: blocks of colour one over the other, no words
    colours = [sign1, "F4F0E4", sign2, sign1, "F4F0E4", sign2, sign1, "F4F0E4"]
    y = 5.2
    k = 0
    while y + 2.9 < high:
        block(y, y + 2.8, 0.55, 0.85, colours[k % 8], x=6.6, z=side * 3.4, mat="lit")
        y += 3.0
        k += 1
    bands(6.0, high - 1, 3.4, 1.4, 6, 4.6, faces=("+z", "-z"), inset=1.2)
    lights(6.0, high - 1, 3.4, 1.4, 6, 4.6, 12, faces=("+z", "-z"), inset=1.2)
    block(high, high + 0.8, 6.1, 4.7, "A:0.85")
    # the frame on the roof
    for z in (-3.8, 3.8):
        line("tube", 4.5, high + 0.8, z, 4.5, high + 8, z, 0.14, 4, "606870")
        line("tube", 4.5, high + 6, z, 1.5, high + 0.8, z, 0.1, 4, "606870")
    block(high + 2.6, high + 7.6, 0.2, 4.3, sign2, x=4.6, mat="lit")
    face("+x", 4.86, -3.6, -0.4, high + 3.4, high + 6.8, "F4F0E4", "lit")
    face("+x", 4.86, 0.6, 3.6, high + 3.4, high + 4.8, sign1, "lit")
    face("+x", 4.86, 0.6, 3.6, high + 5.4, high + 6.8, "F4C820", "lit")
    block(high + 0.8, high + 2.6, 1.4, 1.2, "B8B8B0", x=-1.5, z=-side * 2)
    aerial(-4, high + 3, side * 4, 6, 0.1)


def tokyo():
    tokyo_zakkyo("TWR_TOKYO_SIGNS", 34, "D83030", "2060C8", 1)
    tokyo_zakkyo("TWR_TOKYO_NARROW", 44, "18886A", "E86820", -1)

    shape("TWR_TOKYO_MANSION", "A tiled block of flats: open galleries along the front, an outside stair at one end.")
    block(0, 35, 5, 9, "A")
    block(0, 37, 1.6, 2.0, "A:0.75", x=-1, z=10.6)
    for k in range(10):
        y = 4.6 + 3.0 * k
        block(y, y + 0.22, 0.75, 9, "D8D4CA", x=5.7)
        block(y + 0.22, y + 1.15, 0.06, 9, "A:0.86", x=6.4)
        face("+x", 5.05, -8.4, 8.4, y + 1.2, y + 2.5, "5A5248")
        for i in range(6):
            z = -8.0 + 2.8 * i
            on = random.random() < 0.3
            face("+x", 5.09, z, z + 1.0, y + 1.3, y + 2.4, "C" if on else "3A4652", "lit" if on else "glass")
        # the stair: a landing and a slanting flight per storey
        line("quad", 2.4, y, -9.1, 4.8, y, -9.1, 4.8, y + 3.0, -11.2, 2.4, y + 3.0, -11.2, "8A8880")
        line("quad", 2.4, y + 3.0, -11.2, 4.8, y + 3.0, -11.2, 4.8, y, -9.1, 2.4, y, -9.1, "8A8880")
        block(y - 0.1, y + 0.1, 1.3, 0.5, "B8B4AA", x=3.6, z=-11.3)
    block(4.4, 35, 0.12, 0.12, "909088", x=4.9, z=-11.6)
    block(4.4, 35, 0.12, 0.12, "909088", x=2.3, z=-11.6)
    bands(6.0, 34, 3.0, 1.3, 5, 9, faces=("-x", "-z"), inset=0.8)
    lights(6.0, 34, 3.0, 1.3, 5, 9, 8, faces=("-z",))
    block(35, 36, 5.15, 9.15, "A:0.8")
    block(36, 39, 2, 2.5, "C8C4BA", -2, 3)
    line("cyl", -2, 39, 3, 1.1, 1.1, 2.2, 8, "D8D8D0")
    aerial(-2, 41, 3, 5, 0.1)


def hk_cross(name, high, note):
    shape(name, note, "Cross-shaped in plan, pastel tiles, window bands on every wing, air conditioners, a plant room on top.")
    block(0, 4.8, 8, 10, "BCB6AA")
    block(4.8, 5.6, 8.3, 10.3, "8A8680")
    # the core and four wings
    block(5.6, high + 3, 3.4, 3.4, "A:0.82")
    wings = ((4.6, 0.0, 3.0, 3.0), (-4.6, 0.0, 3.0, 3.0), (0.0, 6.4, 3.2, 3.6), (0.0, -6.4, 3.2, 3.6))
    for x, z, hx, hz in wings:
        block(5.6, high, hx, hz, "A", x, z)
        block(high, high + 1.4, hx + 0.15, hz + 0.15, "B", x, z)
    for x, z, hx, hz in wings:
        outer = [f for f in (("+x",) if x > 0 else ("-x",) if x < 0 else ("+x",))] if x else \
            ["+x", "+z" if z > 0 else "-z", "-x"]
        if x:
            outer = [outer[0], "+z", "-z"] if x > 0 else ["+z", "-z"]
        bands(7.0, high - 1, 3.6, 1.6, hx, hz, "35424E", x=x, z=z, faces=outer, inset=0.55)
        lights(7.0, high - 1, 3.6, 1.6, hx, hz, 16 if x >= 0 else 5, x=x, z=z,
               faces=tuple(f for f in outer if f != "-x") or ("+z",), inset=0.55, w=(1.2, 2.2))
    # white upright between the windows of each wing's front, and the air conditioners under them
    for x, z, hx, hz, at in ((4.6, 0, 3.0, 3.0, 7.72), (0, 6.4, 3.2, 3.6, 3.33), (0, -6.4, 3.2, 3.6, 3.33)):
        face("+x", at, z - 0.3, z + 0.3, 5.6, high, "F0ECE0")
        for k in range(int((high - 10) / 7.2)):
            y = 8.6 + 7.2 * k + random.choice((0, 3.6))
            block(y - 0.1, y + 0.4, 0.22, 0.45, "D8D8D0", x=at + 0.2, z=z + random.choice((-1.9, 1.5)))
    for x, z, hx, hz in wings[2:]:
        for y in range(int(high / 3) - 1, int(high), int(high / 3)):
            block(y, y + 0.7, hx + 0.2, hz + 0.2, "B", x, z)
    block(high + 3, high + 7, 2.2, 2.2, "B")
    block(high + 7, high + 9, 1.0, 1.4, "A:0.7")
    aerial(0, high + 9, 0, 5, 0.15)


def hongkong():
    hk_cross("TWR_HK_CROSS", 112, "A residential tower of Hong Kong.")
    hk_cross("TWR_HK_SLIM", 90, "Its lower neighbour.")


def gulf():
    shape("TWR_GULF_LATTICE", "A light tower of the Gulf: glass in a white sunshade lattice of crossing diagonals,",
          "a wind tower's slots at the foot, a slender crown.")
    block(0, 4.6, 9, 9, "D8CCB0")
    block(4.6, 5.6, 9.4, 9.4, "C4B496")
    block(5.6, 96, 6.5, 6.5, "6C8CA4", mat="glass")
    bands(8.0, 95, 4.4, 0.35, 6.5, 6.5, "D8E0E4", inset=0.0)
    lights(9.0, 94, 4.4, 2.4, 6.5, 6.5, 48, w=(1.6, 3.2))
    # the lattice: diagonals as long thin quads standing off the glass
    for f, at in (("+x", 7.1), ("+z", 7.1), ("-z", -7.1), ("-x", -7.1)):
        for k in range(4):
            y0, y1 = 6 + 22.5 * k, 6 + 22.5 * (k + 1)
            for a, b in ((-6.8, 6.8), (6.8, -6.8), (-6.8, 0), (6.8, 0)):
                top = y1 if abs(a - b) > 10 else (y0 + y1) / 2
                for bottom in ((y0,) if abs(a - b) > 10 else (y0,)):
                    pts = [(a - 0.35, bottom), (a + 0.35, bottom), (b + 0.35, top), (b - 0.35, top)]
                    if f == "+x":
                        q = [(at, y, u) for u, y in pts]
                    elif f == "-x":
                        q = [(at, y, -u) for u, y in pts]
                    elif f == "+z":
                        q = [(-u, y, at) for u, y in pts]
                    else:
                        q = [(u, y, at) for u, y in pts]
                    line("quad", *[c for p in q for c in p], "A")
        for u in (-6.8, 0, 6.8):
            if f[1] == "x":
                face(f, at + (0.04 if at > 0 else -0.04), u - 0.25, u + 0.25, 6, 96, "A")
            else:
                face(f, at + (0.04 if at > 0 else -0.04), u - 0.25, u + 0.25, 6, 96, "A")
    for z in (-6.8, 6.8):
        for x in (-6.8, 6.8):
            block(5.6, 100, 0.4, 0.4, "A", x, z)
    block(96, 98, 7.2, 7.2, "A")
    line("tbox", 0, 98, 0, 6, 6, 0, 112, 0, 2.5, 2.5, "6C8CA4", "glass")
    block(112, 113, 3, 3, "B")
    mast(0, 113, 0, 26, 0.8)
    for z in (-7, -3.5, 0, 3.5, 7):
        face("+x", 9.05, z - 0.5, z + 0.5, 6.0, 6.01, "A")
    block(5.6, 12, 1.2, 1.2, "D8CCB0", 7.4, 7.4)
    face("+x", 8.65, 6.7, 8.1, 8.0, 11.4, "4A4038")


def moscow():
    shape("TWR_STALIN", "A tiered tower of the Soviet fifties: broad wings, a middle shaft, a lantern, a spire and star,",
          "turrets at every step.")
    block(0, 26, 8, 14, "A")
    block(26, 34, 7.5, 10, "A")
    block(34, 66, 6, 6.5, "A")
    block(66, 80, 4.4, 4.6, "A")
    block(80, 89, 2.8, 2.8, "A:0.95")
    for y, hx, hz in ((4.4, 8, 14), (25.4, 8, 14), (33.4, 7.5, 10), (65.4, 6, 6.5), (79.4, 4.4, 4.6), (88.4, 2.8, 2.8)):
        block(y, y + 1.0, hx + 0.35, hz + 0.35, "F0E8D4")
    grid(6.4, 5, 3.7, 8, 14, 3.0, 1.3, 2.3, 0.14, wall="A")
    grid(35.4, 8, 3.7, 6, 6.5, 2.5, 1.2, 2.5, 0.14, wall="A")
    grid(67.0, 3, 3.9, 4.4, 4.6, 2.3, 1.1, 2.6, 0.16, wall="A", faces=SEEN)
    for y, hx, hz, r, h in ((26.4, 8, 14, 1.0, 4), (34.4, 7.5, 10, 0.9, 4), (66.4, 6, 6.5, 0.9, 5),
                            (80.4, 4.4, 4.6, 0.6, 4)):
        for sx in (-1, 1):
            for sz in (-1, 1):
                line("cyl", sx * (hx - r), y, sz * (hz - r), r, r, h, 6, "F0E8D4")
                line("spire", sx * (hx - r), y + h, sz * (hz - r), r * 1.1, h * 0.8, 6, "B")
    # the clock-like front and the spire
    face("+x", 4.52, -1.6, 1.6, 74, 78, "F4E8B0", "lit")
    for z in (-1.6, 1.6):
        face("+x", 2.85, z - 0.55, z + 0.55, 82, 87, "C", "lit")
    line("cyl", 0, 89.4, 0, 2.2, 1.6, 4, 8, "F0E8D4")
    line("spire", 0, 93.4, 0, 1.9, 24, 8, "C8A850", "shiny")
    line("tube", 0, 116, 0, 0, 120, 0, 0.14, 4, "C8A850")
    block(119.4, 121, 0.25, 0.8, "E03020", mat="glow")
    block(119.9, 120.5, 0.25, 1.6, "E03020", mat="glow")

    for name, floors, hz, mosaic, note in (
            ("TWR_PANEL_EAST", 12, 13, ("D85828", "F0C038", "2870A8"), "a sun over a field"),
            ("TWR_PANEL_EAST_TALL", 16, 9.5, ("2870A8", "58A8C8", "E8E4D8"), "waves and a bird")):
        h = 5 + 3.0 * floors
        shape(name, "A prefabricated panel block: the joints between the slabs, glazed balconies in stacks, a large",
              "mosaic on the end walls (%s), lift rooms on the roof." % note)
        block(0, h, 6, hz, "A")
        grid(5.6, floors, 3.0, 6, hz, 3.2, 1.5, 1.5, 0.14, wall="A", faces=("+x", "-x"))
        for k in range(floors):
            face("+x", 6.13, -hz + 0.05, hz - 0.05, 4.9 + 3.0 * k, 5.05 + 3.0 * k, "A:0.72")
        stacks = (-hz * 0.6, 0.0, hz * 0.6)
        for z in stacks:
            block(7.0, h - 1.4, 0.45, 1.6, "A:0.9", x=6.45, z=z)
            for k in range(floors - 1):
                y = 8.0 + 3.0 * k
                tone = random.choice(("46586A", "5A6E80", "46586A", "8A9AA0"))
                face("+x", 6.93, z - 1.45, z + 1.45, y, y + 1.4, tone, "glass")
                if random.random() < 0.18:
                    face("+x", 6.97, z - 1.3, z, y + 0.1, y + 1.3, "C", "lit")
                face("+x", 6.93, z - 1.6, z + 1.6, y - 0.8, y - 0.1, "B")
        for f, at in (("+z", hz), ("-z", -hz)):
            sign = 1 if at > 0 else -1
            face(f, at + 0.05 * sign, -5.2, 5.2, h * 0.30, h * 0.92, "F0EADC")
            a = at + 0.1 * sign

            def tri(p0, p1, p2, col):
                if sign > 0:
                    p0, p1, p2 = p0, p2, p1
                line("tri", p0[0], p0[1], a, p1[0], p1[1], a, p2[0], p2[1], a, col)

            def poly(pts, col):
                for i in range(1, len(pts) - 1):
                    tri(pts[0], pts[i], pts[i + 1], col)

            import math
            cx, cy, r = 0.0, h * 0.68, 3.0
            poly([(cx + r * math.cos(t * math.pi / 6), cy + r * math.sin(t * math.pi / 6)) for t in range(12)],
                 mosaic[1])
            for i, y in enumerate((h * 0.50, h * 0.42, h * 0.34)):
                col = mosaic[0] if i != 1 else mosaic[2]
                poly([(-5.0, y), (0.0, y - 2.2), (0.0, y + 0.2), (-5.0, y + 2.4)], col)
                poly([(0.0, y - 2.2), (5.0, y), (5.0, y + 2.4), (0.0, y + 0.2)], col)
        for z in stacks:
            block(h, h + 3, 2.2, 1.7, "A:0.82", -1, z)
        block(h, h + 0.6, 6.1, hz + 0.1, "7A7A78")
        block(h + 0.6, h + 0.61, 5.8, hz - 0.2, "5A5A58")
        aerial(-1, h + 3, stacks[0], 4, 0.08)
        aerial(-1, h + 3, stacks[2], 3, 0.08)


def mumbai_block(name, floors, hz, note):
    h = 5 + 3.1 * floors
    shape(name, note, "Stained concrete, a balcony and a sunshade on every floor, washing, tanks on the roof.")
    block(0, h, 6, hz, "A")
    block(5, h + 2.5, 0.9, 1.4, "A:0.7", x=6.3, z=0)
    for k in range(floors):
        y = 5.0 + 3.1 * k
        face("+x", 6.04, -hz + 0.6, -1.8, y + 0.9, y + 2.4, "3A424C", "glass")
        face("+x", 6.04, 1.8, hz - 0.6, y + 0.9, y + 2.4, "3A424C", "glass")
        for side in (-1, 1):
            z = side * (hz / 2 + 0.7)
            half = hz / 2 - 0.9
            block(y, y + 0.16, 0.5, half, "A:0.8", x=6.5, z=z)
            block(y + 0.16, y + 1.05, 0.05, half, random.choice(("B", "A:0.9", "A:0.9", "B")), x=6.95, z=z)
            block(y + 2.55, y + 2.68, 0.4, half, "A:0.75", x=6.4, z=z)
            if random.random() < 0.45:
                u = z + random.uniform(-half + 0.4, half - 1.8)
                face("+x", 7.04, u, u + random.uniform(0.6, 1.4), y + 0.2, y + 1.0,
                     random.choice(("C83C48", "2C78B8", "E8A020", "F0ECE0", "3C9060", "C850A0")))
            if random.random() < 0.28:
                face("+x", 6.08, z - 1.0, z + 0.8, y + 1.1, y + 2.3, "C", "lit")
        # the monsoon's stains under the sills
        if random.random() < 0.6:
            u = random.uniform(-hz + 0.5, hz - 2.0)
            face("+z", hz + 0.05, -5.0 + random.uniform(0, 6), -2.0 + random.uniform(0, 6), y - 1.6, y - 0.4, "A:0.82")
    bands(6.0, h - 1, 3.1, 1.3, 6, hz, "3A424C", faces=("+z", "-z", "-x"), inset=1.6)
    lights(6.0, h - 1, 3.1, 1.3, 6, hz, 12, faces=("+z", "-z"), inset=1.6, w=(1.2, 2.2))
    block(h, h + 0.9, 6.1, hz + 0.1, "A:0.85")
    for x, z in ((-2, -hz * 0.5), (-2, hz * 0.55)):
        for dx in (-0.9, 0.9):
            block(h + 0.9, h + 2.2, 0.15, 0.9, "6A6660", x + dx, z)
        line("cyl", x, h + 2.2, z, 1.5, 1.5, 2.2, 8, "2A2A2E")
    block(h + 0.9, h + 3.6, 2, 2, "A:0.9", 2, 0)
    aerial(2, h + 3.6, 1, 3.5, 0.08)


def mumbai():
    mumbai_block("TWR_MUMBAI_FLATS", 11, 9, "A block of flats of an Indian city.")
    mumbai_block("TWR_MUMBAI_TALL", 16, 7.5, "The tall one behind it.")


def saopaulo():
    import math
    for name, floors, hx, hz, heli, note in (
            ("TWR_SAO_PAULO", 24, 6, 8, True, "a helipad on the top"),
            ("TWR_SAO_PAULO_CURVES", 20, 5.5, 7, False, "round balconies all the way up")):
        h = 6 + 3.3 * floors
        shape(name, "A thin concrete tower of flats of Sao Paulo: deep floor slabs, curved balconies, %s." % note)
        block(0, 5.2, hx + 1.5, hz + 1.5, "C8C0B0")
        block(5.2, h, hx, hz, "A")
        for k in range(floors):
            y = 5.6 + 3.3 * k
            x, b = hx, 1.5 if heli else 1.9
            # a curved balcony: three faces of parapet and its floor
            pts = [(x, -hz + 0.4), (x + b * 0.75, -hz * 0.55), (x + b, 0.0), (x + b * 0.75, hz * 0.55), (x, hz - 0.4)]
            if not heli:
                off = 1.4 if (k % 2) else -1.4
                pts = [(x, off - 5.0), (x + b * 0.75, off - 3.4), (x + b, off), (x + b * 0.75, off + 3.4), (x, off + 5.0)]
            for (x0, z0), (x1, z1) in zip(pts, pts[1:]):
                line("quad", x0, y, z0, x1, y, z1, x1, y + 1.05, z1, x0, y + 1.05, z0, "F0ECE2")
            for i in range(1, len(pts) - 1):
                p0, p1, p2 = pts[0], pts[i], pts[i + 1]
                line("tri", p0[0], y + 1.05, p0[1], p2[0], y + 1.05, p2[1], p1[0], y + 1.05, p1[1], "8A867C")
                line("tri", p0[0], y, p0[1], p1[0], y, p1[1], p2[0], y, p2[1], "9A968C")
        bands(6.8, h - 1, 3.3, 1.7, hx, hz, "3C4A56", faces=("+x",), inset=0.7)
        bands(6.8, h - 1, 3.3, 1.3, hx, hz, "3C4A56", faces=("+z", "-z", "-x"), inset=1.8)
        lights(6.8, h - 1, 3.3, 1.7, hx, hz, 22, faces=("+x",), inset=0.7, w=(1.6, 3.0))
        lights(6.8, h - 1, 3.3, 1.3, hx, hz, 18, faces=("+z", "-z"), inset=1.8, w=(1.4, 2.6))
        for z in (-hz, hz):
            block(5.2, h + 2.5, 1.2, 0.35, "B", x=hx - 2.4, z=z)
        block(h, h + 1.2, hx + 0.3, hz + 0.3, "A:0.85")
        if heli:
            block(h + 1.2, h + 5, 3, 3.5, "A:0.9")
            line("cyl", 0, h + 5, 0, 6.2, 6.6, 0.8, 12, "8A8C88")
            line("cyl", 0, h + 5.8, 0, 5.6, 5.6, 0.1, 12, "4A5458")
            for z in (-1.8, 1.8):
                block(h + 5.9, h + 6.0, 2.4, 0.35, "F0C820", z=z)
            block(h + 5.9, h + 6.0, 0.35, 1.45, "F0C820")
            line("box", 6.0, h + 6.1, 0, 0.2, 0.2, 0.2, "FF3020", "glow")
        else:
            block(h + 1.2, h + 6, 2.8, 3.2, "A:0.9")
            line("cyl", 0, h + 6, 0, 2.0, 2.0, 2.4, 10, "B")
            aerial(0, h + 8.4, 0, 7, 0.12)


def build():
    ny()
    tokyo()
    hongkong()
    gulf()
    moscow()
    mumbai()
    saopaulo()
