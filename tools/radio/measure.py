#!/usr/bin/env python3
"""Measures radio stations without playing them (data/stations/README.txt).

    python tools/radio/measure.py MUSETTE GOA [--seeds 1,2] [--seconds 130] [--out DIR] [--trim] [--refs]
    python tools/radio/measure.py --quick MUSETTE GOA ...     one track each, two at a time, a few lines a station

Renders with SunstreakTests (--station, no window, no sound device), with SUNSTREAK_DATA pointing at this tree's data/,
so a changed station file counts at once, without a build. Prints per station: loudness, true peak, crest, onset
density, the stems against the mix table, the electronic share, how true the bass drum keeps the grid, notes outside
scale and chord, five bands of the spectrum beside the reference stations, the cost; draws KEY-SEED.png (spectrogram,
stems, piano roll of eight bars). --trim prints the trim line that reaches the loudness of the genre stations.
Needs numpy, scipy, Pillow and ffmpeg.
"""
import argparse
import contextlib
import io
import json
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image, ImageDraw
from scipy import signal
from scipy.io import wavfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RATE = 48000
STEMS = ["drums", "hats", "bass", "chords", "lead", "comp", "synth", "perc"]
# The mix: where each stem belongs, dB of RMS against the full mix in the busy parts.
TARGET = {"drums": (-8, -5), "hats": (-20, -12), "bass": (-9, -6), "chords": (-13, -9), "lead": (-12, -9),
          "comp": (-18, -11), "synth": (-13, -9), "perc": (-18, -13)}
ELECTRONIC = ("drums", "hats", "bass", "chords", "synth")
BUSY = ("THEME", "CHORUS", "LIFT", "DROP", "SECOND", "GROOVE")
BANDS = [(20, 80), (80, 250), (250, 2000), (2000, 6000), (6000, 20000)]
REFS = {"0": "SUNSET FM", "2": "AMIGA TECHNO", "3": "TRANCE GATE", "7": "BIG BEAT"}
GENRES = [str(i) for i in range(8)]
LOUD = -16.0   # LUFS: what the classic stations are trimmed to
LOW = 0x4000 if os.name == "nt" else 0   # below normal priority
COSTLIEST = 0.602 / 30.0   # GAMELAN DRIVE, the dearest of the fifty before


def tool():
    if os.environ.get("SUNSTREAK_TOOL"):   # a finished program elsewhere, for a tree without a build
        return os.environ["SUNSTREAK_TOOL"]
    for p in ("build/msvc/Release/SunstreakTests.exe", "build/linux/SunstreakTests", "bin/msvc/SunstreakTests.exe"):
        full = os.path.join(ROOT, p)
        if os.path.exists(full):
            return full
    sys.exit("SunstreakTests not built")


def render(station, seed, seconds, out, stems, drive=0.5):
    env = dict(os.environ)
    env.setdefault("SUNSTREAK_DATA", os.path.join(ROOT, "data"))
    args = [tool(), "--station", station, str(seed), str(seconds), out] + (["--stems"] if stems else [])
    args += ["--drive", str(drive)]
    r = subprocess.run(args, env=env, capture_output=True, text=True, creationflags=LOW)
    for line in r.stdout.splitlines():
        if line.startswith("error "):
            print("  DATA", line[6:])
    if r.returncode == 2:
        sys.exit(r.stderr.strip())


def load(path):
    rate, x = wavfile.read(path)
    assert rate == RATE
    return x.astype(np.float64)


def loudness(path):
    r = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-i", path, "-af", "ebur128=peak=true", "-f", "null", "-"],
                       capture_output=True, text=True)
    text = r.stderr[r.stderr.rfind("Summary:"):]
    lufs = float(re.search(r"I:\s+(-?[\d.]+) LUFS", text).group(1))
    peak = float(re.search(r"Peak:\s+(-?[\d.]+|-inf) dBFS", text).group(1))
    return lufs, peak


def db(v):
    return 10.0 * np.log10(max(v, 1e-12))


def bands(x):
    mono = x.mean(axis=1)
    f, p = signal.welch(mono, RATE, nperseg=8192)
    total = p[(f >= 20)].sum()
    return [db(p[(f >= lo) & (f < hi)].sum() / total) for lo, hi in BANDS]


