"""The signs of the number plates that the game's stroke font lacks, as strokes traced from the Noto fonts.

Collects every run of characters beyond ASCII in data/plates.txt (local codes, script letters, pattern literals, band
texts) and adds the sets plates are usually written with (Chinese province signs, kana, Thai, Lao and Khmer consonants,
Arabic letters and digits, Hangul syllables, Cyrillic ...), so that most new lines of the data need no new run.
Accented Latin capitals are left out: the game puts their marks on its own letters. Writes data/plate-glyphs.txt:

    TEXT|width|x,y x,y x,y;x,y x,y ...      in 64ths of an em, x from the left of the ink, y up from the baseline

A word of a joined script (Arabic, Devanagari, a Thai province) is traced as a whole, shaped by HarfBuzz; a single sign
on its own is also traced by itself. The fonts are those of tools/make_signs.py (SIL Open Font License 1.1).

Usage: py -3 tools/make_plate_glyphs.py [FONT_DIR ...]     (run again after data/plates.txt changed)
"""
import glob
import os
import re
import sys
import unicodedata

from make_signs import FONT_DIRS, ROOT, features, font_for, simplify, strokes


def span(a, b):
    return [chr(c) for c in range(a, b + 1) if unicodedata.category(chr(c)) != 'Cn']


# The signs plates are usually written with.
BASE = (
    list('京津沪渝冀豫云辽黑湘皖鲁新苏浙赣鄂桂甘晋蒙陕吉闽贵粤青藏川宁琼港澳使领警学挂')
    + list('あいうえおかきくけこさしすせそたちつてとなにぬねのはひふへほまみむめもやゆよらりるれろわを')
    + list('가나다라마거너더러머버서어저고노도로모보소오조구누두루무부수우주바사아자배하허호')
    + span(0x0E01, 0x0E2E)                                    # Thai consonants
    + list('ກຂຄງຈສຊຍດຕຖທນບປຜຝພຟມຢຣລວຫອຮ')                    # Lao
    + span(0x1780, 0x17A2)                                    # Khmer consonants
    + list('ابجدرسصطعقكلمنهوىيحزشفتثخذضظغپچژگک') + ['هـ']
    + span(0x0660, 0x0669) + span(0x06F0, 0x06F9)             # Arabic and Persian digits
    + list('БГДЖЗИЙЛПФЦЧШЩЭЮЯЄЇЎҐӘҒҚҢӨҰҮҺІЁ')               # Cyrillic beyond the Latin look-alikes
    + span(0x0995, 0x09B9) + span(0x09E6, 0x09EF)             # Bengali
    + span(0x0915, 0x0939) + span(0x0966, 0x096F)             # Devanagari
    + span(0x1000, 0x1021) + span(0x1040, 0x1049)             # Myanmar
    + span(0x1200, 0x1200) + list('ለሐመሠረሰሸቀበተቸኀነኘአከወዐዘየደጀገጠጨጰጸፀፈፐ')
    + span(0x05D0, 0x05EA) + span(0x0531, 0x0556) + span(0x10D0, 0x10F0)
    + span(0x0391, 0x03A9)                                    # Greek
    + ['·', '•', '●', '★']
)

# The accented capitals and small letters the program composes itself (src/PlateDraw.cpp).
OWN = set('ÀÁÂÃÄÅÇÈÉÊÍÎÑÓÔÕÖØÚÜÝĂĄĆČĎĐĘĚĞİŁŃŇŘŚŞŠŤŮŹŻŽȘȚ')
OWN |= {c.lower() for c in OWN}


NEAR = 3.0   # units of a 64th of an em: points closer than this are one


