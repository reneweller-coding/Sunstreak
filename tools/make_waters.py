"""Prints the per-country water figures for data/roads.txt: `waters` (water pollution) and `plastic` (plastic that rivers
carry to the sea), in the game's own country spelling.

Two small tables of Our World in Data (CC BY 4.0) are fetched, nothing else:

* the share of domestic wastewater that is safely treated (UN SDG indicator 6.3.1; WHO, UN-Habitat, UNSD; 2020-2024):
  the latest year of each country; water pollution = 100 minus the treated share, rounded to fives;
* the plastic that enters the ocean through rivers (Meijer et al. 2021, Science Advances 7(18), eaaz5803; tonnes, 2019).
  OWID's per-capita chart of it was tried and does not exist, so a country's score is the rank percentile of its
  tonnes (the highest 100, the lowest 0), rounded to fives. A country with no figure or 0 (the landlocked ones) takes its
  water pollution figure instead.

Wastewater treatment is not river quality: a thinly settled country with few sewers (Iceland, Greenland) has clean
water. So the water figure of a country may not exceed its Numbeo pollution step of data/roads.txt by more than
WATER_STEP (20); the capped countries are printed on stderr. The plastic figure taken from the water figure follows it.

Countries without a wastewater figure get an estimate: the mean water figure of the countries that have one and share
their Numbeo pollution step of data/roads.txt, rounded to fives; they are printed on lines of their own. A country
with neither keeps no line (the game falls back on the air's index). England, Scotland, Wales and Northern Ireland
take the United Kingdom's figures, Alaska and Hawaii the United States'. Every game country without a measured figure
and every row of the tables that matched nothing is printed on stderr.

    python tools/make_waters.py > waters_blocks.txt

@author Rene Weller
"""
import csv
import io
import os
import sys
import urllib.request

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
BASE = 'https://ourworldindata.org/grapher/%s.csv?v=1&csvType=full&useColumnShortNames=false'
WASTEWATER = BASE % 'wastewater-safely-treated'
PLASTIC = BASE % 'plastic-entering-ocean'

# How far a country's water pollution figure may lie above its air pollution step (see the top of this file).
WATER_STEP = 20

# The game's country -> the table's name, where they are spelt differently.
ALIASES = {
    'BOSNIA': 'Bosnia and Herzegovina', 'IVORY COAST': "Cote d'Ivoire", 'DR CONGO': 'Democratic Republic of Congo',
    'MICRONESIA': 'Micronesia (country)', 'UAE': 'United Arab Emirates', 'USA': 'United States',
    'ENGLAND': 'United Kingdom', 'SCOTLAND': 'United Kingdom', 'WALES': 'United Kingdom',
    'NORTHERN IRELAND': 'United Kingdom', 'ALASKA': 'United States', 'HAWAII': 'United States',
    'CZECHIA': 'Czechia', 'EAST TIMOR': 'East Timor', 'SAINT VINCENT': 'Saint Vincent and the Grenadines',
    'NORTH MACEDONIA': 'North Macedonia', 'SOUTH KOREA': 'South Korea', 'NORTH KOREA': 'North Korea',
    'RUSSIA': 'Russia', 'LAOS': 'Laos', 'SYRIA': 'Syria', 'TAIWAN': 'Taiwan', 'CAPE VERDE': 'Cape Verde',
    'CONGO': 'Congo', 'GAMBIA': 'Gambia', 'ESWATINI': 'Eswatini', 'TURKEY': 'Turkey', 'MOLDOVA': 'Moldova',
    'VATICAN': 'Vatican',
}


def fetch(url):
    """A table of OWID as rows of (entity, year, value)."""
    request = urllib.request.Request(url, headers={'User-Agent': 'Sunstreak-tools/1.0'})
    with urllib.request.urlopen(request, timeout=60) as answer:
        text = answer.read().decode('utf-8')
    rows = list(csv.reader(io.StringIO(text)))
    return [(r[0], int(r[2]), float(r[3])) for r in rows[1:] if len(r) >= 4 and r[3] != '']


def latest(rows):
    """The latest year's value of each entity."""
    out = {}
    for entity, year, value in rows:
        if entity not in out or year > out[entity][0]:
            out[entity] = (year, value)
    return {k: v[1] for k, v in out.items()}


