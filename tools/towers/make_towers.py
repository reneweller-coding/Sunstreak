"""Writes data/landmarks/96-towers.txt, the high-rises of the regions.

    py -3 tools/towers/make_towers.py            writes the file of the game
    py -3 tools/towers/make_towers.py OUT.txt    writes to another file, for example to compare

kit.py holds the helpers, round1.py and round2.py the towers. Change a tower there and not in the text file: the next
run would undo it.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True

import round1
import round2
from kit import OUT

HEAD = """# High-rises of the regions of the world (data/architecture.txt says where they stand; the rules of the language are in
# 00-language.txt). Outline and crown first, then the pattern of the facade as few long quads and bands, then the foot.
# A: walls, B: roofs and accents, C: the windows' light. Below 4.2 m the front (+x) is plain: shops are baked there.
# Written by tools/towers/make_towers.py: change a tower there, not here."""


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "..", "data", "landmarks", "96-towers.txt")
    round1.build()
    round2.build()
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(HEAD + "\n" + "\n".join(OUT) + "\n")


if __name__ == "__main__":
    main()
