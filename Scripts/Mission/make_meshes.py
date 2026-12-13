"""Writes the mission's own meshes as GLB to Saved/MissionArt/Meshes: terrain chunks, jungle kit, favela modules, sea, sky.

  python Scripts/Mission/make_meshes.py

Budget: integrated graphics, no Nanite. Plants are opaque modelled leaves (no masked overdraw), trees 300-500 triangles.
UV.y runs from 0 at the root to 1 at the tip of every leaf: the leaf material uses it for colour and wind.
"""
import os

import numpy as np

import world as W
from glb import Mesh

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "MissionArt", "Meshes")
os.makedirs(OUT, exist_ok=True)
for old in os.listdir(OUT):
    os.remove(os.path.join(OUT, old))
rng = np.random.default_rng(11)
total = {}


def save(mesh, name):
    mesh.save(os.path.join(OUT, name + ".glb"), name)
    total[name] = mesh.triangles()


# --------------------------------------------------------------------------------------------------------- terrain
CELL, CW, CH = 150, 3000, 6000
for cx in range(W.X0, W.X1, CW):
    for cy in range(W.Y0, W.Y1, CH):
        xs, ys = np.arange(cx, cx + CW + 1, CELL), np.arange(cy, cy + CH + 1, CELL)
        gx, gy = np.meshgrid(xs, ys, indexing="ij")
        gz, n = W.height(gx, gy), W.normal(gx, gy)
        if gz.max() < -280:
            continue  # sea bed nobody can see
        a = np.arange(gx.size).reshape(gx.shape)
        q = np.stack([a[:-1, :-1], a[1:, :-1], a[1:, 1:], a[:-1, 1:]], -1).reshape(-1, 4)
        m = Mesh()
        # Pivot at the chunk centre, so fog, culling and distance sorting work on sane bounds.
        pos = np.stack([gx - (cx + CW / 2), gy - (cy + CH / 2), gz], -1)
        m.add("Ground", pos, n, np.stack([gx, gy], -1) / 1000, np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]]))
        save(m, f"SM_Mis_Terrain_{(cx - W.X0) // CW:02d}_{(cy - W.Y0) // CH}")


# ------------------------------------------------------------------------------------------------------------ plants
def unit(v):
    v = np.asarray(v, float)
    return v / max(1e-9, np.linalg.norm(v))


def leaf(mesh, mat, base, direction, length, width, droop=0.5, segments=3, fold=0.22, profile=None):
    """One blade: a folded strip that starts along direction and bends down."""
    d = unit(direction)
    side = unit(np.cross([0, 0, 1], d) if abs(d[2]) < 0.97 else [1, 0, 0])
    P, N, U, T = [], [], [], []
    p = np.asarray(base, float)
    for i in range(segments + 1):
        t = i / segments
        w = width * (profile(t) if profile else np.sin(np.pi * min(1, 0.12 + 0.88 * t)) ** 0.7)
        up = unit(np.cross(d, side))
        for s in (-1, 0, 1):
            P.append(p + side * s * w / 2 + up * (abs(s) * fold * w * 0.5))
            N.append(unit(up - side * s * fold))
            U.append([0.5 + 0.5 * s, t])
        if i < segments:
            k = 3 * i
            T += [[k, k + 1, k + 4], [k, k + 4, k + 3], [k + 1, k + 2, k + 5], [k + 1, k + 5, k + 4]]
        step = length / segments
        p = p + d * step
        d = unit(d + np.array([0, 0, -droop / segments]))
    mesh.add(mat, P, N, U, T)
    return p


def frond(mesh, mat, base, direction, length, width, pairs, droop):
    """A feather leaf: a thin rib with pairs of pointed leaflets."""
    d = unit(direction)
    p = np.asarray(base, float)
    P, N, U, T = [], [], [], []
    for i in range(pairs):
        t = (i + 0.5) / pairs
        side = unit(np.cross([0, 0, 1], d) if abs(d[2]) < 0.97 else [1, 0, 0])
        up = unit(np.cross(d, side))
        w = width * 0.5 * np.sin(np.pi * (0.12 + 0.84 * t)) ** 0.8
        step = length / pairs
        for s in (-1, 1):
            k = len(P)
            tip = p + side * s * w + d * step * 0.9 - up * w * 0.28
            P += [p - d * step * 0.45, p + d * step * 0.5, tip]
            n = unit(up + side * s * 0.25)
            N += [n] * 3
            U += [[0.5, t * 0.8], [0.5, t * 0.8 + 0.1], [0.5 + 0.5 * s, min(1, t * 0.8 + 0.3)]]
            T.append([k, k + 1, k + 2])
        p = p + d * step
        d = unit(d + np.array([0, 0, -droop / pairs]))
    mesh.add(mat, P, N, U, T)