def onset_density(x):
    mono = x.mean(axis=1)
    _, _, z = signal.stft(mono, RATE, nperseg=1024, noverlap=1024 - 256)
    mag = np.log1p(100 * np.abs(z))
    flux = np.maximum(np.diff(mag, axis=1), 0).sum(axis=0)
    floor = signal.medfilt(flux, 31)
    peaks, _ = signal.find_peaks(flux - floor, height=flux.std() * 0.6, distance=9)
    return len(peaks) / (len(mono) / RATE)


def basics(path):
    x = load(path)
    lufs, peak = loudness(path)
    rms = np.sqrt((x ** 2).mean())
    crest = 20 * np.log10(np.abs(x).max() / rms)
    return dict(lufs=lufs, peak=peak, crest=crest, onsets=onset_density(x), bands=bands(x)), x


def read_log(path):
    info = dict(bars=[], notes=[], scale=[], lifts=[])
    lift = 0.0
    for line in open(path):
        w = line.split()
        if not w:
            continue
        if w[0] == "bar":
            info["bars"].append((float(w[1]), w[2], [int(v) for v in w[3:]]))
            info["lifts"].append(lift)
        elif w[0] == "lift":   # the key change of the last drop
            lift = float(w[1])
        elif w[0] == "note":
            info["notes"].append((float(w[1]), float(w[2]), w[3], float(w[4])))
        elif w[0] == "scale":
            info["scale"] = [float(v) for v in w[1:]]
        elif w[0] == "track":
            info.update({w[i]: float(w[i + 1]) for i in range(1, len(w), 2)})
        elif w[0] in ("cost", "trim", "station"):
            info[w[0]] = float(w[1])
    return info


def busy_mask(info, n):
    mask = np.zeros(n, bool)
    bars = info["bars"]
    for i, (t, name, _) in enumerate(bars):
        end = bars[i + 1][0] if i + 1 < len(bars) else n / RATE
        if name in BUSY:
            mask[int(t * RATE):int(end * RATE)] = True
    if not mask.any():
        mask[:] = True
    return mask


def grid(info, drums):
    """Share of bass drum strokes heard within 10 ms of where the step grid puts them."""
    env = np.abs(drums.mean(axis=1))
    kicks = [t for t, _, part, _ in info["notes"] if part == "kick"]
    good = total = 0
    step = 60.0 / info["bpm"] / info["beat"]
    for t in kicks:
        a, b = int((t - 0.015) * RATE), int((t + 0.03) * RATE)
        if a < 0 or b >= len(env):
            continue
        part = env[a:b]
        before = env[max(0, a - 200):a].max(initial=0)
        hit = np.argmax(part > before * 1.5 + 0.25 * part.max())
        heard = (a + hit) / RATE
        # The grid: the first stroke plus whole steps (the odd ones late by the swing).
        k = round((t - kicks[0]) / step)
        want = kicks[0] + k * step + (info["swing"] * step if k % 2 else 0.0)
        total += 1
        good += abs(heard - want) <= 0.010
    return good / total if total else None


def harmony(info):
    """Notes outside scale and chord, and lead notes on a strong beat a semitone from the chord."""
    outside = {}
    clashes = count = 0
    bars = info["bars"]
    beat = 60.0 / info["bpm"]
    starts = np.array([b[0] for b in bars])
    for t, hold, part, midi in info["notes"]:
        if part in ("kick", "snare", "hat", "perc"):
            continue
        i = max(0, np.searchsorted(starts, t + 0.001) - 1)
        chord = bars[i][2]
        pc = midi % 12

        def near(a, b, width):
            d = abs(a - b) % 12
            return min(d, 12 - d) <= width

        in_scale = any(near(pc, s + info["lifts"][i], 0.06) for s in info["scale"])
        in_chord = any(near(pc, c, 0.06) for c in chord)
        if not in_scale and not in_chord:
            outside[part] = outside.get(part, 0) + 1
        if part in ("lead", "hook", "synth", "hooksyn"):
            into = (t - bars[i][0]) / beat
            if abs(into - round(into)) < 0.08 or hold >= beat:
                count += 1
                clashes += not in_chord and any(near(pc, c, 1.05) and not near(pc, c, 0.06) for c in chord)
    return outside, clashes, count


