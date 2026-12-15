"""Synthesises the storm, the ship and the machinery for the set pieces (FPSMissionSetPieces) in Saved/MissionArt/Audio.

  python Scripts/Mission/make_storm_audio.py

"_Loop" files are seamless. Stereo is background; mono comes from a spot in the level. Import: import_mission_assets.py.
"""
import numpy as np

from audio_kit import SR, noise, put, rng, save, slow, tone


def secs(n):
    return np.arange(n) / SR


def band(x, lo, hi):
    """Soft band-pass (Hz), wraps round."""
    f = np.fft.rfftfreq(len(x), 1 / SR)
    g = 1 / (1 + (lo / np.maximum(f, 1)) ** 4) / (1 + (f / hi) ** 4)
    return np.fft.irfft(np.fft.rfft(x, axis=0) * (g if x.ndim == 1 else g[:, None]), len(x), axis=0)


def ends(x, fade=0.4):
    k = min(int(fade * SR), len(x))
    x = x - x.mean()  # or the fade ends on a step
    x[-k:] *= np.linspace(1, 0, k) ** 2
    return x


def room(x, seconds, amount, lo=120, hi=3500):
    """The echo of a steel compartment."""
    tail = int(seconds * SR)
    x = ends(x, 0.1)
    # Filtered first and faded after: the filter wraps round, and would put a second bang at the end of the echo.
    echo = ends(band(rng.normal(0, 1, tail), lo, hi) * np.exp(-secs(tail) / seconds * 5), seconds * 0.3)
    n = len(x) + tail
    wet = np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(echo, n), n)
    dry = np.concatenate([x, np.zeros(tail)])
    return dry / np.abs(dry).max() + wet / np.abs(wet).max() * amount


def ring(x, modes):
    """Plays x through a piece of metal: modes of (Hz, seconds, gain)."""
    n = len(x) + SR
    X, out = np.fft.rfft(x, n), np.zeros(n)
    for f, d, g in modes:
        t = secs(SR)
        out += np.fft.irfft(X * np.fft.rfft(np.sin(2 * np.pi * f * t) * np.exp(-t / d), n), n) * g
    return out


def hit(modes, body=70, weight=1.0, click=0.6):
    """Steel on steel."""
    n = int(0.04 * SR)
    x = ring(noise(n, 400, 6000) * np.exp(-secs(n) * 180), modes)
    x = x / np.abs(x).max() * click
    thump = tone(lambda t: body + body * 1.2 * np.exp(-t * 40), 0.5, lambda t: np.exp(-t * 11))
    x[:len(thump)] += thump * weight
    return x


def squeal(seconds, rate, modes, seed):
    """Stick and slip: a train of small jerks whose pace wanders, through the same metal."""
    r = np.random.default_rng(seed)
    n = int(seconds * SR)
    t = secs(n) / seconds
    wander = np.interp(t, np.linspace(0, 1, 7), r.uniform(0.65, 1.35, 7))
    phase = np.cumsum(rate * wander) / SR
    x = np.zeros(n)
    at = np.flatnonzero(np.diff(np.floor(phase)) > 0)
    x[at] = r.uniform(0.4, 1.0, len(at))
    env = np.sin(np.pi * t) ** 0.7 * np.interp(t, np.linspace(0, 1, 9), r.uniform(0.25, 1.0, 9))
    y = ring(x * env, modes)
    return y / np.abs(y).max()


# ------------------------------------------------------------------------------------------------ storm on an open deck
T = 40
n = T * SR
b = np.zeros((n, 2))
gust = 0.35 + 0.65 * slow(n, 6, 101)
for c in (0, 1):
    b[:, c] += noise(n, 1800, 9000, 0.25) * 0.30 * (0.65 + 0.35 * gust)             # rain
    b[:, c] += noise(n, 60, 500, 0.8) * 0.55 * gust                                    # wind
    for k, f in enumerate((310, 470, 720)):                                            # wind in the rigging
        howl = band(rng.normal(0, 1, n), f * 0.96, f * 1.04)
        b[:, c] += howl / np.abs(howl).max() * 0.16 / (k + 1) * np.roll(gust, int(SR * k * 0.7)) ** 3
for at, g, p in ((2.0, 1.0, -0.3), (10.8, 0.7, 0.4), (19.1, 1.0, 0.1), (28.9, 0.8, -0.5), (35.2, 0.6, 0.6)):  # seas against the hull
    m = int(4.5 * SR)
    t = secs(m)
    put(b, at, tone(lambda t: 34 + 30 * np.exp(-t * 5), 1.6, lambda t: np.exp(-t * 3) * np.clip(t * 25, 0, 1)), 0.55 * g, p)
    put(b, at + 0.12, noise(m, 250, 5000, 0.45) * np.clip(t * 5, 0, 1) * np.exp(-t * 1.5), 0.50 * g, p)