def tube(mesh, mat, points, radii, sides=8, v_scale=1 / 120.0, cap=False, flute=None):
    P, N, U, T = [], [], [], []
    points = np.asarray(points, float)
    run = 0.0
    for i, (c, r) in enumerate(zip(points, radii)):
        d = unit(points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)])
        a = unit(np.cross(d, [0.13, 1, 0.05]))
        b = np.cross(d, a)
        if i:
            run += np.linalg.norm(points[i] - points[i - 1])
        for s in range(sides + 1):
            t = 2 * np.pi * s / sides
            n = a * np.cos(t) + b * np.sin(t)
            rr = r * (flute(t, i / (len(points) - 1)) if flute else 1.0)
            P.append(c + n * rr)
            N.append(n)
            U.append([s / sides * max(1, round(r * 6.28 / 110)), run * v_scale])
    w = sides + 1
    for i in range(len(points) - 1):
        for s in range(sides):
            k = i * w + s
            T += [[k, k + 1, k + w + 1], [k, k + w + 1, k + w]]
    mesh.add(mat, P, N, U, T)
    if cap:
        for end in (0, -1):
            d = unit(points[end] - points[end + 1 if end == 0 else end - 1])
            ring = P[:sides] if end == 0 else P[-w:-1]
            mesh.add(mat, [points[end]] + ring, [d] * (sides + 1), [[0.5, 0.5]] + [[0.5 + 0.5 * np.cos(6.28 * s / sides), 0.5 + 0.5 * np.sin(6.28 * s / sides)] for s in range(sides)],
                     [[0, 1 + s, 1 + (s + 1) % sides] for s in range(sides)])


def ring_dirs(n, pitch, jitter=0.3):
    for i in range(n):
        a = 2 * np.pi * (i + rng.uniform(-jitter, jitter)) / n
        p = np.radians(pitch + rng.uniform(-12, 12))
        yield np.array([np.cos(a) * np.cos(p), np.sin(a) * np.cos(p), np.sin(p)])


# Undergrowth
for v in range(2):
    m = Mesh()
    for d in ring_dirs(9, 48):
        frond(m, "Leaf", d * 4, d, rng.uniform(75, 115), rng.uniform(34, 46), 8, 1.5)
    save(m, f"SM_Mis_Fern_{v}")
for v in range(2):
    m = Mesh()
    for d in ring_dirs(7, 62):
        s = rng.uniform(55, 100)
        stem = d * s
        m.add("Leaf", [d * 3 + [1.5, 0, 0], d * 3 - [1.5, 0, 0], stem], [d, d, d], [[0.4, 0], [0.6, 0], [0.5, 0.1]], [[0, 1, 2]])
        leaf(m, "Leaf", stem * 0.97, unit(d + [0, 0, -0.35]), rng.uniform(60, 95), rng.uniform(38, 56), 1.3, 4, 0.3,
             lambda t: (np.sin(np.pi * min(1, 0.28 + 0.72 * t)) ** 0.8))
    save(m, f"SM_Mis_Broadleaf_{v}")
m = Mesh()
for d in ring_dirs(13, 66, 0.8):
    o = np.array([rng.uniform(-14, 14), rng.uniform(-14, 14), 0])
    leaf(m, "Leaf", o, d, rng.uniform(35, 75), rng.uniform(3, 5.5), 1.0, 2, 0.1, lambda t: 1 - 0.95 * t)
save(m, "SM_Mis_Grass")
m = Mesh()  # bush: a dense ball of leaves, tall enough to crouch behind
for d in ring_dirs(34, 25, 2.0):
    d = unit(d + [0, 0, rng.uniform(-0.2, 1.1)])
    leaf(m, "Leaf", d * rng.uniform(15, 45) + [0, 0, 22], d, rng.uniform(40, 75), rng.uniform(22, 34), 0.8, 2)
