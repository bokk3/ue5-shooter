"""Synthesises the mission's ambience and music as seamless stereo loops in Saved/MissionArt/Audio (16-bit, 32 kHz).

  python Scripts/Mission/make_audio.py

Everything wraps: events that run past the end are added back at the start, and noise is shaped in the frequency domain.
"""
import os
import wave

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "MissionArt", "Audio")
os.makedirs(OUT, exist_ok=True)
SR = 32000
rng = np.random.default_rng(3)


def noise(n, lo, hi, tilt=0.0):
    """Loopable band noise (Hz) with a spectral tilt."""
    f = np.fft.rfftfreq(n, 1 / SR)
    mag = np.exp(-np.clip(lo - f, 0, None) / (lo * 0.35 + 1)) * np.exp(-np.clip(f - hi, 0, None) / (hi * 0.3 + 1))
    mag *= np.maximum(f, 20.0) ** -tilt
    mag[0] = 0
    x = np.fft.irfft(mag * np.exp(2j * np.pi * rng.random(len(f))), n)
    return x / np.abs(x).max()


def slow(n, cycles, seed):
    """Loopable slow envelope, 0..1."""
    r = np.random.default_rng(seed)
    t = np.arange(n) / n * 2 * np.pi
    e = sum(np.sin(t * k + r.random() * 6.28) / k ** 0.5 for k in range(1, cycles + 1))
    return (e - e.min()) / (e.max() - e.min())


def put(buf, at, sound, gain=1.0, pan=0.0):
    i = (int(at * SR) + np.arange(len(sound))) % buf.shape[0]
    for c, g in ((0, 1 - max(0, pan)), (1, 1 + min(0, pan))):
        np.add.at(buf[:, c], i, sound * gain * g)


def tone(freq, dur, env):
    t = np.arange(int(dur * SR)) / SR
    f = freq(t) if callable(freq) else np.full_like(t, freq)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * env(t)


def save(name, buf, peak):
    buf = buf - buf.mean(0)
    buf = np.tanh(buf / np.abs(buf).max() * 1.15) / np.tanh(1.15) * peak
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((buf * 32767).astype("<i2").tobytes())
    rms = 20 * np.log10(np.sqrt((buf ** 2).mean()))
    print(f"{name}: {len(buf) / SR:.1f}s, rms {rms:.1f} dB, seam step {np.abs(buf[0] - buf[-1]).max():.4f}")


# ------------------------------------------------------------------------------------------------------------ jungle
T = 40
n = T * SR
b = np.zeros((n, 2))
for c in (0, 1):
    b[:, c] += noise(n, 120, 900, 0.9) * 0.10 * (0.4 + 0.6 * slow(n, 5, 10 + c))
    t = np.arange(n) / SR
    # Two cricket choirs: carrier with fast wing strokes inside slow chirps.
    for f0, rate, stroke, g in ((4400, 1.75, 34, 0.075), (5300, 2.4, 46, 0.045), (3150, 0.5, 60, 0.03)):
        f = f0 * (1 + 0.01 * (c - 0.5))
        chirp = np.clip(np.sin(2 * np.pi * round(rate * T) / T * t + c * 1.9), 0, 1) ** 0.6
        strokes = 0.5 + 0.5 * np.sin(2 * np.pi * round(stroke * T) / T * t)
        b[:, c] += np.sin(2 * np.pi * round(f * T) / T * t) * chirp * strokes ** 2 * g * (0.45 + 0.55 * slow(n, 4, 20 + c + int(f0)))
for _ in range(30):  # tree frogs
    at, f, p = rng.uniform(0, T), rng.uniform(620, 1100), rng.uniform(-0.9, 0.9)
    for k in range(rng.integers(2, 6)):
        put(b, at + k * 0.17, tone(lambda t, f=f: f * (1 + 0.25 * np.exp(-t * 60)), 0.09, lambda t: np.sin(np.pi * t / 0.09) ** 2), rng.uniform(0.03, 0.10), p)
for _ in range(5):  # something big and far away
    at, p = rng.uniform(0, T), rng.uniform(-0.8, 0.8)
    put(b, at, tone(lambda t: 330 - 60 * t, 0.5, lambda t: np.sin(np.pi * t / 0.5) ** 1.5), 0.07, p)
    put(b, at + 0.75, tone(lambda t: 300 - 40 * t, 0.9, lambda t: np.sin(np.pi * t / 0.9) ** 1.5), 0.08, p)
save("S_Mis_Jungle_Loop", b, 0.5)

# --------------------------------------------------------------------------------------------------------------- sea
T = 36
n = T * SR
b = np.zeros((n, 2))
body, hiss = [noise(n, 60, 700, 0.8) for _ in (0, 1)], [noise(n, 900, 7000, 0.35) for _ in (0, 1)]
t = np.arange(n) / SR
for c in (0, 1):
    b[:, c] += body[c] * 0.16
    for period, ph, g in ((9, 0.0, 0.5), (12, 3.1, 0.38), (7.2, 5.0, 0.2)):
        u = ((t + ph + c * 0.35) % period) / period
        swell = np.where(u < 0.35, (u / 0.35) ** 2.2, np.exp(-(u - 0.35) * 5.0))
        b[:, c] += (body[c] * 0.55 + hiss[c] * 0.6 * np.clip(u * 2.2, 0, 1)) * swell * g
save("S_Mis_Sea_Loop", b, 0.55)

# ------------------------------------------------------------------------------- town: hum, a party streets away, dogs
BPM = 130
beat = 60 / BPM
T = 32 * beat
n = int(round(T * SR))
T = n / SR
b = np.zeros((n, 2))
for c in (0, 1):
    b[:, c] += noise(n, 80, 420, 0.7) * 0.13
