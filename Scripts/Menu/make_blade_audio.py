"""Synthesises the blade's two sounds in Saved/MenuArt. Imported by import_menu_art.py.

  python Scripts/Menu/make_blade_audio.py
"""
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "Mission"))
import audio_kit  # noqa: E402

audio_kit.OUT = os.path.join(HERE, "..", "..", "Saved", "MenuArt")
os.makedirs(audio_kit.OUT, exist_ok=True)
SR = audio_kit.SR


def burst(dur, lo, hi, attack, decay):
    x = np.arange(int(dur * SR)) / SR
    return audio_kit.noise(len(x), lo, hi) * np.minimum(x / attack, 1) * np.exp(-np.maximum(x - attack, 0) / decay)


def mix(dur, *parts):
    buf = np.zeros(int(dur * SR))
    for at, sound, gain in parts:
        i = int(at * SR)
        n = min(len(sound), len(buf) - i)
        buf[i:i + n] += sound[:n] * gain
    buf[-400:] *= np.linspace(1, 0, 400)
    return buf


# The air that the blade pushes away: it rises, peaks when the arm is halfway, and falls.
audio_kit.save("S_Blade_Swing", mix(0.42, (0.0, burst(0.40, 500, 1600, 0.13, 0.06), 0.7), (0.05, burst(0.34, 2200, 6500, 0.09, 0.035), 0.6)), 0.6)

# Cloth and a dull thud, with a short edge on top.
thud = audio_kit.tone(lambda t: 55 + 90 * np.exp(-t * 30), 0.25, lambda t: np.exp(-t / 0.06))
audio_kit.save("S_Blade_Hit", mix(0.40, (0.0, burst(0.08, 1800, 7000, 0.001, 0.012), 0.6), (0.004, thud, 1.0), (0.01, burst(0.35, 250, 1400, 0.004, 0.05), 0.7)), 0.85)