save(m, "SM_Mis_Bush")
m = Mesh()  # sapling palm
tube(m, "Bark", [[0, 0, -10], [3, 2, 60], [8, 3, 130]], [8, 6, 4], 5)
for d in ring_dirs(9, 38):
    frond(m, "Leaf", [8, 3, 128], d, rng.uniform(150, 210), rng.uniform(55, 75), 12, 1.5)
save(m, "SM_Mis_PalmSapling")
m = Mesh()  # hanging vines, pivot at the top
for i in range(6):
    x, y = rng.uniform(-110, 110), rng.uniform(-30, 30)
    ln = rng.uniform(220, 520)
    for j in range(2):
        a = rng.uniform(0, 3.14)
        s = np.array([np.cos(a), np.sin(a), 0]) * 1.6
        m.quad("Bark", np.array([x, y, 0]) - s, np.array([x, y, 0]) + s, np.array([x + 8, y, -ln]) + s * 0.5, np.array([x + 8, y, -ln]) - s * 0.5, ((0, 0), (.1, 0), (.1, 3), (0, 3)))
    for z in np.arange(30, ln, rng.uniform(34, 48)):
        a = rng.uniform(0, 6.28)
        leaf(m, "Leaf", [x + 8 * z / ln, y, -z], [np.cos(a), np.sin(a), -0.3], rng.uniform(14, 24), rng.uniform(9, 14), 0.9, 1)
save(m, "SM_Mis_Vines")


# Trees: trunk (collides) and crown (doesn't) are separate meshes placed with the same transforms.
def trunk_and_crown(v, h, r, buttress, lean, crown):
    t = Mesh()
    k = np.linspace(0, 1, 7)
    bend = np.stack([lean * k ** 1.6 * h, lean * 0.5 * np.sin(k * 3) * h * 0.4, k * h - 60], -1)
    rad = r * (1 - 0.45 * k)
    if buttress:
        ph = rng.uniform(0, 6)
        fl = lambda a, q: 1 + buttress * (max(0.0, np.cos(a * 4 + ph)) ** 2) * np.exp(-q * 9)
    else:
        fl = None
    tube(t, "Bark", bend, rad, 12 if buttress else 7, flute=fl)
    c = Mesh()
    top = bend[-1]
    if crown == "broad":
        for b in range(6):
            a = 6.28 * b / 6 + rng.uniform(-0.4, 0.4)
            st = bend[4 + b % 3]
            en = st + np.array([np.cos(a), np.sin(a), 0.45]) * rng.uniform(260, 420)
            tube(c, "Bark", [st, (st + en) / 2 + [0, 0, 25], en], [r * 0.28, r * 0.18, r * 0.08], 4)
            for _ in range(13):
                o = en + rng.normal(0, 95, 3) * [1, 1, 0.45]
                leaf(c, "Leaf", o, unit([rng.normal(), rng.normal(), rng.uniform(-0.6, 0.35)]), rng.uniform(110, 180), rng.uniform(60, 95), 0.8, 1)
    else:
        for d in ring_dirs(12, 28):
            frond(c, "Leaf", top, d, rng.uniform(260, 360), rng.uniform(85, 115), 11, 1.9)
    save(t, f"SM_Mis_Trunk_{v}")
    save(c, f"SM_Mis_Crown_{v}")


trunk_and_crown(0, 1500, 62, 2.1, 0.05, "broad")
trunk_and_crown(1, 1250, 34, 0.7, -0.12, "broad")
trunk_and_crown(2, 1050, 19, 0, 0.16, "palm")
trunk_and_crown(3, 820, 14, 0, -0.1, "broad")

