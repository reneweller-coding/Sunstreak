"""The shop words of data/shops.txt as filled letters, for make_signs.py (which calls write_shop_words()).

Each word is set in the Noto font of its language, its outline traced along the pixel borders, simplified
(Douglas-Peucker, coarser until the word needs at most MAX_TRIS triangles) and cut into triangles by ear clipping
with the holes bridged in. data/shop-words.txt:

    LANG|WORD|width|low|high|x,y x,y ...|a b c a b c ...

in 64ths of an em, x from the left of the ink, y up from the baseline, then the triangles as vertex numbers. A word that
another language writes alike in the same font stands once: its other lines are LANG|WORD|=THE_OTHER. A language
ending in ^ is the same word with its characters stacked, for the tall signs of East Asia.
"""
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage

EM = 160            # pixels per em while tracing
UNIT = 64           # stored units per em
MAX_TRIS = 140      # per word: eased towards, never more than 160 wanted
VERTICAL = ('ja', 'ko', 'zhs', 'zht')
CJK = {'ja': 'JP', 'ko': 'KR', 'zhs': 'SC', 'zht': 'TC'}
FONTS = {
    'ar': 'NotoNaskhArabic-Bold.ttf', 'fa': 'NotoNaskhArabic-Bold.ttf', 'ur': 'NotoNaskhArabic-Bold.ttf',
    'he': 'NotoSansHebrew-Bold.ttf', 'hi': 'NotoSansDevanagari-VF.ttf', 'ne': 'NotoSansDevanagari-VF.ttf',
    'bn': 'NotoSansBengali-VF.ttf', 'ta': 'NotoSansTamil-VF.ttf', 'si': 'NotoSansSinhala-VF.ttf',
    'th': 'NotoSansThai-Bold.ttf', 'lo': 'NotoSansLao-Bold.ttf', 'my': 'NotoSansMyanmar-Bold.otf',
    'km': 'NotoSansKhmer-VF.ttf', 'am': 'NotoSansEthiopic-VF.ttf', 'prs': 'NotoNaskhArabic-Bold.ttf',
    'dv': 'NotoSansThaana-Bold.ttf', 'ka': 'NotoSansGeorgian-VF.ttf', 'hy': 'NotoSansArmenian-VF.ttf',
    'mr': 'NotoSansDevanagari-VF.ttf', 'pa': 'NotoSansGurmukhi-VF.ttf', 'gu': 'NotoSansGujarati-Bold.ttf',
    'or': 'NotoSansOriya-Bold.ttf', 'te': 'NotoSansTelugu-VF.ttf', 'kn': 'NotoSansKannada-VF.ttf',
    'ml': 'NotoSansMalayalam-VF.ttf', 'bo': 'NotoSerifTibetan-VF.ttf',
}
FALLBACK = 'NotoSans-Regular.ttf'
# Pixels the letters are thickened by on every side: signs are lettered bold.
BOLD = {'zhs': 2, 'zht': 1, 'ja': 2, 'ko': 2, 'ar': 1, 'fa': 1, 'ur': 1, 'he': 1, 'th': 1, 'lo': 1, 'my': 1, 'prs': 1,
        'dv': 1, 'bo': 1, 'ka': 2, 'hy': 2, 'mr': 2, 'pa': 2, 'gu': 1, 'or': 1, 'te': 1, 'kn': 1, 'ml': 1}


def shop_words(path):
    """Every (language, word) of data/shops.txt, once, in the file's order."""
    out = {}
    for line in open(path, encoding='utf-8'):
        f = [s.strip() for s in line.split('|')]
        if f[0] != 'word' or len(f) < 3:
            continue
        for entry in f[2].split(';'):
            if ':' in entry:
                out[(f[1], entry.split(':', 1)[1].strip())] = True
    return list(out)


def render(text, font, bold):
    """The word as a mask, with the pixel column of its left edge and the row of its baseline."""
    left, top, right, bottom = ImageDraw.Draw(Image.new('L', (1, 1))).textbbox((0, 0), text, font=font, anchor='ls')
    pad = 8
    img = Image.new('L', (int(right - left) + 2 * pad, int(bottom - top) + 2 * pad), 0)
    ImageDraw.Draw(img).text((pad - left, pad - top), text, font=font, fill=255, anchor='ls')
    mask = np.array(img) > 110
    if bold:
        mask = ndimage.binary_dilation(mask, iterations=bold)
    return mask, pad - bold, pad - top


