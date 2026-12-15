"""Helpers for the scripts that synthesise the missions' sound: make_audio.py and make_storm_audio.py. Import it, do not run it."""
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
    """One column (1-D) is a mono file: for sounds that come from a spot in the level."""
    buf = buf[:, None] if buf.ndim == 1 else buf
    buf = buf - buf.mean(0)
    buf = np.tanh(buf / np.abs(buf).max() * 1.15) / np.tanh(1.15) * peak
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(buf.shape[1])
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((buf * 32767).astype("<i2").tobytes())
    rms = 20 * np.log10(np.sqrt((buf ** 2).mean()))
    print(f"{name}: {len(buf) / SR:.1f}s, rms {rms:.1f} dB, seam step {np.abs(buf[0] - buf[-1]).max():.4f}")