def clean(lines):
    """The tracing's junctions leave knots of tiny strokes: merges the points of a knot, drops what has no length, joins
    the edges into as few lines as they allow and simplifies those."""
    nodes = []   # [x, y]

    def node(p):
        for i, q in enumerate(nodes):
            if (p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2 <= NEAR * NEAR:
                return i
        nodes.append(list(p))
        return len(nodes) - 1

    # The points of the longer strokes first, so that knots fall onto them.
    order = sorted(lines, key=len, reverse=True)
    edges = set()
    for line in order:
        ids = [node(p) for p in line]
        edges |= {frozenset((a, b)) for a, b in zip(ids, ids[1:]) if a != b}
    near = {i: set() for i in range(len(nodes))}
    for e in edges:
        a, b = tuple(e)
        near[a].add(b)
        near[b].add(a)
    out = [[tuple(nodes[i]), tuple(nodes[i])] for i in near if not near[i]]   # dots
    left = set(edges)
    ends = sorted(near, key=lambda i: (len(near[i]) % 2 == 0, i))   # start at the loose ends
    for start in ends:
        while True:
            chain, at = [start], start
            while True:
                step = next((j for j in sorted(near[at]) if frozenset((at, j)) in left), None)
                if step is None:
                    break
                left.remove(frozenset((at, step)))
                chain.append(step)
                at = step
            if len(chain) < 2:
                break
            pts = [(nodes[i][1], nodes[i][0]) for i in chain]
            out.append([(x, y) for y, x in simplify(pts, 2.2)])
    return out


def place_countries(data):
    """The country of every place, by the name on its road signs."""
    out = {}
    for path in glob.glob(os.path.join(data, 'places', '*.txt')):
        for line in open(path, encoding='utf-8'):
            if line.startswith('place '):
                parts = [s.strip() for s in line.split('|')]
                if len(parts) > 2:
                    out[parts[1]] = parts[2]
    return out


def data_runs(path, places):
    """The runs beyond ASCII in the data, outside comments, with the line's country (for the CJK face). A run that
    stands on a Japanese line anywhere keeps Japan's forms."""
    runs = {}
    for line in open(path, encoding='utf-8'):
        line = line.split('#', 1)[0]
        where = line.split('|', 1)[0]
        country = re.search(r'(?:country|region):([^,/]+)', where)
        country = country.group(1).strip() if country else ''
        place = re.search(r'place:([^,]+)', where)
        if place:
            country = places.get(place.group(1).strip(), country)
        for word in re.split(r'[\x00-\x7f]+', line):
            if word and (word not in runs or country == 'JAPAN'):
                runs[word] = country
    return runs


def main():
    if not features.check('raqm'):
        sys.exit('Pillow lacks raqm (HarfBuzz): Arabic and the Indic scripts would not be shaped')
    dirs = sys.argv[1:] + FONT_DIRS
    data = os.path.join(ROOT, 'data')
    runs = data_runs(os.path.join(data, 'plates.txt'), place_countries(data))
    wanted = {}
    for text in BASE:
        wanted.setdefault(text, '')
    for text, country in runs.items():
        rest = ''.join(c for c in text if c not in OWN)
        if not rest:
            continue
        wanted[text] = country
        for c in rest:
            if not unicodedata.combining(c) and unicodedata.category(c)[0] != 'M':
                if country == 'JAPAN' or c not in wanted or not wanted[c]:
                    wanted[c] = country
    rows = ['# Signs of the number plates, traced from the Noto fonts (SIL Open Font License 1.1, docs/OFL-Noto.txt)',
            '# by tools/make_plate_glyphs.py; do not edit.',
            '# TEXT|width|x,y x,y;x,y ...   in 64ths of an em, x from the left of the ink, y up from the baseline']
    missing = []
    for text, country in sorted(wanted.items()):
        kana = any(0x3040 <= ord(c) <= 0x30FF for c in text)
        path, index = font_for(text, 'JAPAN' if kana else country, '', dirs)
        if not path:
            path, index = font_for('А', '', '', dirs)   # symbols: the plain face
        width, lines = strokes(text, path, index, eps=3.2)
        lines = clean(lines)
        if not lines:
            missing.append(text)
            continue
        body = ';'.join(' '.join(f'{x},{y}' for x, y in line) for line in lines)
        rows.append(f'{text}|{width}|{body}')
    open(os.path.join(data, 'plate-glyphs.txt'), 'w', encoding='utf-8', newline='\n').write('\n'.join(rows) + '\n')
    print(len(rows) - 3, 'signs traced', ('; nothing for ' + ' '.join(missing)) if missing else '')


if __name__ == '__main__':
    main()