def stacked(text, font, bold):
    """The characters of a word one below the other, centred (the long vowel mark turned upright)."""
    cells = []
    for ch in text:
        mask = render(ch, font, bold)[0]
        rows, cols = np.nonzero(mask)
        cell = mask[rows.min():rows.max() + 1, cols.min():cols.max() + 1]
        if ch == '\u30fc':
            cell = np.rot90(cell)[:, ::-1]
        cells.append(cell)
    step = int(EM * 1.08)
    width = max(c.shape[1] for c in cells) + 16
    out = np.zeros((step * len(cells) + 16, width), bool)
    for i, c in enumerate(cells):
        y = 8 + i * step + max(0, (step - c.shape[0]) // 2)
        x = (width - c.shape[1]) // 2
        out[y:y + c.shape[0], x:x + c.shape[1]] |= c[:out.shape[0] - y]
    cols = np.nonzero(out)[1]
    return out, int(cols.min()), out.shape[0] - 8


def outlines(mask):
    """The closed loops along the borders between ink and paper, as corner points (x, y)."""
    m = np.pad(mask, 1)
    edges = {}
    ys, xs = np.nonzero(m)
    for y, x in zip(ys.tolist(), xs.tolist()):
        # Each border of an inked pixel with a blank neighbour, directed so that the ink lies on the same side.
        for blank, a, b in ((not m[y - 1, x], (x, y), (x + 1, y)), (not m[y, x + 1], (x + 1, y), (x + 1, y + 1)),
                            (not m[y + 1, x], (x + 1, y + 1), (x, y + 1)), (not m[y, x - 1], (x, y + 1), (x, y))):
            if blank:
                edges.setdefault(a, []).append(b)
    loops = []
    while edges:
        start = next(iter(edges))
        loop, prev, cur = [start], None, start
        while True:
            options = edges[cur]
            k = 0
            if len(options) > 1 and prev is not None:
                # Two pixels touching at a corner: turn towards the ink, so the loops stay apart.
                dx, dy = cur[0] - prev[0], cur[1] - prev[1]
                k = next((i for i, o in enumerate(options) if (o[0] - cur[0], o[1] - cur[1]) == (-dy, dx)), 0)
            nxt = options.pop(k)
            if not options:
                del edges[cur]
            prev, cur = cur, nxt
            if cur == start:
                break
            loop.append(cur)
        loops.append([(x - 1, y - 1) for x, y in loop])
    return loops


def area(loop):
    """Twice the signed area."""
    return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(loop, loop[1:] + loop[:1]))


def simplify(loop, eps, run):
    """Douglas-Peucker on a closed loop, split at its first point and the one farthest from it."""
    far = max(range(len(loop)), key=lambda i: (loop[i][0] - loop[0][0]) ** 2 + (loop[i][1] - loop[0][1]) ** 2)
    out = []
    for part in (loop[:far + 1], loop[far:] + loop[:1]):
        out += run(part, eps)[:-1]
    return out


def inside(p, loop):
    hit = False
    for a, b in zip(loop, loop[1:] + loop[:1]):
        if (a[1] > p[1]) != (b[1] > p[1]) and p[0] < a[0] + (p[1] - a[1]) * (b[0] - a[0]) / (b[1] - a[1]):
            hit = not hit
    return hit


def cross(a, b, c):
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])


def in_tri(p, a, b, c):
    """Inside or on the border of a triangle wound with positive area."""
    return cross(a, b, p) >= 0 and cross(b, c, p) >= 0 and cross(c, a, p) >= 0


def facing(ring, i, m, pts):
    """Whether point m lies within the corner the ring makes at its place i (a cut there stays inside)."""
    a, b, c = pts[ring[i - 1]], pts[ring[i]], pts[ring[(i + 1) % len(ring)]]
    one, two = cross(a, b, m) > 0, cross(b, c, m) > 0
    return one and two if cross(a, b, c) > 0 else one or two


