"""Synthesises every sound and tune in the game. No samples are used.

Run with Blender's Python, which has numpy:
    blender -b --python tools/make_audio.py -- <art folder>
"""
import os
import sys
import wave

import numpy as np

OUT = os.path.join(sys.argv[sys.argv.index("--") + 1], "Audio")
SR = 44100
rng = np.random.default_rng(9)


def t(sec):
    return np.arange(int(sec * SR)) / SR


def save(name, x, peak=.85):
    x = np.asarray(x, float)
    x = x / max(1e-9, np.abs(x).max()) * peak
    if x.ndim == 1:
        x = x[:, None]
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(x.shape[1])
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((x * 32767).astype("<i2").tobytes())


def band(x, lo, hi, soft=.25):
    """Band-pass by shaping the spectrum. The input is treated as a loop."""
    f = np.fft.rfftfreq(len(x), 1 / SR) + 1e-6
    g = 1 / (1 + (lo / f) ** (2 / soft)) / (1 + (f / hi) ** (2 / soft)) if lo > 0 else 1 / (1 + (f / hi) ** (2 / soft))
    return np.fft.irfft(np.fft.rfft(x) * g, len(x))


def noise(sec):
    return rng.standard_normal(int(sec * SR))


def env(n, a, d, power=1.0):
    """Quick attack, then exponential decay with time constant d."""
    x = np.arange(n) / SR
    return np.minimum(1, x / max(a, 1e-4)) * np.exp(-np.maximum(0, x - a) / d) ** power


def sweep(freq):
    return 2 * np.pi * np.cumsum(freq) / SR


def fade(x, sec=.01):
    n = int(sec * SR)
    x = x.copy()
    x[:n] *= np.linspace(0, 1, n)
    x[-n:] *= np.linspace(1, 0, n)
    return x


# ---------------------------------------------------------------- effects
def meow(pitch, sec, tilt=1.0):
    """A voiced buzz through two moving formants."""
    x = t(sec)
    k = x / sec
    f0 = pitch * (1 + .42 * np.sin(np.pi * k ** .7) - .22 * k) * (1 + .012 * np.sin(2 * np.pi * 6.5 * x))
    ph = sweep(f0)
    f1, f2 = 420 + 620 * np.sin(np.pi * k ** .8), 2300 - 1000 * k ** tilt
    y = np.zeros_like(x)
    for h in range(1, 26):
        f = f0 * h
        a = np.exp(-((f - f1) / 260) ** 2) + .55 * np.exp(-((f - f2) / 420) ** 2) + .05
        y += a * np.sin(ph * h) / h ** .55 * (f < 9000)
    y += .02 * band(noise(sec), 1500, 6000) * np.sin(np.pi * k)
    return y * np.sin(np.pi * np.clip(k * 1.04, 0, 1)) ** .55


def bark(pitch):
    x = t(.24)
    ph = sweep(pitch * (1 + .5 * np.exp(-x * 26)) * (1 - .4 * x / .24))
    y = sum(np.sin(ph * h) * np.exp(-((pitch * h - 900) / 700) ** 2) for h in range(1, 18))
    return (y + .5 * band(noise(.24), 400, 2600)) * env(len(x), .008, .07)


def hit(lo, sec, grit):
    x = t(sec)
    y = np.sin(sweep(lo * (1 + 2.2 * np.exp(-x * 42)))) * env(len(x), .001, .07)
    return y + grit * band(noise(sec), 700, 5000) * env(len(x), .001, .022)