def driving(info, x):
    """Motor share, longest stretch without a bass drum, energy of the thirds of the first track (DESIGN: driving music)."""
    bars = info["bars"]
    beat = 60.0 / info["bpm"]
    length = float(np.median(np.diff([b[0] for b in bars])))
    end = len(x) / RATE
    track = [b for b in bars if b[0] + length <= end + 0.01]
    for i in range(1, len(track)):
        if track[i][1] == "INTRO" and track[i - 1][1] != "INTRO":
            track = track[:i]
            break
    motor = [t for t, _, part, _ in info["notes"] if part in ("hat", "arp", "bass")]
    kicks = [t for t, _, part, _ in info["notes"] if part == "kick"]
    slots = max(1, int(round(length / (beat / 2))))
    full = stretch = longest = 0
    for t, _, _ in track:
        hit = {int((n - t) / (beat / 2) + 0.25) for n in motor if -0.02 <= n - t < length - 0.02}
        full += len(hit & set(range(slots))) * 8 >= slots * 7
        if any(-0.02 <= k - t < length - 0.02 for k in kicks):
            stretch = 0
        else:
            stretch += 1
            longest = max(longest, stretch)
    start = track[0][0]
    span = track[-1][0] + length - start
    thirds = [db((x[int((start + i * span / 3) * RATE):int((start + (i + 1) * span / 3) * RATE)] ** 2).mean()) for i in range(3)]
    return full / len(track), longest, thirds, len(track)


