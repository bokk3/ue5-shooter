"""Pictures for the single-player screen: one poster per mission, and bright, cropped icons of every weapon.

Runs in plain Python (numpy, Pillow), not in Unreal:
    python Scripts/Menu/make_menu_art.py <output folder> [1..8 | icons]
Then import_menu_art.py puts them in /Game/NobleFermi/Menu.
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

W, H, S = 1280, 720, 2          # S: drawn larger, then scaled down for clean edges
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


# --- building blocks -------------------------------------------------------------------------------------------------

def sky(stops):
    """Vertical gradient: [(height 0..1, (r, g, b)), ...]"""
    y = np.linspace(0, 1, H)
    rows = np.stack([np.interp(y, [s[0] for s in stops], [s[1][c] for s in stops]) for c in range(3)], 1)
    return np.repeat(rows[:, None, :], W, 1).astype(np.float32)


def noise(seed, scale, octaves=5, stretch=1.0):
    rng = np.random.default_rng(seed)
    out, total = np.zeros((H, W), np.float32), 0.0
    for o in range(octaves):
        gx, gy = max(2, int(W / scale * 2 ** o / stretch)), max(2, int(H / scale * 2 ** o))
        grid = Image.fromarray((rng.random((gy, gx)) * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)
        out += np.asarray(grid, np.float32) / 255 * 0.5 ** o
        total += 0.5 ** o
    return out / total


def glow(img, x, y, radius, color, strength=1.0, power=2.0, squash=1.0):
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    d = np.sqrt((xx - x) ** 2 + ((yy - y) / squash) ** 2) / radius
    return img + (1.0 / (1.0 + d * 4) ** power)[..., None] * np.array(color, np.float32) * strength


class Pen:
    def __init__(self, image):
        self.d = ImageDraw.Draw(image)

    def poly(self, pts, v=255):
        self.d.polygon([(x * S, y * S) for x, y in pts], fill=v)

    def box(self, x0, y0, x1, y1, v=255):
        self.d.rectangle([min(x0, x1) * S, min(y0, y1) * S, max(x0, x1) * S, max(y0, y1) * S], fill=v)

    def line(self, pts, w=2, v=255):
        self.d.line([(x * S, y * S) for x, y in pts], fill=v, width=max(1, int(w * S)), joint="curve")

    def disc(self, x, y, r, v=255, ry=None):
        ry = ry or r
        self.d.ellipse([(x - r) * S, (y - ry) * S, (x + r) * S, (y + ry) * S], fill=v)


def shape(draw_fn, blur=0.0):
    """Mask 0..1 of what draw_fn paints."""
    m = Image.new("L", (W * S, H * S), 0)
    draw_fn(Pen(m))
    m = m.resize((W, H), Image.LANCZOS)
    if blur:
        m = m.filter(ImageFilter.GaussianBlur(blur))
    return np.asarray(m, np.float32)[..., None] / 255


def paint(img, mask, color, rim=None, rim_shift=(0, 2), rim_strength=0.8):
    """Fills a mask. rim lights the edge on the side the light comes from: rim_shift (2, 2) is from the top left."""
    out = img * (1 - mask) + np.array(color, np.float32) * mask
    if rim is not None:
        moved = np.roll(mask, (rim_shift[1], rim_shift[0]), (0, 1))
        out += np.clip(mask - moved, 0, 1) * np.array(rim, np.float32) * rim_strength
    return out


def ridge(seed, base, amp, rough=0.55, steps=9):
    """A mountain line across the picture."""
    rng = np.random.default_rng(seed)
    pts = np.array([base + rng.normal() * amp * 0.3, base + rng.normal() * amp * 0.3])
    a = amp
    for _ in range(steps):
        mid = (pts[:-1] + pts[1:]) / 2 + rng.normal(size=len(pts) - 1) * a * 0.5
        new = np.empty(len(pts) * 2 - 1)
        new[0::2], new[1::2] = pts, mid
        pts, a = new, a * rough
    return list(zip(np.linspace(0, W, len(pts)), pts))


def land(line):
    return lambda p: p.poly([(0, H)] + list(line) + [(W, H)])


def swell(base, tall, long, phase=0.0):
    xs = np.linspace(0, W, 90)
    return land([(x, base + tall * np.sin(x / long + phase) + tall * 0.4 * np.sin(x / (long * 0.33))) for x in xs])


def fog(img, y, spread, color, amount, seed=3, scale=420):
    yy = np.arange(H, dtype=np.float32)[:, None]
    band = np.exp(-((yy - y) / spread) ** 2) * (0.45 + 0.9 * noise(seed, scale, 4, 2.5))
    a = np.clip(band * amount, 0, 1)[..., None]
    return img * (1 - a) + np.array(color, np.float32) * a


def rain(img, seed, count, color, length=34, slant=0.28, strength=0.35):
    rng = np.random.default_rng(seed)

    def draw(p):
        for _ in range(count):
            x, y, k = rng.uniform(-60, W + 60), rng.uniform(-40, H), rng.uniform(0.4, 1.0)
            p.line([(x, y), (x - length * slant * k, y + length * k)], 0.9, int(255 * k))
    return img + shape(draw, 0.4) * np.array(color, np.float32) * strength


def water(img, y0, color, glint, seed, light_x, light_w=160, strength=0.5):
    """Sea from y0 down: mirrors what is above, with long glints under the light."""
    out = img.copy()
    n = H - y0
    src = np.clip(y0 - 1 - (np.arange(n) * 0.85).astype(int), 0, H - 1)
    depth = np.linspace(0, 1, n)[:, None, None]
    mirror = Image.fromarray((np.clip(img[src], 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.BoxBlur(5))
    out[y0:] = np.asarray(mirror, np.float32) / 255 * (0.5 - 0.3 * depth) + np.array(color, np.float32) * (0.55 + 0.35 * depth)
    lines = np.clip((noise(seed, 90, 4, 9.0)[y0:] - 0.54) * 9, 0, 1)
    wide = light_w * (0.5 + 1.8 * np.linspace(0, 1, n)[:, None])
    fall = np.exp(-((np.arange(W)[None, :] - light_x) / wide) ** 2) + 0.06
    out[y0:] += (lines * fall)[..., None] * np.array(glint, np.float32) * strength
    return out


def palm(p, x, y, h, lean=0.1, seed=0, size=1.0):
    rng = np.random.default_rng(seed)
    top = (x + lean * h, y - h)
    p.line([(x, y), (x + lean * h * 0.35, y - h * 0.55), top], 5 * size)
    for k in range(11):
        a = -np.pi * (0.02 + 0.96 * k / 10) + rng.normal() * 0.08
        length = h * (0.36 + rng.uniform(0, 0.1))
        tip = (top[0] + np.cos(a) * length, top[1] + np.sin(a) * length * 0.55 + length * 0.42)
        bend = (top[0] + np.cos(a) * length * 0.55, top[1] + np.sin(a) * length * 0.62)
        for t in np.linspace(0.06, 1.0, 46):
            q = [(1 - t) ** 2 * top[i] + 2 * (1 - t) * t * bend[i] + t * t * tip[i] for i in (0, 1)]
            p.line([q, (q[0] - np.cos(a) * 2 + rng.normal() * 2, q[1] + (1.1 - t) * length * 0.20 * rng.uniform(0.7, 1.1) + 3)], 2.2 * size)
        p.line([top, bend, tip], 2.6 * size)


def leaves(p, side, seed, reach=360, count=26):
    """Big dark leaves in front of the lens."""
    rng = np.random.default_rng(seed)
    for _ in range(count):
        x0, y0 = (0 if side < 0 else W) + side * rng.uniform(0, 40), rng.uniform(H * 0.25, H * 1.05)
        a, length = rng.uniform(-1.0, 0.5), rng.uniform(0.35, 1.0) * reach
        dx, dy = -side * np.cos(a), np.sin(a)
        w = length * rng.uniform(0.07, 0.13)
        pts, back = [], []
        for t in np.linspace(0, 1, 12):
            cx, cy = x0 + dx * length * t, y0 + dy * length * t + t * t * length * 0.25
            half = w * np.sin(np.pi * min(1, t * 0.92 + 0.06))
            pts.append((cx - dy * half, cy + dx * half))
            back.append((cx + dy * half, cy - dx * half))
        p.poly(pts + back[::-1])


def shacks(p, seed, x0, x1, base_fn, rows, size, holes):
    """Stacked brick houses on a slope; holes collects where the windows are."""
    rng = np.random.default_rng(seed)
    for row in range(rows):
        x = x0 - rng.uniform(0, size)
        while x < x1:
            w, h = size * rng.uniform(0.75, 1.4), size * rng.uniform(0.7, 1.15)
            y = base_fn(x) + row * size * 0.75 + rng.uniform(-6, 6)
            p.box(x, y - h, x + w, y + size * 2)
            if rng.random() < 0.5:
                p.poly([(x - 4, y - h), (x + w + 4, y - h - size * 0.12), (x + w + 4, y - h + 3), (x - 4, y - h + 4)])
            if rng.random() < 0.35:
                p.box(x + w * 0.2, y - h - size * 0.3, x + w * 0.5, y - h)          # water tank
            if rng.random() < 0.3:
                p.line([(x + w * 0.8, y - h), (x + w * 0.8, y - h - size * 0.55)], 1.4)
            if rng.random() < 0.55:
                holes.append((x + w * rng.uniform(0.2, 0.65), y - h * rng.uniform(0.45, 0.75), size * 0.17, size * 0.2))
            x += w * rng.uniform(0.85, 1.05)


def person(p, x, y, h, gun=True, flip=1):
    """The operator seen from behind, standing on y."""
    u = h / 100.0

    def f(pts):
        return [(x + flip * a * u, y - b * u) for a, b in pts]
    p.poly(f([(-13, 0), (-4, 0), (-2, 46), (2, 46), (5, 0), (14, 0), (11, 48), (13, 78), (7, 84), (-7, 84), (-13, 78), (-11, 48)]))
    p.disc(x, y - 92 * u, 7.2 * u, ry=8.2 * u)
    p.poly(f([(11, 78), (18, 62), (14, 48), (9, 50), (12, 62), (7, 76)]))
    p.poly(f([(-11, 78), (-18, 62), (-12, 48), (-8, 51), (-12, 62), (-7, 76)]))
    if gun:
        p.poly(f([(8, 46), (36, 30), (38, 33), (22, 45), (14, 54)]))
        p.poly(f([(20, 40), (24, 28), (27, 29), (25, 40)]))


def finish(img, seed, tint=(1, 1, 1), contrast=1.08):
    img = 1 - np.exp(-np.clip(img, 0, 4) * 1.35)                                   # soft shoulder for the lights
    halo = Image.fromarray((np.clip((img - 0.62) * 2.2, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(22))
    img = img + np.asarray(halo, np.float32) / 255 * 0.45
    img = ((img - 0.4) * contrast + 0.4) * np.array(tint, np.float32)
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    d = np.sqrt(((xx - W / 2) / (W * 0.72)) ** 2 + ((yy - H / 2) / (H * 0.78)) ** 2)
    img *= np.clip(1.12 - d ** 2.4 * 0.55, 0, 1.05)[..., None]
    img += np.random.default_rng(seed).normal(size=(H, W, 1)) * 0.013
    return Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8))


# --- the eight missions ----------------------------------------------------------------------------------------------

def mare_escura():
    img = sky([(0, (0.004, 0.018, 0.035)), (0.45, (0.012, 0.07, 0.09)), (0.7, (0.03, 0.14, 0.14)), (1, (0.01, 0.04, 0.05))])
    stars = np.random.default_rng(1).random((H, W)) > 0.9993
    img += stars[..., None] * 0.6 * np.linspace(1, 0, H)[:, None, None]
    img = glow(img, 905, 175, 240, (0.45, 0.85, 0.85), 0.75)
    img = paint(img, shape(lambda p: p.disc(905, 175, 44)), (0.95, 1.25, 1.15))
    img = img * (1 - 0.25 * noise(4, 300, 5, 3)[..., None])
    img = paint(img, shape(land(ridge(11, 380, 120))), (0.012, 0.07, 0.08))
    img = fog(img, 430, 70, (0.05, 0.2, 0.2), 0.6, 8)
    lights = []
    houses = shape(lambda p: shacks(p, 5, 480, W, lambda x: 520 - 190 * np.exp(-((x - 900) / 330) ** 2), 4, 46, lights))
    img = paint(img, houses, (0.008, 0.035, 0.045), (0.1, 0.35, 0.35), (2, 2), 0.5)
    rng = np.random.default_rng(6)
    for x, y, w, h in lights:
        if x < W and y < 600:
            img = paint(img, shape(lambda p: p.box(x, y, x + w, y + h)), (1.5, 0.85, 0.3) if rng.random() < 0.8 else (0.4, 1.1, 1.1))
    img = paint(img, shape(lambda p: [p.line([(900, 330), (900, 110)], 3), p.line([(884, 330), (900, 130), (916, 330)], 1.6)]), (0.005, 0.02, 0.03))
    img = glow(img, 900, 108, 90, (1.6, 0.1, 0.05), 1.1, 2.2)
    img = fog(img, 560, 60, (0.04, 0.17, 0.16), 0.75, 9)
    img = paint(img, shape(land(ridge(21, 610, 46, 0.7))), (0.004, 0.018, 0.022))
    img = paint(img, shape(lambda p: [palm(p, 150, 640, 420, 0.12, 3, 1.5), palm(p, 330, 660, 300, -0.1, 4, 1.2), palm(p, 1200, 660, 330, -0.14, 5, 1.3)]), (0.003, 0.014, 0.018))
    img = paint(img, shape(lambda p: person(p, 560, 668, 190)), (0.002, 0.008, 0.010), (0.25, 0.7, 0.7), (-2, 2), 0.55)
    img = paint(img, shape(lambda p: [leaves(p, -1, 7, 330), leaves(p, 1, 8, 300)], 2.0), (0.002, 0.009, 0.011))
    return finish(img, 1)


def carga_negra():
    img = sky([(0, (0.012, 0.016, 0.03)), (0.5, (0.04, 0.06, 0.1)), (0.72, (0.07, 0.1, 0.15)), (1, (0.02, 0.03, 0.05))])
    img *= (0.35 + 1.5 * noise(31, 380, 6, 2.0) ** 1.6)[..., None]
    img = glow(img, 260, 120, 520, (0.45, 0.6, 1.0), 0.8, 2.2)

    def bolt(p):
        rng = np.random.default_rng(13)
        x, y, pts = 250, 0, []
        while y < 430:
            pts.append((x, y))
            x, y = x + rng.normal() * 24, y + rng.uniform(14, 34)
            if rng.random() < 0.3:
                p.line([(x, y), (x + rng.normal() * 60, y + 50), (x + rng.normal() * 90, y + 95)], 1.1, 150)
        p.line(pts, 3)
    img += shape(bolt) * np.array((1.6, 1.9, 2.6), np.float32)
    img += shape(bolt, 9) * np.array((0.8, 1.0, 1.8), np.float32)
    img = water(img, 520, (0.012, 0.022, 0.035), (0.5, 0.65, 0.9), 15, 300, 300)

    def ship(p):
        p.poly([(380, 420), (1290, 372), (1290, 640), (500, 612), (440, 520)])
        p.poly([(1010, 388), (1010, 180), (1230, 170), (1230, 376)])
        p.box(1050, 132, 1200, 182)
        p.poly([(985, 205), (1255, 192), (1255, 205), (985, 218)])
        p.line([(1120, 132), (1120, 58)], 3)
        p.line([(1085, 86), (1155, 83)], 2)
        rng = np.random.default_rng(5)
        for x in range(470, 985, 84):
            for k in range(rng.integers(1, 4)):
                top = 418 - (x - 380) * 0.053
                p.box(x, top - 42 * (k + 1), x + 80, top - 42 * k - 2)
        p.line([(452, 418), (452, 330)], 3)
    img = paint(img, shape(ship), (0.006, 0.010, 0.017), (0.35, 0.5, 0.85), (2, 2), 0.7)
    rng = np.random.default_rng(16)
    for k in range(16):
        x, y = 1030 + (k % 8) * 24, 230 + (k // 8) * 48
        if rng.random() < 0.7:
            img = paint(img, shape(lambda p: p.box(x, y, x + 12, y + 9)), (1.5, 1.0, 0.45))
    beam = shape(lambda p: p.poly([(1120, 140), (560, 330), (640, 420)]), 26)
    img = img + beam * np.array((0.8, 0.85, 0.75), np.float32) * 0.16
    img = glow(img, 1120, 140, 80, (1.6, 1.5, 1.2), 1.2)
    img = glow(img, 760, 470, 190, (0.0, 0.9, 1.4), 0.75, 2.4)
    img = glow(img, 452, 330, 60, (1.5, 0.12, 0.08), 0.9)
    img = paint(img, shape(swell(606, 26, 120, 0.7)), (0.008, 0.016, 0.026), (0.5, 0.65, 0.95), (0, 3), 0.5)

    def rib(p):
        p.poly([(150, 600), (392, 590), (440, 566), (420, 622), (380, 644), (170, 640)])
        for x, h in ((215, 84), (275, 92), (335, 86)):
            person(p, x, 612, h)
    img = paint(img, shape(rib), (0.002, 0.005, 0.009), (0.5, 0.7, 1.1), (2, 2), 0.7)
    return finish(rain(img, 17, 1500, (0.55, 0.7, 1.0), 44, 0.42, 0.4), 2)


def baia_brava():
    img = sky([(0, (0.5, 0.58, 0.6)), (0.45, (0.72, 0.78, 0.76)), (0.62, (0.86, 0.86, 0.78)), (1, (0.5, 0.54, 0.52))]) * 0.62
    img = glow(img, 860, 300, 520, (1.0, 0.85, 0.6), 0.5, 1.8)
    img = paint(img, shape(land(ridge(41, 330, 90)), 5), (0.40, 0.47, 0.48))
    img = fog(img, 370, 90, (0.60, 0.65, 0.63), 1.1, 42)

    def wreck(p):
        p.poly([(640, 470), (690, 352), (1060, 300), (1150, 330), (1085, 470)])
        p.poly([(930, 318), (955, 215), (1035, 205), (1050, 303)])
        p.line([(800, 336), (842, 130)], 4)
        p.line([(842, 130), (1000, 210)], 1.3)
        p.line([(842, 130), (705, 350)], 1.3)
        p.line([(765, 190), (900, 175)], 3)
    img = paint(img, shape(wreck, 1.6), (0.20, 0.25, 0.26))
    img = fog(img, 440, 60, (0.62, 0.66, 0.63), 1.0, 43)
    img = water(img, 462, (0.30, 0.35, 0.35), (0.9, 0.9, 0.82), 44, 860, 380, 0.35)
    img = fog(img, 466, 34, (0.50, 0.54, 0.52), 0.9, 45)
    img = paint(img, shape(land([(x, 560 + 18 * np.sin(x / 190) + x * 0.035) for x in np.linspace(0, W, 60)]), 1.2), (0.24, 0.235, 0.205), (0.8, 0.8, 0.7), (0, 2), 0.35)
    for x, y, h in ((1010, 606, 78), (1150, 618, 86), (900, 592, 66)):
        beam = shape(lambda p: p.poly([(x - 12, y - h * 0.62), (x - 330, y - h * 0.62 - 70), (x - 340, y + 50)]), 12)
        img = img + beam * np.array((0.75, 0.72, 0.5), np.float32) * 0.34
        img = paint(img, shape(lambda p: person(p, x, y, h, flip=-1), 0.8), (0.13, 0.155, 0.155))
        img = glow(img, x - 12, y - h * 0.62, 40, (1.7, 1.6, 1.2), 1.2)

    def boat(p):
        p.poly([(70, 640), (40, 560), (120, 520), (330, 530), (420, 585), (330, 655)])
        p.line([(150, 525), (135, 470), (265, 474), (300, 530)], 5)
    img = paint(img, shape(boat), (0.07, 0.075, 0.07), (0.75, 0.75, 0.66), (-2, 2), 0.5)
    img = paint(img, shape(lambda p: p.poly([(62, 590), (408, 590), (385, 606), (66, 608)])), (0.36, 0.13, 0.05))
    img = paint(img, shape(lambda p: person(p, 545, 690, 150, False)), (0.035, 0.042, 0.042), (0.7, 0.7, 0.62), (-2, 2), 0.5)
    img = glow(img, 545, 590, 85, (0.0, 0.9, 1.3), 0.85, 2.3)
    img = paint(img, shape(lambda p: [p.line([(x - 11, y + 5), (x, y), (x + 11, y + 4)], 2) for x, y in ((420, 170), (470, 205), (350, 235), (520, 150))]), (0.2, 0.24, 0.25))
    return finish(img, 3, (0.98, 1.0, 0.99))


def ferro_velho():
    img = sky([(0, (0.20, 0.23, 0.26)), (0.5, (0.40, 0.43, 0.45)), (0.75, (0.52, 0.52, 0.49)), (1, (0.2, 0.2, 0.2))])
    img *= (0.55 + 0.85 * noise(51, 420, 6, 2.5))[..., None]

    def crane(p, x, s, y):
        p.line([(x, y), (x + 30 * s, y - 330 * s)], 8 * s)
        p.line([(x + 130 * s, y), (x + 112 * s, y - 330 * s)], 8 * s)
        p.line([(x + 14 * s, y - 150 * s), (x + 122 * s, y - 150 * s)], 6 * s)
        p.line([(x + 14 * s, y - 150 * s), (x + 112 * s, y - 330 * s)], 3 * s)
        p.box(x - 250 * s, y - 345 * s, x + 230 * s, y - 326 * s)
        p.line([(x + 70 * s, y - 345 * s), (x + 78 * s, y - 455 * s)], 8 * s)
        p.line([(x + 78 * s, y - 455 * s), (x - 240 * s, y - 345 * s)], 2 * s)
        p.line([(x + 78 * s, y - 455 * s), (x + 225 * s, y - 345 * s)], 2 * s)
        p.box(x - 130 * s, y - 326 * s, x - 90 * s, y - 300 * s)
    img = paint(img, shape(lambda p: [crane(p, 180, 0.62, 500), crane(p, 980, 0.6, 500)], 1.5), (0.25, 0.27, 0.285))
    img = fog(img, 470, 70, (0.45, 0.46, 0.45), 0.8, 52)
    img = paint(img, shape(lambda p: crane(p, 640, 1.06, 600)), (0.085, 0.092, 0.098), (0.5, 0.5, 0.48), (2, 2), 0.35)
    img = paint(img, shape(lambda p: [p.line([(524, 254), (524, 330)], 1.6), p.line([(550, 254), (550, 330)], 1.6)]), (0.06, 0.06, 0.06))
    colours = ((0.42, 0.10, 0.05), (0.08, 0.17, 0.24), (0.36, 0.22, 0.06), (0.12, 0.17, 0.12), (0.22, 0.22, 0.21), (0.30, 0.08, 0.05))
    rng = np.random.default_rng(53)

    def container(img, x, y, w, h, c, shade=1.0):
        img = paint(img, shape(lambda p: p.box(x, y, x + w, y + h)), np.array(c) * shade, (0.55, 0.55, 0.5), (0, 2), 0.35)
        return img * (1 - shape(lambda p: [p.line([(xx, y + 4), (xx, y + h - 4)], 1.6) for xx in np.arange(x + 7, x + w - 3, 9)]) * 0.35)
    img = container(img, 460, 330, 156, 58, (0.5, 0.12, 0.05))
    for stack_x, levels in ((-30, 5), (136, 4), (850, 2), (1010, 4), (1176, 5)):
        for k in range(levels):
            img = container(img, stack_x + rng.uniform(-5, 5), 604 - 64 * (k + 1), 160, 62, colours[rng.integers(6)], rng.uniform(0.5, 0.85))
    img = glow(img, 730, 560, 420, (1.2, 0.5, 0.15), 0.35, 2.0, 0.6)
    img = paint(img, shape(lambda p: p.box(0, 604, W, H)), (0.085, 0.088, 0.09))
    img[604:] += (np.clip(noise(54, 120, 4, 7)[604:] - 0.52, 0, 1) * 1.6)[..., None] * np.array((0.6, 0.62, 0.62), np.float32)

    def fence(p):
        for x in range(-400, 1700, 17):
            p.line([(x, 720), (x + 190, 530)], 0.9, 190)
            p.line([(x + 190, 720), (x, 530)], 0.9, 190)
        for x in range(60, W, 290):
            p.line([(x, 720), (x, 505), (x + 22, 482)], 6)
        for dy in (0, 10, 20):
            p.line([(0, 484 + dy), (W, 484 + dy)], 1.2)
    hole = shape(lambda p: p.poly([(560, 720), (590, 560), (690, 525), (790, 575), (815, 720)]))
    img = paint(img, shape(fence) * (1 - hole), (0.025, 0.027, 0.029))
    img = paint(img, shape(lambda p: person(p, 690, 700, 176)), (0.014, 0.015, 0.016), (0.75, 0.55, 0.35), (-2, 2), 0.45)
    return finish(img, 4, (1.0, 0.99, 0.95))


def rocha_velha():
    img = sky([(0, (0.10, 0.36, 0.62)), (0.45, (0.30, 0.58, 0.74)), (0.75, (0.75, 0.78, 0.68)), (1, (0.7, 0.6, 0.45))]) * 0.95
    img = glow(img, 250, 70, 620, (1.5, 1.2, 0.8), 0.95, 1.7)
    img += (np.clip(noise(61, 360, 6, 2.5) - 0.54, 0, 1) * 3)[..., None] * np.linspace(0.5, 0.0, H)[:, None, None]
    img = paint(img, shape(land([(0, 420), (190, 330), (330, 120), (420, 80), (520, 170), (640, 350), (900, 400), (W, 360)]), 2), (0.20, 0.33, 0.36))
    img = fog(img, 430, 70, (0.62, 0.66, 0.60), 0.6, 62)
    rng = np.random.default_rng(63)
    walls = ((0.62, 0.30, 0.17), (0.72, 0.55, 0.32), (0.28, 0.50, 0.56), (0.66, 0.40, 0.30), (0.75, 0.68, 0.55), (0.50, 0.24, 0.15), (0.35, 0.46, 0.30))
    for row in range(8):
        size, x = 44 + row * 7, 250 - row * 35
        while x < W + 20:
            w, h = size * rng.uniform(0.8, 1.4), size * rng.uniform(0.8, 1.2)
            y = 500 - 330 * np.exp(-((x - 930) / 360) ** 2) + row * size * 0.72 + rng.uniform(-7, 7)
            c = np.array(walls[rng.integers(7)]) * (0.62 + 0.05 * row)
            img = paint(img, shape(lambda p: p.box(x, y - h, x + w, y + size * 1.6)), c, (0.9, 0.7, 0.45), (2, 2), 0.35)
            img = paint(img, shape(lambda p: p.box(x + w * 0.72, y - h, x + w, y + size * 1.6)), c * 0.45)
            img = paint(img, shape(lambda p: p.box(x + w * 0.2, y - h * 0.7, x + w * 0.45, y - h * 0.32)), (0.05, 0.05, 0.055))
            if rng.random() < 0.3:
                img = paint(img, shape(lambda p: [p.box(x + w * 0.1, y - h - size * 0.36, x + w * 0.5, y - h), p.disc(x + w * 0.3, y - h - size * 0.36, w * 0.2, ry=4)]), (0.05, 0.22, 0.48), (0.7, 0.8, 0.9), (2, 2), 0.4)
            x += w * rng.uniform(0.9, 1.05)
    for x0, y0, x1, y1 in ((330, 440, 640, 400), (610, 520, 900, 560)):
        img = paint(img, shape(lambda p: p.line([(x0, y0), ((x0 + x1) / 2, max(y0, y1) + 14), (x1, y1)], 1.4)), (0.05, 0.05, 0.05))
        for t in np.linspace(0.12, 0.88, 7):
            cx, cy = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t + 18 * np.sin(np.pi * t)
            img = paint(img, shape(lambda p: p.box(cx - 10, cy, cx + 10, cy + 27)), ((0.9, 0.9, 0.86), (0.75, 0.16, 0.1), (0.1, 0.4, 0.6), (0.85, 0.65, 0.1))[rng.integers(4)])

    def heli(p):
        p.poly([(330, 190), (352, 168), (430, 166), (470, 182), (590, 180), (592, 188), (470, 206), (440, 222), (352, 220)])
        p.poly([(580, 184), (604, 148), (612, 150), (596, 190)])
        p.line([(230, 158), (560, 150)], 2.4)
        p.line([(400, 168), (398, 153)], 5)
        p.line([(345, 232), (440, 232)], 3)
        p.line([(362, 220), (358, 232)], 2)
        p.line([(425, 220), (428, 232)], 2)
    img = paint(img, shape(heli), (0.03, 0.035, 0.04), (0.8, 0.75, 0.6), (2, 2), 0.4)
    img = paint(img, shape(lambda p: p.poly([(0, H), (0, 610), (300, 600), (560, 640), (760, H)])), (0.10, 0.065, 0.045), (1.0, 0.75, 0.45), (0, 2), 0.6)
    img = paint(img, shape(lambda p: [person(p, 250, 655, 170), person(p, 372, 662, 152, False)]), (0.03, 0.026, 0.024), (1.2, 0.95, 0.6), (2, 2), 0.6)
    return finish(img, 5, (1.03, 1.0, 0.94), 1.12)


def pista_nove():
    img = sky([(0, (0.16, 0.08, 0.12)), (0.35, (0.55, 0.20, 0.10)), (0.6, (1.15, 0.50, 0.12)), (0.7, (1.3, 0.75, 0.25)), (1, (0.3, 0.12, 0.05))]) * 0.75
    img = glow(img, 560, 415, 520, (1.6, 0.75, 0.2), 0.8, 1.7)
    img = paint(img, shape(lambda p: p.disc(560, 400, 50)), (2.6, 1.7, 0.8))
    cl = np.clip(noise(71, 300, 6, 5) - 0.5, 0, 1) * 2.6
    img = img * (1 - 0.6 * cl[..., None] * np.linspace(1, 0.2, H)[:, None, None])
    img = paint(img, shape(land(ridge(72, 400, 80)), 1.5), (0.34, 0.12, 0.05))
    img = fog(img, 440, 40, (0.95, 0.42, 0.12), 0.7, 73)

    def trees(p):
        rng = np.random.default_rng(74)
        p.box(0, 470, W, H)
        for x in np.arange(-10, W + 20, 18):
            p.disc(x, 470 + rng.uniform(-7, 10), 34 * rng.uniform(0.4, 0.8), ry=34 * rng.uniform(0.35, 0.65))
    img = paint(img, shape(trees), (0.10, 0.045, 0.025))
    img = paint(img, shape(lambda p: p.poly([(548, 486), (590, 486), (1100, H), (180, H)])), (0.22, 0.105, 0.055), (1.4, 0.7, 0.25), (0, 2), 0.3)
    img = paint(img, shape(lambda p: [p.poly([(567 - t * 8, 492 + t * 225), (571 + t * 8, 492 + t * 225), (572 + t * 12, 497 + t * 255), (566 - t * 12, 497 + t * 255)]) for t in np.linspace(0.03, 1, 8) ** 1.8]), (0.75, 0.40, 0.2))
    for t in np.linspace(0.02, 1, 12) ** 2.1:
        for side in (-1, 1):
            img = glow(img, 569 + side * (24 + t * 440), 488 + t * 235, 12 + 40 * t, (1.8, 0.9, 0.25), 1.0, 2.4)

    def plane(p):
        cx, cy = 700, 400
        p.disc(cx, cy, 45, ry=49)
        p.poly([(cx - 330, cy - 60), (cx - 20, cy - 50), (cx + 20, cy - 50), (cx + 330, cy - 60), (cx + 330, cy - 50), (cx, cy - 24), (cx - 330, cy - 50)])
        for s in (-1, 1):
            for d in (115, 215):
                p.disc(cx + s * d, cy - 36, 17)
                p.line([(cx + s * d - 46, cy - 62), (cx + s * d + 46, cy - 10)], 2.2)
                p.line([(cx + s * d + 40, cy - 66), (cx + s * d - 40, cy - 6)], 2.2)
        p.poly([(cx - 7, cy - 44), (cx - 4, cy - 145), (cx + 4, cy - 145), (cx + 7, cy - 44)])
        p.poly([(cx - 100, cy - 138), (cx + 100, cy - 138), (cx + 96, cy - 128), (cx - 96, cy - 128)])
        for s in (-1, 0, 1):
            p.line([(cx + s * 40, cy + 40), (cx + s * 44, cy + 72)], 5)
            p.disc(cx + s * 44, cy + 76, 10)
    img = paint(img, shape(plane), (0.035, 0.016, 0.012), (2.0, 1.1, 0.4), (2, 1), 0.6)
    img = glow(img, 678, 392, 60, (2.2, 1.8, 1.2), 1.0, 2.3)
    img = glow(img, 722, 392, 60, (2.2, 1.8, 1.2), 1.0, 2.3)

    def tower(p):
        p.line([(1065, 560), (1080, 300)], 5)
        p.line([(1145, 560), (1130, 300)], 5)
        p.line([(1068, 520), (1140, 400), (1078, 340)], 2.4)
        p.line([(1142, 520), (1072, 400), (1132, 340)], 2.4)
        p.poly([(1050, 306), (1040, 250), (1170, 250), (1160, 306)])
        p.poly([(1032, 252), (1105, 226), (1178, 252)])
        p.line([(1105, 228), (1105, 170)], 2)
    img = paint(img, shape(tower), (0.03, 0.014, 0.01), (1.8, 0.9, 0.3), (2, 1), 0.5)
    img = paint(img, shape(lambda p: p.poly([(0, H), (0, 560), (160, 590), (360, 650), (470, H)])), (0.02, 0.010, 0.008), (1.6, 0.8, 0.25), (-1, 2), 0.6)
    img = paint(img, shape(lambda p: person(p, 212, 640, 196)), (0.014, 0.007, 0.006), (2.0, 1.1, 0.4), (-2, 1), 0.6)
    img = paint(img, shape(lambda p: [palm(p, 60, 640, 420, 0.06, 75, 1.5), palm(p, 1250, 700, 420, -0.1, 76, 1.5)]), (0.014, 0.007, 0.006))
    return finish(img, 6, (1.02, 0.98, 0.95), 1.1)


def camara_zero():
    """The same corridor twice: then (left, lit and clean) and now (right, dark and flooded)."""
    img = np.zeros((H, W, 3), np.float32) + np.array((0.010, 0.014, 0.02), np.float32)
    cx, cy = W // 2, 300
    warm, cold = np.array((1.0, 0.82, 0.52), np.float32), np.array((0.03, 0.30, 0.36), np.float32)
    for k in np.linspace(0, 1, 15) ** 1.7:
        s = 0.16 + 1.6 * k
        hw, top, bot = 420 * s, 260 * s, 250 * s
        frame = shape(lambda p: p.line([(cx - hw, cy + bot), (cx - hw, cy - top * 0.7), (cx - hw * 0.72, cy - top), (cx + hw * 0.72, cy - top), (cx + hw, cy - top * 0.7), (cx + hw, cy + bot)], 3 + 12 * k))
        img = paint(img, frame, (0.03, 0.035, 0.04))
        img = img + shape(lambda p: p.box(cx - hw * 0.5, cy - top, cx - hw * 0.12, cy - top + 3 + 8 * k)) * warm * 1.9
        img = glow(img, cx - hw * 0.31, cy - top, 130 * s + 20, warm, 0.16, 1.8)
    lit = np.clip((cx - np.arange(W)) / (W * 0.5), 0, 1)[None, :, None] ** 0.5
    img = img + lit * warm * 0.17 * (0.6 + 0.6 * noise(82, 260)[..., None])
    img = img + (1 - lit) * cold * 0.20 * noise(83, 200)[..., None]

    def broken(p):
        rng = np.random.default_rng(84)
        for _ in range(16):
            x = rng.uniform(cx + 120, W)
            y = cy - 260 * (0.2 + (x - cx) / 420)
            p.line([(x, y), (x + rng.normal() * 24, y + 60), (x + rng.normal() * 40, y + rng.uniform(90, 210))], rng.uniform(1.5, 4))
        p.poly([(1010, 100), (1280, 250), (1280, 300), (1000, 126)])
    img = paint(img, shape(broken), (0.006, 0.010, 0.013), (0.1, 0.6, 0.7), (2, 2), 0.4)
    img = water(img, 498, (0.008, 0.02, 0.026), (0.2, 0.9, 1.1), 85, cx, 150, 0.7)
    floor = np.zeros_like(img) + np.array((0.20, 0.175, 0.13), np.float32) * np.linspace(0.7, 1.5, H)[:, None, None]
    tiles = shape(lambda p: [p.line([(cx, 470), (x, H)], 1.4) for x in range(-1200, cx, 130)] + [p.line([(0, 498 + d), (cx, 498 + d)], 1.2) for d in (10, 28, 58, 104, 168)])
    dry = np.clip((cx - 8 - np.arange(W)) / 10, 0, 1)[None, :, None] * (np.arange(H) >= 498)[:, None, None]
    img = img * (1 - dry) + floor * (1 - tiles * 0.5) * dry
    img = glow(img, cx, cy + 20, 210, (0.2, 1.3, 1.7), 1.5, 2.0)
    for r, w, v in ((92, 7, 0.9), (118, 3, 0.5), (70, 2, 0.5)):
        ring = [(cx + np.cos(t) * r, cy + 20 + np.sin(t) * r) for t in np.linspace(0, 2 * np.pi, 120)]
        img = img + shape(lambda p: p.line(ring, w)) * np.array((0.5, 1.6, 2.0), np.float32) * v
    img = paint(img, shape(lambda p: p.disc(cx, cy + 20, 24)), (1.4, 2.4, 2.8))
    crack = shape(lambda p: p.line([(cx + 3 * np.sin(y * 0.19) + 5 * np.sin(y * 0.053), y) for y in range(0, H + 6, 6)], 1.6))
    rng = np.random.default_rng(86)
    glass = [[(x, y), (x + rng.uniform(4, 15), y + rng.uniform(-8, 8)), (x + rng.uniform(-4, 8), y + rng.uniform(6, 16))] for x, y in zip(rng.normal(cx + 60, 230, 90), rng.uniform(120, 560, 90))]
    img = img + crack * np.array((0.6, 1.8, 2.2), np.float32) + shape(lambda p: [p.poly(g) for g in glass]) * np.array((0.14, 0.44, 0.55), np.float32)
    img = paint(img, shape(lambda p: person(p, cx, 660, 205)), (0.004, 0.007, 0.009), (0.6, 1.7, 2.0), (2, 2), 0.5)
    return finish(img, 7)


def mare_cheia():
    img = sky([(0, (0.03, 0.045, 0.09)), (0.4, (0.10, 0.09, 0.15)), (0.62, (0.62, 0.26, 0.16)), (0.7, (1.2, 0.62, 0.28)), (1, (0.1, 0.08, 0.1))])
    img *= (0.45 + 1.15 * noise(91, 420, 6, 2.6) ** 1.2)[..., None]
    img = glow(img, 1080, 505, 560, (1.7, 0.8, 0.35), 0.95, 1.8, 0.6)
    img = paint(img, shape(lambda p: p.disc(1080, 506, 34)), (2.8, 1.9, 1.0))
    img = glow(img, 560, 300, 420, (0.1, 0.8, 1.2), 0.5, 2.0)

    def rig(p):
        for x in (360, 500, 690, 830):
            p.line([(x, 250), (x + (x - 595) * 0.10, 600)], 15)
        for x0, x1 in ((360, 500), (690, 830), (500, 690)):
            p.line([(x0, 320), (x1, 440)], 4)
            p.line([(x1, 320), (x0, 440)], 4)
            p.line([(x0, 445), (x1, 445)], 5)
        p.box(310, 236, 880, 290)
        p.box(340, 178, 600, 238)
        p.box(640, 196, 860, 238)
        p.box(360, 130, 470, 180)
        p.box(290, 288, 900, 296)
        p.line([(546, 180), (580, 12)], 6)
        p.line([(630, 180), (596, 12)], 6)
        for k in range(8):
            y = 30 + k * 19
            w = 9 + (y - 12) * 0.20
            p.line([(588 - w, y), (588 + w, y + 19)], 2)
            p.line([(588 + w, y), (588 - w, y + 19)], 2)
        p.line([(870, 210), (1010, 92)], 5)
        p.line([(870, 236), (1010, 92)], 2)
        p.line([(330, 190), (210, 100), (200, 108), (330, 214)], 5)
        p.line([(205, 102), (205, 190)], 1.5)
        p.poly([(250, 232), (345, 222), (345, 236), (262, 244)])
    img = paint(img, shape(rig), (0.016, 0.017, 0.026), (1.5, 0.7, 0.3), (-2, 1), 0.55)
    rng = np.random.default_rng(92)
    windows = [(rng.uniform(345, 590), y) for y in (194, 208, 222) for _ in range(7)] + [(rng.uniform(320, 870), y) for y in (256, 272) for _ in range(10)] + [(rng.uniform(365, 462), 152) for _ in range(5)]
    img = paint(img, shape(lambda p: [p.box(x, y, x + 5, y + 4) for x, y in windows]), (1.7, 1.2, 0.6))
    img = glow(img, 1010, 88, 120, (2.4, 1.0, 0.25), 1.3, 2.1)
    img = paint(img, shape(lambda p: p.poly([(1003, 94), (996, 62), (1012, 24), (1034, 50), (1020, 92)]), 2.5), (2.6, 1.4, 0.4))
    img = glow(img, 595, 262, 130, (0.1, 1.4, 2.0), 1.3, 2.0)
    img = paint(img, shape(lambda p: p.disc(595, 262, 13)), (1.4, 2.6, 3.0))
    img = water(img, 548, (0.02, 0.03, 0.05), (1.8, 0.95, 0.45), 93, 1080, 130, 0.9)
    img = paint(img, shape(swell(640, 20, 150, 2)), (0.012, 0.016, 0.028), (1.4, 0.7, 0.35), (0, 2), 0.5)

    def rib(p):
        p.poly([(130, 648), (368, 640), (420, 612), (398, 668), (356, 692), (152, 688)])
        person(p, 250, 668, 118)
    img = paint(img, shape(rib), (0.005, 0.006, 0.011), (1.6, 0.85, 0.4), (-2, 1), 0.6)
    return finish(rain(img, 94, 420, (0.7, 0.6, 0.7), 34, 0.3, 0.22), 8, (1.0, 0.98, 1.0), 1.1)


MISSIONS = (mare_escura, carga_negra, baia_brava, ferro_velho, rocha_velha, pista_nove, camara_zero, mare_cheia)


# --- weapon icons ----------------------------------------------------------------------------------------------------

def weapon_icon(path, out, lie_down):
    """The thumbnails are nearly black and small in their frame: crop, lighten, add a rim."""
    im = Image.open(path).convert("RGBA")
    if lie_down:
        im = im.rotate(-90, expand=True, resample=Image.BICUBIC)
    im = im.crop(im.getchannel("A").point(lambda v: 255 if v > 24 else 0).getbbox())
    k = min(480 / im.width, 216 / im.height)
    im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    canvas = Image.new("RGBA", (512, 256))
    canvas.paste(im, ((512 - im.width) // 2, (256 - im.height) // 2))
    a = np.asarray(canvas, np.float32) / 255
    alpha = a[..., 3]
    lum = (a[..., :3] * (0.3, 0.5, 0.2)).sum(-1)
    low, high = np.percentile(lum[alpha > 0.5], (2, 99))
    lum = np.clip((lum - low) / max(1e-3, high - low), 0, 1) ** 0.62
    top = np.clip(alpha - np.roll(alpha, 2, 0), 0, 1)
    rgb = (0.30 + 0.58 * lum + 0.45 * top)[..., None] * np.array((0.86, 0.95, 1.0))
    Image.fromarray((np.clip(np.dstack([rgb, alpha]), 0, 1) * 255).astype(np.uint8)).save(out)


if __name__ == "__main__":
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    only = sys.argv[2:]
    for i, fn in enumerate(MISSIONS, 1):
        if not only or str(i) in only:
            fn().save(os.path.join(out, f"T_Mission_{i}.png"))
            print("mission", i, flush=True)
    if not only or "icons" in only:
        thumbs = os.path.join(ROOT, "Content", "Weapons", "Thumbnails")
        for name in sorted(os.listdir(thumbs)):
            if name.endswith(".png"):
                weapon_icon(os.path.join(thumbs, name), os.path.join(out, "T_Icon_" + name), name.startswith(("W10", "W11")))
        print("icons", flush=True)