def effects():
    for i, p in enumerate((520, 600, 455)):
        save(f"Meow{i + 1}", meow(p, .62 + .1 * i))
    save("Yowl", np.tanh(2.4 * meow(640, 1.25, .5)))
    x = t(1.6)
    save("Purr", fade(band(noise(1.6), 60, 420) * (.35 + .65 * np.maximum(0, np.sin(2 * np.pi * 25 * x))), .1))
    for i, p in enumerate((230, 185)):
        save(f"Bark{i + 1}", bark(p))
    for i in range(3):
        n = noise(.19)
        k = t(.19) / .19
        save(f"Swipe{i + 1}", band(n, 900 + 500 * i, 6500) * np.sin(np.pi * k ** .6) ** 2, .5)
        save(f"Hit{i + 1}", hit(118 - 12 * i, .26, .9))
        s = noise(.075) * env(int(.075 * SR), .002, .013)
        save(f"Step{i + 1}", band(s, 250, 1900 + 400 * i), .35)
    # Pottery: a cluster of short, unrelated bells
    y = band(noise(.7), 2500, 9000) * env(int(.7 * SR), .001, .05)
    x = t(.7)
    for _ in range(26):
        s, f = rng.uniform(0, .22), rng.uniform(1700, 7200)
        y += rng.uniform(.1, .5) * np.sin(2 * np.pi * f * x) * np.where(x > s, np.exp(-(x - s) * rng.uniform(18, 60)), 0)
    save("Smash", y)
    y = np.zeros(int(.5 * SR))
    for s in (0, .04, .075, .13):
        n = hit(rng.uniform(150, 260), .2, 1.6)
        a = int(s * SR)
        y[a:a + len(n)] += n * (1 - s * 4)
    save("Crack", y)
    x = t(.55)
    save("Coin", sum(np.sin(2 * np.pi * f * x) * np.where(x > s, np.exp(-(x - s) * 9), 0) for f, s in ((988, 0), (1319, .075), (2637, .075))), .5)
    x = t(1.3)
    save("Fish", sum(np.sin(2 * np.pi * f * x) * np.where(x > s, np.exp(-(x - s) * 5), 0) for f, s in ((659, 0), (831, .09), (988, .18), (1319, .27), (1661, .27))), .5)
    save("Blip", fade(np.sin(2 * np.pi * 740 * t(.055)), .008), .3)
    save("Pick", fade(np.sin(sweep(np.linspace(620, 1180, int(.11 * SR)))), .012), .4)
    save("Bad", fade(sum(np.sign(np.sin(2 * np.pi * f * t(.34))) for f in (155, 164)) * np.exp(-t(.34) * 5), .01), .32)
    save("Alert", fade(sum(np.sin(2 * np.pi * f * t(.42)) for f in (880, 1245, 1760)) * np.exp(-t(.42) * 7), .004), .55)
    x = t(.5)
    save("Jump", band(noise(.16), 500, 3000) * np.sin(np.pi * t(.16) / .16) ** 2, .3)
    save("Land", hit(82, .2, .35), .5)
    save("Dodge", band(noise(.26), 700, 4200) * np.sin(np.pi * (t(.26) / .26) ** .5) ** 2, .45)
    save("Slow", np.sin(sweep(300 + 900 * np.exp(-x * 9))) * np.exp(-x * 5), .5)
    save("Shot", np.sin(sweep(260 + 700 * np.exp(-t(.16) * 40))) * env(int(.16 * SR), .001, .03) + .4 * band(noise(.16), 900, 5000) * env(int(.16 * SR), .001, .016), .6)
    save("Hairball", band(noise(.5), 200, 1400) * (np.sin(2 * np.pi * 19 * t(.5)) > -.2) * np.sin(np.pi * t(.5) / .5), .6)
    n = int(1.7 * SR)
    boom = np.tanh(3 * (np.sin(sweep(46 + 90 * np.exp(-t(1.7) * 16))) * env(n, .002, .32) + band(noise(1.7), 30, 900) * env(n, .001, .24)))
    save("Boom", fade(boom, .004))
    save("Crash", hit(70, .8, 2.2) + band(noise(.8), 1200, 8000) * env(int(.8 * SR), .001, .12) * .8)
    x = t(.55)
    save("Horn", fade(np.tanh(1.5 * sum(np.sin(2 * np.pi * f * h * x) / h for f in (392, 494) for h in range(1, 7))), .02), .5)
    save("Click", band(noise(.05), 1500, 7000) * env(int(.05 * SR), .001, .006), .45)
    x = t(1.1)
    save("Win", sum(np.sin(2 * np.pi * f * h * x) / h ** 2 * np.where(x > s, np.exp(-(x - s) * 3.2), 0) for f, s in ((523, 0), (659, .12), (784, .24), (1047, .36)) for h in (1, 2, 3)), .55)
    x = t(1.3)
    save("Lose", sum(np.sin(sweep(f * (1 - .05 * np.maximum(0, x - s)))) * np.where(x > s, np.exp(-(x - s) * 3), 0) for f, s in ((392, 0), (370, .22), (349, .44), (262, .66))), .55)


