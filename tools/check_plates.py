"""Checks data/plates.txt the way the program reads it, and more strictly.

Usage: python tools/check_plates.py

Every country of data/countries.txt has a line for private cars; every line can be read; the places, regions and
countries named exist; a pattern with @ finds a code; code lines of places are used by their plates. Prints what is
wrong and ends with 1 if anything is.
"""
import os
import re
import sys

DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data')
SHAPES = {'long', 'wide', 'half', 'cn', 'square', 'small'}
KINDS = {'car', 'truck', 'taxi', 'bus', 'kei', 'electric', 'two-wheeler'}
MOTIFS = {'sun', 'mountain', 'palm', 'tree', 'wave', 'star', 'maple', 'cactus', 'hills'}
SIDES = {'left', 'right', 'top', 'bottom', 'corner'}
COLOUR = re.compile(r'^[0-9A-Fa-f]{6}$')

wrong = []


def lines(path):
    """The lines of a data file that say something."""
    for number, line in enumerate(open(path, encoding='utf-8'), 1):
        line = line.split('#')[0].strip()
        if line:
            yield number, line


def colours(words):
    """Whether all words are colours."""
    return bool(words) and all(COLOUR.match(w) for w in words)


def decor(words):
    """Whether one DECOR entry can be read."""
    head, rest = words[0], words[1:]
    side = bool(rest) and rest[0] in SIDES
    if head == 'band':
        text = [w for i, w in enumerate(rest[2:]) if w not in ('ink', 'stars') and (i == 0 or rest[1 + i] != 'ink')]
        inks = [rest[i + 1] for i, w in enumerate(rest[:-1]) if w == 'ink']
        return side and len(rest) > 1 and colours([rest[1]] + inks) and len(text) <= 3
    if head == 'code':
        return side and len(rest) == 1
    if head in ('flag', 'shield'):
        start = 2 if head == 'flag' and len(rest) > 1 and rest[1] in ('H', 'V') else 1
        return side and colours(rest[start:])
    if head in ('line', 'sticker'):
        return side and len(rest) == 2 and colours(rest[1:])
    if head == 'seal':
        return len(rest) == 2 and colours(rest)
    if head == 'motif':
        return len(rest) == 2 and rest[0] in MOTIFS and colours(rest[1:])
    return head in ('tuv', 'emboss', 'nofront') and not rest


