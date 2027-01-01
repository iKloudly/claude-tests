"""Composes and plays every piece of music in the game. Nothing is sampled: each instrument is computed here.

Called by make_audio.py. To make only some pieces, name them:
    blender -b --python tools/make_music.py -- <art folder> Menu Rain
All pieces share the keys around E flat major and C minor, so that any two can be cross-faded. One theme, THEME
below, comes back in the title, the night, the rain and the final fight.
"""
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_voices import save

SR = 32000  # Nothing here sounds above 15 kHz, and 23 pieces are a lot of samples
TAU = 2 * np.pi


# ---------------------------------------------------------------- notes and chords
NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def pitch(name):
    m = re.fullmatch(r"([A-G])([b#]?)(-?\d)", name)
    return NAMES[m[1]] + {"b": -1, "#": 1, "": 0}[m[2]] + 12 * (int(m[3]) + 1)


def hz(n):
    return 440 * 2 ** ((n - 69) / 12)


KINDS = {  # The notes a pianist would play above the bass, in semitones from the root
    "M9": (4, 7, 11, 14), "M7": (4, 7, 11, 12), "6": (4, 7, 9, 14), "m9": (3, 7, 10, 14), "m7": (3, 7, 10, 12), "m6": (3, 7, 9, 14),
    "9": (4, 7, 10, 14), "7": (4, 7, 10, 12), "13": (4, 9, 10, 14), "7b9": (4, 7, 10, 13), "7#9": (4, 7, 10, 15), "m7b5": (3, 6, 10, 12), "sus": (5, 7, 10, 14)}


def chord(name):
    m = re.fullmatch(r"([A-G][b#]?)(.*)", name)
    return pitch(m[1] + "2") % 12, KINDS[m[2]]


def bars(text):
    """'Cm9 | Fm9 Bb13' becomes a list of bars, each a list of chords that share it evenly."""
    return [b.split() for b in text.split("|")]


def tune(text):
    """'G4/.5 -/1 C5/2' becomes (start, note, length) with the time in beats. A dash is a rest."""
    out, at = [], 0.0
    for w in text.replace("|", " ").split():
        n, d = w.split("/")
        d = float(d)
        if n != "-":
            out.append((at, pitch(n), d))
        at += d
    return out, at


# ---------------------------------------------------------------- instruments. Each returns one note, mono
rng = np.random.default_rng(9)


def secs(s):
    return np.arange(int(s * SR)) / SR


def noise(n):
    return rng.standard_normal(n)


def shape(x, lo=0, hi=0, steep=4):
    """Band-pass by shaping the spectrum. The input counts as a loop."""
    f = np.fft.rfftfreq(len(x), 1 / SR) + 1e-6
    g = np.ones_like(f)
    if lo:
        g /= 1 + (lo / f) ** steep
    if hi:
        g /= 1 + (f / hi) ** steep
    return np.fft.irfft(np.fft.rfft(x, axis=0) * (g if x.ndim == 1 else g[:, None]), len(x), axis=0)


