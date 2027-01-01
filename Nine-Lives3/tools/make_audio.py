"""Makes every sound in the game: effects and music by calculation, and the animals and the weather from recordings.

Run fetch_sounds.py once first. Then, with Blender's Python, which has numpy:
    blender -b --python tools/make_audio.py -- <art folder> [effects] [voices] [music]
Without a list it makes all three. To use recordings of your own, see make_voices.py, then make only "voices".
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_music
import make_voices

ART, PARTS = sys.argv[sys.argv.index("--") + 1], sys.argv[sys.argv.index("--") + 2:] or ["effects", "voices", "music"]
OUT = os.path.join(ART, "Audio")
SR = 44100
rng = np.random.default_rng(9)


def t(sec):
    return np.arange(int(sec * SR)) / SR


def save(name, x, peak=.85):
    x = np.asarray(x, float)
    make_voices.save(os.path.join(OUT, name + ".wav"), x / max(1e-9, np.abs(x).max()) * peak, SR)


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
def hit(lo, sec, grit):
    x = t(sec)
    y = np.sin(sweep(lo * (1 + 2.2 * np.exp(-x * 42)))) * env(len(x), .001, .07)
    return y + grit * band(noise(sec), 700, 5000) * env(len(x), .001, .022)


def effects():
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
    things()


def tones(sec, parts):
    """Struck tones: when, frequency, how long it rings and how loud."""
    x = t(sec)
    return sum(g * np.sin(2 * np.pi * f * np.maximum(0, x - s)) * np.where(x >= s, np.exp(-np.maximum(0, x - s) / d), 0) for s, f, d, g in parts)


def things():
    """What the machines, doors and instruments in town do."""
    # A coin goes in, something thinks, a can drops and rolls
    y = tones(1.9, [(.02, 2950, .05, .3), (.10, 3480, .07, .25)])
    whirr = .05 * band(noise(.6), 80, 420) * np.sin(np.pi * t(.6) / .6)
    y[int(.35 * SR):][:len(whirr)] += whirr
    for s, g in ((1.0, 1), (1.13, .45), (1.24, .25), (1.31, .14)):
        n = hit(105, .3, .7) + .35 * tones(.3, [(0, 1240, .05, 1), (0, 2130, .03, .7), (0, 3310, .02, .5)])
        a = int(s * SR)
        y[a:a + len(n)] += g * n
    save("Vend", fade(y), .6)
    save("Bell", fade(tones(1.7, [(s, f * h, d / h, g / h) for s, f, d, g in ((0, 659.3, .42, 1), (.42, 523.3, .6, 1)) for h in (1, 2.01, 3.02, 4.2)])), .5)
    # Lift the receiver, hear the tone, press six buttons
    x = t(2.3)
    y = .28 * (np.sin(2 * np.pi * 350 * x) + np.sin(2 * np.pi * 440 * x)) * (x > .12) * (x < .85)
    for i, (lo, hi) in enumerate(((770, 1336), (697, 1477), (852, 1209), (770, 1209), (941, 1336), (697, 1336))):
        on = (x > 1.0 + .2 * i) * (x < 1.11 + .2 * i)
        y += .4 * (np.sin(2 * np.pi * lo * x) + np.sin(2 * np.pi * hi * x)) * on
    y[:int(.05 * SR)] += band(noise(.05), 1500, 7000) * env(int(.05 * SR), .001, .006)
    save("Dial", fade(band(y, 280, 3400), .003), .35)
    # Two paws and then a bottom on the keys
    y = np.zeros(int(3.2 * SR))
    for s, keys, v in ((0, (60,), .5), (.22, (63, 64), .6), (.40, (67,), .5), (.72, (70, 71, 72), .7), (1.15, (43, 45, 46, 48, 50), .9)):
        for k in keys:
            n = make_music.piano(k, 1.6, v)
            n = np.interp(np.arange(0, len(n), make_music.SR / SR), np.arange(len(n)), n)
            a = int(s * SR)
            y[a:a + len(n)] += n[:len(y) - a]
    save("Piano", fade(y, .02), .6)
    # A coin in the fountain
    y = np.zeros(int(.7 * SR))
    y[:int(.35 * SR)] += .5 * band(noise(.35), 700, 5200) * env(int(.35 * SR), .004, .06)
    for _ in range(9):
        d, f = rng.uniform(.03, .08), rng.uniform(420, 1300)
        a = int(rng.uniform(.03, .5) * SR)
        k = t(d) / d
        y[a:a + len(k)] += rng.uniform(.2, .6) * np.sin(sweep(f * (1 + .9 * k))) * np.sin(np.pi * k) ** 2
    save("Splash", fade(y), .5)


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
    x = t(8)
    hum = band(noise(8), 40, 260) * (1 + .3 * np.sin(2 * np.pi * x / 4))
    birds = np.zeros_like(x)
    for _ in range(16):
        s, p, d = rng.uniform(0, 7.6), rng.uniform(2600, 4600), rng.uniform(.06, .14)
        a = int(s * SR)
        k = t(d) / d
        birds[a:a + len(k)] += np.sin(sweep(p * (1 + .25 * np.sin(np.pi * 3 * k)))) * np.sin(np.pi * k) * rng.uniform(.03, .1)
    save("Day", hum / np.abs(hum).max() * .5 + birds, .45)
    save("Night", hum, .4)  # The crickets are recordings
    x = t(3)
    save("Screech", band(noise(3), 900, 3200, .1) * (1 + .4 * np.sin(2 * np.pi * 37 * x)), .5)


os.makedirs(OUT, exist_ok=True)
if "effects" in PARTS:
    effects()
    loops()
if "voices" in PARTS:
    make_voices.make(OUT, os.path.join(ART, "SoundSources"), os.path.join(ART, "Hand"))
if "music" in PARTS:
    make_music.make(OUT)
print("AUDIO made", ", ".join(PARTS), "in", OUT)