# Rocks and a fallen trunk
for v in range(3):
    n = 9
    th, ph = np.meshgrid(np.linspace(0, np.pi, n), np.linspace(0, 2 * np.pi, 2 * n), indexing="ij")
    s = np.stack([np.sin(th) * np.cos(ph), np.sin(th) * np.sin(ph), np.cos(th)], -1)
    off = 40 + 13 * v
    r = 1 + 0.55 * (W.fbm(s[..., 0] * 1.7 + off, s[..., 1] * 1.7 + s[..., 2] * 2.3 + off, 3) - 0.5) * 2
    r[:, -1] = r[:, 0]
    r[0], r[-1] = r[0].mean(), r[-1].mean()
    p = s * r[..., None] * np.array([[85, 62, 55], [60, 70, 80], [120, 80, 48]][v])
    a = np.arange(n * 2 * n).reshape(n, 2 * n)
    q = np.stack([a[:-1, :-1], a[1:, :-1], a[1:, 1:], a[:-1, 1:]], -1).reshape(-1, 4)
    tri = np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]])
    fn = np.cross(p.reshape(-1, 3)[tri[:, 1]] - p.reshape(-1, 3)[tri[:, 0]], p.reshape(-1, 3)[tri[:, 2]] - p.reshape(-1, 3)[tri[:, 0]])
    area = np.linalg.norm(fn, axis=1)
    tri, fn = tri[area > 1e-3], fn[area > 1e-3]
    nn = np.zeros((n * 2 * n, 3))
    for c in range(3):
        np.add.at(nn, tri[:, c], fn)
    nn *= np.sign((nn * s.reshape(-1, 3)).sum(1, keepdims=True) + 1e-9)
    nn = nn.reshape(n, 2 * n, 3)
    nn[:, 0] = nn[:, -1] = nn[:, 0] + nn[:, -1]
    nn = nn.reshape(-1, 3)
    nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-6)
    m = Mesh()
    m.add("Rock", p, nn, np.stack([ph, th], -1), tri)
    save(m, f"SM_Mis_Rock_{v}")
m = Mesh()
tube(m, "Bark", [[-330, 0, 30], [-150, 10, 34], [60, 0, 36], [330, -14, 28]], [44, 40, 36, 30], 10, cap=True)
save(m, "SM_Mis_Log")


# --------------------------------------------------------------------------------------------------- favela modules
# Facade modules face +X with the wall plane at X = 0 and the pivot at the bottom centre.
def window(w, h, bars, shutters):
    m = Mesh()
    f = 9
    for lo, hi in (((-2, -w / 2 - f, -f), (7, w / 2 + f, 0)), ((-2, -w / 2 - f, h), (7, w / 2 + f, h + f)),
                   ((-2, -w / 2 - f, 0), (6, -w / 2, h)), ((-2, w / 2, 0), (6, w / 2 + f, h))):
        m.box("Frame", lo, hi, "XyYzZ")
    m.quad("Glass", (1.5, -w / 2, 0), (1.5, w / 2, 0), (1.5, w / 2, h), (1.5, -w / 2, h), ((0, 0), (1, 0), (1, 1), (0, 1)), (1, 0, 0))
    m.box("Frame", (1.5, -2, 0), (4, 2, h), "XyY")
    if bars:
        for i in range(7):
            y = -w / 2 + w * (i + 0.5) / 7
            m.box("Metal", (6, y - 0.9, 0), (7.6, y + 0.9, h), "XyY")
        for z in (h * 0.25, h * 0.75):
            m.box("Metal", (6, -w / 2, z - 1), (8, w / 2, z + 1), "XzZ")
    if shutters:
        for s in (-1, 1):
            y0 = s * (w / 2 + f + 2)
            m.box("Paint", (1, min(y0, y0 + s * w / 2), -2), (5, max(y0, y0 + s * w / 2), h + 2), "XyYzZ")
    return m


save(window(100, 105, True, False), "SM_Mis_WindowBars")
save(window(95, 110, False, True), "SM_Mis_WindowShutter")
m = Mesh()
m.box("Frame", (-2, -58, 0), (8, -48, 214), "XyYZ")
m.box("Frame", (-2, 48, 0), (8, 58, 214), "XyYZ")
m.box("Frame", (-2, -58, 206), (8, 58, 216), "XyYzZ")
m.box("Paint", (0, -48, 0), (3, 48, 206), "X")
for z in (18, 112):
    m.box("Paint", (3, -36, z), (5, 36, z + 74), "XyYzZ")
