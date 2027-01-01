"""Cuts the recordings that fetch_sounds.py downloaded into calls, sorts them by animal and mood, and makes the loops
for the sea, the rain, the crickets, the fountain and the cafe. Called by make_audio.py. Needs FFmpeg on the PATH.

Your own recordings can join or replace these. Put them in Intermediate/Hand, named after the animal and the mood
they belong to, for example DogAngry-neighbour.wav or CatGreet2.ogg. Animals: Cat, Dog, Mouse, Raccoon. Moods: MOODS
below. A long file is cut at its pauses. One or two calls join the ones for that mood, three or more replace them.
"""
import glob
import io
import os
import subprocess
import wave

import numpy as np

SR = 48000
MOODS = ("Greet", "Ask", "Annoyed", "Scared", "Happy", "Sleepy", "Angry", "Hurt")

# The calls: recording, start and end in seconds, then what to do with it. The recordings with a spoken title are cut
# after it. trill beats a mew like a rolled r, slow and quick change the length, low and high the pitch, and as is
# leaves out the change of throat
CAT = {
    "Greet": [("CatMeows", 2.90, 3.46, "trill"), ("CatMeows", 20.76, 21.32, "trill"), ("CatMeows", 7.60, 8.26, ""), ("CatMeows", 2.90, 3.46, ""), ("CatTalk", 2.68, 3.30, ""),
              ("CatTalk", 7.52, 8.08, ""), ("CatMeows", 26.05, 26.85, ""), ("CatJorge", 41.93, 42.60, "")],
    "Ask": [("CatMeows", 3.50, 4.30, ""), ("CatMeows", 13.24, 14.14, ""), ("CatJorge", 5.86, 6.62, ""), ("CatJorge", 26.73, 27.46, ""), ("CatMeows", 21.80, 22.54, ""),
            ("CatMeows", 20.76, 21.32, ""), ("CatJorge", 28.00, 28.66, ""), ("CatGrowl", 9.85, 10.75, "")],
    "Annoyed": [("CatTalk", .50, 1.33, ""), ("CatTalk", 3.88, 4.66, ""), ("CatImpatient", 4.60, 5.50, ""), ("CatImpatient", 6.17, 7.16, ""), ("CatAlley", 28.92, 29.66, "low"),
                ("CatPlead", 9.42, 10.12, ""), ("CatGrowl", 9.85, 10.75, "low")],
    "Scared": [("CatSad", 4.04, 4.88, "high"), ("CatGrowl", 13.05, 14.45, "quick"), ("CatHiss", 0, .90, ""), ("CatImpatient", 2.10, 3.36, "high quick"), ("CatFight", 7.55, 8.92, "high"),
               ("CatGrowls", 13.93, 14.50, "high")],
    "Happy": [("CatMeows", 13.24, 14.14, "trill"), ("CatMeows", 10.20, 11.46, ""), ("CatMeows", 5.86, 7.26, ""), ("PurrWhiskers", 3.0, 4.3, ""), ("CatMeows", 26.05, 26.85, "trill"),
              ("CatMeows", 22.70, 23.68, "")],
    "Sleepy": [("CatYawn", 0, 1.50, ""), ("CatSad", 2.12, 2.88, "slow low"), ("PurrBertie", 2.0, 4.1, ""), ("CatMeows", 21.80, 22.54, "slow low"), ("PurrMysid", 3.0, 4.9, ""),
               ("CatMeows", 22.70, 23.68, "slow low")],
    "Angry": [("CatAlley", 2.36, 4.38, ""), ("CatAlley", 5.30, 6.44, ""), ("CatAlley", 14.00, 15.36, ""), ("CatHiss", 0, .90, "low"), ("CatFight", 4.72, 6.14, ""), ("CatAlley", 25.14, 26.48, ""),
              ("CatFight", 1.14, 2.50, "")],
    "Hurt": [("CatFight", 11.49, 12.42, "quick"), ("CatSad", 6.08, 6.92, "high quick"), ("CatAlley", 11.88, 12.90, "high quick"), ("CatGrowl", 6.55, 7.76, "quick"), ("CatFight", 16.00, 16.62, "high")],
}
MISO = {  # A cat with opinions
    "Greet": [("CatSiamese", .12, 1.08, "quick"), ("CatPlead", .26, 1.20, ""), ("CatImpatient", .12, .68, "")],
    "Ask": [("CatPlead", 3.70, 4.78, ""), ("CatImpatient", 7.89, 9.28, ""), ("CatPlead", 6.68, 7.60, "")],
    "Annoyed": [("CatSiamese", .12, 1.08, ""), ("CatImpatient", 2.10, 3.36, ""), ("CatPlead", 10.17, 11.30, "low")],
    "Angry": [("CatSiamese", .12, 1.08, "slow"), ("CatAlley", 7.80, 8.90, ""), ("CatFight", 11.49, 14.0, "")],
}
DOG = {
    "Greet": [("DogSingle", 1.00, 1.32, ""), ("DogSingle", 8.21, 8.62, ""), ("DogMedium", 5.93, 6.28, ""), ("DogSmall", 3.48, 3.86, ""), ("DogWhineBark", 5.28, 5.62, ""), ("DogMedium", 4.25, 4.64, "")],
    "Ask": [("DogLowWhine", 2.94, 3.40, ""), ("DogWhimper", .99, 1.36, ""), ("DogWhineBark", 14.18, 14.66, ""), ("DogWhineBark", 58.14, 58.66, ""), ("DogPlay", 12.89, 13.24, "high")],
    "Annoyed": [("DogGrowl", 8.62, 9.58, ""), ("DogLowWhine", 2.06, 2.40, "low"), ("DogLarge", 3.68, 4.05, ""), ("DogGrowl", 4.66, 5.60, "low"), ("DogRising", 2.45, 2.86, "")],
    "Scared": [("DogWhimper", .99, 2.24, ""), ("DogWhimper", 2.37, 3.45, ""), ("DogWhineSnarl", 18.80, 19.86, ""), ("DogWhineBark", 21.08, 21.72, ""), ("DogPuppy", 8.76, 9.70, "")],
    "Happy": [("DogPant", 5.0, 6.5, ""), ("DogPlay", 12.89, 14.10, ""), ("DogPuppy", 7.05, 7.68, ""), ("DogSmall", 10.75, 11.36, ""), ("DogSingle", 12.84, 13.72, ""), ("DogPant", 10.2, 11.6, "")],
    "Sleepy": [("DogWhineSnarl", 13.25, 14.48, "slow"), ("DogHowl", 10.48, 11.56, "low"), ("DogPant", 2.0, 3.6, "slow"), ("DogLowWhine", 4.92, 5.58, "slow low")],
    "Angry": [("DogFerocious", 3.30, 3.70, ""), ("DogFerocious", 5.01, 5.46, ""), ("DogSnarl", 7.75, 9.56, ""), ("DogGrowl", 10.0, 11.6, ""), ("DogLarge2", 5.52, 5.96, ""), ("DogRising", 10.89, 12.76, ""),
              ("DogSnarl", 2.52, 4.2, "")],
    "Hurt": [("DogWhineSnarl", 3.04, 3.46, ""), ("DogPlay", 7.89, 8.26, ""), ("DogWhimper", 6.90, 7.32, "high"), ("DogWhineSnarl", .75, 1.10, "")],
}
YAP = {  # Small dogs bark differently, not only higher
    "Greet": [("DogTiny", 7.75, 8.05, ""), ("DogVerySmall", 5.22, 5.48, ""), ("DogTiny", 10.75, 11.10, ""), ("DogVerySmall", 2.70, 2.97, "")],
    "Angry": [("DogTiny", .56, 1.52, ""), ("DogSmall", 6.15, 7.20, ""), ("DogTiny", 20.71, 21.08, ""), ("DogMedium2", 2.90, 3.95, "high")],
}
MOUSE = {  # The dog's whistling through its nose is a perfect squeak, and so is a very small mew
    "Greet": [("CatMeows", 20.76, 21.32, ""), ("DogWhineSnarl", 24.83, 25.02, "as is"), ("CatMeows", 2.90, 3.46, "trill"), ("DogWhineBark", 60.91, 61.11, "as is")],
    "Ask": [("CatMeows", 3.50, 4.30, "quick"), ("CatJorge", 26.73, 27.46, "low quick"), ("DogWhineBark", 14.18, 14.66, "as is quick"), ("CatMeows", 13.24, 14.14, "quick")],
    "Annoyed": [("CatMeows", 27.10, 27.62, "low"), ("DogWhineBark", 58.14, 58.66, "as is quick"), ("CatTalk", 3.88, 4.66, "low quick")],
    "Scared": [("DogWhineSnarl", .75, 1.10, "as is quick"), ("DogWhineSnarl", 3.04, 3.46, "as is quick"), ("DogWhineSnarl", 23.29, 23.67, "as is quick"), ("DogPlay", 7.89, 8.26, "")],
}
RACCOON = {
    "Greet": [("MonkeySmall", 5.85, 6.62, "trill"), ("MonkeySmall", 12.50, 12.85, "trill"), ("MonkeySmall", 2.29, 2.63, "trill slow")],
    "Ask": [("MonkeySmall", 11.45, 12.41, ""), ("MonkeySmall", 8.31, 8.75, "slow"), ("MonkeySmall", 3.66, 4.50, "trill")],
    "Annoyed": [("CatGrowls", 33.60, 34.6, "trill"), ("MonkeySmall", 7.28, 8.15, "low"), ("CatFight", 1.14, 2.50, "trill")],
    "Scared": [("MonkeySmall", 1.42, 2.63, ""), ("CatFight", 11.49, 12.42, "trill"), ("MonkeySmall", 6.20, 7.05, "high")],
}