for _ in range(260):                                                                  # drops on steel
    k = int(0.03 * SR)
    put(b, rng.uniform(0, T), np.sin(2 * np.pi * rng.uniform(900, 3200) * secs(k)) * np.exp(-secs(k) * 160), rng.uniform(0.01, 0.06), rng.uniform(-1, 1))
save("S_Mis_Storm_Loop", b, 0.6)

# ------------------------------------------------------------------------------------------ the same storm from inside
T = 40
n = T * SR
b = np.zeros((n, 2))
swell = 0.4 + 0.6 * slow(n, 4, 111)
t = secs(n)
for c in (0, 1):
    b[:, c] += noise(n, 28, 130, 0.5) * 0.55 * swell
    b[:, c] += noise(n, 200, 800, 0.9) * 0.10 * (0.5 + 0.5 * slow(n, 6, 112 + c))
    for f, g in ((60, 0.030), (120, 0.022), (240, 0.007)):                              # ventilation
        b[:, c] += np.sin(2 * np.pi * f * t + c * 0.8) * g
for at, g in ((2.0, 1.0), (10.8, 0.7), (19.1, 1.0), (28.9, 0.8), (35.2, 0.6)):
    put(b, at, tone(lambda t: 30 + 28 * np.exp(-t * 4), 2.2, lambda t: np.exp(-t * 2.2) * np.clip(t * 12, 0, 1)), 0.7 * g, rng.uniform(-0.4, 0.4))
for i in range(5):                                                                    # far-off groans
    put(b, 4 + i * 7.6 + rng.uniform(-1, 1), band(squeal(1.8, 30, ((95, 0.3, 1), (161, 0.25, 0.7), (270, 0.2, 0.4)), 120 + i), 60, 420), 0.10, rng.uniform(-0.9, 0.9))
save("S_Mis_Hull_Loop", b, 0.5)

# ----------------------------------------------------------------------------------- main engine: six cylinders, 7.9 Hz
T = 16
n = T * SR
b = np.zeros(n)
t = secs(n)
m = int(0.35 * SR)
strength = (1.0, 0.82, 0.95, 0.78, 1.0, 0.88)
knock = band(noise(m, 300, 2600, 0.4), 250, 2600) * np.exp(-secs(m) * 45)
for i in range(126):
    g = strength[i % 6] * rng.uniform(0.96, 1.04)
    at = i * T / 126
    i0 = (int(at * SR) + np.arange(m)) % n
    b[i0] += tone(lambda t, k=i: 46 + (k % 6) * 1.5 + 60 * np.exp(-t * 45), 0.35, lambda t: np.exp(-t * 12))[:m] * 0.8 * g
    b[i0] += knock * 0.30 * g
    valve = (int((at + 0.061) * SR) + np.arange(m)) % n
    b[valve] += np.roll(knock, 40) * 0.10
b += noise(n, 80, 500, 0.8) * 0.16
for f, g in ((1468, 0.020), (2203, 0.010), (734, 0.012)):                              # turbocharger
    b += np.sin(2 * np.pi * round(f * T) / T * t + 2.5 * np.sin(2 * np.pi * 2 / T * t)) * g
save("S_Mis_Engine_Loop", b, 0.7)

# ------------------------------------------------------------------------------------------------------- general alarm
T = 2.4
n = int(T * SR)
t = secs(n)
on = np.clip(np.minimum((t % 1.2) * 60, (0.85 - (t % 1.2)) * 40), 0, 1)
pitch = np.where(t % 2.4 < 1.2, 560.0, 440.0)
ph = 2 * np.pi * np.cumsum(pitch) / SR
horn = sum(np.sin(ph * h) / h ** 0.9 for h in range(1, 12))
b = np.tanh(band(horn, 350, 2600) * 0.9) * on
save("S_Mis_Alarm_Loop", b, 0.5)

# ------------------------------------------------------------------------------------------------------- escaping steam
T = 12
n = T * SR
b = noise(n, 1500, 9500, -0.1) * (0.75 + 0.25 * slow(n, 30, 131)) + noise(n, 150, 900, 0.5) * 0.35 * (0.5 + 0.5 * slow(n, 14, 132))
save("S_Mis_Steam_Loop", b, 0.5)

