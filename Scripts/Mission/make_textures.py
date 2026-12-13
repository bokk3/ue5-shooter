"""Writes the mission's textures to Saved/MissionArt/Textures: leaf litter, bark, camo cloth and the ground mask.

  python Scripts/Mission/make_textures.py      (after make_layout.py: the mask darkens the ground under trees and walls)

T_Mis_GroundMask covers the whole level (world.X0..X1, Y0..Y1): R = trodden path / paving / wet sand blend,
G = occlusion (contact shadow of trees, rocks and houses, so nothing needs real shadows), B = large-scale variation.
"""
import json
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import world as W

ART = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "MissionArt")
OUT = os.path.join(ART, "Textures")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(5)


def save(name, a):
    Image.fromarray(np.clip(a * 255, 0, 255).astype(np.uint8)).save(os.path.join(OUT, name + ".png"))


def tile_noise(n, freq, octaves=5, sx=1, sy=1, seed=0):
    """Tileable fractal noise, 0..1."""
    r = np.random.default_rng(seed)
    out, amp, tot = np.zeros((n, n)), 1.0, 0.0
    for o in range(octaves):
        fx, fy = int(freq * sx * 2 ** o), int(freq * sy * 2 ** o)
        if max(fx, fy) > n // 2:
            break
        g = r.random((fy, fx))
        x, y = np.arange(n) * fx / n, np.arange(n) * fy / n
        xi, yi = x.astype(int), y.astype(int)
        tx, ty = x - xi, (y - yi)[:, None]
        tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
        a = g[yi % fy][:, xi % fx] * (1 - tx) + g[yi % fy][:, (xi + 1) % fx] * tx
        b = g[(yi + 1) % fy][:, xi % fx] * (1 - tx) + g[(yi + 1) % fy][:, (xi + 1) % fx] * tx
        out += amp * (a * (1 - ty) + b * ty)
        tot += amp
        amp *= 0.55
    out /= tot
    return (out - out.min()) / (out.max() - out.min())


def normal_map(h, strength):
    """Height (0..1, tileable) to a DirectX-style normal map, as the favela textures use."""
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength
    n = np.stack([-dx, -dy, np.ones_like(h)], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True) * 0.5 + 0.5


def lerp(a, b, t):
    return np.asarray(a) * (1 - t) + np.asarray(b) * t


N = 1024
# ------------------------------------------------------------------------------------------------------ leaf litter
soil = tile_noise(N, 8, seed=1)
col = lerp([0.10, 0.075, 0.05], [0.20, 0.15, 0.095], soil[..., None])
img = Image.fromarray((col * 255).astype(np.uint8))
hgt = Image.fromarray((soil * 70).astype(np.uint8))
d, dh = ImageDraw.Draw(img), ImageDraw.Draw(hgt)
palette = [(92, 66, 36), (112, 84, 44), (74, 52, 30), (128, 100, 54), (58, 62, 30), (70, 78, 36), (46, 38, 26), (140, 118, 72)]
for i in range(3600):
    x, y = rng.uniform(0, N, 2)
    ln, wd, a = rng.uniform(22, 58), rng.uniform(0.28, 0.5), rng.uniform(0, 6.283)
    t = np.linspace(0, np.pi, 8)
    u = np.concatenate([np.cos(t), -np.cos(t)]) * ln / 2
    v = np.concatenate([np.sin(t) ** 1.3, -np.sin(t) ** 1.3]) * ln * wd / 2
    px, py = u * np.cos(a) - v * np.sin(a), u * np.sin(a) + v * np.cos(a)
    c = np.array(palette[rng.integers(len(palette))]) * rng.uniform(0.55, 1.15) * (0.6 + 0.4 * i / 3600)
    lev = int(70 + 170 * i / 3600)
    for ox in (-N, 0, N):
        for oy in (-N, 0, N):
            if -60 < x + ox < N + 60 and -60 < y + oy < N + 60:
                pts = list(zip(px + x + ox, py + y + oy))
                half = pts[:8]
                d.polygon(pts, tuple(int(k) for k in c))
                d.polygon(half, tuple(int(k * 1.16) for k in c))
                d.line([pts[0], pts[7]], tuple(int(k * 0.62) for k in c), 1)
                dh.polygon(pts, lev)
                dh.polygon(half, min(255, lev + 22))
bc = np.asarray(img).astype(float) / 255
h = np.asarray(hgt.filter(ImageFilter.GaussianBlur(1.3))).astype(float) / 255
save("T_Mis_Litter_BC", bc * (0.72 + 0.5 * h[..., None]))
save("T_Mis_Litter_N", normal_map(h, 5.0))