# The voices: calls, size of the head (formants), pitch, speed, then breath and roughness from 0 to 1. Every mood that
# a voice has no calls of its own for comes from the second set
VOICES = {
    "Cat": (CAT, None, 1, 1, 1, 0, 0),
    "Kit": (CAT, None, 1.24, 1.34, 1.18, 0, 0),
    "Tom": (CAT, None, .80, .70, .92, 0, .25),
    "Munji": (CAT, None, 1.13, 1.17, 1.12, .2, 0),
    "Leo": (CAT, None, .86, .68, 1.32, 0, .1),
    "Miso": (MISO, CAT, .96, 1.02, 1, 0, .1),
    "Dog": (DOG, None, 1, 1, 1, 0, 0),
    "Big": (DOG, None, .80, .74, .90, 0, .3),
    "Yap": (YAP, DOG, 1.16, 1.22, 1.1, 0, 0),
    "Mouse": (MOUSE, None, 1.62, 2.15, 1.7, .08, 0),
    "Raccoon": (RACCOON, None, .86, .80, .95, .1, .2),
}
GAIN = {"Sleepy": -5, "Happy": -1, "Ask": -1, "Angry": 1.5, "Scared": 0}  # dB against the others

LOOPS = {  # Name: recording, start, length, joint, low cut, high cut, loudness
    "Sea": ("SurfQuiet", 3, 46, 4, 60, 9000, -23),
    "Rain": ("RainStreet", 20, 24, 2, 150, 12000, -23),
    "RainRoof": ("RainRoof2", 1.2, 8.5, 1, 90, 5000, -23),
    "Crickets": ("Crickets", 3, 26, 2, 1500, 12000, -25),
    "Fountain": ("Fountain", 1.5, 19, 2, 150, 10000, -23),
    "Cafe": ("Cafe", 6, 40, 3, 140, 2600, -24),  # Dull, as if from the next table, so that nobody can make out a word
}
GULLS = [("Gull", .52, 1.60), ("Gull", 3.44, 4.74), ("GullsBeach", 1.72, 2.90)]

