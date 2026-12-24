"""Counts what the farmland still lacks, region by region, from the data files alone.

usage: python tools/count_farming.py [-v] [DATA]

A "region" is a (country, state or province) pair that some place with farmland names. Farmland: a place with a country,
neither a town nor under water, not on a "wild" line of fields.txt and ruled by one of its other lines. The options of
crops.txt (wet, above= ...) are not looked at, and the farms per kilometre are an estimate from the sizes of
fields.txt (both sides of the road, the rows of fields a yard fits into), not a measurement in the game."""
import collections, glob, io, os, re, sys

args = [a for a in sys.argv[1:] if a != "-v"]
verbose = "-v" in sys.argv
data = args[0] if args else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data")


def lines(name):
    for raw in io.open(os.path.join(data, name), encoding="utf-8"):
        s = raw.split("#")[0].strip()
        if s:
            yield s


fleets = {}
for s in lines("countries.txt"):
    f = [x.strip() for x in s.split("|")]
    if len(f) > 3:
        fleets[f[0]] = f[2]

places = {}
for path in sorted(glob.glob(os.path.join(data, "places", "*.txt"))):
    cur = None
    for s in lines(os.path.relpath(path, data)):
        word = s.split()[0]
        if word in ("place", "template"):
            f = [x.strip() for x in s[len(word):].split("|")]
            cur = places[f[0]] = {"id": f[0], "country": f[2] if word == "place" else None,
                                  "region": f[4] if word == "place" and len(f) > 4 else "", "flags": {}}
        elif cur and word in ("town", "underwater", "fields", "like"):
            cur["flags"][word] = s.split()[1:] or [""]


def flag(p, name, seen=()):
    if name in p["flags"]:
        return p["flags"][name]
    like = p["flags"].get("like")
    if like and like[0] in places and like[0] not in seen:
        return flag(places[like[0]], name, seen + (like[0],))
    return None


def where(text):
    words, kind, last = [], "country", ""
    for w in (x.strip() for x in text.split(",")):
        if not w:
            continue
        neg = False
        if w == "all":
            words.append((False, "all", ""))
            continue
        if ":" in w:
            neg = w.startswith("-")
            kind, name = w.lstrip("-").split(":", 1)
        else:
            name = w
            if kind == "region" and "/" not in w:
                name = last.split("/")[0] + "/" + w
        last = name
        words.append((neg, kind, name))
    return words


def rank(words, p):
    best = 0
    for neg, kind, name in words:
        hit = {"all": 1, "fleet": 2 if fleets.get(p["country"]) == name else 0,
               "country": 3 if p["country"] == name else 0,
               "region": 4 if p["country"] + "/" + p["region"] == name else 0,
               "place": 5 if p["id"] == name else 0}[kind]
        if hit and neg:
            return 0
        if not neg:
            best = max(best, hit)
    return best


rules, wild = [], []
for s in lines("fields.txt"):
    f = [x.strip() for x in s.split("|")]
    if f[0] == "wild":
        wild.append(where(f[1]))
    else:
        span = lambda t: tuple(float(v) for v in t.split("-"))
        rules.append((where(f[0]), f[1], span(f[2]), span(f[3]), float(f[4])))


def rule_of(p):
    best, got = None, 0
    for r in rules:
        n = rank(r[0], p)
        if n and n >= got:
            best, got = r, n
    return best


farmland = []
for p in places.values():
    if (not p["country"] or p["country"] == "-" or flag(p, "town") is not None or flag(p, "underwater") is not None
            or any(rank(w, p) for w in wild)):
        continue
    r = rule_of(p)
    if r:
        farmland.append((p, r))

farm = []
for s in lines("farm.txt"):
    f = [x.strip() for x in s.split("|")]
    farm.append((f[0], where(f[1]), f[2], f[3], float(f[4]), f[5]))


def best_lines(p, spots):
    got = {}
    for shape, w, months, crops, chance, spot in farm:
        n = rank(w, p) if spot in spots else 0
        if n and (shape not in got or n > got[shape][0]):
            got[shape] = (n, chance, crops)
    return got


OFFSETS = [0, 6, 15, 28, 44, 64, 95, 150, 240, 420, 700]