# -------------------------------------------------------------------------------------------------------------- bark
n1 = tile_noise(N, 4, 6, 5, 1, seed=2)
n2 = tile_noise(N, 6, 5, seed=3)
ridge = np.abs(n1 - 0.5) * 2
h = np.clip(ridge ** 0.6 * 0.85 + n2 * 0.25, 0, 1)
moss = np.clip((tile_noise(N, 3, 5, seed=4) - 0.5) * 4, 0, 1)
bc = lerp([0.07, 0.055, 0.042], [0.30, 0.25, 0.19], h[..., None] ** 1.3)
bc = lerp(bc, lerp([0.05, 0.08, 0.025], [0.16, 0.21, 0.08], h[..., None]), moss[..., None] * 0.75)
save("T_Mis_Bark_BC", bc)
save("T_Mis_Bark_N", normal_map(h, 9.0))

# ------------------------------------------------------------------------------- cloth: R weave height, G wrinkles, B camo
w = np.arange(N)
weave = 0.5 + 0.25 * (np.sin(w * 2 * np.pi / 8)[None] + np.sin(w * 2 * np.pi / 8)[:, None])
wr = tile_noise(N, 5, 4, 1, 2, seed=8)
wr = 1 - np.abs(wr - 0.5) * 2
blob = tile_noise(N, 6, 3, seed=9)
save("T_Mis_Cloth_M", np.stack([weave, wr, blob], -1))
save("T_Mis_Cloth_N", normal_map(wr ** 2 * 0.8 + weave * 0.05, 6.0))

# ------------------------------------------------------------------------------------------------------- ground mask
MW, MH = 2048, 1024
gx, gy = np.meshgrid(W.X0 + (np.arange(MW) + 0.5) * (W.X1 - W.X0) / MW, W.Y0 + (np.arange(MH) + 0.5) * (W.Y1 - W.Y0) / MH)
rough = W.fbm(gx / 160, gy / 160, 3) - 0.5
jungle = 1 - W.smooth(12900, 13700, gx)
dist = W.path_dist(gx, gy) + rough * 190
path = 1 - W.smooth(70, 190, dist)
path = np.maximum(path, 1 - W.smooth(520, 900, np.hypot(gx - W.CAMP_X, gy - W.path_y(W.CAMP_X)) + rough * 500))
path = np.maximum(path, W.river(gx, gy) * 0.9)
path = np.maximum(path, W.smooth(12700, 13500, gx + rough * 500)) * jungle
paved = np.zeros_like(path)
for x0, x1, y0, y1 in W.STREETS:
    e = np.minimum(np.minimum(gx - x0, x1 - gx), np.minimum(gy - y0, y1 - gy))
    paved = np.maximum(paved, W.smooth(-60, 40, e + rough * 90))
paved = np.maximum(paved, W.smooth(23600, 23900, gx) * (1 - W.smooth(25350, 25600, gx + rough * 120)) * (1 - W.smooth(3000, 3300, np.abs(gy))))
paved *= W.smooth(13500, 14000, gx + rough * 700)
paved *= 1 - 0.35 * W.smooth(0.12, 0.3, W.fbm(gx / 300 + 9, gy / 300, 3) - 0.5)
R = np.where(gx < 13500, path, paved)
wet = W.smooth(26300, 26900, gx + rough * 260)
R = np.where(gx > 25700, np.maximum(R, 0), R)
ao = np.ones_like(path)
stamps = json.load(open(os.path.join(ART, "layout.json")))["ao"]
sx, sy = MW / (W.X1 - W.X0), MH / (W.Y1 - W.Y0)
dark = Image.new("L", (MW, MH), 0)
dd = ImageDraw.Draw(dark)
for kind, x, y, a, b, yaw, k in stamps:
    cx, cy = (x - W.X0) * sx, (y - W.Y0) * sy
    if kind == "round":
        dd.ellipse([cx - a * sx, cy - a * sy, cx + a * sx, cy + a * sy], fill=int(255 * k))
    else:
        c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
        dd.polygon([((x + u * c - v * s - W.X0) * sx, (y + u * s + v * c - W.Y0) * sy) for u, v in ((-a, -b), (a, -b), (a, b), (-a, b))], fill=int(255 * k))
ao = 1 - np.asarray(dark.filter(ImageFilter.GaussianBlur(3.2))).astype(float) / 255
# Patchy moonlight under the canopy.
canopy = W.smooth(0.38, 0.62, W.fbm(gx / 420 + 70, gy / 420, 3))
ao *= 1 - jungle * 0.42 * (1 - canopy)
macro = W.fbm(gx / 900 + 33, gy / 900, 4)
save("T_Mis_GroundMask", np.stack([R, ao, np.clip(macro * 0.8 + 0.1, 0, 1), wet], -1)[..., :3])
print("textures written")