def picture(path, info, x, stems):
    w, spec_h, stem_h, roll_h = 1400, 360, 260, 420
    img = Image.new("RGB", (w, spec_h + stem_h + roll_h + 40), (16, 16, 22))
    d = ImageDraw.Draw(img)
    mono = x.mean(axis=1)
    f, _, s = signal.spectrogram(mono, RATE, nperseg=4096, noverlap=4096 - max(256, len(mono) // w))
    want = np.geomspace(30, 18000, spec_h)
    s = 10 * np.log10(s + 1e-12)
    rows = s[np.searchsorted(f, want[::-1])]
    top = rows.max()
    norm = np.clip((rows - (top - 75)) / 75, 0, 1)
    rgb = np.stack([np.clip(norm * 1.8, 0, 1), np.clip(norm * 1.8 - 0.6, 0, 1), np.clip(norm * 1.2, 0, 1) * (1 - norm) + norm * 0.3], -1)
    img.paste(Image.fromarray((rgb * 255).astype(np.uint8)).resize((w, spec_h)), (0, 0))
    total = len(mono) / RATE
    bars = info["bars"]
    for t, name, _ in bars:
        prev = getattr(picture, "last", None)
        if name != prev:
            d.line([(t / total * w, 0), (t / total * w, spec_h + stem_h)], fill=(120, 120, 120))
            d.text((t / total * w + 3, 3), name, fill=(255, 255, 255))
        picture.last = name
    picture.last = None
    colours = [(255, 90, 90), (200, 200, 200), (80, 160, 255), (180, 110, 255), (90, 230, 120), (240, 180, 60),
               (255, 100, 200), (120, 220, 220)]
    for i, name in enumerate(STEMS):
        if name not in stems:
            continue
        e = stems[name].mean(axis=1) ** 2
        chunk = len(e) // w
        r = 10 * np.log10(e[:chunk * w].reshape(w, chunk).mean(axis=1) + 1e-10)
        y = spec_h + np.clip(-(r + 2) / 48, 0, 1) * stem_h
        d.line(list(zip(range(w), y)), fill=colours[i])
        d.text((6 + i * 70, spec_h + stem_h + 4), name, fill=colours[i])
    # Piano roll of eight bars: the drop if there is one.
    first = next((i for i, b in enumerate(bars) if b[1] == "DROP"), min(12, max(0, len(bars) - 9)))
    t0 = bars[first][0]
    t1 = bars[min(first + 8, len(bars) - 1)][0]
    parts = {"bass": (80, 160, 255), "arp": (170, 110, 255), "stab": (130, 90, 170), "comp": (240, 180, 60),
             "synth": (255, 100, 200), "hooksyn": (255, 100, 200), "lead": (90, 230, 120), "hook": (230, 255, 90)}
    notes = [n for n in info["notes"] if n[2] in parts and t0 - 0.01 <= n[0] < t1 - 0.01]
    top_y = spec_h + stem_h + 40
    if notes and t1 > t0:
        lo = min(n[3] for n in notes) - 1
        hi = max(n[3] for n in notes) + 1
        h = (roll_h - 6) / (hi - lo)
        for i in range(first, min(first + 9, len(bars))):
            px = (bars[i][0] - t0) / (t1 - t0) * w
            d.line([(px, top_y), (px, top_y + roll_h)], fill=(90, 90, 100))
            if i < first + 8:
                d.text((px + 3, top_y), "chord " + " ".join(str(c) for c in bars[i][2]), fill=(150, 150, 160))
        for m in range(int(lo) + 1, int(hi) + 1):
            if m % 12 == 0:
                y = top_y + (hi - m) * h
                d.line([(0, y), (w, y)], fill=(50, 50, 60))
                d.text((2, y - 10), "C%d" % (m // 12 - 1), fill=(110, 110, 120))
        for part in ("arp", "stab", "comp", "bass", "synth", "hooksyn", "lead", "hook"):
            for t, hold, p, midi in notes:
                if p != part:
                    continue
                px = (t - t0) / (t1 - t0) * w
                y = top_y + (hi - midi) * h
                thick = 3 if part in ("arp", "stab", "comp") else 6
                d.rectangle([px, y - thick / 2, px + max(2, min(hold, t1 - t) / (t1 - t0) * w - 1), y + thick / 2], fill=parts[part])
    for i, (name, c) in enumerate(parts.items()):
        d.text((600 + i * 70, spec_h + stem_h + 4), name, fill=c)
    img.save(path)


def station(key, seeds, seconds, out, trim, quick):
    """Renders and judges one station."""
    trims = []
    for seed in seeds:
        render(key, seed, seconds, out, True)
        base = os.path.join(out, "%s-%d" % (key, seed))
        r, x = basics(base + ".wav")
        info = read_log(base + ".txt")
        stems = {n: load("%s-%s.wav" % (base, n)) for n in STEMS}
        mask = busy_mask(info, len(x))
        full = (x[mask] ** 2).mean()
        print("\n%s  seed %d  %.0f bpm" % (key, seed, info["bpm"]))
        print(FMT % ("", "%.1f" % r["lufs"], "%.1f" % r["peak"], "%.1f" % r["crest"], "%.1f" % r["onsets"],
                     " ".join("%5.1f" % b for b in r["bands"])))
        line = []
        for n in STEMS:
            # A part that only plays some of the time (a lead) is weighed where it plays.
            on = np.zeros(len(x), bool)
            bars = info["bars"]
            for i, (t, _, _) in enumerate(bars):
                a0 = int(t * RATE)
                b0 = int(bars[i + 1][0] * RATE) if i + 1 < len(bars) else len(x)
                on[a0:b0] = (stems[n][a0:b0] ** 2).mean() > 0.01 * full if b0 > a0 else False
            on &= mask
            if on.sum() < RATE * 4:
                continue
            e = (stems[n][on] ** 2).mean()
            v = db(e / (x[on] ** 2).mean())
            lo, hi = TARGET[n]
            line.append("%s %.1f%s" % (n, v, "" if lo - 0.5 <= v <= hi + 0.5 else (" (low)" if v < lo else " (high)")))
        print("  stems  " + ", ".join(line))
        lowpass = signal.butter(8, 120, "lowpass", fs=RATE, output="sos")
        highpass = signal.butter(8, 120, "highpass", fs=RATE, output="sos")
        share = []
        for filt in (highpass, lowpass):
            e = {n: (signal.sosfilt(filt, stems[n].mean(axis=1))[mask] ** 2).sum() for n in STEMS}
            share.append(sum(e[n] for n in ELECTRONIC) / max(sum(e.values()), 1e-12))
        g = grid(info, stems["drums"])
        outside, clashes, strong = harmony(info)
        print("  electronic %.0f%% above 120 Hz (>=60), %.0f%% below (>=90); kicks on the grid %s" %
              (share[0] * 100, share[1] * 100, "-" if g is None else "%.0f%%" % (g * 100)))
        print("  outside scale and chord: %s; semitone against the chord on a strong lead note: %d of %d" %
              (outside or "none", clashes, strong))
        share_full, longest, thirds, n = driving(info, x)
        bpm = info["bpm"]
        slow = 92 <= bpm <= 104 and share_full >= 0.8
        print("  driving: motor full in %.0f%% of %d bars (>=80), %d bars at most without a kick (<=4), %.0f bpm%s, thirds %s%s" %
              (share_full * 100, n, longest, bpm, "" if bpm >= 108 or slow else " (TOO SLOW)",
               " ".join("%.1f" % v for v in thirds), "" if thirds[2] >= max(thirds[:2]) - 0.3 else " (last third not the highest)"))
        if seed == seeds[0] and not quick:
            line = []
            for drive in (0.0, 1.0):
                sub_dir = os.path.join(out, "drive%d" % int(drive * 100))
                render(key, seed, seconds, sub_dir, False, drive)
                q, _ = basics(os.path.join(sub_dir, "%s-%d.wav" % (key, seed)))
                line.append((drive, q))
            line.insert(1, (0.5, r))
            print("  drive " + ";  ".join("%.1f: %.1f LUFS, above 2 kHz %.1f dB, onsets %.1f" %
                                          (d, q["lufs"], db(10 ** (q["bands"][3] / 10) + 10 ** (q["bands"][4] / 10)), q["onsets"])
                                          for d, q in line))
        print("  cost %.4f s a second, %.2f of the dearest old station (<=1.3)" % (info["cost"], info["cost"] / COSTLIEST))
        trims.append(info["trim"] * 10 ** ((LOUD - r["lufs"]) / 20))
        picture(base + ".png", info, x, stems)
        print("  picture " + base + ".png")
    if trim:
        print("trim %.2f   # for %s" % (float(np.mean(trims)), key))



def references(out, seconds, seed, anew):
    """The four reference stations' numbers, measured once for a directory."""
    path = os.path.join(out, "refs.json")
    if os.path.exists(path) and not anew:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    refs = {}
    for s in REFS:
        render(s, seed, seconds, os.path.join(out, "refs"), False)
        r, _ = basics(os.path.join(out, "refs", "%s-%d.wav" % (s, seed)))
        refs[s] = {"lufs": float(r["lufs"]), "peak": float(r["peak"]), "crest": float(r["crest"]), "onsets": float(r["onsets"]),
                   "bands": [float(b) for b in r["bands"]]}
    with open(path, "w", encoding="utf-8") as f:
        json.dump(refs, f)
    return refs


FMT = "%-22s %6s %6s %6s %7s  %s"


def quietly(job):
    """One station in a process of its own: its report as a text."""
    text = io.StringIO()
    with contextlib.redirect_stdout(text):
        try:
            station(*job)
        except SystemExit as e:
            print(job[0], e)
        except Exception as e:   # (one broken station does not stop the others)
            print(job[0], "FAILED", repr(e))
    return text.getvalue()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("stations", nargs="+")
    ap.add_argument("--seeds", default="")
    ap.add_argument("--seconds", type=int, default=0)
    ap.add_argument("--out", default=os.path.join(tempfile.gettempdir(), "sunstreak-radio"))
    ap.add_argument("--trim", action="store_true", help="print the trim that reaches the loudness")
    ap.add_argument("--refs", action="store_true", help="render the reference stations anew")
    ap.add_argument("--quick", action="store_true", help="one track of 125 s, no speeds, short report")
    ap.add_argument("--jobs", type=int, default=2, help="stations at a time")
    a = ap.parse_args()
    seeds = [int(s) for s in (a.seeds or ("1" if a.quick else "1,2")).split(",")]
    seconds = a.seconds or (125 if a.quick else 185)
    os.makedirs(a.out, exist_ok=True)
    if not a.quick:
        refs = references(a.out, seconds, seeds[0], a.refs)
        print("loudness wanted %.1f LUFS, +-1; true peak below -1" % LOUD)
        print(FMT % ("reference", "LUFS", "peak", "crest", "onsets", "bands dB: <80  <250  <2k  <6k  >6k"))
        for s, name in REFS.items():
            r = refs[s]
            print(FMT % (name, "%.1f" % r["lufs"], "%.1f" % r["peak"], "%.1f" % r["crest"], "%.1f" % r["onsets"],
                         " ".join("%5.1f" % b for b in r["bands"])))
    work = [(key, seeds, seconds, a.out, a.trim or a.quick, a.quick) for key in a.stations]
    if len(work) == 1:
        station(*work[0])
        return
    with ProcessPoolExecutor(max(1, a.jobs)) as pool:
        for text in pool.map(quietly, work):
            print(text, end="", flush=True)

if __name__ == "__main__":
    main()