FF = ["ffmpeg", "-v", "error", "-nostdin"]


def load(path):
    raw = subprocess.run(FF + ["-i", path, "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"], capture_output=True, check=True).stdout
    return np.frombuffer(raw, "<f4").astype(float)


def through(x, chain):
    """Runs a sound through FFmpeg filters."""
    raw = subprocess.run(FF + ["-f", "f32le", "-ar", str(SR), "-ac", "1", "-i", "-", "-af", chain, "-f", "f32le", "-"], input=x.astype("<f4").tobytes(), capture_output=True, check=True).stdout
    return np.frombuffer(raw, "<f4").astype(float)


def band(x, lo, hi, steep=6):
    f = np.fft.rfftfreq(len(x), 1 / SR) + 1e-6
    return np.fft.irfft(np.fft.rfft(x) / (1 + (lo / f) ** steep) / (1 + (f / hi) ** steep), len(x))


def denoise(x, noise, strength=1.7, least=.06):
    """Turns down whatever is no louder than the hiss of the recording."""
    n, h = 1024, 256
    w = np.hanning(n + 1)[:n]
    pad = np.concatenate([np.zeros(n), x, np.zeros(n + h)])
    at = np.arange(0, len(pad) - n, h)
    s = np.fft.rfft(pad[at[:, None] + np.arange(n)] * w, axis=1)
    m = np.abs(s)
    g = np.clip(1 - strength * noise / (m + 1e-12), least, 1)
    g = np.maximum(g, .5 * (np.roll(g, 1, 0) + np.roll(g, -1, 0)))  # Loud moments open the gate a little early
    k = np.array([.25, .5, .25])
    g = np.apply_along_axis(lambda r: np.convolve(r, k, "same"), 1, g)
    y = np.zeros(len(pad))
    y2 = np.fft.irfft(s * g, n, axis=1) * w
    for i, a in enumerate(at):
        y[a:a + n] += y2[i]
    return y[n:n + len(x)] / 1.5


