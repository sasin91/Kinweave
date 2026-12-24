"""Synthesise the camp drum, reed flute and Moss's whistle. Same bytes on every run.

    python3 tools/make-instruments.py          write game/ArtSource/Audio/SW_*.wav
    python3 tools/make-instruments.py --check  compare with the files on disk

Import the results with tools/import-instruments.py.
"""
from array import array
import math
from pathlib import Path
import random
import sys
import wave

RATE = 48_000
TAU = math.tau
OUTPUT = Path(__file__).resolve().parents[1] / "game/ArtSource/Audio"


def ease(x):
    """Raised cosine from 0 to 1."""
    return 0.5 - 0.5 * math.cos(math.pi * min(1.0, max(0.0, x)))


class Band:
    """Two-pole band-pass with unity gain at the centre."""

    def __init__(self, hz, q):
        w = TAU * hz / RATE
        alpha = math.sin(w) / (2 * q)
        self.b = alpha / (1 + alpha)
        self.a1 = -2 * math.cos(w) / (1 + alpha)
        self.a2 = (1 - alpha) / (1 + alpha)
        self.x1 = self.x2 = self.y1 = self.y2 = 0.0

    def __call__(self, x):
        y = self.b * (x - self.x2) - self.a1 * self.y1 - self.a2 * self.y2
        self.x2, self.x1 = self.x1, x
        self.y2, self.y1 = self.y1, y
        return y


class Low:
    """One-pole low-pass."""

    def __init__(self, hz):
        self.k = 1 - math.exp(-TAU * hz / RATE)
        self.y = 0.0

    def __call__(self, x):
        self.y += self.k * (x - self.y)
        return self.y


def finish(samples, peak, fade):
    """Remove DC, close the tail and set the peak. Both ends land on silence."""
    trend = Low(18)
    out = [x - trend(x) for x in samples]
    count = int(fade * RATE)
    lead = int(0.0008 * RATE)
    for i in range(lead):
        out[i] *= ease(i / lead)
    for i in range(count):
        out[-1 - i] *= ease(i / count)
    gain = peak / max(map(abs, out))
    return [x * gain for x in out]


def drum(seconds, modes, glide, slap, wood, drive, seed):
    """Struck skin: decaying membrane modes, a hand or stick transient, then the wooden hoop."""
    noise = random.Random(seed)
    phases = [0.0] * len(modes)
    slap_level, slap_decay, slap_hz = slap
    skin = Band(slap_hz, 0.8)
    soften = Low(slap_hz * 2.2)
    hoops = [(Band(hz, q), level) for hz, q, level in wood]
    out = []
    for i in range(int(seconds * RATE)):
        t = i / RATE
        # The skin is tightest at the strike and settles to its resting pitch.
        bend = 1 + glide * math.exp(-t / 0.045)
        tone = 0.0
        for m, (hz, level, decay, attack) in enumerate(modes):
            phases[m] += TAU * hz * bend / RATE
            tone += math.sin(phases[m]) * level * math.exp(-t / decay) * (1 - math.exp(-t / attack))
        hit = noise.uniform(-1, 1) * math.exp(-t / slap_decay)
        strike = soften(skin(hit)) * slap_level
        body = sum(hoop(hit) * level for hoop, level in hoops)
        out.append(math.tanh((tone + strike + body) * drive) / drive)
    return out


def flute(hz, seconds, seed):
    """One long breath. Chiff, a small scoop into pitch, late vibrato and a natural run-out."""
    noise = random.Random(seed)
    # Upper notes on a reed flute lose their overtones and gain air.
    height = math.log2(hz / 220)
    partials = [(1, 1.0), (2, 0.46 - 0.15 * height), (3, 0.25 - 0.09 * height),
                (4, 0.10 - 0.04 * height), (5, 0.055 - 0.022 * height), (6, 0.024 - 0.01 * height)]
    phases = [noise.uniform(0, TAU) for _ in partials]
    wander, flutter = Low(1.6), Low(11)
    air = [(Band(hz, 5), 1.0), (Band(hz * 2, 5), 0.55), (Band(hz * 3.02, 4), 0.35), (Band(2600, 0.7), 0.16)]
    chiff = [(Band(hz * 2.0, 3), 0.7), (Band(hz * 4.1, 2), 0.6), (Band(3400, 0.8), 0.25)]
    out = []
    sway = 0.0
    for i in range(int(seconds * RATE)):
        t = i / RATE
        drift = wander(noise.gauss(0, 1)) * 90
        shake = flutter(noise.gauss(0, 1)) * 24
        sway += TAU * (5.0 + 0.25 * math.sin(TAU * 0.23 * t)) / RATE
        vibrato = ease((t - 0.45) / 1.1) * math.sin(sway)
        cents = -55 * math.exp(-t / 0.035) + 8 * vibrato + 2.2 * drift
        step = TAU * hz * 2 ** (cents / 1200) / RATE
        breath = ease(t / 0.055) * (0.88 + 0.12 * math.exp(-t / 0.25))
        push = 1 + 0.07 * vibrato + 0.035 * shake
        tone = 0.0
        for n, (order, level) in enumerate(partials):
            phases[n] += step * order
            # Overtones speak later and follow the breath more closely.
            speak = 1 - math.exp(-t / (0.012 + 0.016 * n))
            tone += math.sin(phases[n]) * level * speak * push ** (1 + 0.9 * n)
        raw = noise.uniform(-1, 1)
        hiss = sum(band(raw) * level for band, level in air) * (0.85 + 0.10 * height)
        puff = sum(band(raw) * level for band, level in chiff) * 0.80 * ease(t / 0.008) * math.exp(-t / 0.038)
        out.append(tone * breath * push + hiss * breath * (1 + 0.25 * vibrato) + puff)
    return out


