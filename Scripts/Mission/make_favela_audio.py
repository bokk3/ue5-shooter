"""Synthesises the sounds of mission five (Rocha Velha) in Saved/MissionArt/Audio: the helicopter's rotor, and samba from a radio.

  python Scripts/Mission/make_favela_audio.py

Both are mono and seamless: they come from a place in the level. Import: import_mission_assets.py with NF_MISSION_STEPS=audio.
"""
import numpy as np

from audio_kit import SR, noise, rng, save, tone


def add(buf, at, sound, gain=1.0):
    """Mixes into a loop; what runs over the end comes back at the start."""
    np.add.at(buf, (int(at * SR) + np.arange(len(sound))) % len(buf), sound * gain)


def secs(n):
    return np.arange(n) / SR


# ------------------------------------------------------------------------------------------------------------ rotor
# The slap of each blade, the rush of air between them, and the whine of the turbine on top. 5.5 blades a second, 22 in the loop.
RATE, BLADES = 5.5, 22
n = int(BLADES / RATE * SR)
rotor = np.zeros(n)
phase = secs(n) * RATE % 1.0
rise = np.minimum(1, phase / 0.03)  # no click at the start of a blade
rotor += noise(n, 60, 420) * (0.25 + 0.75 * rise * np.exp(-phase * 5.0)) * 0.9
rotor += noise(n, 500, 2600, 0.5) * (0.15 + 0.5 * rise * np.exp(-phase * 7.0)) * 0.30
for i in range(BLADES):
    k = int(0.11 * SR)
    slap = (noise(k, 40, 260) * 0.8 + np.sin(2 * np.pi * (62 - 90 * secs(k)) * secs(k))) * np.exp(-secs(k) * 34) * np.minimum(1, secs(k) / 0.004)
    add(rotor, i / RATE, slap, 1.25 * rng.uniform(0.88, 1.0))
for f, g in ((1180, 0.030), (2360, 0.018), (3545, 0.010)):  # whole turns in the loop, so the whine has no seam
    whole = round(f * n / SR) * SR / n
    rotor += np.sin(2 * np.pi * whole * secs(n) + 0.7 * np.sin(2 * np.pi * secs(n) * 0.5)) * g
save("S_Mis_Rotor_Loop", rotor, 0.8)

# ------------------------------------------------------------------------------------------------------------ samba
# Eight bars of two beats at 102 a minute: surdo, pandeiro, tamborim, agogô and a small guitar, through a cheap loudspeaker.
BEAT = 60 / 102
STEP = BEAT / 4
BARS = 8
n = int(BARS * 2 * BEAT * SR)
samba = np.zeros(n)


def surdo(low):
    return tone(lambda t: low + 45 * np.exp(-t * 45), 0.55, lambda t: np.exp(-t * 7))


def shake(length, gain):
    k = int(length * SR)
    return noise(k, 3500, 9500) * np.exp(-secs(k) / length * 5) * gain


def wood(f):
    return tone(f, 0.09, lambda t: np.exp(-t * 60)) + tone(f * 2.7, 0.09, lambda t: np.exp(-t * 110)) * 0.5


def bell(f):
    return tone(f, 0.22, lambda t: np.exp(-t * 18)) + tone(f * 2.42, 0.22, lambda t: np.exp(-t * 30)) * 0.4


def string(f, length=0.34):
    """A plucked string: noise that goes round and round and loses its edge."""
    period = int(SR / f)
    line, out = noise(period * 4, 300, 7000)[:period].copy(), np.zeros(int(length * SR))
    for i in range(0, len(out), period):
        part = out[i:i + period]
        part[:] = line[:len(part)]
        line = 0.5 * (line + np.roll(line, 1)) * 0.992
    return out * np.minimum(1, (length - secs(len(out))) / 0.05)


def hz(note):
    return 440 * 2 ** ((note - 69) / 12)


TAMBORIM = (0, 2, 4, 5, 7, 9, 11, 12, 14)          # of the sixteen steps in two bars
CHOP = (0, 3, 6, 8, 10, 13)
CHORDS = ((62, 66, 69, 73), (59, 62, 66, 69), (64, 67, 71, 74), (57, 61, 64, 67))  # D7M Bm7 Em7 A7
for bar in range(BARS):
    at = bar * 2 * BEAT
    add(samba, at, surdo(78), 0.45)
    add(samba, at + BEAT, surdo(58), 1.0)
    for s in range(8):
        add(samba, at + s * STEP, shake(0.07 if s % 4 else 0.13, 1.0), (0.30, 0.13, 0.17, 0.22)[s % 4])
for pair in range(BARS // 2):
    at = pair * 4 * BEAT
    for s in TAMBORIM:
        add(samba, at + s * STEP, wood(620), 0.30 * rng.uniform(0.85, 1.0))
    for s, f in ((0, 880), (3, 1175), (6, 880), (8, 1175), (11, 1175), (14, 880)):
        add(samba, at + s * STEP, bell(f), 0.12)
    for s in CHOP:
        for j, note in enumerate(CHORDS[pair % 4]):
            add(samba, at + s * STEP + j * 0.006, string(hz(note + 12)), 0.22 * rng.uniform(0.85, 1.0))
# The loudspeaker: nothing low, nothing high, and a bit too loud for what it is.
f = np.fft.rfftfreq(n, 1 / SR)
samba = np.fft.irfft(np.fft.rfft(samba) / (1 + (170 / np.maximum(f, 1)) ** 4) / (1 + (f / 5200) ** 4), n)
samba = np.tanh(samba / np.abs(samba).max() * 2.2)
save("S_Mis_Samba_Loop", samba, 0.6)