def loops():
    """Loops whose ends meet, because every tone fits a whole number of cycles."""
    x = t(2)
    f = 55  # whole cycles in two seconds
    wob = .25 * np.sin(2 * np.pi * 27.5 * x)
    y = sum(np.sin(2 * np.pi * f * h * x + wob * h + h * h) / h ** .8 for h in range(1, 22))
    save("Engine", np.tanh(1.2 * y / 3) + .10 * band(noise(2), 200, 2500), .6)
    x = t(2.4)
    lfo = .5 - .5 * np.cos(2 * np.pi * x / 1.2)
    ph = sweep(620 + 520 * lfo)
    ph *= round(ph[-1] / (2 * np.pi)) * 2 * np.pi / ph[-1]
    save("Siren", sum(np.sin(ph * h) / h ** 1.4 for h in (1, 2, 3, 4)), .45)
    n = noise(6)
    save("Rain", band(n, 900, 9000) + .5 * band(noise(6), 200, 900), .5)
    x = t(8)
    surf = (.5 + .5 * np.sin(2 * np.pi * x / 8)) ** 2
    save("Sea", band(noise(8), 150, 1500) * (.15 + surf), .5)
    hum = band(noise(8), 40, 260) * (1 + .3 * np.sin(2 * np.pi * x / 4))
    birds = np.zeros_like(x)
    for _ in range(16):
        s, p, d = rng.uniform(0, 7.6), rng.uniform(2600, 4600), rng.uniform(.06, .14)
        a = int(s * SR)
        k = t(d) / d
        birds[a:a + len(k)] += np.sin(sweep(p * (1 + .25 * np.sin(np.pi * 3 * k)))) * np.sin(np.pi * k) * rng.uniform(.03, .1)
    save("Day", hum / np.abs(hum).max() * .5 + birds, .45)
    cr = np.sin(2 * np.pi * 4300 * x) * np.maximum(0, np.sin(2 * np.pi * 15 * x)) ** 2 * (np.sin(2 * np.pi * x / 2) > .1)
    save("Night", hum / np.abs(hum).max() * .5 + .07 * cr, .4)
    x = t(3)
    save("Screech", band(noise(3), 900, 3200, .1) * (1 + .4 * np.sin(2 * np.pi * 37 * x)), .5)


# ---------------------------------------------------------------- music
def midi(n):
    return 440 * 2 ** ((n - 69) / 12)


class Song:
    """A looping bar grid. Notes ring past the end and wrap round to the start."""

    def __init__(self, bpm, bars, swing=0.0):
        self.step = 60 / bpm / 4
        self.swing = swing
        self.n = int(bars * 16 * self.step * SR)
        self.mix = np.zeros((self.n, 2))

    def at(self, s):
        return (s + (self.swing if int(s) % 2 else 0)) * self.step

    def put(self, step, x, gain, pan=0.0):
        a = int(self.at(step) * SR)
        i = (a + np.arange(len(x))) % self.n
        np.add.at(self.mix, i, np.stack([x * gain * np.sqrt(.5 * (1 - pan)), x * gain * np.sqrt(.5 * (1 + pan))], 1))

    def kick(self, s, g=.9):
        x = t(.3)
        self.put(s, np.sin(sweep(48 + 120 * np.exp(-x * 34))) * env(len(x), .001, .09), g)

    def snare(self, s, g=.5):
        x = t(.22)
        self.put(s, .5 * np.sin(2 * np.pi * 190 * x) * np.exp(-x * 30) + .5 * band(noise(.22), 1200, 8000) * env(len(x), .001, .05), g)

    def rim(self, s, g=.3):
        x = t(.06)
        self.put(s, np.sin(2 * np.pi * 1650 * x) * np.exp(-x * 90), g, .3)

    def hat(self, s, g=.12, open_=False):
        d = .2 if open_ else .05
        self.put(s, band(noise(d), 6500, 15000) * env(int(d * SR), .001, .07 if open_ else .012), g, -.3)

    def bass(self, s, note, length, g=.5):
        x = t(length * self.step + .06)
        f = midi(note)
        y = sum(np.sin(2 * np.pi * f * h * x) / h ** (1.1 + 5 * x) for h in range(1, 9))
        self.put(s, fade(np.tanh(1.4 * y) * np.exp(-x * 1.6), .008), g)

    def keys(self, s, notes, length, g=.16, pan=-.15):
        """A soft electric piano."""
        x = t(length * self.step + .5)
        trem = 1 + .14 * np.sin(2 * np.pi * 4.6 * x)
        gate = np.minimum(1, np.exp(-(x - length * self.step) * 9))
        for n in notes:
            f = midi(n)
            y = np.sin(2 * np.pi * f * x + 1.3 * np.exp(-x * 5) * np.sin(2 * np.pi * f * 2 * x) + .25 * np.exp(-x * 22) * np.sin(2 * np.pi * f * 14 * x))
            self.put(s, fade(y * np.exp(-x * 1.3) * trem * gate, .004), g, pan)

    def lead(self, s, note, length, g=.16, pan=.2, kind="horn"):
        x = t(length * self.step + .08)
        f = midi(note) * (1 + .006 * np.sin(2 * np.pi * 5.4 * x) * np.minimum(1, x * 4))
        ph = sweep(f)
        if kind == "horn":
            y = sum(np.sin(ph * h) / h ** (1.0 + .8 * np.exp(-x * 14)) for h in range(1, 12))
            y *= np.minimum(1, x / .035)
        elif kind == "vibe":
            y = (np.sin(ph) + .3 * np.sin(4 * ph) * np.exp(-x * 12)) * np.exp(-x * 2.6)
        else:
            y = np.sin(ph) + .33 * np.sin(3 * ph) + .2 * np.sin(5 * ph)
            y *= np.exp(-x * 4)
        self.put(s, fade(y, .012), g, pan)

    def guitar(self, s, notes, g=.1, pan=.45):
        """A clipped, choppy strum."""
        x = t(.09)
        for k, n in enumerate(notes):
            f = midi(n)
            self.put(s, sum(np.sin(2 * np.pi * f * h * x + h) / h for h in range(1, 14)) * np.exp(-x * 34), g, pan)

    def save(self, name):
        m = self.mix / np.abs(self.mix).max()
        save(name, np.tanh(1.5 * m), .8)