def main():
    """Read everything and compare."""
    countries = [l.split('|')[0].strip() for _, l in lines(os.path.join(DATA, 'countries.txt'))]
    place_of, regions = {}, set()
    for name in sorted(os.listdir(os.path.join(DATA, 'places'))):
        for _, l in lines(os.path.join(DATA, 'places', name)):
            if l.startswith('place '):
                f = [x.strip() for x in l[6:].split('|')]
                if len(f) > 2 and f[2] != '-':
                    region = f[4] if len(f) > 4 else ''
                    place_of.setdefault(f[1], []).append((f[2], region))   # two places may share a name
                    regions.add((f[2], region))

    def where(text, n):
        kind, _, rest = text.partition(':')
        if text == 'all' or (kind == 'country' and rest in countries) or (kind == 'place' and rest in place_of):
            return kind, rest
        if kind == 'region' and tuple(rest.split('/', 1)) in regions:
            return kind, rest
        wrong.append('%d: unknown place, region or country: %s' % (n, text))
        return kind, rest

    styles, codes, letters = [], {}, {}
    for n, line in lines(os.path.join(DATA, 'plates.txt')):
        f = [x.strip() for x in line.split('|')]
        key, _, target = f[0].partition(' ')
        # A '|' inside a pattern would split it.
        if key == 'never':
            continue
        kind, name = where(target, n)
        if key == 'letters':
            if not f[1].isalpha() or (len(f) > 2 and not f[2].startswith('script ')):
                wrong.append('%d: letters' % n)
            letters[(kind, name)] = f
        elif key in ('code', 'visitors'):
            words = f[1].split()
            if not words or not re.search(r':[1-9]\d*$', words[-1]) and len(words) > 1:
                wrong.append('%d: weights' % n)
            if key == 'code':
                codes[(kind, name)] = words
                if any(not re.match(r'^[^:]+:[1-9]\d*$', w) for w in words):
                    wrong.append('%d: code without weight' % n)
            else:
                items = re.findall(r'\s*([^:]+):(\d+)', f[1])
                if any(c not in countries for c, _ in items) or sum(int(w) for _, w in items) > 80:
                    wrong.append('%d: visitors' % n)
        elif key == 'plate':
            if len(f) < 4 or len(f) > 6:
                wrong.append('%d: number of fields (%d)' % (n, len(f)))
                continue
            patterns = f[1].split()
            if len(patterns) > 1 and any(not re.search(r':[1-9]\d*$', p) for p in patterns):
                wrong.append('%d: several patterns need a weight each' % n)
            for p in patterns:
                body = re.sub(r':\d+$', '', p)
                if ':' in body or body.endswith('\\') or body.count('/') > 1:
                    wrong.append('%d: pattern %s' % (n, p))
            if f[2] not in SHAPES:
                wrong.append('%d: shape %s' % (n, f[2]))
            c = f[3].split()
            if len(c) % 2 or 'face' not in c[::2] or not set(c[::2]) <= {'face', 'rear', 'ink', 'rim', 'fade'} \
                    or not colours(c[1::2]):
                wrong.append('%d: colours %s' % (n, f[3]))
            style = {'n': n, 'where': (kind, name), 'patterns': patterns, 'decor': [], 'kinds': set()}
            for field in f[4:]:
                words = field.split()
                if words and words[0] in ('for', 'share'):
                    rest = words[1:] if words[0] == 'for' else words
                    while rest:
                        if rest[0] == 'share' and len(rest) > 1 and float(rest[1]) > 0:
                            rest = rest[2:]
                        elif rest[0] in KINDS:
                            style['kinds'].add(rest.pop(0))
                        else:
                            wrong.append('%d: kind %s' % (n, rest.pop(0)))
                    continue
                for entry in field.split(';'):
                    if entry.split():
                        style['decor'].append(entry.split())
                        if not decor(entry.split()):
                            wrong.append('%d: decor %s' % (n, entry.strip()))
            styles.append(style)
        else:
            wrong.append('%d: unknown line %s' % (n, key))

    def private(country, region, place):
        """The private lines of the most particular scope."""
        for scope in (('place', place), ('region', '%s/%s' % (country, region)), ('country', country)):
            found = [s for s in styles if s['where'] == scope and (not s['kinds'] or 'car' in s['kinds'])]
            if found:
                return found
        return []

    for country in countries:
        if not private(country, '', ''):
            wrong.append('no private line: ' + country)
        own = [s for s in styles if s['where'][1].split('/')[0] == country]
        if any('@' in p for s in own for p in s['patterns']) and ('country', country) not in codes:
            wrong.append('@ without a code line: ' + country)
        script = letters.get(('country', country), [])
        if any('~' in p for s in own for p in s['patterns']) and len(script) < 3:
            wrong.append('~ without a script list: ' + country)
    for kind, name in codes:
        if kind != 'place' or name not in place_of:
            continue
        if not any(any('@' in p for p in s['patterns']) or ['code'] in [d[:1] for d in s['decor']]
                   for country, region in place_of[name] for s in private(country, region, name)):
            wrong.append('codes nobody shows: ' + name)
    print('\n'.join(wrong) or 'fine: %d countries, %d plate lines, %d code lines (%d places)' %
          (len(countries), len(styles), len(codes), sum(1 for k, _ in codes if k == 'place')))
    sys.exit(1 if wrong else 0)


if __name__ == '__main__':
    main()