def hiss_of(x):
    """The spectrum of the quietest parts of a recording."""
    n = 1024
    w = np.hanning(n + 1)[:n]
    m = np.abs(np.fft.rfft(x[:len(x) // n * n].reshape(-1, n) * w, axis=1))
    e = (m ** 2).sum(1)
    m = m[e > e.max() * 1e-9]  # Digital silence says nothing
    e = (m ** 2).sum(1)
    return m[e <= np.percentile(e, 12)].mean(0)


def weight(n):
    f = np.fft.rfftfreq(n, 1 / SR)
    return f * f / (f * f + 38 ** 2) * 10 ** (3.99 / 20 / (1 + (1500 / np.maximum(f, 1)) ** 3))


def loudest(x, sec=.3):
    """The loudest moment, in LUFS."""
    y = np.fft.irfft(np.fft.rfft(x) * weight(len(x)), len(x))
    b = min(len(y), int(sec * SR))
    c = np.cumsum(np.concatenate([[0], y ** 2]))
    return -.691 + 10 * np.log10(((c[b:] - c[:-b]) / int(sec * SR)).max() + 1e-12)


def trim(x, drop=36, before=.008, after=.05):
    h = 240
    e = np.sqrt([(x[i:i + h] ** 2).mean() + 1e-14 for i in range(0, max(1, len(x) - h), h)])
    on = np.flatnonzero(e > e.max() * 10 ** (-drop / 20))
    return x[max(0, int(on[0] * h - before * SR)):int((on[-1] + 1) * h + after * SR)].copy()


def fade(x, a=.004, b=.045):
    a, b = int(a * SR), min(len(x) // 3, int(b * SR))
    x[:a] *= np.linspace(0, 1, a)
    x[-b:] *= np.linspace(1, 0, b) ** 1.5
    return x


def write(folder, name, x):
    save(os.path.join(folder, name + ".wav"), np.clip(x, -1, 1), SR)


def save(path, x, rate):
    """Writes a sound, unless the same one is there already: import_audio.py only takes files that are new."""
    data = io.BytesIO()
    with wave.open(data, "wb") as w:
        w.setnchannels(x.shape[1] if x.ndim == 2 else 1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(np.round(x * 32767).astype("<i2").tobytes())
    if os.path.exists(path):
        with open(path, "rb") as f:
            if f.read() == data.getvalue():
                return
    with open(path, "wb") as f:
        f.write(data.getvalue())


def level(x, loud):
    x = x * 10 ** ((loud - loudest(x)) / 20)
    top = np.abs(x).max()
    return np.tanh(x / .8) * .8 if top > .72 else x  # Shave the odd peak instead of making the call quieter


class Shelf:
    """The recordings, each opened once and with its hiss measured."""

    def __init__(self, folder):
        self.folder, self.open = folder, {}

    def cut(self, name, a, b, lo):
        if name not in self.open:
            found = glob.glob(os.path.join(self.folder, name + ".*"))
            if not found:
                raise SystemExit(f"{name} is missing. Run tools/fetch_sounds.py first")
            x = band(load(found[0]), 50, 15000)
            self.open[name] = x, hiss_of(x)
        x, hiss = self.open[name]
        around = int(.05 * SR)
        a, b = int(a * SR), int(b * SR)
        y = np.concatenate([np.zeros(max(0, around - a)), x[max(0, a - around):b + around]])
        y = denoise(y, hiss)[around:]
        return band(y[:b - a], lo, 15000)


def change(x, how, size, pitch, speed, breath, rough, rng):
    """Turns a call into the same call from another throat."""
    if "as is" in how:
        size = pitch = speed = 1
    pitch *= (.86 if "low" in how else 1) * (1.14 if "high" in how else 1)
    speed *= (.80 if "slow" in how else 1) * (1.25 if "quick" in how else 1)
    if "trill" in how:
        k = np.arange(len(x)) / SR
        roll = np.clip(1.25 - k / (len(x) / SR), 0, 1)
        x = x * (1 - .85 * roll * (.5 + .5 * np.sin(2 * np.pi * (26 * k + 3 * k * k))))
        speed *= 1.25
    if abs(size - 1) + abs(pitch - 1) + abs(speed - 1) > .01:
        # Playing it faster makes the head smaller. The pitch and the length are then set apart from that
        x = np.concatenate([np.zeros(SR // 10), x, np.zeros(SR // 5)])
        x = through(x, f"asetrate={int(SR * size)},aresample={SR},rubberband=pitch={pitch / size:.4f}:tempo={speed / size:.4f}:formant=preserved:pitchq=quality:window=short")
    if rough:  # A gravelly throat: every second beat of the voice is weaker
        k = np.arange(len(x)) / SR
        x = x * (1 - .5 * rough * (.5 + .5 * np.sin(2 * np.pi * np.cumsum(38 + 9 * np.sin(2 * np.pi * 3.1 * k)) / SR)))
        x = np.tanh(x / (np.abs(x).max() + 1e-9) * (1 + 1.2 * rough))
    if breath:
        e = np.convolve(np.abs(x), np.ones(960) / 960, "same")
        x = x + breath * .55 * band(rng.standard_normal(len(x)), 2200, 9000, 4) * e
    return x


def split(x):
    """A long recording, cut at its pauses."""
    h = 480
    e = np.sqrt([(x[i:i + h] ** 2).mean() + 1e-12 for i in range(0, len(x) - h, h)])
    on = e > max(np.percentile(e, 10) * 2.5, e.max() * .08)
    out, start, last = [], None, 0
    for i, v in enumerate(np.append(on, [False] * 20)):
        if v:
            start = i if start is None else start
            last = i
        elif start is not None and i - last > 14:
            if .06 < (last - start) * h / SR < 3:
                out.append(x[max(0, start * h - h * 2):(last + 4) * h])
            start = None
    return out[:8]


def loop(x, joint):
    """Lays the end over the beginning, so that it can go round."""
    n = int(joint * SR)
    k = np.linspace(0, np.pi / 2, n)
    y = x[:-n].copy()
    y[:n] = y[:n] * np.sin(k) + x[-n:] * np.cos(k)
    return y


def make(folder, sources, hand):
    rng = np.random.default_rng(5)
    shelf = Shelf(sources)
    base = {"Cat": CAT, "Dog": DOG, "Mouse": MOUSE, "Raccoon": RACCOON}
    own = {}
    for path in sorted(glob.glob(os.path.join(hand, "*"))):
        n = os.path.basename(path)
        who = next((b for b in base for m in MOODS if n.startswith(b + m)), None)
        if not who:
            print("HAND skipped, no animal and mood at the start of its name:", n)
            continue
        mood = next(m for m in MOODS if n.startswith(who + m))
        x = band(load(path), 70 if who == "Dog" else 170, 15000)
        own.setdefault((who, mood), []).extend(split(denoise(x, hiss_of(x))))
    for (who, mood), calls in own.items():
        print("HAND", who, mood, len(calls), "calls")
    count, kept = 0, set()
    for voice, (calls, rest, size, pitch, speed, breath, rough) in VOICES.items():
        kind = "Cat" if calls in (CAT, MISO) else "Dog" if calls in (DOG, YAP) else voice
        made = []
        for mood in MOODS:
            cuts = calls.get(mood) or (rest or {}).get(mood) or []
            takes = [(c, how) for c, how in ((shelf.cut(n, a, b, 70 if kind == "Dog" else 170), how) for n, a, b, how in cuts)]
            mine = [(c, "") for c in own.get((kind, mood), [])]
            takes = mine if len(mine) > 2 else takes + mine
            for i, (x, how) in enumerate(takes, 1):
                y = fade(trim(change(x, how, size, pitch, speed, breath, rough, rng)))
                write(folder, f"V_{voice}{mood}{i}", level(y, -17 + GAIN.get(mood, 0)))
                kept.add(f"V_{voice}{mood}{i}.wav")
            made.append(len(takes))
            count += len(takes)
        print("VOICE", voice, dict(zip(MOODS, made)), flush=True)
    for old in glob.glob(os.path.join(folder, "V_*.wav")):
        if os.path.basename(old) not in kept:
            os.remove(old)  # From a longer list of calls
    for i, (n, a, b) in enumerate(GULLS, 1):
        write(folder, f"Gull{i}", level(fade(trim(shelf.cut(n, a, b, 350)), .01, .2), -19))
    x = shelf.cut("PurrWhiskers", 1.0, 5.2, 40)
    write(folder, "Purr", level(fade(x, .25, .9), -20))
    x = change(shelf.cut("CatFight", 11.45, 14.2, 170), "low", .96, 1.05, 1.2, 0, .2, rng)
    write(folder, "Yowl", level(fade(trim(x)), -15))
    for name, (n, start, sec, joint, lo, hi, loud) in LOOPS.items():
        x = load(glob.glob(os.path.join(sources, n + ".*"))[0])[int(start * SR):int((start + sec) * SR)]
        write(folder, name, level(loop(band(x, lo, hi), joint), loud + 2))
    print("VOICES", count, "calls")