def whistle(hz, seconds, seed):
    """Moss: a small rounded whistle that slides up into the note and lets it fall."""
    noise = random.Random(seed)
    phase = 0.0
    air = Band(hz, 7)
    hush = Band(hz * 2.6, 1.2)
    out = []
    for i in range(int(seconds * RATE)):
        t = i / RATE
        life = t / seconds
        cents = -170 * math.exp(-t / 0.028) - 60 * ease((life - 0.6) / 0.4) + 11 * math.sin(TAU * 6.2 * t) * ease(t / 0.2)
        phase += TAU * hz * 2 ** (cents / 1200) / RATE
        shape = ease(t / 0.028) * (1 - ease((life - 0.30) / 0.70)) ** 1.15
        raw = noise.uniform(-1, 1)
        tone = math.sin(phase) + 0.09 * math.sin(2 * phase + 0.4) + 0.03 * math.sin(3 * phase)
        out.append((tone + air(raw) * 0.75 + hush(raw) * 0.10) * shape)
    return out


def sounds():
    # Circular membrane ratios, lowered slightly at the top by the shallow air space.
    low = [(84 * ratio, level, decay, attack) for ratio, level, decay, attack in (
        (1.00, 1.00, 0.46, 0.0018), (1.58, 0.52, 0.27, 0.0012), (2.12, 0.30, 0.19, 0.0010),
        (2.28, 0.20, 0.16, 0.0010), (2.88, 0.13, 0.11, 0.0008), (3.55, 0.08, 0.08, 0.0008))]
    rim = [(hz, level, decay, 0.0004) for hz, level, decay in (
        (168, 0.26, 0.11), (392, 0.62, 0.085), (623, 0.50, 0.062), (871, 0.34, 0.046),
        (1240, 0.20, 0.030), (1790, 0.10, 0.018))]
    yield "SW_DrumLow", lambda: finish(
        drum(1.9, low, 0.17, (0.95, 0.010, 520), [(236, 7, 0.55), (410, 9, 0.30)], 0.85, 41), 0.82, 0.30)
    yield "SW_DrumRim", lambda: finish(
        drum(0.7, rim, 0.04, (1.10, 0.0045, 2100), [(980, 8, 0.8), (1530, 10, 0.5)], 0.9, 43), 0.62, 0.15)
    # Four roots keep every playable note within three semitones of a recording.
    for name, hz, seed in (("A3", 220.0, 51), ("E4", 329.628, 52), ("A4", 440.0, 53), ("E5", 659.255, 54)):
        yield f"SW_Flute{name}", lambda hz=hz, seed=seed: finish(flute(hz, 8.0, seed), 0.60, 0.7)
    for name, hz, seed in (("D5", 587.33, 61), ("D6", 1174.659, 62)):
        yield f"SW_MossWhistle{name}", lambda hz=hz, seed=seed: finish(whistle(hz, 0.62, seed), 0.55, 0.05)


def main():
    check = "--check" in sys.argv[1:]
    OUTPUT.mkdir(parents=True, exist_ok=True)
    for name, render in sounds():
        pcm = array("h", (round(max(-1.0, min(1.0, x)) * 32767) for x in render()))
        if sys.byteorder == "big":
            pcm.byteswap()
        path = OUTPUT / f"{name}.wav"
        if check:
            with wave.open(str(path), "rb") as file:
                if file.readframes(file.getnframes()) != pcm.tobytes():
                    raise SystemExit(f"{path.name} differs from the generator")
        else:
            with wave.open(str(path), "wb") as file:
                file.setnchannels(1)
                file.setsampwidth(2)
                file.setframerate(RATE)
                file.writeframes(pcm.tobytes())
        level = math.sqrt(sum(x * x for x in pcm) / len(pcm)) / 32768
        print(f"{name:20} {len(pcm) / RATE:5.2f} s  peak {max(map(abs, pcm)) / 32768:.2f}  rms {level:.3f}")


if __name__ == "__main__":
    main()