# ------------------------------------------------------------------------------------------------------- water pouring in
T = 16
n = T * SR
b = noise(n, 250, 3800, 0.45) * (0.7 + 0.3 * slow(n, 20, 141))
for _ in range(420):                                                                  # bubbles
    d = rng.uniform(0.02, 0.07)
    f = rng.uniform(260, 1100)
    x = tone(lambda t, f=f: f * (1 + 4 * t), d, lambda t, d=d: np.sin(np.pi * t / d) ** 2)
    i0 = (int(rng.uniform(0, T) * SR) + np.arange(len(x))) % n
    b[i0] += x * rng.uniform(0.05, 0.22)
save("S_Mis_Flood_Loop", b, 0.5)

# -------------------------------------------------------------------------------------------------------------- thunder
for v, (length, crack) in enumerate(((6.5, 1.0), (7.5, 0.45), (8.5, 0.15))):
    n = int(length * SR)
    t = secs(n)
    r = np.random.default_rng(150 + v)
    roll = sum(np.exp(-np.maximum(t - at, 0) * r.uniform(1.0, 2.2)) * np.clip((t - at) * r.uniform(6, 20), 0, 1) * r.uniform(0.3, 1.0)
               for at in np.sort(r.uniform(0.05, length * 0.55, 9)))
    out = np.zeros((n, 2))
    for c in (0, 1):
        out[:, c] = noise(n, 22, 130, 0.3) * roll * 0.9 + noise(n, 130, 700, 0.7) * roll * 0.35
        tear = noise(n, 300, 7000, 0.35) * np.exp(-t * 7) * (0.4 + 0.6 * np.abs(band(r.normal(0, 1, n), 10, 45)) / 0.06).clip(0, 1.6)
        out[:, c] += tear * crack * 1.1
        out[:, c] = ends(out[:, c], 1.5)
    save(f"S_Mis_Thunder_{v}", out, 0.8)

# ------------------------------------------------------------------------------------------------------- the hull creaks
HULL = ((88, 0.35, 1.0), (147, 0.30, 0.8), (233, 0.22, 0.6), (391, 0.15, 0.35), (702, 0.08, 0.18))
for v, (length, rate) in enumerate(((2.2, 24), (1.5, 38), (3.0, 17), (1.1, 55))):
    detune = 1 + 0.13 * (v - 1.5)
    x = squeal(length, rate, tuple((f * detune, d, g) for f, d, g in HULL), 160 + v)
    save(f"S_Mis_Creak_{v}", ends(room(x, 1.2, 0.5, 60, 1800)), 0.6)

# --------------------------------------------------------------------------------------------- watertight door and levers
DOOR = ((118, 0.22, 1.0), (203, 0.20, 0.8), (347, 0.16, 0.7), (611, 0.10, 0.5), (1130, 0.06, 0.35), (1890, 0.03, 0.2))
SMALL = ((420, 0.06, 1.0), (910, 0.05, 0.8), (1730, 0.035, 0.6), (2950, 0.02, 0.4))


def mix(length, *parts):
    out = np.zeros(int(length * SR))
    for at, x, g in parts:
        i = int(at * SR)
        x = x[:len(out) - i]
        out[i:i + len(x)] += x / np.abs(x).max() * g
    return out


groan = squeal(1.3, 46, tuple((f * 1.9, d * 0.7, g) for f, d, g in HULL), 171)
save("S_Mis_Door_Open", ends(room(mix(2.2, (0.0, hit(SMALL, 130, 0.5), 0.7), (0.16, hit(SMALL, 110, 0.6), 0.9), (0.35, groan, 0.45)), 1.1, 0.35)), 0.7)
save("S_Mis_Door_Close", ends(room(mix(2.4, (0.0, groan, 0.30), (1.15, hit(DOOR, 62, 1.5), 1.0), (1.55, hit(SMALL, 120, 0.5), 0.45)), 1.8, 0.55)), 0.85)
turns = [(0.1 + i * 0.75, squeal(0.6, 120 + 12 * i, ((980, 0.04, 1), (1510, 0.03, 0.7), (2380, 0.02, 0.5)), 180 + i), 0.5 + 0.1 * i) for i in range(4)]
save("S_Mis_Valve", ends(room(mix(3.3, *turns, (3.0, hit(SMALL, 140, 0.4), 0.8)), 1.0, 0.35)), 0.6)
down = tone(lambda t: 118 * np.exp(-t * 0.9) + 14, 3.2, lambda t: np.exp(-t * 1.0) * np.clip(t * 50, 0, 1))
down = np.tanh(down * 2.2) * 0.5
save("S_Mis_Breaker", ends(room(mix(3.4, (0.0, hit(DOOR, 85, 1.0, 1.0), 1.0), (0.05, down, 0.45)), 1.4, 0.45)), 0.85)