def five(x):
    """Rounded to fives, 0..100."""
    return int(max(0, min(100, round(x / 5.0) * 5)))


def countries():
    """The game's countries (data/countries.txt)."""
    out = []
    for line in open(os.path.join(ROOT, 'data', 'countries.txt'), encoding='utf-8'):
        if line.strip() and not line.startswith('#'):
            out.append(line.split('|')[0].strip())
    return out


def pollution_steps():
    """The Numbeo pollution step of each country (data/roads.txt)."""
    out = {}
    for line in open(os.path.join(ROOT, 'data', 'roads.txt'), encoding='utf-8'):
        if line.startswith('pollution '):
            head, names = line.split('|', 1)
            step = float(head.split()[1])
            for name in names.split(','):
                out[name.strip()] = step
    return out


def lookup(table, name):
    """A country's value in a table by its game name."""
    key = ALIASES.get(name, name.title().replace(' And ', ' and '))
    return table.get(key), key


def blocks(key, values, title):
    """`key N | A, B` lines, the highest first."""
    lines = []
    for n in sorted(set(values.values()), reverse=True):
        names = sorted(c for c, v in values.items() if v == n)
        lines.append('%s %d | %s' % (key, n, ', '.join(names)))
    return '# %s\n%s\n' % (title, '\n'.join(lines))


def main():
    wastewater = latest(fetch(WASTEWATER))
    plastic = latest(fetch(PLASTIC))
    names = countries()
    steps = pollution_steps()
    used = set()
    measured = {}
    for c in names:
        value, key = lookup(wastewater, c)
        if value is not None:
            measured[c] = five(100.0 - value)
            used.add(key)
    estimated = {}
    for c in names:
        if c in measured or c not in steps:
            continue
        mates = [v for m, v in measured.items() if steps.get(m) == steps[c]]
        if mates:
            estimated[c] = five(sum(mates) / len(mates))
    capped = []
    for table in (measured, estimated):
        for c in table:
            if c in steps and table[c] > steps[c] + WATER_STEP:
                capped.append('%s %d -> %d' % (c, table[c], steps[c] + WATER_STEP))
                table[c] = int(steps[c] + WATER_STEP)
    water = dict(measured)
    water.update(estimated)
    # Plastic: the rank percentile among all the table's countries with a figure.
    ranked = sorted(v for v in plastic.values() if v > 0)
    score, via_water = {}, {}
    for c in names:
        value, key = lookup(plastic, c)
        if value is not None:
            used.add(key)
        if value is not None and value > 0:
            below = sum(1 for v in ranked if v < value)
            score[c] = five(100.0 * below / max(1, len(ranked) - 1))
        elif c in water:
            via_water[c] = water[c]
    print(blocks('waters', measured, 'Water pollution by country: 100 minus the share of domestic wastewater safely '
                 'treated (SDG 6.3.1, the latest of 2020-2024; Our World in Data, CC BY 4.0), rounded to fives.'))
    print(blocks('waters', estimated, 'Estimated (no figure in that table): the mean of the countries of the same '
                 'pollution step above that have one.'))
    print(blocks('plastic', score, 'Plastic entering the ocean through rivers (Meijer et al. 2021, Science Advances 7(18), '
                 'eaaz5803; Our World in Data, CC BY 4.0): the rank percentile of the tonnes of 2019 among the countries '
                 'of the table, times 100, rounded to fives.'))
    print(blocks('plastic', via_water, 'Estimated (landlocked, or no plastic in that table): the water pollution figure '
                 'above.'))
    sys.stderr.write("capped by the air's step + %d: %s\n" % (WATER_STEP, ', '.join(capped) or '-'))
    sys.stderr.write('measured %d, estimated %d, plastic %d (+%d from the water figure), none: %s\n' % (
        len(measured), len(estimated), len(score), len(via_water),
        ', '.join(c for c in names if c not in water) or '-'))
    sys.stderr.write('game countries without a measured wastewater figure: %s\n' % ', '.join(
        c for c in names if c not in measured))
    sys.stderr.write('rows that matched no game country: wastewater %s; plastic %s\n' % (
        sorted(set(wastewater) - used), sorted(set(plastic) - used)))


if __name__ == '__main__':
    main()