def ends(y, attack=.003, release=.02):
    a, r = max(1, int(attack * SR)), max(1, min(len(y) // 2, int(release * SR)))
    y[:a] *= np.sin(np.linspace(0, np.pi / 2, a)) ** 2
    y[-r:] *= np.cos(np.linspace(0, np.pi / 2, r)) ** 2
    return y


def ring(f, sec, amps, tau, damp=.25, stiff=0.0, vel=.8, split=0.0):
    """A plucked or struck string: partials that die away, the high ones first."""
    x = secs(sec)
    y = np.zeros_like(x)
    for k, a in enumerate(amps, 1):
        fk = f * k * np.sqrt(1 + stiff * k * k)
        if fk > 13000:
            break
        a = a * vel ** (.35 * (k - 1) ** .7)  # Soft notes are darker
        d = np.exp(-x * (1 + damp * (k - 1)) / tau)
        y += a * d * np.sin(TAU * fk * x + .3 * k)
        if split:
            y += .7 * a * d * np.sin(TAU * fk * (1 + split) * x + 1.1 * k)
    return y


def nylon(n, sec, vel):
    f = hz(n)
    amps = [abs(np.sin(np.pi * k * .19)) / k ** 1.15 for k in range(1, 26)]
    y = ring(f, sec + .25, amps, 1.5 * (200 / f) ** .4, .32, 2e-5, vel)
    k = int(.02 * SR)
    y[:k] += .10 * vel * shape(noise(k), 700, 3500) * np.linspace(1, 0, k)
    return ends(y, .0015, .22)


def uke(n, sec, vel):
    f = hz(n)
    return ends(ring(f, min(sec, .7) + .15, [abs(np.sin(np.pi * k * .27)) / k for k in range(1, 20)], .42 * (300 / f) ** .3, .30, 4e-5, vel), .001, .12)


def mandolin(n, sec, vel):
    f = hz(n)
    return ends(ring(f, min(sec, .6) + .12, [abs(np.sin(np.pi * k * .13)) / k ** .85 for k in range(1, 24)], .38 * (400 / f) ** .3, .16, 6e-5, vel, .0021), .001, .1)


def piano(n, sec, vel):
    """A felt piano: soft hammers, and two decays, a quick one and a slow one."""
    f = hz(n)
    top = int(min(30, 9000 / f)) + 1
    amps = [abs(np.sin(np.pi * k * .125)) / k ** 1.55 for k in range(1, top)]
    x = min(sec, 3) + .3
    y = ring(f, x, amps, 1.7 * (260 / f) ** .5, .22, 2.4e-4, vel, .0007) + .5 * ring(f, x, amps[:6], 4.5 * (260 / f) ** .5, .2, 2.4e-4, vel)
    k = int(.03 * SR)
    y[:k] += .10 * shape(noise(k), 120, 900) * np.linspace(1, 0, k) ** 2
    return ends(y, .004, .25)


def rhodes(n, sec, vel):
    """An electric piano: a tine that barks when hit hard."""
    f = hz(n)
    x = secs(min(sec, 4) + .3)
    w = TAU * f * x
    y = np.sin(w + (.35 + 1.5 * vel * vel) * np.exp(-x * 3.4) * np.sin(w))
    if f * 7 < 9000:
        y += .10 * vel * np.exp(-x * 16) * np.sin(7.02 * w)
    y = y + .16 * y * y
    y -= y.mean()
    return ends(y * np.exp(-x / (1.9 * (260 / f) ** .4)), .003, .26)


def bar(n, sec, vel, partials, trem=0.0, knock=0.0, release=.3):
    """Vibraphone, marimba and music box: a bar with a few partials that are not in tune with each other."""
    f = hz(n)
    x = secs(sec)
    y = np.zeros_like(x)
    for r, a, d in partials:
        if f * r < 12000:
            y += a * (vel if r > 1 else 1) * np.sin(TAU * f * r * x) * np.exp(-x * d)
    if knock:
        k = int(.012 * SR)
        y[:k] += knock * vel * shape(noise(k), 300, 2500) * np.linspace(1, 0, k)
    return ends(y * (1 + trem * np.sin(TAU * 5.1 * x)), .0015, release)


def vibes(n, sec, vel):
    return bar(n, min(sec + .6, 3.2), vel, ((1, 1, 1.5), (4, .22, 6), (9.9, .07, 25)), .22, 0, .35)


def marimba(n, sec, vel):
    return bar(n, .75, vel, ((1, 1, 7), (3.95, .3, 22), (9.2, .12, 50)), 0, .12, .1)


def musicbox(n, sec, vel):
    return bar(n, 2.2, vel, ((1, 1, 2.2), (2.98, .25, 6), (6.3, .13, 14)))


def upright(n, sec, vel):
    f = hz(n)
    x = secs(sec + .08)
    ph = TAU * f * (x - .010 * np.exp(-x * 30) / 30)
    y = np.zeros_like(x)
    for k, a in enumerate((1, .75, .42, .30, .16, .10, .07, .05), 1):
        y += a * np.sin(ph * k + .4 * k) * np.exp(-x * (1.5 + .9 * k)) * vel ** (.2 * (k - 1))
    k = int(.025 * SR)
    y[:k] += .22 * vel * shape(noise(k), 180, 1400) * np.linspace(1, 0, k) ** 2
    return ends(np.tanh(1.2 * y), .004, .06)


def fingerbass(n, sec, vel):
    f = hz(n)
    x = secs(sec + .04)
    y = np.zeros_like(x)
    for k in range(1, 13):
        y += abs(np.sin(np.pi * k * .22)) / k ** .8 * np.sin(TAU * f * k * x + .2 * k) * np.exp(-x * (1.1 + (.9 + 1.2 * (1 - vel)) * k))
    return ends(np.tanh(1.6 * y), .003, .035)


def blown(n, sec, vel, roll, formants, breath, bite, vib, rate, attack, odd=False, scoop=.03):
    """Winds and brass: harmonics that open up as the note swells, breath, and a vibrato that comes in late."""
    f = hz(n)
    x = secs(sec + .06)
    late = np.clip((x - .22) / .35, 0, 1)
    f0 = f * (1 + vib * late * np.sin(TAU * rate * x)) * (1 - scoop * np.exp(-x * 38))
    ph = TAU * np.cumsum(f0) / SR
    e = np.minimum(1, x / attack) * (.82 + .18 * np.exp(-x * 4)) * (1 + .05 * late * np.sin(TAU * rate * x + 1))
    y = np.zeros_like(x)
    for h in range(1, 26):
        fh = f * h
        if fh > 11000:
            break
        a = h ** -roll * (.12 if odd and h % 2 == 0 else 1)
        a *= sum(g * np.exp(-((fh - c) / w) ** 2) for c, w, g in formants) + .12
        y += a * np.sin(ph * h + .5 * h) * e ** (1 + bite * (h - 1))
    y += breath * shape(noise(len(x)), f * .9, min(9000, f * 5)) * e * np.abs(y).max() * .3
    return ends(y * vel, .008, .05)


def flute(n, sec, vel):
    return blown(n, sec, vel, 1.9, ((600, 900, 1), (1500, 900, .5)), .32, .10, .006, 5.0, .06)


def clarinet(n, sec, vel):
    return blown(n, sec, vel, .95, ((500, 700, 1), (1500, 700, .55), (3000, 900, .2)), .07, .08, .003, 4.8, .05, True)


def muted(n, sec, vel):
    """A trumpet with a mute."""
    return blown(n, sec, vel, .35, ((1500, 650, 1), (2700, 800, .6), (600, 400, .3)), .08, .05, .006, 5.4, .03)


def trumpet(n, sec, vel):
    return blown(n, sec, vel, .75, ((1200, 1000, 1), (2500, 1300, .6), (500, 500, .6)), .04, .14, .005, 5.5, .03)


def trombone(n, sec, vel):
    return blown(n, sec, vel, .85, ((520, 480, 1), (1400, 900, .45)), .04, .12, .004, 5.0, .04)


def sax(n, sec, vel):
    return blown(n, sec, vel, .7, ((650, 420, 1), (1500, 600, .55), (2900, 800, .22)), .14, .07, .007, 5.1, .035, False, .05)


def reeds(n, sec, vel):
    """A small accordion: two reeds a hair apart."""
    f = hz(n)
    x = secs(sec + .07)
    y = np.zeros_like(x)
    for d in (-.0021, .0021):
        for h in range(1, 18):
            fh = f * h * (1 + d)
            if fh < 9000:
                y += np.sin(TAU * fh * x + h * 1.7 + d * 900) / h ** 1.15 * (1 + .7 * np.exp(-((fh - 1500) / 700) ** 2))
    return ends(y * vel * np.minimum(1, x / .05), .02, .07)


PADS = {}


def strings(n, sec, vel, wide=26, roll=1.25, top=4200, attack=.35, release=.6):
    """Many players at once: each harmonic is a narrow hill in the spectrum, turned back into sound."""
    key = (n, wide, roll, top)
    size = 1 << 18
    if key not in PADS:
        f = np.fft.rfftfreq(size, 1 / SR)
        g = np.zeros_like(f)
        for h in range(1, 40):
            c = hz(n) * h
            if c > 9000:
                break
            w = c * (2 ** (wide / 1200) - 1)
            g += h ** -roll / (1 + (c / top) ** 4) * np.exp(-((f - c) / w) ** 2) / np.sqrt(w)
        y = np.fft.irfft(g * np.exp(1j * rng.uniform(0, TAU, len(f))), size)
        PADS[key] = y / np.abs(y).max()
    m = int((sec + release * .8) * SR)
    y = np.resize(np.roll(PADS[key], -int(rng.integers(size))), m)
    return ends(y.copy() * vel, min(attack, sec * .5), release)


def bows(n, sec, vel):
    """The same players, short and biting."""
    return strings(n, sec, vel, 18, 1.0, 5500, .012, .07)


def pulse(n, sec, vel, duty=.25):
    """A games console from 1987."""
    f = hz(n)
    x = secs(sec)
    y = np.zeros_like(x)
    for h in range(1, int(min(30, 12000 / f)) + 1):
        y += np.sin(np.pi * h * duty) / h * np.cos(TAU * f * h * x + (.02 * h * np.sin(TAU * 6 * x) if sec > .3 else 0))
    return ends(y * np.exp(-x * 2.2) * vel, .002, .012)


def square(n, sec, vel):
    return pulse(n, sec, vel, .5)


def triangle(n, sec, vel):
    x = secs(sec)
    return ends(sum(np.sin(TAU * hz(n) * h * x) * (-1) ** (h // 2) / h ** 2 for h in (1, 3, 5, 7)) * vel, .002, .012)


def analog(n, sec, vel):
    """A warm synthesiser with a closing filter."""
    f = hz(n)
    x = secs(sec + .1)
    y = np.zeros_like(x)
    cut = 500 + 3500 * vel * np.exp(-x * 5)
    for h in range(1, int(min(26, 9000 / f)) + 1):
        y += (np.sin(TAU * f * h * x * 1.0015 + h) + np.sin(TAU * f * h * x * .9985)) / h / (1 + (f * h / cut) ** 4)
    return ends(y, .004, .09)


# ---------------------------------------------------------------- drums
def thud(sec, f, drop, rate, tau):
    x = secs(sec)
    return np.sin(TAU * np.cumsum(f * (1 + drop * np.exp(-x * rate))) / SR) * np.exp(-x / tau)


METAL = [rng.uniform(2300, 11500) for _ in range(46)]


def cymbal(sec, tau, ping, bright):
    x = secs(sec)
    y = sum(np.sin(TAU * f * x + i) * np.exp(-x / (tau * (.4 + 3000 / f))) for i, f in enumerate(METAL)) / 9
    y += bright * shape(noise(len(x)), 5000, 14000) * np.exp(-x / tau)
    y += ping * (np.sin(TAU * 3170 * x) + .6 * np.sin(TAU * 4730 * x)) * np.exp(-x * 28)
    return ends(y, .0008, .05)


def hiss(sec, lo, hi, tau, attack=.001):
    n = int(sec * SR)
    return ends(shape(noise(n), lo, hi) * np.exp(-np.arange(n) / SR / tau), attack, .01)


def swirl(sec):
    """One round of the brush on the snare."""
    n = int(sec * SR)
    k = np.arange(n) / n
    return shape(noise(n), 1400, 6500) * (np.sin(np.pi * k) ** 1.5 * .7 + .3 * np.sin(np.pi * k ** .45) ** 6)


def make_drums():
    k = {
        "kick": [ends(thud(.35, 52, 1.6, 45, .10) + .10 * hiss(.35, 800, 3000, .004), .001, .05)],
        "feather": [ends(thud(.3, 58, .7, 40, .09), .003, .05)],
        "punch": [ends(np.tanh(2 * thud(.32, 50, 3.2, 52, .11)) + .22 * hiss(.32, 1500, 5000, .005), .0008, .05)],
        "rim": [ends(thud(.09, 1720, 0, 1, .012) + .5 * thud(.09, 830, 0, 1, .016), .0005, .02)],
        "clave": [ends(thud(.12, 2480, 0, 1, .02), .0005, .02)],
        "tap": [hiss(.16, 900, 6000, .03, .003) for _ in range(5)],
        "snare": [ends(.55 * thud(.24, 188, .5, 60, .055) + .9 * hiss(.24, 1300, 8500, .06), .0008, .03) for _ in range(5)],
        "crack": [ends(np.tanh(1.6 * (.7 * thud(.28, 205, .6, 60, .06) + 1.1 * hiss(.28, 1500, 9500, .075))), .0006, .03) for _ in range(5)],
        "ghost": [hiss(.09, 1000, 5500, .02, .002) for _ in range(5)],
        "clap": [sum(np.roll(hiss(.25, 900, 4500, .05 if i == 3 else .008), int(i * .011 * SR)) for i in range(4)) for _ in range(3)],
        "hat": [hiss(.07, 6500, 14500, .014) for _ in range(6)],
        "foot": [hiss(.09, 4500, 11000, .02, .004) for _ in range(4)],
        "open": [cymbal(.34, .10, 0, .7)],
        "ride": [cymbal(1.3, .30, .55 + .1 * i, .10) for i in range(4)],
        "crash": [cymbal(2.2, .62, 0, .8)],
        "shaker": [hiss(.09, 5200, 12500, .022, .02) for _ in range(6)],
        "conga": [ends(thud(.3, 205, .12, 60, .085) + .15 * hiss(.3, 900, 3500, .006), .001, .04)],
        "low": [ends(thud(.36, 140, .12, 60, .11), .001, .04)],
        "tom": [ends(thud(.5, 118, .45, 22, .15) + .08 * hiss(.5, 500, 2500, .01), .001, .06)],
        "floor": [ends(thud(.6, 78, .45, 20, .18) + .08 * hiss(.6, 400, 2000, .012), .001, .06)],
        "tamb": [hiss(.13, 7000, 14000, .03, .002) for _ in range(4)],
        "block": [ends(thud(.1, 1150, 0, 1, .018), .0005, .02)],
        "snap": [hiss(.12, 1500, 4200, .012) for _ in range(3)],
    }
    return {n: [y / np.abs(y).max() for y in v] for n, v in k.items()}


# ---------------------------------------------------------------- the band
def weight(n):
    """How loud each frequency seems, after ITU BS.1770."""
    f = np.fft.rfftfreq(n, 1 / SR)
    return f * f / (f * f + 38 ** 2) * 10 ** (3.99 / 20 / (1 + (1500 / np.maximum(f, 1)) ** 3))


def loudness(x):
    """Integrated loudness in LUFS, close to what ffmpeg's ebur128 says."""
    x = x if x.ndim == 2 else x[:, None]
    y = np.fft.irfft(np.fft.rfft(x, axis=0) * weight(len(x))[:, None], len(x), axis=0)
    b = min(len(y), int(.4 * SR))
    p = np.array([(y[i:i + b] ** 2).mean(0).sum() for i in range(0, max(1, len(y) - b + 1), max(1, b // 4))]) + 1e-12
    p = p[p > min(1e-7, p.max() / 2)]
    p = p[p > p.mean() / 10]
    return -.691 + 10 * np.log10(p.mean())


class Band:
    """A loop of whole bars. Notes and echoes that ring past the end come round again at the start."""
    drums = None

    def __init__(self, bpm, song, meter=4, swing=0.0, seed=1, loose=.006):
        """song is the chords of the whole piece, bar by bar."""
        self.beat = round(60 / bpm * SR)
        self.song, self.meter, self.swing, self.loose = song, meter, swing, loose
        self.n = self.beat * meter * len(song)
        self.bus, self.cache = {}, {}
        self.rng = np.random.default_rng(seed)
        Band.drums = Band.drums or make_drums()

    def when(self, b):
        i, f = divmod(b, 1)
        s = .5 + self.swing
        return i + (f / .5 * s if f < .5 else s + (f - .5) / .5 * (1 - s))

    def put(self, bus, b, x, gain=1.0, pan=0.0, tight=False):
        out = self.bus.setdefault(bus, np.zeros((self.n, 2)))
        a = int((self.when(b) + (0 if tight else self.rng.normal(0, self.loose) * SR / self.beat)) * self.beat) % self.n
        l, r = gain * np.sqrt(.5 * (1 - pan)), gain * np.sqrt(.5 * (1 + pan))
        while len(x):
            m = min(len(x), self.n - a)
            out[a:a + m, 0] += x[:m] * l
            out[a:a + m, 1] += x[:m] * r
            x, a = x[m:], 0

    def note(self, bus, voice, b, n, length, vel=.8, pan=0.0):
        vel = float(np.clip(round(vel * self.rng.uniform(.9, 1.08), 1), .2, 1))
        sec = round((self.when(b + length) - self.when(b)) * self.beat / SR, 3)
        key = (voice, n, sec, vel)
        if key not in self.cache:
            y = voice(n, sec, vel)
            self.cache[key] = y / (np.sqrt((y[:SR // 2] ** 2).mean()) + 1e-9) * vel * .1
        self.put(bus, b, self.cache[key], 1, pan)

    def chords(self):
        """Start, length and name of each chord, in beats."""
        for i, names in enumerate(self.song):
            for j, c in enumerate(names):
                yield (i + j / len(names)) * self.meter, self.meter / len(names), c

    def at(self, b):
        b %= self.meter * len(self.song)
        names = self.song[int(b // self.meter)]
        return names[int(b % self.meter / self.meter * len(names) + 1e-6)]

    def tones(self, b):
        """The notes of the chord that sounds at this beat, without its root."""
        root, kind = chord(self.at(b))
        return {(root + k) % 12 for k in kind}

    def voicings(self, middle=62):
        """Each chord in the position that is the shortest way from the one before."""
        last, out = None, {}
        for b, _, c in self.chords():
            pcs = self.tones(b)
            best = None
            for low in range(middle - 11, middle + 2):
                if low % 12 not in pcs:
                    continue
                v = [low]
                while len(v) < len(pcs):
                    v.append(next(p for p in range(v[-1] + 1, v[-1] + 13) if p % 12 in pcs))
                cost = abs(np.mean(v) - middle) * .6 + (sum(abs(p - q) for p, q in zip(v, last)) if last else 0)
                if v[1] - v[0] == 1:
                    cost += 3  # No semitone at the bottom
                if best is None or cost < best[0]:
                    best = (cost, v)
            last = out[b] = best[1]
        return out

    def comp(self, bus, voice, pattern, vel=.6, middle=62, pan=0.0, roll=0.0):
        """Chords in a rhythm. pattern is (beat, length) or (beat, length, louder) for each bar, or one list for each of several bars."""
        v = self.voicings(middle)
        many = pattern if isinstance(pattern[0], list) else [pattern]
        for i in range(len(self.song)):
            for p in many[i % len(many)]:
                b = i * self.meter + p[0]
                notes = v[max(s for s in v if s <= b)]
                for k, n in enumerate(notes):
                    self.note(bus, voice, b + k * roll, n, p[1], vel * (p[2] if len(p) > 2 else 1), pan)

    def pad(self, bus, vel=.6, middle=62, where=None):
        v = self.voicings(middle)
        for b, d, _ in self.chords():
            if where is None or int(b // self.meter) in where:
                for k, n in enumerate(v[b]):
                    self.note(bus, strings, b, n, d, vel, (k - 1.5) * .35)

    def low(self, c, near=38):
        """The root of this chord in the bass, close to a note."""
        r = chord(c)[0]
        return min((n for n in range(28, 54) if n % 12 == r), key=lambda n: abs(n - near))

    def walk(self, bus="bass", voice=upright, vel=.8):
        """A walking bass: the root, a chord note or two, then a step into the next root."""
        last = 38
        spots = list(self.chords())
        for j, (b, d, c) in enumerate(spots):
            r = self.low(c, last * .5 + 19)
            nxt = self.low(spots[(j + 1) % len(spots)][2], r * .5 + 19)
            pcs = self.tones(b) - {(chord(c)[0] + 2) % 12, (chord(c)[0] + 1) % 12}  # Ninths sound lost down there
            line = [r]
            for _ in range(int(d) - 2):
                pick = [t for t in range(28, 51) if t % 12 in pcs and t != line[-1]]
                line.append(min(pick, key=lambda t: abs(t - line[-1]) + abs(t - nxt) * .3 + self.rng.uniform(0, 5)))
            if d > 1:
                line.append(nxt + (1 if line[-1] > nxt else -1))
            for k, n in enumerate(line):
                self.note(bus, voice, b + k, n, .92, vel * (1 if k % 2 else .92))
                if self.rng.random() < .10 and k:
                    self.note(bus, voice, b + k + .5, n, .3, vel * .5)
            last = line[-1]

    def bassline(self, pattern, bus="bass", voice=upright, vel=.8, near=38):
        """pattern: (beat, step, length) with step r root, 5 fifth, 8 octave, 7 seventh, 3 third or > a semitone below the next root."""
        many = pattern if isinstance(pattern[0], list) else [pattern]
        for i in range(len(self.song)):
            for p in many[i % len(many)]:
                b = i * self.meter + p[0]
                c = self.at(b)
                kind = chord(c)[1]
                r = self.low(c, near)
                n = {"r": r, "5": r + (kind[1] if kind[1] in (6, 7) else 7), "8": r + 12, "3": r + (kind[0] if kind[0] < 5 else 5),
                     "7": r + (10 if 10 in kind else 9), ">": self.low(self.at((i + 1) * self.meter), near) - 1}[p[1]]
                self.note(bus, voice, b, n if n < near + 15 else n - 12, p[2], vel * (p[3] if len(p) > 3 else 1))

    def under(self, b, n, most):
        """A chord note a third to a sixth below n."""
        pcs = self.tones(b)
        return max((p for p in range(n - 9, n - 2) if p % 12 in pcs), default=n - most)

    def sing(self, bus, voice, start, text, vel=.8, up=0, pan=0.0, dress=0.0, harmony=0.0):
        """Plays a tune from this bar on. dress adds grace notes and little turns, harmony a second voice below."""
        for b, n, d in tune(text)[0]:
            at = start * self.meter + b
            v = vel * (1.06 if b % 2 == 0 else .95)
            n += up
            if dress and d >= .5 and self.rng.random() < dress:
                self.note(bus, voice, at - .12, n - (1 if self.rng.random() < .6 else 2), .13, v * .6, pan)
            if dress and d >= 1.5 and self.rng.random() < dress:
                # The long note goes up to the next chord note and back
                pcs = self.tones(at + d - 1)
                near = min((p for p in range(n + 2, n + 8) if p % 12 in pcs), default=n)
                self.note(bus, voice, at, n, d - 1, v, pan)
                self.note(bus, voice, at + d - 1, near, .47, v * .8, pan)
                self.note(bus, voice, at + d - .5, n, .47, v * .85, pan)
            else:
                self.note(bus, voice, at, n, d * .94, v, pan)
            if harmony:
                self.note(bus, voice, at, self.under(at, n, 12), d * .94, v * harmony, pan)

    def answer(self, bus, voice, start, text, vel=.5, up=0, pan=0.0, gap=1.5):
        """Fills the rests in somebody else's tune with a few notes of the chord."""
        notes, total = tune(text)
        for (b, n, d), after in zip(notes, [x[0] for x in notes[1:]] + [total]):
            free = after - (b + d)
            if free < gap - 1e-6:
                continue
            at, last = start * self.meter + b + d + .5, min(n + up, 86)
            for _ in range(min(6, int((free - .5) / .5))):
                pcs = self.tones(at)
                pick = [p for p in range(last - 6, last + 8) if p % 12 in pcs and p != last and 60 <= p <= 88]
                last = pick[int(self.rng.integers(len(pick)))]
                self.note(bus, voice, at, last, .45, vel, pan)
                at += .5

    def drum(self, kind, pattern, vel=.8, pan=0.0, where=None):
        """pattern: sixteenths for one or more bars. x is full, o softer, . nothing. Bars are split by spaces."""
        lines = pattern.split()
        for i in range(len(self.song)):
            if where is not None and i not in where:
                continue
            for k, ch in enumerate(lines[i % len(lines)]):
                if ch in "xo":
                    v = vel * (1 if ch == "x" else .5) * self.rng.uniform(.88, 1.12)
                    takes = Band.drums[kind]
                    self.put("drums", i * self.meter + k / 4, takes[int(self.rng.integers(len(takes)))], v, pan, True)

    def brush(self, vel=.16):
        for q in range(self.meter * len(self.song)):
            self.put("drums", q, swirl(1.05 * self.beat / SR), vel * (1.15 if q % 2 else .85), -.15, True)

    # ------------------------------------------------------------ mixing
    def room(self, x, sec, dark):
        """The echoes of a room, wrapped round the loop."""
        r = np.random.default_rng(4)
        n = int(min(sec * 1.6 * SR, self.n))
        k = np.arange(n) / SR
        ir = np.stack([shape(r.standard_normal(n), 180, dark) * 10 ** (-3 * k / sec) + .6 * shape(r.standard_normal(n), 2500, 9000) * 10 ** (-3 * k / (sec * .45)) for _ in range(2)], 1)
        ir[:int(.012 * SR)] = 0
        ir /= np.sqrt((ir ** 2).sum(0))
        pad = np.zeros((self.n, 2))
        pad[:n] = ir
        return np.fft.irfft(np.fft.rfft(x, axis=0) * np.fft.rfft(pad, axis=0), self.n, axis=0)

    def mix(self, levels, room=1.4, dark=4500, loud=-18.0, warm=0, crackle=0.0):
        """levels: for each bus (loudness, share sent to the room, low cut, high cut)."""
        total, wet = np.zeros((self.n, 2)), np.zeros((self.n, 2))
        for name, x in self.bus.items():
            level, send, lo, hi = levels[name]
            x = shape(x, lo, hi) if lo or hi else x
            x = x * 10 ** ((level - loudness(x)) / 20)
            total += x
            wet += x * send
        total += self.room(wet, room, dark)
        if warm:
            total = shape(total, 0, warm, 3)
        if crackle:  # An old record
            c = np.zeros(self.n)
            at = self.rng.integers(0, self.n, int(self.n / SR * 7))
            c[at] = self.rng.normal(0, 1, len(at)) * self.rng.random(len(at)) ** 3
            c = shape(c, 900, 6000)
            total += (c / np.abs(c).max() * 3 + shape(self.rng.standard_normal(self.n), 500, 5000) * .06)[:, None] * crackle
        total = shape(total, 32, 0)
        for _ in range(3):
            total = limit(total * 10 ** ((loud - loudness(total)) / 20), .84)
        return total


def limit(x, top):
    """Turns down for a moment where a peak would clip. Works round the loop."""
    b = 64
    m = -(-len(x) // b)
    peak = np.abs(np.concatenate([x, x[:m * b - len(x)]])).max(1).reshape(m, b).max(1)
    g = np.minimum(1, top / np.maximum(peak, 1e-9))
    g = np.min([np.roll(g, k) for k in range(-5, 6)], 0)
    g = np.mean([np.roll(g, k) for k in range(-4, 5)], 0)
    return x * np.interp(np.arange(len(x)) / b, np.arange(m + 1), np.append(g, g[0]))[:, None]


# ---------------------------------------------------------------- the pieces
THEME = """-/.5 G4/.5 C5/.5 D5/.5 Eb5/1.5 D5/.5 | C5/.5 A4/1 G4/.5 -/2 | -/.5 Ab4/.5 C5/.5 Eb5/.5 G5/1.5 F5/.5 | Eb5/.5 D5/1 C5/.5 D5/1.5 -/.5 |
           Bb5/1 G5/.5 F5/.5 Eb5/1 F5/.5 G5/.5 | C5/2.5 -/.5 Bb4/.5 C5/.5 | D5/1 C5/.5 Ab4/.5 B4/1 D5/.5 F5/.5 | Eb5/1 -/.5 G4/.5 C5/2"""
THEME_CHORDS = "Cm9 | F9 | Fm9 | Bb13 | EbM9 | AbM9 | Dm7b5 G7b9 | Cm6"
BRIDGE = """Eb5/1.5 F5/.5 G5/1 C5/1 | D5/1.5 Eb5/.5 F5/1 Bb4/1 | C5/1.5 D5/.5 Eb5/1 Ab4/1 | Bb4/3 -/1 |
            C5/.5 Eb5/.5 G5/1 Bb5/1.5 G5/.5 | A5/1 G5/.5 Eb5/.5 F#5/1 D5/1 | G5/1.5 F5/.5 E5/.5 G5/.5 Bb4/1 | Ab4/1 C5/1 B4/1.5 -/.5"""
BRIDGE_CHORDS = "AbM9 | Gm7 | Fm9 | EbM9 | AbM9 | Am7b5 D7b9 | Gm7 C7b9 | Fm9 G7b9"
SWING = 1 / 6
BOSSA = [[(0, .9), (1.5, .4, .8), (3, .8)], [(.5, .4, .8), (2, .9), (3.5, .45, .8)]]
BOSSA_BASS = [[(0, "r", 1.4), (1.5, "5", .45, .75), (2, "5", 1.4), (3.5, ">", .45, .7)]]


def join(*parts):
    return bars(" | ".join(parts))


def menu():
    """The title: the theme at sunset, unhurried."""
    b = Band(84, join(THEME_CHORDS, BRIDGE_CHORDS, THEME_CHORDS), swing=.09)
    b.comp("keys", rhodes, [[(0, 1.4), (1.5, 2.2, .8)], [(0, 1.4), (2.5, 1.2, .8)]], .55, 60)
    b.pad("pad", .6, 65, range(8, 24))
    b.bassline([[(0, "r", 1.4), (1.5, "5", .45, .8), (2, "8", .9), (3, "5", .9, .8)], [(0, "r", 1.4), (1.5, "r", .45, .7), (2, "5", 1.4), (3.5, ">", .45, .8)]])
    b.brush(.15)
    b.drum("feather", "x.....x...x.....", .8)
    b.drum("rim", "....x.......x..o", .33, .25)
    b.drum("ride", "x...x.o.x...x.o.", .16, .3, range(8, 24))
    b.sing("lead", vibes, 0, THEME)
    b.sing("horn", muted, 8, BRIDGE, .7, dress=.2)
    b.sing("lead", vibes, 16, THEME, dress=.35, harmony=.55)
    b.answer("keys", rhodes, 0, THEME, .4, 0, -.2)
    return b, b.mix(dict(keys=(-24, .22, 120, 6000), pad=(-31, .4, 200, 5000), bass=(-24, .04, 0, 2500), drums=(-30, .15, 0, 12000), lead=(-22, .3, 200, 9000), horn=(-24, .35, 250, 6500)), 1.8)


OLD_A = """G5/1.5 F5/.5 G5/.5 Bb5/1 G5/.5 | F5/1.5 D5/.5 Ab5/1 G5/.5 F5/.5 | Eb5/1 -/.5 G4/.5 Bb4/.5 D5/1 Eb5/.5 | F5/1.5 Db5/.5 -/1 C5/.5 Db5/.5 |
           Eb5/1.5 C5/.5 G5/1.5 F5/.5 | Eb5/1 B4/.5 Ab4/1.5 -/1 | Bb4/.5 D5/.5 F5/.5 D5/.5 E5/1 G5/.5 E5/.5 | F5/1.5 Eb5/.5 D5/1 C5/.5 Bb4/.5"""
OLD_B = """Eb5/.5 D5/.5 C5/.5 Eb5/1.5 -/1 | D5/.5 C5/.5 A4/.5 D5/1.5 -/1 | D5/.5 C5/.5 Bb4/.5 D5/1 F5/1 D5/.5 | Bb4/3 -/1 |
           Eb5/.5 F5/.5 G5/.5 Bb5/1.5 -/1 | A5/.5 G5/.5 F5/.5 D5/1.5 -/1 | C5/.5 D5/.5 Eb5/.5 F5/.5 G5/1 Ab5/1 | G5/1.5 F5/.5 D5/1 -/1"""
OLD_CHORDS = "EbM9 | Dm7b5 G7b9 | Cm9 | Bbm9 Eb9 | AbM9 | Abm6 | Gm7 C7b9 | Fm9 Bb13"


def old_day():
    """The old town by day: a bossa nova for guitar and flute."""
    b = Band(124, join(OLD_CHORDS, OLD_CHORDS, "Cm9 | F13 | BbM9 | Gm7 | Cm9 | F13 | Fm9 | Bb13", OLD_CHORDS), seed=2)
    b.comp("guitar", nylon, BOSSA, .65, 59, -.25, .012)
    b.bassline(BOSSA_BASS, vel=.75)
    b.drum("rim", "x..x..x...x..x.. ..x...x..x..x...", .26, .3)
    b.drum("shaker", "xoxoxoxoxoxoxoxo", .13, -.35)
    b.drum("feather", "x......xx......x", .6)
    b.sing("lead", flute, 0, OLD_A, .75)
    b.sing("lead", flute, 8, OLD_A, .75, dress=.3)
    b.sing("second", clarinet, 16, OLD_B, .75)
    b.answer("keys", vibes, 16, OLD_B, .5, 12, .3, 1)
    b.sing("lead", flute, 24, OLD_A, .8, dress=.2)
    b.sing("second", clarinet, 24, OLD_A, .5, -12, -.2)
    b.pad("pad", .5, 64, range(16, 32))
    return b, b.mix(dict(guitar=(-23, .16, 100, 7000), bass=(-24, .03, 0, 2200), drums=(-31, .12, 0, 12000), lead=(-22, .3, 250, 8000), second=(-23, .3, 150, 6000), keys=(-28, .35, 200, 9000), pad=(-33, .4, 200, 4500)), 1.3)


OLD_NIGHT = """-/1 G4/.5 Bb4/.5 D5/1.5 C5/.5 | -/1 Eb5/.5 D5/.5 C5/2 | -/1 Bb4/.5 D5/.5 F5/1.5 Eb5/.5 | D5/1 Bb4/1 G4/2 |
               -/1 Ab4/.5 C5/.5 Eb5/1 G5/1 | F5/.5 Eb5/.5 D5/1 F5/2 | -/.5 Eb5/.5 D5/.5 C5/.5 B4/1 D5/1 | C5/2.5 -/1.5"""
OLD_NIGHT_CHORDS = "Cm9 | AbM9 | EbM9 | Gm7 | Fm9 | Bb13 | Dm7b5 G7b9 | Cm9"


def old_night():
    """The old town by night: a soft piano, brushes, a record that has been played before."""
    b = Band(74, join(OLD_NIGHT_CHORDS, OLD_NIGHT_CHORDS, THEME_CHORDS), swing=.12, seed=3, loose=.010)
    b.comp("piano", piano, [[(0, 1.9), (2.5, 1.3, .75)], [(0, 1.4), (1.5, 2.3, .8)]], .45, 58, -.15, .01)
    b.bassline([[(0, "r", 1.9), (2.5, "5", 1.3, .8)], [(0, "r", 1.4), (1.5, "8", .4, .7), (2, "5", 1.8)]], vel=.7)
    b.drum("kick", "x......o..x.....", .5)
    b.drum("tap", "....x.......x...", .42, .1)
    b.drum("hat", "o.x.o.x.o.x.o.xo", .10, -.3)
    b.sing("lead", piano, 0, OLD_NIGHT, .7, 0, .15)
    b.sing("vibes", vibes, 8, OLD_NIGHT, .7, dress=.3)
    b.answer("lead", piano, 8, OLD_NIGHT, .4, 0, .2, 1)
    b.sing("lead", piano, 16, THEME, .7, 0, .15, dress=.25)
    b.pad("pad", .5, 62, range(8, 24))
    return b, b.mix(dict(piano=(-24, .2, 120, 3800), bass=(-23, .03, 0, 1800), drums=(-28, .12, 0, 7500), lead=(-22, .3, 200, 5000), vibes=(-23, .35, 200, 6000), pad=(-32, .4, 200, 3000)), 1.8, 3500, warm=7500, crackle=.012)


EAST_A = """C5/.5 Eb5/.5 -/.5 G5/1 F5/.5 Eb5/1 | Db5/.5 F5/.5 -/.5 Ab5/1.5 F5/1 | -/.5 G5/.5 F5/.5 Eb5/.5 C5/1 Bb4/1 | C5/.5 A4/.5 -/3 |
            Db5/.5 F5/.5 -/.5 Ab5/1 G5/.5 F5/1 | G5/.5 F5/.5 Db5/.5 Bb4/1.5 -/1 | C5/.5 Eb5/.5 G5/.5 Eb5/.5 C5/1 A4/1 | F5/1 -/.5 Eb5/.5 -/2"""
EAST_CHORDS = "AbM9 | Bbm9 | Cm7 | F13 | Bbm9 | Eb13 | Cm7 F7b9 | Bbm9 Eb13"
EAST_B = """Ab5/1 F5/1 Db5/1.5 -/.5 | Gb5/1 F5/.5 Eb5/.5 Db5/1 Bb4/1 | C5/1 Eb5/1 G5/1.5 -/.5 | F5/.5 G5/.5 Ab5/1 C5/2 |
            Bb4/.5 Db5/.5 F5/1 Ab5/1 F5/1 | D5/1 F5/1 Ab5/1.5 -/.5 | G5/.5 F5/.5 Db5/1 F5/1 Bb5/1 | G5/2 -/2"""


def east_day():
    """The bank quarter by day: a quick swing in a pressed suit."""
    b = Band(132, join(EAST_CHORDS, EAST_CHORDS, "DbM9 | Gb13 | AbM9 | Fm9 | Bbm9 | Bb13 | Bbm9 Eb9 | Eb13", EAST_CHORDS), swing=SWING, seed=4)
    b.walk(vel=.75)
    b.comp("piano", piano, [[(.5, .35), (2.5, .35)], [(1, .35), (3.5, .4)], [(.5, .3), (2, .9, .8)], [(1.5, .3), (3, .4)]], .55, 61, -.25)
    b.drum("ride", "x...x.x.x...x.x.", .28, .3)
    b.drum("foot", "....x.......x...", .2, -.3)
    b.brush(.10)
    b.drum("tap", "......o.......x. ..........o...x.", .28, -.1)
    b.sing("lead", vibes, 0, EAST_A)
    b.sing("lead", vibes, 8, EAST_A, dress=.3, harmony=.5)
    b.answer("second", clarinet, 8, EAST_A, .55, 0, -.2, 1)
    b.sing("second", clarinet, 16, EAST_B, .75, dress=.15)
    b.sing("lead", vibes, 24, EAST_A, .8)
    b.sing("second", clarinet, 24, EAST_A, .65, 0, -.2)
    return b, b.mix(dict(bass=(-23, .04, 0, 2500), piano=(-26, .18, 150, 6500), drums=(-29, .14, 0, 12500), lead=(-22, .26, 200, 9000), second=(-22, .28, 150, 7000)), 1.2)


NOIR = """C5/1.5 B4/.5 C5/1 G4/1 | -/1 Ab4/.5 C5/.5 Eb5/2 | D5/1.5 C5/.5 B4/1 Ab4/1 | G4/3 -/1 |
          F5/1.5 E5/.5 F5/1 C5/1 | -/1 Eb5/.5 F5/.5 G5/2 | Ab5/1 F5/.5 Eb5/.5 C5/1 Bb4/1 | B4/1 D5/1 G4/1.5 -/.5"""
NOIR_CHORDS = "Cm6 | AbM9 | Dm7b5 G7b9 | Cm9 | Fm9 | Cm9 | Ab13 | G7b9"


def east_night():
    """The bank quarter by night: a trumpet with a mute, and somebody's footsteps."""
    b = Band(88, join(NOIR_CHORDS, NOIR_CHORDS, BRIDGE_CHORDS), swing=SWING, seed=5)
    b.walk(vel=.75)
    b.comp("keys", rhodes, [[(1.5, 2.1)], [(.5, .4, .8), (2.5, 1.2)]], .45, 60, -.2)
    b.drum("ride", "x...x.x.x...x.x.", .22, .3)
    b.drum("foot", "....x.......x...", .18, -.3)
    b.drum("rim", "............x...", .22, .1)
    b.brush(.13)
    b.sing("lead", muted, 0, NOIR, .75)
    b.sing("lead", muted, 8, NOIR, .75, dress=.35)
    b.answer("vibes", vibes, 8, NOIR, .45, 0, .3, 1)
    b.sing("vibes", vibes, 16, BRIDGE, .7)
    b.pad("pad", .5, 63, range(8, 24))
    return b, b.mix(dict(bass=(-22, .05, 0, 2200), keys=(-26, .25, 150, 4500), drums=(-29, .18, 0, 10500), lead=(-22, .38, 250, 6500), vibes=(-24, .4, 200, 7500), pad=(-32, .5, 200, 3500)), 2.3, 3800)


PARK = """Bb4/1 D5/1 F5/1 | A5/2 G5/1 | F5/1 D5/1 Bb4/1 | C5/3 | Eb5/1 G5/1 Bb5/1 | A5/2 F5/1 | G5/1 F5/1 Eb5/1 | D5/2 -/1 |
          G4/1 Bb4/1 D5/1 | F5/2 D5/1 | D5/1 C5/1 Bb4/1 | G5/3 | F5/1 Eb5/1 C5/1 | Eb5/1 D5/1 A4/1 | Bb4/3 | -/3"""
PARK_CHORDS = "BbM9 | BbM9 | Gm7 | Cm9 | EbM9 | F13 | Eb6 | Bb6 | Gm9 | Gm9 | Gm7 | EbM9 | Cm9 | F13 | Bb6 | F13"


def park_day():
    """The park by day: a waltz with a bounce."""
    b = Band(150, join(*[PARK_CHORDS] * 3), 3, .10, 6)
    b.comp("guitar", nylon, [[(0, .9, .8), (1, .8), (2, .8)], [(0, .9, .8), (1.5, .4, .8), (2, .8)]], .55, 59, -.25, .01)
    b.bassline([[(0, "r", 2.6)], [(0, "5", 1.6), (2, ">", .8, .7)]], vel=.75)
    b.drum("ride", "x...x.x.x...", .15, .3)
    b.drum("tap", "....o...x...", .26)
    b.drum("feather", "x...........", .5)
    b.sing("lead", flute, 0, PARK, .75)
    b.sing("second", marimba, 16, PARK, .75, 0, .2)
    b.sing("second", marimba, 32, PARK, .6, -12, .2)
    b.sing("lead", flute, 32, PARK, .8, dress=.3)
    b.pad("pad", .5, 64, range(16, 48))
    return b, b.mix(dict(guitar=(-24, .18, 100, 7500), bass=(-25, .04, 0, 2200), drums=(-31, .14, 0, 12000), lead=(-22, .32, 250, 8500), second=(-23, .3, 150, 8000), pad=(-31, .45, 200, 5000)), 1.6)


PARK_NIGHT = """D5/1 F5/1 Bb5/1.5 A5/.5 | G5/1 D5/1 -/2 | Eb5/1 G5/1 D6/1.5 C6/.5 | Bb5/1 F5/1 -/2 |
                G5/1 A5/.5 Bb5/.5 D6/1 Bb5/1 | A5/1 F5/1 C5/2 | Eb5/1 D5/.5 C5/.5 A4/1 C5/1 | Bb4/3 -/1"""


def park_night():
    """The park by night: a music box under the trees, with fireflies."""
    b = Band(70, join(*["Bb6 | Gm9 | EbM9 | Bb6 | Gm9 | F13 | Cm9 F13 | Bb6"] * 2), seed=7, loose=.012)
    b.comp("guitar", nylon, [[(0, 1.9), (2, 1.9, .8)]], .45, 57, -.2, .5)
    b.bassline([(0, "r", 3.6)], vel=.6)
    b.pad("pad", .6, 63)
    b.sing("lead", musicbox, 0, PARK_NIGHT, .7)
    b.sing("lead", musicbox, 8, PARK_NIGHT, .7, harmony=.5)
    b.sing("flute", flute, 8, PARK_NIGHT, .6, -12)
    b.answer("lead", musicbox, 0, PARK_NIGHT, .35, 0, .3)
    return b, b.mix(dict(guitar=(-25, .3, 100, 6000), bass=(-26, .05, 0, 1600), pad=(-27, .5, 180, 4000), lead=(-23, .42, 300, 9500), flute=(-26, .45, 200, 5000)), 2.8, 4200)


SEA_A = """D5/.5 F5/.5 G5/.5 F5/1 D5/.5 -/1 | C5/.5 D5/.5 Eb5/.5 G5/1.5 -/1 | F5/.5 G5/.5 A5/.5 C6/1 A5/.5 F5/1 | G5/.5 F5/.5 D5/1 Bb4/1 -/1 |
           D5/.5 F5/.5 G5/.5 Bb5/1 G5/.5 F5/1 | Eb5/.5 G5/.5 Bb5/.5 G5/1.5 -/1 | A5/.5 G5/.5 F5/.5 Eb5/.5 C5/.5 D5/.5 Eb5/1 | D5/1.5 Bb4/.5 -/2"""
SEA_B = """Bb5/1.5 G5/.5 Eb5/1 G5/1 | A5/1.5 F5/.5 D5/1.5 -/.5 | G5/1.5 Eb5/.5 C5/1 Eb5/1 | F5/2 D5/1 -/1 |
           Bb5/1.5 G5/.5 Eb5/1 G5/1 | Ab5/1 F5/.5 D5/.5 D5/1 B4/1 | C5/1 Eb5/1 G5/1 Bb5/1 | A5/1.5 G5/.5 F5/1 -/1"""


def sea_day():
    """The seafront by day: ukulele, marimba and nowhere to be."""
    a = "Bb6 | Cm9 | F9 | Bb6 | Gm7 | EbM9 | Cm9 F13 | Bb6"
    b = Band(112, join(a, a, "EbM9 | Dm7 | Cm9 | Bb6 | EbM9 | Dm7b5 G7b9 | Cm9 | F13", a), swing=.05, seed=8)
    b.comp("uke", uke, [(0, .5), (1, .3, .8), (1.5, .3), (2.5, .4), (3, .3, .8), (3.5, .3)], .6, 67, -.3, .015)
    b.bassline([[(0, "r", 1.2), (1.5, "5", .5, .8), (2, "5", .9), (3, "8", .5, .8), (3.5, "5", .4, .7)]], vel=.75)
    b.drum("shaker", "xooxxooxxooxxoox", .15, -.3)
    b.drum("conga", "..x...x...x...xx", .30, .3)
    b.drum("low", "x.......x..x....", .34, .2)
    b.drum("feather", "x...x...x...x...", .5)
    b.drum("clave", "x..x..x...x.x...", .10, .5)
    b.sing("lead", marimba, 0, SEA_A, harmony=.6)
    b.sing("lead", marimba, 8, SEA_A, harmony=.6, dress=.25)
    b.answer("flute", flute, 8, SEA_A, .6, 0, .2, 1)
    b.sing("flute", flute, 16, SEA_B, .75)
    b.sing("lead", marimba, 24, SEA_A, harmony=.6)
    b.sing("flute", flute, 24, SEA_A, .55, 0, .2)
    return b, b.mix(dict(uke=(-25, .14, 200, 8500), bass=(-24, .03, 0, 2200), drums=(-28, .12, 0, 12500), lead=(-21, .22, 150, 9500), flute=(-23, .32, 250, 8000)), 1.2)


SEA_NIGHT = """D5/1.5 Eb5/.5 D5/1 Bb4/1 | -/1 A4/.5 C5/.5 F#5/2 | G5/1.5 A5/.5 Bb5/1 G5/1 | -/.5 F5/.5 Eb5/.5 D5/.5 C5/2 |
               Eb5/1.5 D5/.5 C5/1 A4/1 | D5/1.5 C5/.5 Bb4/1 G4/1 | C5/1 Eb5/1 D5/1 F#5/1 | G5/2.5 -/1.5"""


def sea_night():
    """The seafront by night: a slow bolero for one guitar and the moon."""
    a = "Gm9 | D7b9 | Gm9 | Cm9 | Am7b5 | Gm7 | Cm9 D7b9 | Gm6"
    b = Band(80, join(a, a, "EbM9 | F13 | Bb6 | Gm9 | Cm9 | F13 | Am7b5 | D7b9"), seed=9)
    b.comp("guitar", nylon, [[(0, .9), (.5, .4, .6), (1, .4, .6), (1.5, .4, .7), (2, .9, .9), (3, .9, .7)]], .5, 58, -.25, .02)
    b.bassline([(0, "r", 1.9), (2, "5", .9, .8), (3, "8", .9, .75)], vel=.7)
    b.drum("shaker", "x.ooo.o.x.o.x.o.", .10, -.3)
    b.drum("conga", "............x.x.", .25, .3)
    b.drum("low", "x.......x.......", .3, .2)
    b.sing("lead", nylon, 0, SEA_NIGHT, .85, 0, .15, dress=.2)
    b.sing("lead", nylon, 8, SEA_NIGHT, .85, 0, .15, dress=.4, harmony=.6)
    b.answer("vibes", vibes, 8, SEA_NIGHT, .4, 0, .3, 1)
    b.sing("second", clarinet, 16, "G5/2 Bb5/1 G5/1 | A5/1.5 G5/.5 F5/1 Eb5/1 | D5/2 F5/1 D5/1 | Bb4/3 -/1 | Eb5/2 G5/1 Eb5/1 | D5/1.5 C5/.5 A4/1 C5/1 | Eb5/1 C5/1 A4/2 | C5/1 Eb5/1 D5/1.5 -/.5", .7)
    b.pad("pad", .6, 62, range(8, 24))
    return b, b.mix(dict(guitar=(-25, .2, 100, 5500), bass=(-24, .04, 0, 1800), drums=(-31, .18, 0, 9500), lead=(-21, .34, 150, 7500), vibes=(-26, .4, 200, 7000), second=(-23, .38, 150, 5500), pad=(-30, .5, 200, 3800)), 2.2, 3800)


def rain():
    """Rain: the theme, slowly, from under an awning."""
    b = Band(68, join(THEME_CHORDS, "AbM9 | Gm7 | Fm9 | Eb6 | AbM9 | Gm7 | Fm9 | Bb13"), swing=.10, seed=10, loose=.012)
    b.comp("keys", rhodes, [[(0, 2.4), (2.5, 1.4, .7)], [(0, 1.4), (1.5, 2.4, .8)]], .45, 59, 0, .02)
    b.bassline([[(0, "r", 2.4), (2.5, "5", 1.3, .75)], [(0, "r", 1.4), (1.5, "r", .4, .6), (2, "5", 1.8)]], vel=.65)
    b.drum("kick", "x.........x..o..", .5)
    b.drum("tap", "....x.......x...", .4, .1)
    b.drum("hat", "x.o.x.o.x.o.x.oo", .08, -.3)
    b.sing("lead", piano, 0, THEME, .6, 0, .1)
    b.sing("lead", piano, 8, "Eb5/1 G5/1 C6/1 Bb5/1 | D5/1 F5/1 Bb5/2 | C5/1 Eb5/1 Ab5/1 G5/1 | Bb4/1 F5/1 G5/2 | Eb5/1 G5/1 C6/1 Eb6/1 | D6/1 Bb5/1 F5/2 | Ab5/1 G5/1 Eb5/1 C5/1 | D5/1.5 C5/.5 Bb4/1 -/1", .55, 0, .1)
    b.sing("flute", flute, 8, "C5/3 Bb4/1 | Bb4/2 D5/2 | C5/3 Eb5/1 | F5/2 G5/1 -/1 | G5/3 Eb5/1 | F5/2 D5/2 | Eb5/2 C5/2 | D5/3 -/1", .6)
    b.pad("pad", .6, 62)
    return b, b.mix(dict(keys=(-23, .28, 120, 3200), bass=(-24, .04, 0, 1500), drums=(-29, .14, 0, 6500), lead=(-22, .4, 200, 5500), flute=(-27, .5, 250, 4500), pad=(-29, .5, 180, 3000)), 2.6, 3200, warm=7000, crackle=.012)


def dawn():
    """Dawn: a guitar, a flute, and the lamps going out."""
    b = Band(76, join("Eb6 | AbM9 | Eb6 | Bbsus | Cm9 | AbM9 | Fm9 | Bbsus Bb13", "Eb6 | AbM9 | Gm7 | Cm9 | Fm9 | Bb13 | AbM9 Bb13 | Eb6"), seed=11, loose=.010)
    v = b.voicings(58)
    for s, d, c in b.chords():  # Picked one string at a time
        up = [b.low(c, 46)] + v[s]
        for k, i in enumerate((0, 2, 3, 1, 4, 3, 2, 3)[:int(d * 2)]):
            b.note("guitar", nylon, s + k / 2, up[i], 1.6, .65 if k % 4 else .8, -.15)
    b.pad("pad", .6, 65)
    b.bassline([(0, "r", 3.8)], vel=.5)
    b.sing("flute", flute, 0, "-/2 Bb4/1 Eb5/1 | G5/2.5 F5/.5 Eb5/1 | F5/1 Eb5/1 Bb4/2 | -/1 C5/1 F5/1.5 Eb5/.5 | D5/1 G5/1 Eb5/2 | -/1 C5/1 Eb5/1 G5/1 | Ab5/1.5 G5/.5 F5/1 C5/1 | Eb5/2 D5/1.5 -/.5", .7)
    b.sing("lead", musicbox, 8, "Bb5/1.5 G5/.5 F5/1 C5/1 | C5/1 Eb5/1 G5/2 | F5/1.5 D5/.5 Bb4/2 | D5/1 Eb5/1 G5/2 | Ab5/1.5 G5/.5 F5/1 Eb5/1 | D5/1 F5/1 C5/2 | Eb5/1 G5/1 F5/1 D5/1 | Eb5/3 -/1", .6)
    b.sing("flute", flute, 8, "Bb4/3 -/1 | C5/2 Eb5/2 | D5/3 -/1 | Eb5/2 D5/2 | C5/2 Ab4/2 | Bb4/2 D5/2 | C5/2 D5/2 | Bb4/3 -/1", .5, 0, -.2)
    return b, b.mix(dict(guitar=(-23, .26, 90, 7000), bass=(-28, .05, 0, 1500), pad=(-27, .5, 180, 4500), flute=(-23, .42, 250, 7000), lead=(-26, .45, 300, 9000)), 2.6)


CAFE_A = """A4/.5 C5/.5 E5/.5 G5/1 E5/.5 C5/1 | D5/.5 F5/.5 A5/.5 G5/1.5 -/1 | Bb5/1 A5/.5 G5/.5 E5/1 D5/1 | C5/1.5 A4/.5 -/2 |
            D5/.5 F5/.5 A5/.5 C6/1 A5/.5 F5/1 | G5/.5 F5/.5 Db5/.5 Bb4/1.5 -/1 | A4/.5 C5/.5 E5/.5 G5/.5 F#5/1 D5/1 | F5/1.5 E5/.5 D5/1 -/1"""


def cafe():
    """The milk bar: an accordion that has been to Paris once."""
    a = "FM9 | Gm9 | C13 | F6 | BbM9 | Bbm6 | Am7 D7b9 | Gm9 C13"
    b = Band(116, join(a, a, "BbM9 | Am7 | Gm9 | F6 | BbM9 | Bm7b5 E7b9 | Am7 D7b9 | Gm9 C13", a), seed=12)
    b.comp("keys", rhodes, BOSSA, .5, 61, -.2)
    b.comp("guitar", nylon, [(0, .4), (1, .3, .8), (2, .4), (3, .3, .8)], .5, 57, .3, .01)
    b.bassline(BOSSA_BASS, vel=.72)
    b.brush(.13)
    b.drum("rim", "x..x..x...x..x..", .20, .3)
    b.drum("feather", "x......xx......x", .5)
    b.sing("lead", reeds, 0, CAFE_A, .7)
    b.sing("vibes", vibes, 8, CAFE_A, .75, dress=.3)
    b.answer("lead", reeds, 8, CAFE_A, .5, 0, -.2, 1)
    b.sing("lead", reeds, 16, "D5/2 F5/1 A5/1 | G5/1.5 E5/.5 C5/2 | Bb4/1 D5/1 F5/1 A5/1 | G5/1 D5/1 C5/1.5 -/.5 | D5/1 F5/1 A5/1 C6/1 | B5/1 A5/1 G#5/1 E5/1 | G5/1 E5/1 F#5/1 A5/1 | G5/1.5 F5/.5 E5/1 -/1", .7)
    b.sing("vibes", vibes, 24, CAFE_A, .7)
    b.sing("lead", reeds, 24, CAFE_A, .55)
    return b, b.mix(dict(keys=(-25, .2, 120, 5000), guitar=(-27, .14, 120, 6500), bass=(-24, .03, 0, 2000), drums=(-31, .1, 0, 11500), lead=(-22, .24, 200, 6500), vibes=(-23, .28, 200, 8500)), 1.1)


ARCADE_A = """C5/.25 -/.25 Eb5/.25 -/.25 G5/.5 F5/.25 Eb5/.25 F5/.5 -/.5 C5/1 | -/.5 Bb4/.5 C5/.5 Eb5/.5 F5/.5 G5/.5 Bb5/1 |
              Ab5/.25 -/.25 G5/.25 -/.25 F5/.5 Eb5/.5 C5/1 -/1 | D5/.5 F5/.5 Bb5/.5 Ab5/.5 G5/.5 F5/.5 D5/1 |
              C5/.25 -/.25 Eb5/.25 -/.25 G5/.5 F5/.25 Eb5/.25 F5/.5 -/.5 C5/1 | -/.5 Bb4/.5 C5/.5 Eb5/.5 G5/.5 Bb5/.5 C6/1 |
              Ab5/.5 G5/.5 F5/.5 Eb5/.5 D5/.5 F5/.5 B5/1 | C6/1 G5/.5 Eb5/.5 C5/1 -/1"""


def arcade():
    """The arcade: four channels and a dream."""
    a = "Cm9 | Cm9 | AbM9 | Bb13 | Cm9 | Cm9 | Fm9 G7 | Cm9"
    b = Band(128, join(a, a, "AbM9 | Bb13 | Gm7 | Cm9 | AbM9 | Bb13 | Eb6 | G7", a), seed=13, loose=0)
    v = b.voicings(67)
    for s, d, _ in b.chords():
        for k in range(int(d * 4)):
            b.note("arp", pulse, s + k / 4, v[s][(0, 1, 2, 3, 2, 1)[k % 6]], .2, .5, .4 * (-1) ** k)
    b.bassline([[(0, "r", .4), (.75, "r", .2, .8), (1.5, "8", .4), (2, "r", .4), (2.75, "7", .2, .8), (3.5, "5", .4)]], voice=triangle)
    b.drum("punch", "x...x...x...x...", .75)
    b.drum("clap", "....x.......x...", .4)
    b.drum("hat", "..x...x...x...xo", .22, .2)
    b.sing("lead", square, 0, ARCADE_A)
    b.sing("lead", square, 8, ARCADE_A, harmony=.6)
    b.sing("lead", square, 16, "Eb5/1 C5/.5 Eb5/.5 G5/1 Eb5/1 | F5/1 D5/.5 F5/.5 Bb5/1 F5/1 | D5/1 Bb4/.5 D5/.5 F5/1 G5/1 | Eb5/2 -/2 | C6/1 G5/.5 Eb5/.5 C5/1 Eb5/1 | D5/.5 F5/.5 Bb5/1 C6/1 D6/1 | Bb5/1 G5/1 F5/1 C5/1 | B4/.5 D5/.5 F5/.5 G5/.5 B5/1 -/1")
    b.sing("lead", square, 24, ARCADE_A, harmony=.6)
    b.comp("keys", analog, [(0, 1.4), (1.5, 1.4), (3, .8)], .5, 60)
    return b, b.mix(dict(arp=(-28, .12, 300, 9000), bass=(-23, .02, 0, 3000), drums=(-22, .08, 0, 13000), lead=(-22, .16, 200, 8500), keys=(-28, .2, 200, 5000)), .9)


DRIVE_A = """-/.5 C5/.5 Eb5/.25 F5/.5 G5/.75 -/1.5 | Bb5/.5 G5/.5 F5/.25 Eb5/.5 C5/.75 -/1.5 | -/.5 C5/.5 Eb5/.25 F5/.5 A5/.75 -/1.5 | G5/.5 F5/.25 Eb5/.5 C5/.75 -/2 |
             -/.5 Eb5/.5 G5/.25 Ab5/.5 C6/.75 Bb5/.5 G5/1 | F5/.5 D5/.25 F5/.5 Ab5/.75 -/2 | G5/.25 -/.25 G5/.25 Bb5/.5 G5/.25 F5/.5 D5/.5 B4/1 -/.5 | C5/1.5 -/2.5"""


def funk_drums(b, kick="x..o..x...x..x.."):
    b.drum("punch", kick, .85)
    b.drum("crack", "....x.......x...", .62)
    b.drum("ghost", ".......o.o.....o", .3)
    b.drum("hat", "xoxoxoxoxoxoxoxo", .20, .25)


def drive():
    """Driving, station one: funk."""
    a = "Cm9 | Cm9 | F13 | Cm9 | AbM9 | Bb13 | Dm7b5 G7#9 | Cm9"
    b = Band(108, join(a, a, "Fm9 | Bb13 | EbM9 | AbM9 | Fm9 | Bb13 | G7#9 | G7#9", a), seed=14, loose=.003)
    funk_drums(b)
    b.drum("open", "..............x.", .2, .25)
    b.bassline([[(0, "r", .4), (.75, "r", .2, .8), (1.5, "8", .3), (1.75, "7", .2, .8), (2.5, "r", .4), (3, "5", .3, .8), (3.5, "7", .2), (3.75, "8", .2)],
                [(0, "r", .6), (1.25, "5", .2, .8), (1.5, "7", .3), (2, "8", .3), (2.75, "7", .2, .8), (3.25, "5", .2, .8), (3.5, ">", .4)]], voice=fingerbass)
    b.comp("scratch", uke, [(.5, .1), (.75, .1, .6), (1.5, .1), (2.25, .1, .7), (2.5, .1), (3.5, .1), (3.75, .1, .7)], .7, 66, .45)
    b.comp("keys", rhodes, [[(0, .7), (1.75, .4, .8), (2.5, 1, .9)], [(.5, .4), (2.25, 1.4, .9)]], .65, 60, -.3)
    b.sing("lead", sax, 0, DRIVE_A, .8)
    b.sing("lead", sax, 8, DRIVE_A, .8, dress=.35)
    v = b.voicings(65)
    for i in (*range(8, 16), *range(24, 32)):  # The horns keep out of the way of the tune
        for s in (2.75, 3.5) if i % 2 else (3,):
            for n in v[max(k for k in v if k <= i * 4 + s)][-3:]:
                b.note("brass", trumpet, i * 4 + s, n, .3, .75, -.1)
    b.sing("vibes", vibes, 16, "C5/1.5 Eb5/.5 G5/1 Ab5/1 | F5/1.5 D5/.5 Bb4/2 | D5/1.5 F5/.5 G5/1 Bb5/1 | G5/1.5 Eb5/.5 C5/2 | Ab5/1.5 G5/.5 F5/1 Eb5/1 | D5/1 F5/1 Ab5/1 G5/1 | B4/1 D5/1 F5/1 G5/1 | Bb5/1 G5/1 F5/1.5 -/.5", harmony=.6)
    b.sing("lead", sax, 24, DRIVE_A, .85, dress=.25)
    return b, b.mix(dict(drums=(-20, .06, 0, 13500), bass=(-21, .01, 0, 3500), scratch=(-29, .05, 400, 8500), keys=(-25, .12, 150, 6500), lead=(-21, .18, 200, 7500), brass=(-26, .2, 250, 8000), vibes=(-23, .22, 200, 8500)), .9, loud=-17)


CITY = """C5/1.5 Eb5/.5 G5/1 Eb5/1 | F5/1.5 D5/.5 Bb4/1.5 -/.5 | D5/1 F5/.5 G5/1 Bb5/1 -/.5 | G5/1.5 Eb5/.5 C5/1.5 -/.5 |
          C5/.5 Eb5/.5 G5/1 C6/1 Bb5/1 | Ab5/.5 G5/.5 F5/1 D5/1 F5/1 | G5/3 F5/.5 Eb5/.5 | Bb4/2.5 -/1.5"""


def drive_night():
    """Driving, station two: city lights, a synthesiser and a chorus that never quite arrives."""
    a = "AbM9 | Bb13 | Gm7 | Cm9 | AbM9 | Bb13 | EbM9 | EbM9"
    b = Band(114, join(a, a, "Fm9 | Gm7 | AbM9 | Bb13 | Fm9 | Gm7 | AbM9 | Bbsus", a), seed=15, loose=.003)
    b.drum("punch", "x...x...x...x...", .8)
    b.drum("crack", "....x.......x...", .5)
    b.drum("clap", "....x.......x...", .3, .1)
    b.drum("hat", "xoxoxoxoxoxoxoxo", .14, .25)
    b.drum("open", "..x...x...x...x.", .16, .25)
    b.bassline([[(0, "r", .4), (.5, "8", .3, .8), (1, "r", .4), (1.5, "8", .3, .8), (2, "r", .4), (2.5, "8", .3, .8), (3, "5", .4), (3.5, "8", .3, .8)]], voice=fingerbass)
    b.comp("keys", rhodes, [(0, 1.4), (1.5, .9, .8), (2.5, 1.3, .9)], .6, 62, -.2)
    b.comp("scratch", uke, [(.75, .1, .7), (1.5, .1), (2.75, .1, .7), (3.5, .1)], .7, 68, .45)
    b.pad("pad", .6, 67)
    b.sing("lead", analog, 0, CITY, .75)
    b.sing("lead", analog, 8, CITY, .75, dress=.2)
    b.answer("vibes", vibes, 8, CITY, .5, 0, .3)
    b.sing("vibes", vibes, 16, "Ab5/1 G5/.5 F5/.5 C5/2 | Bb5/1 F5/.5 D5/.5 Bb4/2 | C5/1 Eb5/1 G5/1 C6/1 | Bb5/1.5 Ab5/.5 G5/1 F5/1 | Ab5/1 G5/.5 F5/.5 Eb5/2 | D5/1 F5/1 Bb5/2 | C6/1 Bb5/1 G5/1 Eb5/1 | F5/3 -/1", .75, harmony=.6)
    b.sing("lead", analog, 24, CITY, .8, harmony=.5)
    return b, b.mix(dict(drums=(-21, .08, 0, 13000), bass=(-21, .01, 0, 3000), keys=(-25, .16, 150, 7000), scratch=(-30, .06, 400, 9000), pad=(-29, .35, 250, 6000), lead=(-22, .25, 200, 6500), vibes=(-23, .3, 250, 9000)), 1.5, loud=-17)


RIFF = """C5/.5 C5/.5 -/.5 Eb5/.5 -/.5 C5/.5 F5/.5 -/.5 | F#5/.5 F5/.5 Eb5/.5 C5/.5 -/2 | C5/.5 C5/.5 -/.5 Eb5/.5 -/.5 G5/.5 Bb5/.5 -/.5 | G5/.5 F5/.5 Eb5/.5 C5/.5 -/2 |
          F5/.5 F5/.5 -/.5 Ab5/.5 -/.5 F5/.5 Bb5/.5 -/.5 | C6/.5 Ab5/.5 F5/.5 Eb5/.5 -/2 | D5/1 F5/.5 Ab5/.5 B5/1 G5/.5 F5/.5 | Eb5/.5 C5/.5 -/.5 G5/.5 C6/1 -/1"""
RIFF_CHORDS = "Cm6 | Cm6 | Cm9 | Cm6 | Fm9 | Fm9 | Dm7b5 G7b9 | Cm6"


def shout(b, start, text):
    """The whole brass section: the tune, a chord note below it, and the tune again on trombones."""
    b.sing("brass", trumpet, start, text, .8, 0, -.15, harmony=.7)
    b.sing("brass", trombone, start, text, .75, -12, .15)


def fight():
    """Fights, one: a big band falls down the stairs in time."""
    b = Band(176, join(RIFF_CHORDS, RIFF_CHORDS, "Ab13 | Ab13 | Cm6 | Cm6 | F13 | F13 | Dm7b5 | G7#9", RIFF_CHORDS, RIFF_CHORDS), swing=.13, seed=16, loose=.004)
    b.drum("ride", "x...x.x.x...x.x.", .34, .3)
    b.drum("foot", "....x.......x...", .3, -.3)
    b.drum("kick", "x...x...x...x...", .55)
    b.drum("snare", "....x.......x..o ....x.o.....x...", .42)
    b.drum("tom", "............x.xx", .5, -.2, (7, 15, 23, 31, 39))
    b.drum("crash", "x...............", .3, .2, (0, 8, 16, 24, 32))
    b.walk(vel=.95)
    b.comp("piano", piano, [[(.5, .3), (2.5, .3)], [(1.5, .3), (3, .5)]], .8, 63, -.3)
    shout(b, 0, RIFF)
    b.sing("lead", sax, 8, RIFF, .85, dress=.35)
    for i in range(9, 16, 2):
        shout(b, i, "-/2.5 C5/.5 -/.5 C5/.5" if i % 4 == 1 else "-/3 C5/.5 Eb5/.5")
    shout(b, 16, """-/.5 Eb5/.5 -/.5 Eb5/.5 -/1 Gb5/1 | -/.5 Eb5/.5 -/.5 Eb5/.5 -/2 | -/.5 C5/.5 -/.5 C5/.5 -/1 Eb5/1 | -/.5 C5/.5 -/.5 C5/.5 -/2 |
                    -/.5 F5/.5 -/.5 F5/.5 -/1 A5/1 | -/.5 F5/.5 -/.5 F5/.5 -/2 | D5/1 F5/1 Ab5/1 C6/1 | B5/3 -/1""")
    b.sing("lead", clarinet, 16, "C6/2 Bb5/1 Ab5/1 | Gb5/1 Eb5/1 C5/2 | Eb5/2 G5/1 C6/1 | A5/1 G5/1 Eb5/2 | A5/2 G5/1 F5/1 | Eb5/1 D5/1 C5/2 | D5/1 F5/1 Ab5/2 | G5/3 -/1", .8, 0, .2)
    b.sing("lead", sax, 24, RIFF, .8, dress=.2)
    shout(b, 32, RIFF)
    b.sing("lead", clarinet, 32, RIFF, .7, 0, .25)
    return b, b.mix(dict(drums=(-21, .12, 0, 13500), bass=(-21, .04, 0, 3000), piano=(-27, .14, 200, 7500), brass=(-20, .2, 150, 8500), lead=(-22, .2, 200, 8000)), 1.1, loud=-16)


STABS = """Eb5/.25 -/.5 Eb5/.25 -/1 G5/.5 -/.5 Eb5/.5 -/.5 | -/1.5 C5/.5 D5/.5 Eb5/1 -/.5 | Gb5/.25 -/.5 Gb5/.25 -/1 Bb5/.5 -/.5 Gb5/.5 -/.5 | -/1.5 G5/.5 F5/.5 Eb5/1 -/.5 |
           C6/.25 -/.5 Ab5/.25 -/1 C6/.5 -/.5 Ab5/.5 -/.5 | -/1.5 Gb5/.5 Eb5/.5 C5/1 -/.5 | B4/.5 D5/.5 F5/.5 G5/.5 Bb5/1 -/1 | B5/2.5 -/1.5"""
ALLEY = """-/1 G4/.5 C5/.5 Eb5/.5 F5/.5 G5/1 | Bb5/.5 G5/.5 F5/.5 Eb5/.5 C5/2 | -/1 Bb4/.5 Eb5/.5 Gb5/.5 Ab5/.5 Bb5/1 | G5/.5 F5/.5 Eb5/.5 D5/.5 C5/2 |
           Ab5/1 G5/.5 F5/.5 C5/2 | Gb5/1 F5/.5 Eb5/.5 C5/2 | B4/.5 D5/.5 F5/.5 G5/.5 Bb5/1 G5/1 | F5/.5 D5/.5 B4/1 G4/1.5 -/.5"""


def fight_two():
    """Fights, two: the back alley. Funk, a low riff and stabs."""
    a = "Cm9 | Cm9 | Ebm9 | Cm9 | Fm9 | Ab13 | G7#9 | G7#9"
    b = Band(138, join(a, a, "Ab13 | Ab13 | Cm9 | Cm9 | Ab13 | Ab13 | G7#9 | G7#9", a), seed=17, loose=.003)
    funk_drums(b, "x..x..x...x...o.")
    b.drum("conga", "..x..x..x..x..x.", .22, .4)
    b.drum("crash", "x...............", .28, .2, (0, 8, 16, 24))
    b.drum("tom", "........x.x.x.xx", .5, -.2, (7, 15, 23, 31))
    low = [(0, "r", .4), (.5, "r", .2, .8), (1.25, "3", .2), (1.5, "r", .4), (2.5, "7", .3), (3, "8", .4), (3.5, "7", .3, .8)]
    b.bassline(low, voice=fingerbass, vel=.95, near=36)
    b.bassline(low, "growl", trombone, .8, 48)
    b.comp("scratch", uke, [(.25, .1, .7), (.5, .1), (1.25, .1, .7), (1.5, .1), (2.25, .1, .7), (2.5, .1), (3.25, .1), (3.75, .1)], .8, 66, .4)
    shout(b, 0, STABS)
    b.sing("lead", sax, 8, ALLEY, .85, dress=.3)
    shout(b, 16, "C5/3 -/1 | Eb5/2 Gb5/2 | G5/3 -/1 | Eb5/2 C5/2 | C6/3 -/1 | Bb5/2 Gb5/2 | F5/2 G5/2 | B5/3 -/1")
    b.sing("lead", sax, 24, ALLEY, .8, dress=.2)
    shout(b, 24, STABS)
    return b, b.mix(dict(drums=(-20, .08, 0, 13500), bass=(-21, .01, 0, 3200), growl=(-25, .1, 60, 3500), scratch=(-29, .05, 400, 8500), brass=(-21, .2, 180, 8500), lead=(-22, .2, 200, 7500)), 1.0, loud=-16)


def final():
    """The last fight: the theme, with everything the orchestra has."""
    b = Band(168, join(THEME_CHORDS, THEME_CHORDS, "AbM9 | Bb13 | Cm9 | Cm9 | Fm9 | Fm9 | G7b9 | G7b9", BRIDGE_CHORDS, THEME_CHORDS), seed=18, loose=.004)
    b.drum("punch", "x..x..x.x..x..x.", .7)
    b.drum("crack", "....x..o....x.oo", .5)
    b.drum("floor", "x.....x...x.....", .5, -.2)
    b.drum("tom", "............x.xx", .5, .2, range(3, 40, 4))
    b.drum("tamb", "o.x.o.x.o.x.o.x.", .16, .3)
    b.drum("crash", "x...............", .3, .2, range(0, 40, 8))
    b.bassline([[(k / 2, "8" if k in (3, 6) else "5" if k == 7 else "r", .4, 1 if k % 2 == 0 else .75) for k in range(8)]], voice=fingerbass)
    v = b.voicings(60)
    for s, d, _ in b.chords():
        for k in range(int(d * 2)):
            for n in v[s][:3]:
                b.note("strings", bows, s + k / 2, n, .32, .85 if k % 3 == 0 else .6, .25)
    b.pad("pad", .7, 67, range(8, 40))
    shout(b, 0, THEME)
    b.sing("lead", strings, 8, THEME, .8, 12, .1)
    shout(b, 8, "C5/3 -/1 | A4/3 -/1 | Ab4/3 -/1 | D5/3 -/1 | G5/3 -/1 | Eb5/3 -/1 | D5/2 B4/2 | C5/2 -/2")
    shout(b, 16, "Eb5/1.5 Eb5/.5 G5/2 | F5/1.5 F5/.5 Bb5/2 | G5/1.5 Eb5/.5 C5/2 | -/1 G5/1 Bb5/1 C6/1 | Ab5/1.5 Ab5/.5 G5/2 | F5/1.5 Eb5/.5 C5/2 | D5/1 F5/1 Ab5/1 B5/1 | D6/3 -/1")
    b.sing("lead", strings, 24, BRIDGE, .8, 12, .1)
    b.sing("solo", trumpet, 24, BRIDGE, .8)
    shout(b, 32, THEME)
    b.sing("lead", strings, 32, THEME, .8, 12, .1)
    return b, b.mix(dict(drums=(-20, .16, 0, 13500), bass=(-22, .02, 0, 2800), strings=(-24, .22, 150, 8500), pad=(-29, .4, 250, 6500), brass=(-20, .26, 120, 8500), lead=(-24, .35, 250, 8000), solo=(-23, .3, 200, 8000)), 1.8, loud=-16)


SNEAK = """-/1.5 Eb5/.5 D5/.5 C5/1.5 | -/4 | -/1.5 C5/.5 Bb4/.5 Gb4/1.5 | G4/1 -/3 | -/1.5 F5/.5 Eb5/.5 C5/1 Ab4/.5 | -/4 | -/1 Ab4/.5 B4/.5 D5/.5 F5/.5 -/1 | Eb5/.5 -/.5 C5/1 -/2"""


def sneak():
    """On tiptoe: a walking bass, finger clicks and a clarinet up to no good."""
    b = Band(108, join(*["Cm6 | Cm6 | Cm6 | Cm6 | Fm9 | Fm9 | Dm7b5 G7b9 | Cm6"] * 3), swing=SWING, seed=19)
    b.walk(vel=.8)
    b.drum("snap", "....x.......x...", .45, .15)
    b.drum("hat", "x...x.o.x...x.o.", .10, -.3)
    b.brush(.08)
    b.comp("vibes", vibes, [[(2.5, .4)], [(1, .3), (3.5, .4, .8)]], .5, 65, .3)
    b.sing("lead", clarinet, 0, SNEAK, .75, -12)
    b.sing("lead", clarinet, 8, SNEAK, .75, dress=.35)
    b.sing("horn", muted, 16, SNEAK, .7, dress=.3)
    b.answer("vibes", vibes, 0, SNEAK, .5, 0, .3, 2.5)
    return b, b.mix(dict(bass=(-21, .06, 0, 2500), drums=(-28, .25, 0, 11500), vibes=(-25, .35, 200, 8000), lead=(-22, .3, 120, 6000), horn=(-23, .35, 250, 6500)), 1.7)


def heist():
    """The bank job: a clock, a pulse, and nobody breathing."""
    b = Band(120, join(*["Cm9 | Cm9 | AbM9 | AbM9 | Fm9 | Fm9 | G7b9 | G7b9"] * 3), seed=20, loose=.002)
    b.bassline([[(k / 2, "8" if k == 6 else "r", .35, 1 if k % 4 == 0 else .7) for k in range(8)]], voice=fingerbass)
    v = b.voicings(67)
    for s, d, _ in b.chords():
        for k in range(int(d * 2)):
            b.note("tick", marimba, s + k / 2, v[s][(0, 2, 1, 3)[k % 4]], .4, .6 if k % 4 else .8, .4 * (-1) ** k)
    b.drum("block", "x...o...x...o...", .22, .3)
    b.drum("feather", "x.......x.......", .9)
    b.drum("shaker", "o.x.o.x.o.x.o.x.", .10, -.3)
    b.drum("low", "..x..x....x..x..", .28, .2, range(8, 24))
    b.pad("pad", .6, 60)
    b.sing("lead", clarinet, 8, "G4/3 -/1 | -/2 C5/1 Eb5/1 | C5/2 Bb4/2 | -/4 | Ab4/3 -/1 | -/2 C5/1 F5/1 | Ab5/2 F5/2 | D5/1 B4/1 G4/2", .7)
    b.sing("horn", muted, 16, "-/1 G5/.5 F5/.5 Eb5/2 | -/1 D5/.5 Eb5/.5 G5/2 | -/1 C5/.5 Eb5/.5 G5/1 Bb5/1 | G5/2 -/2 | -/1 Ab5/.5 G5/.5 F5/2 | -/1 Eb5/.5 F5/.5 C5/2 | B4/1 D5/1 F5/1 Ab5/1 | G5/3 -/1", .7)
    return b, b.mix(dict(bass=(-22, .02, 0, 2200), tick=(-25, .25, 200, 8000), drums=(-27, .2, 0, 11000), pad=(-28, .45, 150, 3500), lead=(-23, .35, 150, 5500), horn=(-23, .38, 250, 6500)), 2.0)


BUSK = """F5/.5 D5/.5 Bb4/.5 D5/.5 F5/1 G5/1 | F5/.5 D5/.5 Bb4/1 -/2 | G5/.5 Eb5/.5 C5/.5 Eb5/.5 G5/1 Bb5/1 | A5/.5 G5/.5 F5/1 -/2 |
          F5/.5 D5/.5 Bb4/.5 D5/.5 F5/1 Bb5/1 | G5/1 Bb5/1 G5/1 Eb5/1 | C5/.5 Eb5/.5 G5/.5 Eb5/.5 A5/1 F5/1 | Bb5/1 F5/.5 D5/.5 Bb4/1 -/1 |
          G5/1 Bb5/.5 G5/.5 Eb5/2 | F5/1 A5/.5 F5/.5 D5/2 | Eb5/1 G5/.5 Eb5/.5 C5/1 D5/1 | Eb5/.5 F5/.5 G5/.5 A5/.5 C6/2 |
          D6/1 Bb5/.5 F5/.5 D5/1 F5/1 | G5/.5 F5/.5 D5/.5 B4/.5 D5/1 F5/1 | Eb5/.5 G5/.5 C6/1 A5/.5 F5/.5 C5/1 | Bb4/1 D5/.5 F5/.5 Bb5/1 -/1"""


def busk():
    """A busker on the corner, with an upturned hat."""
    b = Band(126, bars("Bb6 | Gm7 | Cm9 | F9 | Bb6 | EbM9 | Cm9 F9 | Bb6 | EbM9 | Dm7 | Cm9 | F9 | Bb6 | G7 | Cm9 F9 | Bb6"), swing=.09, seed=21, loose=.009)
    b.comp("uke", uke, [(0, .3, .7), (1, .3), (1.5, .3, .7), (2, .3, .7), (3, .3), (3.5, .3, .7)], .65, 65, -.15, .02)
    b.bassline([(0, "r", .9), (2, "5", .9)], vel=.6)
    b.sing("lead", mandolin, 0, BUSK, .8, dress=.25)
    b.drum("feather", "x.......x.......", .6)
    b.drum("tamb", "....x.......x...", .25, .2)
    return b, b.mix(dict(uke=(-24, .04, 200, 8000), bass=(-28, .02, 0, 1800), lead=(-20, .05, 200, 10000), drums=(-29, .04, 0, 11000)), .5)


def solo():
    """A record: the theme on one piano, late, with the lid half closed."""
    b = Band(66, join(THEME_CHORDS, BRIDGE_CHORDS, THEME_CHORDS), swing=.05, seed=22, loose=.014)
    b.comp("left", piano, [[(0, 1.9), (2, 1.8, .75)], [(0, 1.4), (1.5, 2.3, .8)]], .4, 55, -.15, .03)
    b.bassline([[(0, "r", 3.6)], [(0, "r", 1.9), (2, "5", 1.8, .7)]], "left", piano, .5)
    b.sing("lead", piano, 0, THEME, .7, 0, .1)
    b.sing("lead", piano, 8, BRIDGE, .65, 0, .1, harmony=.45)
    b.sing("lead", piano, 16, THEME, .75, 12, .1, dress=.3)
    b.answer("lead", piano, 16, THEME, .35, 0, .1)
    return b, b.mix(dict(left=(-23, .3, 60, 4200), lead=(-20, .35, 200, 6500)), 2.4, 3600, warm=7500, crackle=.01)


def swing():
    """A record: the theme as a dance band played it, when everybody still had all nine."""
    b = Band(138, join(THEME_CHORDS, BRIDGE_CHORDS, THEME_CHORDS, THEME_CHORDS), swing=SWING, seed=23)
    b.walk(vel=.75)
    b.brush(.2)
    b.drum("ride", "x...x.o.x...x.o.", .2, .3)
    b.drum("foot", "....x.......x...", .3, -.2)
    b.drum("feather", "x...x...x...x...", .4)
    b.comp("keys", piano, [[(0, .4), (1.5, .4, .8)], [(.5, .3, .7), (2.5, .5)]], .5, 62, -.2)
    b.sing("lead", clarinet, 0, THEME, .75, 0, .1, dress=.3)
    b.answer("vibes", vibes, 0, THEME, .45, 0, .35)
    b.sing("horn", muted, 8, BRIDGE, .75, 0, -.1, dress=.3)
    b.sing("lead", clarinet, 16, THEME, .8, 0, .1, dress=.5, harmony=.5)
    b.sing("horn", muted, 24, THEME, .8, 0, -.1, harmony=.5)
    b.answer("lead", clarinet, 24, THEME, .5, 0, .15)
    return b, b.mix(dict(bass=(-23, .03, 0, 2000), drums=(-28, .1, 0, 10000), keys=(-26, .15, 150, 6000), lead=(-21, .22, 200, 7500), vibes=(-27, .25, 250, 8000), horn=(-22, .25, 250, 6500)), 1.2, warm=8500, crackle=.01)


PIECES = {"Menu": menu, "OldDay": old_day, "OldNight": old_night, "EastDay": east_day, "EastNight": east_night, "ParkDay": park_day, "ParkNight": park_night, "SeaDay": sea_day,
          "SeaNight": sea_night, "Rain": rain, "Dawn": dawn, "Cafe": cafe, "Arcade": arcade, "Drive": drive, "DriveNight": drive_night, "Fight": fight, "Fight2": fight_two,
          "Final": final, "Sneak": sneak, "Heist": heist, "Busk": busk, "Solo": solo, "Swing": swing}
BEATS = ("OldDay", "OldNight", "EastDay", "EastNight", "ParkDay", "ParkNight", "SeaDay", "SeaNight", "Rain", "Dawn", "Cafe", "Arcade")  # These get drums that join in a chase


def beat_layer(b):
    """Four bars of urgent drums in the tempo of a piece, to be faded in on top of it."""
    d = Band(120, [["Cm9"]] * 4, b.meter, b.swing, 30)
    d.beat, d.n = b.beat, b.beat * b.meter * 4
    if b.meter == 3:
        d.drum("punch", "x.....x...x.", .7)
        d.drum("crack", "....x...x..o", .45)
        d.drum("shaker", "xoxoxoxoxoxo", .3, .3)
        d.drum("low", "x..x..x..x..", .4, -.3)
        d.drum("floor", "........x.x.", .5, .1, (3,))
    elif 60 * SR / b.beat < 95:  # Twice as busy, so that a slow tune still hurries
        d.drum("punch", "x..x..x.x..x..x.", .7)
        d.drum("crack", "..x...x...x...xo", .4)
        d.drum("shaker", "xxxxxxxxxxxxxxxx", .22, .3)
        d.drum("low", "x..x..x.x..x..x.", .4, -.3)
        d.drum("floor", "............x.xx", .5, .1, (3,))
    else:
        d.drum("punch", "x..x..x...x.x...", .7)
        d.drum("crack", "....x..o....x..o", .45)
        d.drum("shaker", "xoxxxoxxxoxxxoxx", .28, .3)
        d.drum("conga", "..x..x....x..x.x", .4, -.3)
        d.drum("floor", "............x.xx", .5, .1, (3,))
    return d.mix(dict(drums=(-20, .10, 0, 12500)), .9, loud=-19)


class Listener(Band):
    """Checks the tunes while they are played, because nobody hears them here."""
    said = []

    def sing(self, bus, voice, start, text, *a, **k):
        for i, line in enumerate(x for x in text.split("|") if x.strip()):
            long = tune(line)[1]
            assert abs(long - self.meter) < 1e-6, f"bar {i + 1} of a tune is {long} beats long: {line}"
        for s, n, d in tune(text)[0]:
            at = start * self.meter + s
            root = chord(self.at(at))[0]
            pcs = self.tones(at) | {root}
            # A long note on the beat that rubs a semitone against the chord
            if d >= 1 and s % 1 == 0 and n % 12 not in pcs and ((n - 1) % 12 in pcs or (n + 1) % 12 in pcs):
                self.said.append(f"bar {int(at // self.meter) + 1} beat {at % self.meter + 1:g}: {'C Db D Eb E F Gb G Ab A Bb B'.split()[n % 12]} over {self.at(at)}")
        super().sing(bus, voice, start, text, *a, **k)


def write(folder, name, x):
    save(os.path.join(folder, name + ".wav"), np.clip(x, -1, 1), SR)


def make(folder, only=()):
    global Band
    plain, Band = Band, Listener
    for name in only or PIECES:
        Listener.said = []
        b, x = PIECES[name]()
        write(folder, name if name == "Busk" else "Music" + name, x)
        # The game needs the length of a bar: see Pieces in NLSound.cpp
        print(f"MUSIC {name} {len(x) / SR:.1f}s bar {b.beat * b.meter / SR:.4f} loud {loudness(x):.1f} peak {np.abs(x).max():.2f}", "; ".join(sorted(set(b.said))), flush=True)
        if name in BEATS:
            write(folder, "Beat" + name, beat_layer(b).mean(1, keepdims=True) * 1.3)
    Band = plain


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:]
    os.makedirs(os.path.join(args[0], "Audio"), exist_ok=True)
    make(os.path.join(args[0], "Audio"), args[1:])