Cm9, Fm9, Ab, G7 = (51, 55, 58, 62), (51, 56, 60, 67), (51, 55, 60, 63), (53, 59, 63, 68)


def riff(s, bar, line, **kw):
    for st, n, ln in line:
        s.lead(bar * 16 + st, n, ln, **kw)


def music():
    # Menu: slow sunset groove
    s = Song(84, 8, .22)
    chords = [(Cm9, 36), (Fm9, 41), (Ab, 44), (G7, 43)] * 2
    for b, (c, r) in enumerate(chords):
        o = b * 16
        s.keys(o, c, 7, .16)
        s.keys(o + 10, c, 4, .11)
        for st, n, ln in ((0, r, 3), (6, r + 12, 1), (7, r + 7, 2), (10, r, 2), (14, r + 10, 2)):
            s.bass(o + st, n - (12 if r > 42 else 0), ln, .42)
        for q in (0, 7, 10):
            s.kick(o + q, .7)
        s.rim(o + 4), s.rim(o + 12)
        for q in range(0, 16, 2):
            s.hat(o + q, .07 if q % 4 else .10)
    for b, line in ((0, [(2, 67, 3), (6, 70, 2), (8, 72, 6)]), (1, [(2, 72, 2), (4, 70, 2), (6, 68, 2), (8, 67, 7)]), (2, [(2, 63, 3), (6, 67, 2), (8, 70, 6)]),
                    (3, [(2, 71, 4), (8, 74, 7)]), (4, [(2, 75, 3), (6, 74, 2), (8, 72, 6)]), (5, [(2, 72, 2), (4, 75, 2), (6, 77, 2), (8, 75, 7)]), (6, [(2, 74, 3), (6, 72, 2), (8, 70, 6)]), (7, [(4, 67, 3), (8, 71, 7)])):
        riff(s, b, line, g=.13, kind="vibe")
    s.save("MusicMenu")

    # Roaming: easy funk
    s = Song(98, 8, .16)
    for b, (c, r) in enumerate([(Cm9, 36), (Cm9, 36), (Fm9, 41), (Fm9, 41), (Ab, 32), (G7, 31), (Cm9, 36), (G7, 31)]):
        o = b * 16
        for q in (0, 6, 10):
            s.kick(o + q, .8)
        s.snare(o + 4, .38), s.snare(o + 12, .38)
        for q in range(16):
            s.hat(o + q, .10 if q % 4 == 2 else .045)
        for st, n, ln in ((0, r, 2), (3, r + 12, 1), (6, r + 10, 1), (8, r, 2), (11, r + 7, 1), (14, r + 10, 1), (15, r + 11, 1)):
            s.bass(o + st, n, ln, .44)
        for q in (2, 5, 10, 13):
            s.guitar(o + q, [n + 12 for n in c[1:]], .06)
        s.keys(o, c, 5, .10)
    for b, line in ((2, [(0, 72, 1), (2, 75, 1), (4, 77, 3), (10, 75, 1), (12, 72, 3)]), (4, [(0, 72, 1), (2, 70, 1), (4, 67, 4)]), (6, [(0, 75, 2), (3, 74, 1), (4, 72, 2), (8, 67, 4)])):
        riff(s, b, line, g=.09)
    s.save("MusicRoam")

    # Sneaking: walking bass and finger clicks
    s = Song(104, 8, .3)
    walk = [36, 39, 41, 42, 43, 46, 48, 46, 41, 44, 46, 47, 43, 42, 41, 38]
    for b in range(8):
        o = b * 16
        for q in range(4):
            s.bass(o + q * 4, walk[(b * 4 + q) % 16], 3, .42)
        s.rim(o + 4, .34), s.rim(o + 12, .34)
        for q in (0, 4, 7, 8, 12, 15):
            s.hat(o + q, .06)
        if b % 2:
            s.keys(o + 6, Cm9 if b % 4 == 1 else Fm9, 2, .10)
    for b, line in ((0, [(6, 75, 1), (7, 74, 1), (8, 72, 3)]), (2, [(6, 72, 1), (7, 70, 1), (8, 66, 4)]), (4, [(6, 77, 1), (7, 75, 1), (8, 72, 3), (12, 70, 2)]), (6, [(4, 63, 2), (7, 66, 1), (8, 67, 5)])):
        riff(s, b, line, g=.10, kind="vibe")
    s.save("MusicSneak")

    # Chases and fights: fast and brassy
    s = Song(142, 8)
    for b, r in enumerate((36, 36, 39, 39, 41, 41, 44, 43)):
        o = b * 16
        for q in (0, 3, 8, 10):
            s.kick(o + q, .85)
        s.snare(o + 4, .5), s.snare(o + 12, .5)
        if b % 4 == 3:
            for q in (13, 14, 15):
                s.snare(o + q, .3)
        for q in range(0, 16, 2):
            s.hat(o + q, .11, q % 8 == 6)
        for q in range(16):
            if q not in (4, 12):
                s.bass(o + q, r + (12 if q in (3, 7, 11) else 0) + (10 if q == 14 else 0), .9, .36)
        for q in (0, 3, 6):
            for n in (r + 24, r + 27, r + 31):
                s.lead(o + q, n, 1.2, .055, -.2)
        for q in (2, 6, 10, 14):
            s.guitar(o + q, (r + 36, r + 39, r + 43), .05)
    for b, line in ((2, [(8, 75, 1), (10, 77, 1), (12, 78, 1), (14, 79, 2)]), (6, [(0, 80, 3), (4, 79, 3), (8, 77, 3), (12, 74, 4)])):
        riff(s, b, line, g=.10)
    s.save("MusicChase")

    # Heist: tense pulse
    s = Song(116, 8)
    for b, r in enumerate((36, 36, 34, 34, 32, 32, 31, 31)):
        o = b * 16
        for q in range(16):
            s.bass(o + q, r + (12 if q % 8 == 6 else 0), .7, .26)
        s.kick(o, .8), s.kick(o + 8, .8)
        s.rim(o + 4, .3), s.rim(o + 12, .3)
        for q in range(16):
            s.hat(o + q, .09 if q % 4 == 2 else .035)
        for q, n in enumerate((0, 7, 12, 15, 12, 7, 14, 12)):
            s.lead(o + q * 2, r + 36 + n, 1.4, .07, .5 * (-1) ** q, "pluck")
        s.keys(o, (r + 24, r + 27, r + 31), 14, .08)
    s.save("MusicHeist")


os.makedirs(OUT, exist_ok=True)
effects()
loops()
music()
names = sorted(os.listdir(OUT))
for n in names:
    with wave.open(os.path.join(OUT, n)) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(float) / 32768
        print(f"AUDIO {n} {w.getnframes() / SR:.2f}s ch{w.getnchannels()} rms {np.sqrt((x ** 2).mean()):.3f} edge {abs(x[0] - x[-1]):.3f}")
