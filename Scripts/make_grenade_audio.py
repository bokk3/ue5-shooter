"""Synthesises the grenade sounds in Saved/FXArt/Audio (mono, 16-bit, 44.1 kHz). Imported by create_grenade_effects.py.

  python Scripts/make_grenade_audio.py
"""
import os
import wave

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "FXArt", "Audio")
os.makedirs(OUT, exist_ok=True)
SR = 44100
rng = np.random.default_rng(11)


def band(dur, lo, hi, tilt=0.0):
    n = int(dur * SR)
    f = np.fft.rfftfreq(n, 1 / SR)
    mag = np.exp(-np.clip(lo - f, 0, None) / (lo * 0.3 + 1)) * np.exp(-np.clip(f - hi, 0, None) / (hi * 0.3 + 1)) * np.maximum(f, 20.0) ** -tilt
    x = np.fft.irfft(mag * np.exp(2j * np.pi * rng.random(len(f))), n)
    return x / np.abs(x).max()


def t(dur):
    return np.arange(int(dur * SR)) / SR


def env(dur, attack, decay):
    x = t(dur)
    return np.minimum(x / attack, 1) * np.exp(-np.maximum(x - attack, 0) / decay)


def sweep(dur, f0, f1, speed):
    x = t(dur)
    return np.sin(2 * np.pi * np.cumsum(f1 + (f0 - f1) * np.exp(-x * speed)) / SR)


def add(buf, at, x, gain=1.0):
    i = int(at * SR)
    n = min(len(x), len(buf) - i)
    buf[i:i + n] += x[:n] * gain


def save(name, buf, peak, drive=1.5):
    buf = np.tanh(buf / np.abs(buf).max() * drive) / np.tanh(drive)
    fade = min(len(buf) // 4, int(0.03 * SR))
    buf[-fade:] *= np.linspace(1, 0, fade)
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((buf * peak * 32767).astype("<i2").tobytes())
    print(f"{name}: {len(buf) / SR:.2f}s")


# Frag: a crack, a chest-deep thump, a roar that darkens as it rolls away, and debris coming down.
b = np.zeros(int(3.4 * SR))
add(b, 0, band(0.12, 900, 14000) * env(0.12, 0.0006, 0.018), 1.1)
add(b, 0, sweep(1.2, 120, 34, 16) * env(1.2, 0.002, 0.28), 1.5)
add(b, 0, band(3.0, 40, 1500, 0.35) * env(3.0, 0.003, 0.32), 1.2)
add(b, 0.02, band(3.2, 30, 320, 0.4) * env(3.2, 0.05, 0.85), 0.8)
for _ in range(46):
    at = 0.35 + rng.exponential(0.5)
    if at < 2.9:
        lo = rng.uniform(900, 3500)
        add(b, at, band(0.06, lo, lo * 2.2) * env(0.06, 0.001, 0.010), rng.uniform(0.02, 0.09))
save("S_Frag_Explosion", b, 0.97, 2.6)

# Flashbang: all crack, hardly any bass, with a slap off the walls.
b = np.zeros(int(1.8 * SR))
add(b, 0, band(0.25, 700, 17000) * env(0.25, 0.0004, 0.030), 1.6)
add(b, 0, sweep(0.5, 260, 70, 30) * env(0.5, 0.001, 0.09), 0.9)
add(b, 0, band(1.7, 200, 5000, 0.3) * env(1.7, 0.002, 0.20), 0.7)
for at, g in ((0.085, 0.22), (0.17, 0.13), (0.29, 0.07)):
    add(b, at, band(0.3, 400, 6000) * env(0.3, 0.002, 0.05), g)
save("S_Flash_Bang", b, 0.97, 3.0)

# Ears ringing after a flashbang (2D, only for whoever got it).
x = t(5.0)
ring = (np.sin(2 * np.pi * 5870 * x) + 0.55 * np.sin(2 * np.pi * 5893 * x) + 0.35 * np.sin(2 * np.pi * 3920 * x)) * np.minimum(x / 0.05, 1) * np.exp(-x / 1.7)
save("S_Ear_Ring", ring + 0.5 * band(5.0, 60, 260, 0.3) * np.exp(-x / 0.9), 0.5, 1.0)

# Small parts: the pin, the body bouncing on stone, one second of fuse gone.
b = np.zeros(int(0.42 * SR))
for at, f, g in ((0.0, 3400, 0.7), (0.07, 4700, 0.5), (0.20, 2600, 1.0), (0.215, 5200, 0.6)):
    add(b, at, (np.sin(2 * np.pi * f * t(0.12)) + 0.6 * np.sin(2 * np.pi * f * 1.53 * t(0.12)) + 0.8 * band(0.12, 2000, 9000)) * env(0.12, 0.0005, 0.016), g)
save("S_Grenade_Pin", b, 0.6)
b = np.zeros(int(0.35 * SR))
for f, g, d in ((820, 1.0, 0.030), (1490, 0.7, 0.035), (2710, 0.5, 0.045), (4300, 0.25, 0.03)):
    add(b, 0, np.sin(2 * np.pi * f * t(0.35)) * env(0.35, 0.0004, d), g)
add(b, 0, band(0.05, 300, 5000) * env(0.05, 0.0004, 0.008), 1.2)
save("S_Grenade_Bounce", b, 0.7)
save("S_Grenade_Tick", np.sin(2 * np.pi * 1900 * t(0.07)) * env(0.07, 0.001, 0.014), 0.5, 1.0)
print("done")