def bridge(outer, hole, pts):
    """Joins a hole into the outer ring by a cut from its rightmost point to a visible outer point."""
    h = max(range(len(hole)), key=lambda i: pts[hole[i]][0])
    m = pts[hole[h]]
    best, hit = None, None
    for i in range(len(outer)):
        a, b = pts[outer[i]], pts[outer[(i + 1) % len(outer)]]
        if a[1] != b[1] and min(a[1], b[1]) <= m[1] <= max(a[1], b[1]):
            x = a[0] + (m[1] - a[1]) * (b[0] - a[0]) / (b[1] - a[1])
            if x >= m[0] and (hit is None or x < hit):
                hit = x
                best = i if a[0] > b[0] else (i + 1) % len(outer)
    if best is None:
        best = min(range(len(outer)), key=lambda i: (pts[outer[i]][0] - m[0]) ** 2 + (pts[outer[i]][1] - m[1]) ** 2)
    else:
        # A corner between the ray and that point may hide it: take the one nearest the ray's direction.
        p = pts[outer[best]]
        tri = [m, (hit, m[1]), p]
        if cross(*tri) < 0:
            tri = [m, p, (hit, m[1])]
        block = [i for i in range(len(outer))
                 if p[1] != m[1] and pts[outer[i]] != p and pts[outer[i]][0] >= m[0] and in_tri(pts[outer[i]], *tri)]
        if block:
            best = min(block, key=lambda i: (abs(pts[outer[i]][1] - m[1]) / (pts[outer[i]][0] - m[0] + 1e-9),
                                            pts[outer[i]][0]))
    # A point an earlier cut passes through stands in the ring twice: take the corner that faces the hole.
    best = next((i for i in range(len(outer)) if pts[outer[i]] == pts[outer[best]] and facing(outer, i, m, pts)), best)
    return outer[:best + 1] + hole[h:] + hole[:h + 1] + outer[best:]


def clip(ring, pts):
    """Ear clipping of a ring of point numbers wound with positive area."""
    ring = list(ring)
    tris = []
    while len(ring) > 3:
        n = len(ring)
        ear, fallback = None, None
        for i in range(n):
            a, b, c = pts[ring[i - 1]], pts[ring[i]], pts[ring[(i + 1) % n]]
            area2 = cross(a, b, c)
            if area2 == 0:
                ear = i
                break
            if area2 < 0:
                continue
            if fallback is None or area2 < fallback[0]:
                fallback = (area2, i)
            if not any(pts[j] not in (a, b, c) and in_tri(pts[j], a, b, c) for j in ring):
                ear = i
                break
        if ear is None:
            ear = fallback[1] if fallback else 0
        a, b, c = ring[ear - 1], ring[ear], ring[(ear + 1) % n]
        if cross(pts[a], pts[b], pts[c]) > 0:
            tris.append((a, b, c))
        del ring[ear]
    if len(ring) == 3 and cross(pts[ring[0]], pts[ring[1]], pts[ring[2]]) != 0:
        tris.append(tuple(ring))
    return tris


def triangulate(loops):
    """Points and triangles of the inked area between loops (outer ones wound positive, holes negative)."""
    outers = [lp for lp in loops if area(lp) > 0]
    holes = [[] for _ in outers]
    for lp in loops:
        if area(lp) < 0:
            owners = [i for i, o in enumerate(outers) if inside(lp[0], o)]
            if owners:
                holes[min(owners, key=lambda i: area(outers[i]))].append(lp)
    pts, tris = [], []
    for outer, inner in zip(outers, holes):
        ring = list(range(len(pts), len(pts) + len(outer)))
        pts += outer
        rings = []
        for hole in inner:
            rings.append(list(range(len(pts), len(pts) + len(hole))))
            pts += hole
        for hole in sorted(rings, key=lambda r: -max(pts[i][0] for i in r)):
            ring = bridge(ring, hole, pts)
        tris += clip(ring, pts)
    return pts, tris


def flaws(mask, left, base, pts, tris):
    """Pixels of whole patches filled or missing against the ink (what only shifts an edge does not count)."""
    drawn = Image.new('L', (mask.shape[1], mask.shape[0]), 0)
    d = ImageDraw.Draw(drawn)
    for t in tris:
        d.polygon([(left + pts[i][0] * EM / UNIT, base - pts[i][1] * EM / UNIT) for i in t], fill=255)
    return int(ndimage.binary_opening((np.array(drawn) > 0) ^ mask, iterations=4).sum())