party = np.zeros((n, 2))
thump = tone(lambda t: 48 + 95 * np.exp(-t * 32), 0.34, lambda t: np.exp(-t * 10))
tom = tone(lambda t: 105 + 60 * np.exp(-t * 25), 0.22, lambda t: np.exp(-t * 15))
for bar in range(8):
    for s in (0, 3, 6, 10, 12):
        put(party, (bar * 4 + s / 4) * beat, thump, 0.5)
    for s in (4, 7, 11, 14, 15):
        put(party, (bar * 4 + s / 4) * beat, tom, 0.3, 0.15)
    f = [55, 55, 65.4, 49][bar % 4]
    put(party, bar * 4 * beat, tone(f, 4 * beat, lambda t: 0.6 * np.exp(-((t / beat * 2) % 1) * 2.5)), 0.22)
spec = np.fft.rfft(party, axis=0)
fr = np.fft.rfftfreq(n, 1 / SR)
party = np.fft.irfft(spec * (1 / (1 + (fr / 170) ** 4))[:, None], n, axis=0)  # through a few walls
b += party / np.abs(party).max() * 0.32
for at, k, p in ((3.1, 3, -0.7), (9.6, 2, 0.8)):
    for i in range(k):
        bark = tone(lambda t: 520 - 900 * t, 0.16, lambda t: np.sin(np.pi * t / 0.16) ** 0.7)
        put(b, at + i * 0.42, np.tanh(bark * 3 + 0.5 * rng.normal(0, 1, len(bark)) * np.abs(bark)), 0.035, p)
save("S_Mis_Town_Loop", b, 0.42)

# ----------------------------------------------------------------------------------------------- tension drone (D minor)
T = 32
n = T * SR
t = np.arange(n) / SR
b = np.zeros((n, 2))


def cyc(f):
    return round(f * T) / T


for c in (0, 1):
    for f, g, k in ((36.7, 0.5, 1), (73.4, 0.28, 2), (110.0, 0.10, 3), (146.8, 0.07, 4), (174.6, 0.06, 5)):
        for det in (-0.12, 0.12):
            x = sum(np.sin(2 * np.pi * cyc((f + det * (1 + c)) * h) * t + c + h) / h ** 1.6 for h in range(1, 7))
            b[:, c] += x * g * (0.35 + 0.65 * slow(n, 3 + k, 40 + k + c)) * 0.5
    b[:, c] += noise(n, 200, 1400, 1.0) * 0.08 * slow(n, 4, 60 + c)
for i in range(8):  # heartbeat
    for d, g in ((0, 0.55), (0.28, 0.38)):
        put(b, i * 4 + d, tone(lambda t: 42 + 30 * np.exp(-t * 30), 0.4, lambda t: np.exp(-t * 9)), g)
for i, f in enumerate((587.3, 698.5, 554.4, 587.3)):
    put(b, i * 8 + 5, tone(f, 3.2, lambda t: np.exp(-t * 1.5) * np.clip(t * 60, 0, 1)), 0.05, (-1) ** i * 0.5)
save("S_Mis_Tension_Loop", b, 0.6)

# -------------------------------------------------------------------------------------------------------- combat loop
BPM = 144
beat = 60 / BPM
T = 32 * beat
n = int(round(T * SR))
b = np.zeros((n, 2))
low = tone(lambda t: 52 + 70 * np.exp(-t * 28), 0.55, lambda t: np.exp(-t * 7))
mid = tone(lambda t: 95 + 70 * np.exp(-t * 30), 0.3, lambda t: np.exp(-t * 13)) + 0.25 * noise(int(0.3 * SR), 300, 3000) * np.exp(-np.arange(int(0.3 * SR)) / SR * 35)
snap = noise(int(0.2 * SR), 900, 8000) * np.exp(-np.arange(int(0.2 * SR)) / SR * 26)
tick = noise(int(0.05 * SR), 5000, 12000) * np.exp(-np.arange(int(0.05 * SR)) / SR * 90)
for bar in range(8):
    o = bar * 4 * beat
    for s in (0, 6, 8, 14) if bar % 2 else (0, 3, 8, 11):
        put(b, o + s * beat / 4, low, 0.75)
    for s in (2, 5, 10, 13) + ((15,) if bar % 4 == 3 else ()):
        put(b, o + s * beat / 4, mid, 0.42, 0.3 if s % 2 else -0.3)
    for s in (4, 12):
        put(b, o + s * beat / 4, snap, 0.3)
    for s in range(16):
        put(b, o + s * beat / 4, tick, 0.10 if s % 4 else 0.17, 0.4 * (-1) ** s)
    root = [73.4, 73.4, 87.3, 65.4][bar // 2 % 4]
    for s in range(16):
        f = root * (1 if s % 8 < 6 else 1.4983)
        note = sum(tone(f * h, beat / 4 * 0.95, lambda t: np.exp(-t * 9) * np.clip(t * 300, 0, 1)) / h for h in range(1, 8))
        put(b, o + s * beat / 4, np.tanh(note * 1.4), 0.17)
    for k, f in enumerate((293.7, 349.2, 440.0) if bar % 4 < 2 else (261.6, 349.2, 440.0)):
        put(b, o, tone(f, 4 * beat, lambda t: np.sin(np.pi * t / (4 * beat)) ** 0.7 * (0.75 + 0.25 * np.sin(2 * np.pi * 5 * t))), 0.045, (k - 1) * 0.6)
save("S_Mis_Combat_Loop", b, 0.72)
