#!/usr/bin/env python3
"""Writes docs/RADIO.md: every radio station, what it is and where AUTO plays it.

    python tools/radio/list.py

Reads data/stations/*.txt (a file's first comment describes its station), data/radio.txt and data/countries.txt.
tools/manual/make_manual.py takes its table from here.
"""
import glob
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
AREAS = [("GENRE", "Genres"), ("EUROPE", "Europe"), ("ASIA", "Asia"), ("AFRICA", "Africa"), ("AMERICA", "America"),
         ("OCEANIA", "Oceania and Antarctica")]
# The stations of src/Music.cpp: key, name, area, what they are.
CLASSIC = [
    ("", "SUNSET FM", "GENRE", "Synthwave."), ("", "TURBO HOUSE", "GENRE", "House."),
    ("", "AMIGA TECHNO", "GENRE", "Acid bass and tracker arpeggios."), ("", "TRANCE GATE", "GENRE", "Trance."),
    ("", "JUNGLE PRESSURE", "GENRE", "Drum and bass."), ("", "8-BIT RACER", "GENRE", "Chiptune."),
    ("", "FUSION DRIVE", "GENRE", "Funk fusion."), ("", "BIG BEAT", "GENRE", "Broken beats and a distorted riff."),
    ("", "LO-FI CRUISE", "GENRE", "Slow and dusty."),
    ("CITYPOP", "CITY POP FM", "ASIA", "The neon eighties of the big cities."),
    ("KOTO", "KOTO WAVE", "ASIA", "Koto, ney and taiko over a synth bass."),
    ("BOLLYWOOD", "BOLLYWOOD EXPRESS", "ASIA", "Sitar, tabla and tanpura."),
    ("DESERT", "DESERT CARAVAN", "ASIA", "Oud and darbuka in Hijaz."),
    ("AFRO", "AFRO HIGHWAY", "AFRICA", "Kalimba, marimba and congas."),
    ("SAMBA", "SAMBA AVENIDA", "AMERICA", "Samba."), ("TANGO", "TANGO TURBO", "AMERICA", "Bandoneon."),
    ("ANDES", "ANDES WIND", "AMERICA", "Pan flute and charango."),
    ("CARIBBEAN", "CARIBBEAN STEEL", "AMERICA", "Steel drums."),
    ("MARIACHI", "MARIACHI MOTOR", "AMERICA", "Trumpets and guitars."),
    ("CELTIC", "CELTIC COAST", "EUROPE", "Whistle, fiddle, bodhran and pipes."),
    ("BALKAN", "BALKAN BRASS", "EUROPE", "Brass and clarinet."),
    ("GAMELAN", "GAMELAN DRIVE", "ASIA", "Gamelan gongs."),
    ("OUTBACK", "OUTBACK DRONE", "OCEANIA", "Didgeridoo and clapsticks."),
    ("STEPPE", "STEPPE RIDER", "ASIA", "Horse-head fiddle, a deep drone and a gallop."),
    ("NORDIC", "NORDIC NIGHT", "EUROPE", "Cold synths of the north."),
    ("ROUTE66", "ROUTE 66 RADIO", "AMERICA", "Outrun with a twang guitar."),
    ("KPOP", "K-POP NEON", "ASIA", "Bright and quick."),
    ("FADO", "FADO NOITE", "EUROPE", "Melancholy synthwave with the Portuguese guitar."),
    ("SCHLAGER", "SCHLAGER EXPRESS", "EUROPE", "Disco fox."), ("POLKA", "POLKA PARADE", "EUROPE", "Accordion and tuba."),
    ("AFROBEAT", "AFROBEAT LAGOS", "AFRICA", "Horns, organ and a long groove."),
]
SMALL = {"and", "of", "the", "de", "del", "do", "da", "y", "la", "van", "in", "on"}
CAPITALS = {"USA", "UAE", "DR", "FM", "UK"}


def read(name):
    with open(os.path.join(ROOT, name), encoding="utf-8") as f:
        return f.read()


def title(text):
    words = [w if w in CAPITALS else w.lower() if i and w.lower() in SMALL else "-".join(p.capitalize() for p in w.split("-"))
             for i, w in enumerate(text.split())]
    return " ".join(words)


def homes():
    """For every key: where it is the first of a line's stations."""
    names = {}
    for f in glob.glob(os.path.join(ROOT, "data/places/*.txt")):
        for m in re.finditer(r"(?m)^place\s+(\S+)\s*\|\s*([^|]*?)\s*\|", open(f, encoding="utf-8").read()):
            names[m[1]] = m[2]
    out, own = {}, set()
    for line in read("data/radio.txt").splitlines():
        line = line.split("#")[0].strip()
        if not line:
            continue
        where, keys = [w.strip() for w in line.split("|")]
        kind, rest = where.split(":", 1)
        for one in rest.split(","):
            one = one.strip()
            if kind == "country":
                own.add(one)
            shown = one.split("/")[1] if kind == "region" else names.get(one, one.replace("_", " ")) if kind == "place" else one
            mine = out.setdefault(keys.split()[0], [])
            if title(shown) not in mine:
                mine.append(title(shown))
    for line in read("data/countries.txt").splitlines():
        p = [w.strip() for w in line.split("#")[0].split("|")]
        if len(p) > 7 and p[7] != "-" and p[0] not in own:
            out.setdefault(p[7], []).append(title(p[0]))
    return out


def stations():
    """(area, name, what it is, where) of all stations, in the areas' order."""
    home = homes()
    rows = [(area, name, what, home.get(key, [])) for key, name, area, what in CLASSIC]
    for f in sorted(glob.glob(os.path.join(ROOT, "data/stations/[0-9]*.txt"))):
        text = open(f, encoding="utf-8").read()
        m = re.search(r"(?m)^station\s+(\S+)\s*\|\s*(.*?)\s*\|\s*(\S+)", text)
        if not m:
            continue
        note = " ".join(l.lstrip("# ").strip() for l in text[:m.start()].splitlines() if l.startswith("#")).strip()
        if note.lower().startswith(m[2].lower()):
            note = note[len(m[2]):].lstrip(" :,.")
        rows.append((m[3], m[2], note[:1].upper() + note[1:], home.get(m[1], [])))
    order = [a for a, _ in AREAS]
    return sorted(rows, key=lambda r: order.index(r[0]))


def main():
    rows = stations()
    out = ["# The radio stations", "",
           "%d stations, all composed by the program as you listen. On AUTO a station plays where it is at home, often in turn with a"
           % len(rows), "neighbour. Written by `tools/radio/list.py` from the data; do not edit.", ""]
    for area, head in AREAS:
        mine = [r for r in rows if r[0] == area]
        out += ["## %s (%d)" % (head, len(mine)), "", "| Station | What it is | At home in |", "|---|---|---|"]
        for _, name, what, where in mine:
            shown = where if len(where) <= 9 else where[:8] + ["%d more" % (len(where) - 8)]
            out.append("| %s | %s | %s |" % (title(name), what.replace("|", "/"), ", ".join(shown) or "motorways and towns" if area == "GENRE" else ", ".join(shown)))
        out.append("")
    with open(os.path.join(ROOT, "docs/RADIO.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    print(len(rows), "stations;", [r[1] for r in rows if not r[3] and r[0] != "GENRE"], "play nowhere on their own;",
          [r[1] for r in rows if not r[2]], "have no description")


if __name__ == "__main__":
    main()