def traced(mask, left, base, run):
    """The word's points (in units) and triangles, how much of the ink the triangles cover, and the flaws left."""
    loops = [lp for lp in outlines(mask) if abs(area(lp)) > 24]
    eps, best, turn = 1.6, None, 0
    while True:
        rings = []
        for lp in loops:
            s = simplify(lp[turn * len(lp) // 5:] + lp[:turn * len(lp) // 5], eps, run)
            q = [(round((x - left) * UNIT / EM), round((base - y) * UNIT / EM)) for x, y in s]
            q = [p for i, p in enumerate(q) if p != q[i - 1]]
            # Flipping y turns the loops round: the outer ones come out negative here, so reverse them all.
            q.reverse()
            if len(q) > 2 and area(q) != 0:
                rings.append(q)
        pts, tris = triangulate(rings)
        # Where the simplified outlines cross each other a counter fills up: another tolerance gets it right.
        bad = flaws(mask, left, base, pts, tris)
        rank = (len(tris) > MAX_TRIS + 20, bad > 0, len(tris) > MAX_TRIS, bad, len(tris))
        if best is None or rank < best[0]:
            best = (rank, pts, tris, bad)
        if len(tris) <= MAX_TRIS and not bad:
            break
        eps += 0.15
        if eps > 7.6:
            # No tolerance is right: begin each outline at another of its points, which simplifies it otherwise.
            turn, eps = turn + 1, 1.6
            if turn > 4 or not best[0][0] and not best[0][1]:
                break
    _, pts, tris, bad = best
    ink = mask.sum() * (UNIT / EM) ** 2
    cover = sum(cross(pts[a], pts[b], pts[c]) for a, b, c in tris) * 0.5 / max(1.0, ink)
    used = sorted({i for t in tris for i in t})
    at = {old: new for new, old in enumerate(used)}
    return [pts[i] for i in used], [(at[a], at[b], at[c]) for a, b, c in tris], cover, bad


def write_shop_words(data, find_font, cjk_index, dirs, run):
    """data/shop-words.txt from data/shops.txt."""
    rows = ['# The words of the shop signs (data/shops.txt) as filled letters, traced from the Noto fonts (SIL Open Font',
            '# License 1.1, docs/OFL-Noto.txt) by tools/make_signs.py; do not edit.',
            '# LANG|WORD|width|low|high|x,y ...|a b c ...   in 64ths of an em; triangles as vertex numbers']
    fonts, worst, heavy, off, torn = {}, 0, [], [], []
    faces = {}
    done, same = {}, 0   # (word, font, face, bold, stacked) -> the language that has its letters
    for lang, word in shop_words(os.path.join(data, 'shops.txt')):
        if lang not in fonts:
            if lang in CJK:
                path = find_font(['NotoSansCJK-Regular.ttc'], dirs)
                index = cjk_index(path, CJK[lang])
            else:
                path, index = find_font([FONTS.get(lang, FALLBACK)], dirs), 0
            if not path:
                raise SystemExit('no font for ' + lang)
            fonts[lang] = ImageFont.truetype(path, EM, index=index, layout_engine=ImageFont.Layout.RAQM)
            faces[lang] = (path, index)
        bold = BOLD.get(lang, 3)
        jobs = [(lang, render)] + ([(lang + '^', stacked)] if lang in VERTICAL else [])
        for key, draw in jobs:
            alike = (word, faces[lang], bold, draw is stacked)
            if alike in done:
                rows.append('|'.join([key, word, '=' + done[alike]]))
                same += 1
                continue
            done[alike] = key
            pts, tris, cover, bad = traced(*draw(word, fonts[lang], bold), run)
            for thin in range(bold - 1, -1, -1):
                if not bad:
                    break
                other = traced(*draw(word, fonts[lang], thin), run)   # its counters may be too narrow for bold strokes
                if other[3] < bad:
                    pts, tris, cover, bad = other
            worst = max(worst, len(tris))
            if len(tris) > 160:
                heavy.append((key, word, len(tris)))
            if not 0.85 < cover < 1.15:
                off.append((key, word, round(cover, 2)))
            if bad:
                torn.append((key, word, bad))
            xs, ys = [p[0] for p in pts], [p[1] for p in pts]
            rows.append('|'.join([key, word, str(max(xs)), str(min(ys)), str(max(ys)),
                                  ' '.join(f'{x},{y}' for x, y in pts), ' '.join(f'{a} {b} {c}' for a, b, c in tris)]))
    open(os.path.join(data, 'shop-words.txt'), 'w', encoding='utf-8', newline='\n').write('\n'.join(rows) + '\n')
    print(len(rows) - 3 - same, 'shop words traced,', same, 'shared, at most', worst, 'triangles; over 160:', ascii(heavy),
          '; badly covered:', ascii(off), '; with flaws:', ascii(torn))