m.box("Metal", (3, 34, 98), (9, 41, 101), "XyYzZ")
save(m, "SM_Mis_Door")
m = Mesh()  # roller shutter of a closed shop
for i in range(11):
    z = i * 19
    m.quad("Metal", (2, -110, z), (2, 110, z), (6, 110, z + 12), (6, -110, z + 12), ((0, 0), (2.2, 0), (2.2, .12), (0, .12)))
    m.quad("Metal", (6, -110, z + 12), (6, 110, z + 12), (2, 110, z + 19), (2, -110, z + 19), ((0, 0), (2.2, 0), (2.2, .08), (0, .08)))
m.box("Frame", (-2, -122, 0), (10, -110, 222), "XyYZ")
m.box("Frame", (-2, 110, 0), (10, 122, 222), "XyYZ")
m.box("Paint", (-2, -122, 209), (22, 122, 245), "XyYzZ")
save(m, "SM_Mis_Shutter")
m = Mesh()  # cloth awning
for i in range(6):
    y0, y1 = -130 + i * 43.3, -130 + (i + 1) * 43.3
    mat = "Paint" if i % 2 else "Cloth"
    m.quad(mat, (0, y0, 55), (120, y0, 12), (120, y1, 12), (0, y1, 55), normal=(0.35, 0, 1))
    m.quad(mat, (120, y0, 12), (122, y0, -8), (122, y1, -8), (120, y1, 12), normal=(1, 0, 0))
for y in (-128, 126):
    m.box("Metal", (116, y, -215), (120, y + 4, 12), "XxyY")
save(m, "SM_Mis_Awning")
m = Mesh()  # balcony rail + slab, pivot at the wall
m.box("Frame", (0, -130, -14), (95, 130, 0), "XyYzZ")
for y in np.linspace(-126, 126, 15):
    m.box("Metal", (89, y - 1, 0), (91, y + 1, 92), "XxyY")
for y in (-127, 127):
    for x in (20, 45, 70):
        m.box("Metal", (x, y - 1, 0), (x + 2, y + 1, 92), "XxyY")
m.box("Metal", (86, -129, 92), (94, 129, 96), "XxyYzZ")
for y in (-129, 125):
    m.box("Metal", (0, y, 92), (86, y + 4, 96), "yYzZ")
save(m, "SM_Mis_Balcony")
m = Mesh()  # washing line between walls, 300 cm along Y
m.box("Metal", (-0.5, -150, 0), (0.5, 150, 1), "Xx")
y = -135
i = 0
while y < 125:
    w, h = rng.uniform(28, 62), rng.uniform(45, 90)
    m.quad(["Paint", "Cloth", "Glass2"][i % 3], (0, y, 0), (0, y + w, 0), (6, y + w - 3, -h), (6, y + 3, -h), normal=(1, 0, 0.1))
    y += w + rng.uniform(5, 20)
    i += 1
save(m, "SM_Mis_Laundry")
m = Mesh()  # army tent, open towards +X
L, w, h = 320, 150, 205
for s in (-1, 1):
    m.quad("Canvas", (-L / 2, 0, h), (L / 2, 0, h), (L / 2, s * w, 35), (-L / 2, s * w, 35), ((0, 0), (3, 0), (3, 2), (0, 2)), (0, s, 0.8))
    m.quad("Canvas", (-L / 2, s * w, 35), (L / 2, s * w, 35), (L / 2, s * w, -10), (-L / 2, s * w, -10), ((0, 2), (3, 2), (3, 2.4), (0, 2.4)), (0, s, 0))
m.add("Canvas", [(-L / 2, -w, -10), (-L / 2, w, -10), (-L / 2, w, 35), (-L / 2, 0, h), (-L / 2, -w, 35)], [(-1, 0, 0)] * 5, [(0, 0), (3, 0), (3, .4), (1.5, 2), (0, .4)], [[0, 1, 2], [0, 2, 4], [4, 2, 3]])
for x in (-L / 2 + 4, L / 2 - 4):
    m.box("Metal", (x - 2, -2, 0), (x + 2, 2, h), "XxyY")