def farms_per_km(p, r):
    """Farmsteads a driver passes per kilometre, both sides together (only yards of any crop)."""
    _, layout, length, depth, share = r
    if layout == "terraces":
        return 0.0
    big = best_lines(p, ("yard", "cover", "rows"))
    yards = sum(c for s, (n, c, crops) in got_yards(big))
    total = max(1.0, sum(c for n, c, crops in big.values()))
    mean, deep = sum(length) / 2, sum(depth) / 2
    band0, rows = 1, 0.0
    while band0 <= 5:
        band1 = band0
        while band1 < 9 and abs(OFFSETS[band1 + 2] - OFFSETS[band0] - deep) < abs(OFFSETS[band1 + 1] - OFFSETS[band0] - deep):
            band1 += 1
        room = min(OFFSETS[band1 + 1], OFFSETS[band0] + 44) - OFFSETS[band0] - 1
        rows += 1.0 if room > 24 else 0.5 if room > 16 else 0.0
        band0 = band1 + 1
    fits = max(0.0, min(1.0, (length[1] - 24) / max(1.0, length[1] - length[0])))
    return 2 * rows * 1000 / mean * share * fits * yards / total


def got_yards(big):
    shapes = farm_yard_shapes
    return [(s, v) for s, v in big.items() if s in shapes]


farm_yard_shapes = {s for s, w, m, c, ch, spot in farm if spot == "yard"}

crops = []
for s in lines("crops.txt"):
    f = [x.strip() for x in s.split("|")]
    crops.append((where(f[1]), f[3]))
NOCROP = ("ploughed", "meadow", "orchard_bare")

GRAZERS = ("cow", "redcow", "browncow", "bull", "zebu", "ox", "yak", "highland", "buffalo", "gaur", "sheep",
           "brownsheep", "whitesheep", "lamb", "ram", "goat", "horse", "pony", "donkey", "camel", "bactrian", "llama",
           "guanaco", "whitellama", "alpaca", "reindeer", "pig", "iberianpig", "boar", "ankole", "longhorn", "awassi",
           "muskox", "hen", "whitehen", "blackhen", "goose", "duck", "whiteduck", "turkey", "ostrich")
herds, homes = set(), []
for path in sorted(glob.glob(os.path.join(data, "landmarks", "*.txt"))):
    shape = None
    for s in lines(os.path.relpath(path, data)):
        w = s.split()
        if w[0] == "shape":
            shape, beasts = w[1], [0]
        elif w[0] == "home" and shape and "|" in s:
            homes.append((shape, where(s[5:].split("|")[0])))
        elif w[0] == "animal" and shape and w[1] in GRAZERS:
            beasts[0] += 1
            if beasts[0] >= 2 or shape.startswith("HERD_"):
                herds.add(shape)
shepherds = []
for s in lines("life.txt"):
    f = [x.strip() for x in s.split("|")]
    if f[0] == "shepherd":
        shepherds.append(where(f[1]))
grazing = []
for s in farm:
    if s[0] in herds:
        grazing.append(s[1])
grazing += shepherds + [w for shape, w in homes if shape in herds]

regions = collections.defaultdict(list)
for p, r in farmland:
    regions[(p["country"], p["region"])].append((p, r))

no_farm, few_crops, no_herd, density = [], [], [], {}
for key, members in sorted(regions.items()):
    own = any(any(n >= 3 for n, c, cr in [v for s, v in got_yards(best_lines(p, ("yard",)))]) for p, r in members)
    if not own:
        no_farm.append(key)
    kinds = set()
    for p, r in members:
        kinds |= {look for w, look in crops if rank(w, p) and look not in NOCROP and not look.startswith("stubble")}
    if len(kinds) < 3:
        few_crops.append(key)
    if not any(rank(w, p) for w in grazing for p, r in members):
        no_herd.append(key)
    for p, r in members:
        density[p["id"]] = farms_per_km(p, r)

countries = {k[0] for k in regions}
countries_farm = {k[0] for k in regions if k not in no_farm}
print("%d places with farmland in %d regions of %d countries" % (len(farmland), len(regions), len(countries)))


def say(title, keys):
    print("%-34s %3d regions, %3d countries wholly" % (title, len(keys), len(countries - {k[0] for k in regions if k not in keys})))
    if verbose:
        print("    " + ", ".join(c + ("/" + r if r else "") for c, r in keys))


say("without a farmstead of their own", no_farm)
say("with fewer than 3 crops", few_crops)
say("without grazing animals", no_herd)
flat = [v for p, r in farmland for v in [density[p["id"]]] if r[1] != "terraces"]
flat.sort()
print("farmsteads per km of farmland (estimate, terraces left out): median %.2f, a tenth below %.2f, a tenth above %.2f; "
      "%d places with none" % (flat[len(flat) // 2], flat[len(flat) // 10], flat[len(flat) * 9 // 10],
                              sum(1 for v in flat if v == 0)))
if verbose:
    print("    none: " + ", ".join(k for k, v in density.items() if v == 0))
    print("    over 1.2: " + ", ".join("%s %.1f" % (k, v) for k, v in density.items() if v > 1.2))
    print("    under 0.3: " + ", ".join("%s %.2f" % (k, v) for k, v in density.items() if 0 < v < 0.3))
