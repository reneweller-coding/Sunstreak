"""Writes data/landmarks/97-cities-east-towers.txt, the high-rises of further towns of Arabia and Asia.

    py -3 tools/towers/make_cities_east.py            writes the file of the game
    py -3 tools/towers/make_cities_east.py OUT.txt    writes to another file, for example to compare

A file of its own, so that data/landmarks/96-towers.txt (make_towers.py) stays as it is. kit.py holds the helpers.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True

from kit import ALL, OUT, SEEN, aerial, bands, block, face, grid, lights, line, mast, piers, plane, shape

HEAD = """# High-rises of further towns of Arabia and Asia (data/architecture.txt says where they stand).
# A: walls, B: roofs and accents, C: the windows' light. Below 4.2 m the front (+x) is plain: shops are baked there.
# Written by tools/towers/make_cities_east.py: change a tower there, not here."""


def kuwait():
    shape("TWR_KUWAIT_RIBS", "A tower of Kuwait City: dark glass behind close upright sun blades of pale stone, a tall",
          "open frame at the top.")
    block(0, 6, 9, 9, "A")
    block(6, 88, 7, 7, "3C5262", mat="glass")
    bands(9.4, 86, 3.8, 0.5, 7, 7, "A:0.85", inset=0.0, mat="")
    lights(10.2, 86, 3.8, 2.6, 7, 7, 40, w=(1.6, 3.2))
    piers(6, 92, 7, 7, 6, 0.55, "A", faces=ALL, off=0.55)
    block(88, 89.5, 7.7, 7.7, "A")
    for x in (-6.8, 6.8):
        for z in (-6.8, 6.8):
            block(89.5, 100, 0.6, 0.6, "A", x, z)
    block(100, 101.5, 7.7, 7.7, "A")
    block(89.5, 95, 3, 3, "B")
    aerial(0, 101.5, 0, 9, 0.15)


def astana():
    shape("TWR_ASTANA_CROWN", "A white apartment tower of Astana: a broad body, two lower wings, a crown of columns,",
          "a golden cupola and a needle.")
    block(0, 5, 8, 13, "D8D0C0")
    block(5, 52, 5.5, 7, "A")
    grid(5.6, 14, 3.2, 5.5, 7, 2.8, 1.5, 1.9, 0.16, wall="A", faces=SEEN)
    for z in (-10, 10):
        block(5, 40, 4.5, 3, "A:0.94", 0, z)
        grid(5.6, 10, 3.2, 4.5, 3, 2.8, 1.5, 1.9, 0.16, x=0, z=z, wall="A:0.94", faces=SEEN)
        block(40, 41.2, 5, 3.4, "B", 0, z)
    block(52, 53.4, 6.3, 7.8, "B")
    block(53.4, 60, 3.8, 5, "A")
    piers(53.4, 60, 3.8, 5, 4, 0.7, "F8F6F0", faces=ALL, off=0.5)
    block(60, 61.2, 4.6, 5.8, "B")
    line("cyl", 0, 61.2, 0, 3.2, 3.2, 2.5, 10, "A")
    line("dome", 0, 63.7, 0, 3.4, 4.2, "D8A830", "shiny")
    line("spire", 0, 67.4, 0, 0.6, 10, 6, "D8A830", "shiny")

    shape("TWR_ASTANA_GOLD", "An office of Astana: a slender drum of golden glass between two blades of blue glass.")
    block(0, 5, 9, 11, "D8D4CA")
    line("cyl", 0, 5, 0, 6.2, 6.2, 70, 12, "C89838", "glass")
    for k in range(12):
        line("cyl", 0, 9 + 5.6 * k, 0, 6.35, 6.35, 0.5, 12, "E8D090")
    for z in (-7.4, 7.4):
        block(5, 62, 3.6, 1.6, "2C68B0", 0, z, "glass")
        line("tri", 3.6, 62, z - 1.6, 3.6, 62, z + 1.6, 3.6, 72, z, "2C68B0", "glass")
        line("tri", -3.6, 62, z + 1.6, -3.6, 62, z - 1.6, -3.6, 72, z, "2C68B0", "glass")
        bands(8, 60, 3.8, 0.4, 3.6, 1.6, "A", x=0, z=z, inset=0.0, mat="")
    lights(9.0, 58, 3.8, 2.4, 6.0, 4.0, 24, faces=("+x",), w=(1.4, 2.6), off=0.4)
    line("dome", 0, 75, 0, 6.4, 5.5, "D8A830", "shiny")
    mast(0, 80, 0, 12, 0.35)


def tehran():
    shape("TWR_TEHRAN_FLATS", "An apartment block of north Tehran: travertine, bays of tan brick, long thin balconies,",
          "a stepped top with coolers.")
    block(0, 5, 6, 10, "A:0.8")
    block(5, 34, 5.5, 10, "A")
    grid(5.6, 9, 3.15, 5.5, 10, 3.2, 1.7, 2.1, 0.15, wall="A", faces=SEEN)
    for z in (-6.4, 6.4):
        face("+x", 5.66, z - 0.5, z + 0.5, 5.0, 34, "A8704C")
    for k in range(9):
        block(5.1 + 3.15 * k, 5.35 + 3.15 * k, 0.55, 4.4, "E8E0D0", 6.0)
        face("+x", 6.6, -4.4, 4.4, 5.35 + 3.15 * k, 6.15 + 3.15 * k, "5A5E62")
    block(34, 34.8, 5.9, 10.3, "E8E0D0")
    block(34.8, 38, 4, 5.5, "A", -1, -3)
    block(38, 38.6, 4.4, 5.9, "E8E0D0", -1, -3)
    for z in (3.5, 6.0, 8.0):
        block(34.8, 36.2, 0.8, 0.8, "A8B0B4", 1.5, z)


def chandigarh():
    shape("TWR_CHANDIGARH_GRID", "A long low slab of Chandigarh: a deep concrete grid against the sun, painted panels,",
          "a stair block in red brick and a roof slab floating above.")
    block(0, 5, 5, 13, "8A8882")
    block(5, 29, 4.6, 13, "4C4C4A")
    for k in range(9):
        block(4.85 + 3.0 * k, 5.15 + 3.0 * k, 0.8, 13, "A", 4.9)
    for i in range(10):
        z = -12.85 + i * 2.855
        block(5, 29, 0.75, 0.13, "A", 4.9, z)
    paints = ("C84830", "E8B030", "2868A8", "3A8458")
    for n, (i, k) in enumerate(((0, 1), (3, 6), (5, 2), (7, 4), (2, 3), (8, 7), (4, 0), (6, 5))):
        z = -12.6 + i * 2.855
        face("+x", 5.2, z, z + 2.4, 5.3 + 3.0 * k, 6.3 + 3.0 * k, paints[n % 4])
    lights(5.3, 29, 3.0, 2.6, 4.6, 13, 22, faces=("+x",), w=(1.6, 2.4), off=0.12)
    bands(6, 27, 3.0, 1.4, 4.6, 13, "2E3A48", faces=("+z", "-z", "-x"), inset=0.8)
    block(5, 33, 2.2, 2.0, "A8583C", 3.6, 13.0)
    for z in (-10, -3, 4, 10):
        block(29, 31, 0.3, 0.6, "A", 2.0, z)
    block(31, 31.8, 5.8, 12.5, "A", 0.6)


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "..", "data", "landmarks",
                                                              "97-cities-east-towers.txt")
    kuwait()
    astana()
    tehran()
    chandigarh()
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(HEAD + "\n" + "\n".join(OUT) + "\n")


if __name__ == "__main__":
    main()