save(m, "SM_Mis_Tent")
m = Mesh()  # flames: three crossed cards
for a in (0, 1.05, 2.1):
    s = np.array([np.cos(a), np.sin(a), 0]) * 42
    m.quad("Flame", -s, s, s * 0.9 + [0, 0, 130], -s * 0.9 + [0, 0, 130], ((0, 0), (1, 0), (1, 1), (0, 1)))
save(m, "SM_Mis_Flame")
m = Mesh()  # pier section, 400 long along X, deck top at Z = 0
for i in range(16):
    x = -200 + i * 25
    m.box("Wood", (x + 1, -205 + rng.uniform(-5, 5), -6), (x + 24, 205 + rng.uniform(-5, 5), 0 + rng.uniform(-0.8, 0.8)), "XxyYZ")
for y in (-170, 170):
    m.box("Wood", (-200, y - 8, -26), (200, y + 8, -6), "yYz")
    m.box("Wood", (-12, y - 12, -420), (12, y + 12, 105), "XxyYZ")
    m.box("Wood", (-200, y - 3, 78), (200, y + 3, 90), "yYzZ")
save(m, "SM_Mis_Pier")

# ------------------------------------------------------------------------------------------------- sea, sky, horizon
m = Mesh()
xs = np.concatenate([np.arange(-6000, 6000, 300), np.geomspace(6000, 60000, 18)])
ys = np.concatenate([-np.geomspace(6000, 60000, 14)[::-1], np.arange(-5700, 5900, 300), np.geomspace(6000, 60000, 14)])
gx, gy = np.meshgrid(xs, ys, indexing="ij")
a = np.arange(gx.size).reshape(gx.shape)
q = np.stack([a[:-1, :-1], a[1:, :-1], a[1:, 1:], a[:-1, 1:]], -1).reshape(-1, 4)
m.add("Water", np.stack([gx, gy, 0 * gx], -1), np.broadcast_to([0, 0, 1.0], gx.shape + (3,)), np.stack([gx, gy], -1) / 1000, np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]]))
save(m, "SM_Mis_Sea")
m = Mesh()
th, ph = np.meshgrid(np.linspace(0, np.pi * 0.58, 13), np.linspace(0, 2 * np.pi, 33), indexing="ij")
s = np.stack([np.sin(th) * np.cos(ph), np.sin(th) * np.sin(ph), np.cos(th)], -1)
a = np.arange(th.size).reshape(th.shape)
q = np.stack([a[:-1, :-1], a[1:, :-1], a[1:, 1:], a[:-1, 1:]], -1).reshape(-1, 4)
tri = np.concatenate([q[:, [0, 2, 1]], q[:, [0, 3, 2]]])
m.add("Sky", s * 50000, -s, np.stack([ph / 6.283, th / np.pi], -1), tri)
save(m, "SM_Mis_SkyDome")
for v, (rx, ry, rz, e) in enumerate(((2600, 2000, 5200, 1.7), (7000, 3500, 2300, 1.1))):  # sugarloaf and island
    th, ph = np.meshgrid(np.linspace(0, np.pi / 2, 9), np.linspace(0, 2 * np.pi, 25), indexing="ij")
    k = 1 + 0.35 * (W.fbm(np.cos(ph) * 1.5 + 60 + v, np.sin(ph) * 1.5 + th + 60, 3) - 0.5) * 2
    k[:, -1] = k[:, 0]
    p = np.stack([np.sin(th) ** (1 / e) * np.cos(ph) * rx * k, np.sin(th) ** (1 / e) * np.sin(ph) * ry * k, np.cos(th) ** e * rz * (0.85 + 0.15 * k)], -1)
    n = p / [rx ** 2, ry ** 2, rz ** 2]
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    a = np.arange(th.size).reshape(th.shape)
    q = np.stack([a[:-1, :-1], a[1:, :-1], a[1:, 1:], a[:-1, 1:]], -1).reshape(-1, 4)
    m = Mesh()
    m.add("Rock", p, n, np.stack([ph, th], -1), np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]]))
    save(m, f"SM_Mis_Island_{v}")

terrain = sum(t for n, t in total.items() if "Terrain" in n)
print(f"{len(total)} meshes; terrain {terrain} triangles in {sum('Terrain' in n for n in total)} chunks")
print(", ".join(f"{n[7:]} {t}" for n, t in total.items() if "Terrain" not in n))
