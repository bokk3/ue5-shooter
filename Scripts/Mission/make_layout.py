"""Places everything in the mission level and writes Saved/MissionArt/layout.json, read by create_mission_map.py.

  python Scripts/Mission/make_layout.py

Instances are [x, y, z, pitch, yaw, roll, sx, sy, sz, custom...] per "mesh|material|collision|cull" group.
"""
import json
import math
import os

import numpy as np

import world as W

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "MissionArt")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(21)
L = {"instances": {}, "props": [], "lights": [], "zones": [], "guards": [], "starts": [], "blockers": [], "cameras": [], "texts": [], "ao": [], "decks": []}


def H(x, y):
    return float(W.height(x, y))


def inst(mesh, material, x, y, z, yaw=0.0, scale=1.0, pitch=0.0, roll=0.0, custom=(), collide=True, cull=0):
    if not isinstance(scale, (tuple, list)):
        scale = (scale,) * 3
    key = f"{mesh}|{material}|{int(collide)}|{cull}"
    L["instances"].setdefault(key, []).append([round(float(v), 3) for v in (x, y, z, pitch, yaw, roll, *scale, *custom)])


def cube(material, x0, x1, y0, y1, z0, z1, tint=(1, 1, 1), peel=1.0, base=None, collide=True, pitch=0.0, cull=0):
    inst("Cube", material, (x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2, 0, ((x1 - x0) / 100, (y1 - y0) / 100, (z1 - z0) / 100),
         pitch=pitch, custom=(*tint, peel, z0 if base is None else base), collide=collide, cull=cull)


def prop(name, x, y, yaw=0.0, z=None, scale=1.0, tags=(), pitch=0.0, roll=0.0, hidden=False, cull=5000, sink=0.0, ao=None):
    L["props"].append(dict(name=name, x=x, y=y, z=(H(x, y) if z is None else z) - sink, yaw=yaw, pitch=pitch, roll=roll, scale=scale,
                           tags=list(tags), hidden=hidden, cull=cull))
    if ao:
        L["ao"].append(["round", x, y, ao, ao, 0, 0.55])


def light(x, y, z, color, intensity, radius, tags=(), hidden=False):
    L["lights"].append(dict(x=float(x), y=float(y), z=float(z), color=color, intensity=intensity, radius=radius, tags=list(tags), hidden=hidden))


WARM, FIRE, COLD, GREEN = (1.0, 0.62, 0.28), (1.0, 0.42, 0.12), (0.72, 0.88, 1.0), (0.55, 1.0, 0.6)


def PY(x):
    return float(W.path_y(x))


# ------------------------------------------------------------------------------------------------------------ jungle
CRASH = (1900.0, PY(1900) + 1330.0)
CAMP = (W.CAMP_X, PY(W.CAMP_X))
BR0, BR1 = (10900.0, PY(10900)), (12500.0, PY(12500))
BYAW = math.degrees(math.atan2(BR1[1] - BR0[1], BR1[0] - BR0[0]))
BLEN = math.hypot(BR1[0] - BR0[0], BR1[1] - BR0[1])


def bridge_y(x):
    return BR0[1] + (x - BR0[0]) * (BR1[1] - BR0[1]) / (BR1[0] - BR0[0])


def clear(x, y, pad):
    """True where the route, clearings and set pieces leave room for something of radius pad."""
    if x > 12900 or W.path_dist(x, y) < 130 + pad:
        return False
    if math.hypot(x - CRASH[0], y - CRASH[1]) < 1000 + pad or math.hypot(x - CAMP[0], y - CAMP[1]) < 850 + pad:
        return False
    return not (10700 < x < 12700 and abs(y - bridge_y(x)) < 230 + pad)


def scatter(count, spacing, pad, dmax, density=None, river_max=0.25):
    pts, grid = [], {}
    for _ in range(count * 12):
        x = rng.uniform(-2600, 12900)
        y = PY(x) + rng.uniform(-dmax, dmax)
        if not clear(x, y, pad) or W.river(x, y) > river_max:
            continue
        if density is not None and rng.random() > density(x, y):
            continue
        k = (int(x // spacing), int(y // spacing))
        if any(math.hypot(x - a, y - b) < spacing for i in (-1, 0, 1) for j in (-1, 0, 1) for a, b in grid.get((k[0] + i, k[1] + j), ())):
            continue
        grid.setdefault(k, []).append((x, y))
        pts.append((x, y))
        if len(pts) >= count:
            break
    return pts


RAD = [62, 34, 19, 14]
trees = []
for x, y in scatter(470, 400, 120, 4300):
    v = int(rng.choice(4, p=[0.22, 0.33, 0.22, 0.23]))
    s, yaw, z = rng.uniform(0.8, 1.3), rng.uniform(0, 360), H(x, y)
    inst(f"SM_Mis_Trunk_{v}", "Bark", x, y, z, yaw, s, cull=9000)
    inst(f"SM_Mis_Crown_{v}", "Leaf", x, y, z, yaw, s, custom=(rng.uniform(0.6, 1.0), 0.35), collide=False, cull=9000)
    trees.append((x, y))
    L["ao"].append(["round", x, y, RAD[v] * s * 2.6 + 25, 0, 0, 0.75])
    if v < 2 and rng.random() < 0.4:
        a = rng.uniform(0, 6.28)
        inst("SM_Mis_Vines", "Leaf", x + 180 * math.cos(a), y + 180 * math.sin(a), z + rng.uniform(560, 760), rng.uniform(0, 360), 1.0, custom=(0.7, 0.5), collide=False, cull=4500)
    for _ in range(rng.integers(1, 4)):  # ferns hug the roots
        a, r = rng.uniform(0, 6.28), RAD[v] * s * 1.6 + rng.uniform(15, 60)
        fx, fy = x + r * math.cos(a), y + r * math.sin(a)
        if clear(fx, fy, 0):
            inst(f"SM_Mis_Fern_{rng.integers(2)}", "Leaf", fx, fy, H(fx, fy) - 3, rng.uniform(0, 360), rng.uniform(0.8, 1.5), custom=(rng.uniform(0.6, 1.0), 1.0), collide=False, cull=3200)


def near_path(x, y):
    return math.exp(-max(0.0, float(W.path_dist(x, y)) - 250) / 900)


for name, n, sp, pad, s0, s1, cull in (("Fern", 900, 130, 20, 0.8, 1.6, 3200), ("Broadleaf", 620, 160, 30, 0.8, 1.7, 3200),
                                       ("Grass", 1500, 70, -70, 0.7, 1.5, 2300), ("Bush", 420, 220, 60, 0.9, 1.7, 4000),
                                       ("PalmSapling", 200, 320, 90, 0.8, 1.4, 5000)):
    for x, y in scatter(n, sp, pad, 3300, density=near_path):
        mesh = f"SM_Mis_{name}" + (f"_{rng.integers(2)}" if name in ("Fern", "Broadleaf") else "")
        inst(mesh, "Leaf", x, y, H(x, y) - 4, rng.uniform(0, 360), rng.uniform(s0, s1), pitch=rng.uniform(-6, 6),
             custom=(rng.uniform(0.55, 1.05), 1.0), collide=False, cull=cull)
for x, y in scatter(130, 350, 60, 3000):
    s = rng.uniform(0.6, 1.8)
    inst(f"SM_Mis_Rock_{rng.integers(3)}", "Rock", x, y, H(x, y) - 12 * s, rng.uniform(0, 360), s, pitch=rng.uniform(-12, 12), cull=6000)
    L["ao"].append(["round", x, y, 105 * s, 0, 0, 0.6])
for _ in range(70):  # river bed and banks
    y = rng.uniform(-3200, 3200)
    x = W.RIVER_X + 0.16 * y + 160 * math.sin(y / 900) + rng.choice([-1, 1]) * rng.uniform(200, 640)
    if abs(y - bridge_y(x)) > 350:
        inst(f"SM_Mis_Rock_{rng.integers(3)}", "Rock", x, y, H(x, y) - 10, rng.uniform(0, 360), rng.uniform(0.5, 1.5), cull=6000)
# Logs near the path: cover to crouch behind.
for x, side, yaw in ((3050, 1, 70), (4350, -1, 100), (5350, 1, 60), (8600, -1, 80), (9700, 1, 115), (10350, -1, 75)):
    y = PY(x) + side * 370
    inst("SM_Mis_Log", "Bark", x, y, H(x, y) - 6, yaw, 0.68, cull=6000)
    L["ao"].append(["rect", x, y, 215, 50, yaw, 0.7])

# The way in: the helicopter that didn't make it.
prop("TransportHelicopter", *CRASH, yaw=-152, pitch=-7, roll=14, sink=70, cull=12000, ao=700)
for dx, dy, s in ((-250, -420, 1.5), (330, -330, 1.0), (520, 250, 1.8)):
    x, y = CRASH[0] + dx, CRASH[1] + dy
    inst("SM_Mis_Flame", "Flame", x, y, H(x, y) - 5, rng.uniform(0, 90), s, collide=False, cull=9000)
for dx, dy, k, r in ((-250, -420, 1.0, 1500), (520, 250, 0.8, 1300)):
    x, y = CRASH[0] + dx, CRASH[1] + dy
    light(x, y, H(x, y) + 140, FIRE, k, r, ["Flicker"])
for name, dx, dy, yaw in (("WeaponCases", -700, -560, 30), ("AirdropCrate", -860, -380, 75), ("JerryCan", -540, -700, 10)):
    prop(name, CRASH[0] + dx, CRASH[1] + dy, yaw)

# Camp in a clearing on the path; cover to sneak round on both sides.
cx, cy = CAMP
for dx, dy, yaw in ((260, 520, -120), (560, 330, -160), (90, -560, 95)):
    inst("SM_Mis_Tent", "Tent", cx + dx, cy + dy, H(cx + dx, cy + dy), yaw, 1.0)
    L["ao"].append(["rect", cx + dx, cy + dy, 160, 150, yaw, 0.7])
for i in range(7):
    a = i / 7 * 6.28
    inst("SM_Mis_Rock_1", "Rock", cx + 55 * math.cos(a), cy + 180 + 55 * math.sin(a), H(cx, cy + 180) - 4, i * 50, 0.2)
inst("SM_Mis_Flame", "Flame", cx, cy + 180, H(cx, cy + 180), 0, 0.75, collide=False)
light(cx, cy + 180, H(cx, cy + 180) + 110, FIRE, 1.0, 1300, ["Flicker"])
for name, dx, dy, yaw in (("SandbagWall", -830, -190, 0), ("SandbagWall", -830, -95, 0), ("MilitaryJeep", 640, 60, 115), ("Generator", 330, -600, 80),
                          ("AmmoCrate", 190, 330, 20), ("TacticalTable", -220, 470, 10), ("FoldingChair", -110, 270, 200), ("FoldingChair", 120, 250, 150),
                          ("OilDrum_Rusty", 200, -640, 0), ("OilDrum_Rusty", 150, -690, 60), ("SandbagWall", -380, -430, 20), ("SandbagWall", -380, 520, -15),
                          ("WeaponRack", 400, 560, -120), ("JerryCan", 300, -500, 40), ("Pallet", 30, -380, 12), ("SandbagStack", 760, 180, 180)):
    prop(name, cx + dx, cy + dy, yaw, ao=70 if name != "MilitaryJeep" else 190)
light(cx + 250, cy - 470, H(cx, cy) + 230, COLD, 0.45, 900)
light(cx + 330, cy + 480, H(cx, cy) + 170, WARM, 0.4, 700)

# Bridge and its guard post.
n = int(round(BLEN / 400))
for i in range(n):
    t = (i + 0.5) / n
    inst("SM_Mis_Pier", "Pier", BR0[0] + t * (BR1[0] - BR0[0]), BR0[1] + t * (BR1[1] - BR0[1]), 1006, BYAW, (BLEN / n / 400, 0.72, 1))
for bx, off, yaw, name in ((12700, 190, 0, "SandbagWall"), (12700, 290, 0, "SandbagWall"), (12820, -230, 10, "SandbagWall"), (13000, 330, 160, "OilDrum_Rusty"),
                           (12950, -360, 40, "SandbagStack"), (10700, 240, 10, "SandbagWall")):
    prop(name, bx, PY(bx) + off, yaw + BYAW, ao=70)
for x, o in ((10850, 230), (12560, -230)):
    prop("StreetLamp", x, PY(x) + o, 90 if o < 0 else -90, cull=7000)
    light(x, PY(x) + o * 0.8, H(x, PY(x) + o) + 375, WARM, 0.75, 1100)

# ------------------------------------------------------------------------------------------------------------ favela
STUCCO = [(0.80, 0.42, 0.28), (0.85, 0.66, 0.30), (0.35, 0.55, 0.62), (0.75, 0.72, 0.64), (0.45, 0.62, 0.48), (0.78, 0.48, 0.48), (0.42, 0.45, 0.66),
          (0.88, 0.80, 0.58), (0.60, 0.34, 0.30)]
PAINT = [(0.25, 0.42, 0.5), (0.5, 0.2, 0.14), (0.2, 0.36, 0.24), (0.6, 0.5, 0.2), (0.45, 0.45, 0.45), (0.16, 0.2, 0.34)]
FLOOR = 275.0


def module(mesh, x, y, z, yaw, paint=None, lit=0.0, scale=1.0, cull=7000):
    p = paint if paint is not None else PAINT[rng.integers(len(PAINT))]
    inst(mesh, "Module", x, y, z, yaw, scale, custom=(*p, lit, rng.random()), collide=False, cull=cull)


def facade(side, x0, x1, y0, y1, z0, floors, shop):
    """Doors and windows along one wall that faces a street. side: X x Y y = the wall's outward direction."""
    yaw = {"X": 0, "x": 180, "Y": 90, "y": -90}[side]
    out = {"X": (1, 0), "x": (-1, 0), "Y": (0, 1), "y": (0, -1)}[side]
    length = (y1 - y0) if side in "Xx" else (x1 - x0)
    slots = max(1, int(length // 190))

    def at(s):
        if side in "Xx":
            return (x1 if side == "X" else x0), y0 + s
        return x0 + s, (y1 if side == "Y" else y0)

    door = rng.integers(slots)
    for f in range(floors):
        for i in range(slots):
            x, y = at(length * (i + 0.5) / slots)
            gz = H(x + out[0] * 40, y + out[1] * 40)
            z = z0 + f * FLOOR
            if f == 0:
                if any(a - 60 < x < b + 60 for a, b, *_ in W.STAIRS):
                    continue
                if i == door and shop and length > 330:
                    module("SM_Mis_Shutter", x, y, gz, yaw)
                    if rng.random() < 0.6:
                        module("SM_Mis_Awning", x, y, gz + 235, yaw)
                elif i == door:
                    module("SM_Mis_Door", x, y, gz, yaw)
                    if rng.random() < 0.45:
                        light(x + out[0] * 45, y + out[1] * 45, gz + 235, WARM, 0.42, 620)
                elif rng.random() < 0.7:
                    module("SM_Mis_WindowBars", x, y, gz + 95, yaw, lit=rng.uniform(0.4, 1) if rng.random() < 0.3 else 0)
            else:
                r = rng.random()
                if r < 0.16:
                    module("SM_Mis_Balcony", x, y, z + 12, yaw)
                    module("SM_Mis_Door", x, y, z + 12, yaw)
                elif r < 0.85:
                    module("SM_Mis_WindowShutter" if rng.random() < 0.55 else "SM_Mis_WindowBars", x, y, z + 90, yaw,
                           lit=rng.uniform(0.4, 1.0) if rng.random() < 0.38 else 0.0)
                    if rng.random() < 0.22:
                        inst("SM_Favela_WindowAC", "-", x + out[0] * 2, y + out[1] * 2, z + 55, yaw, custom=(1, 1, 1, 1, 0), collide=False, cull=4500)
    if rng.random() < 0.3:
        x, y = at(rng.uniform(90, max(91, length - 90)))
        inst("SM_Favela_Ivy", "-", x + out[0] * 3, y + out[1] * 3, z0 + rng.uniform(40, 260), yaw, rng.uniform(1.0, 1.6), collide=False, cull=4500)


def brick_tint():
    """The brick texture is fire-engine red; this takes it to weathered clay, a little different per house."""
    k = rng.uniform(0.7, 1.0)
    return 0.52 * k, 0.86 * k * rng.uniform(0.9, 1.1), 1.0 * k


def house(x0, x1, y0, y1):
    mx, my = (x0 + x1) / 2, (y0 + y1) / 2
    top = float(W.base(x0 + 30))
    low = min(H(x, y) for x in (x0, x1) for y in (y0, y1))
    floors = int(rng.choice([1, 2, 3, 4], p=[0.2, 0.42, 0.3, 0.08]))
    kind = rng.choice(["Stucco", "Brick", "Cinder", "Concrete"], p=[0.52, 0.28, 0.12, 0.08])
    tint = STUCCO[rng.integers(len(STUCCO))] if kind == "Stucco" else brick_tint() if kind == "Brick" else tuple(rng.uniform(0.75, 1.05) for _ in range(3))
    peel = rng.uniform(0.4, 1.7)
    cube(kind, x0, x1, y0, y1, low - 60, top + FLOOR, tint, peel, low)
    for f in range(1, floors):
        k2 = kind if rng.random() < 0.7 else "Brick"
        cube(k2, x0, x1, y0, y1, top + f * FLOOR, top + (f + 1) * FLOOR, tint if k2 == kind else brick_tint(), peel, low)
        cube("Concrete", x0 - 9, x1 + 9, y0 - 9, y1 + 9, top + f * FLOOR - 12, top + f * FLOOR + 10, collide=False)
    roof = top + floors * FLOOR
    cube("Concrete", x0 - 12, x1 + 12, y0 - 12, y1 + 12, roof - 14, roof + 10)
    L["ao"].append(["rect", mx, my, (x1 - x0) / 2 + 45, (y1 - y0) / 2 + 45, 0, 0.8])
    r = rng.random()
    if r < 0.35:
        for px in (x0 + 18, x1 - 18):
            for py in (y0 + 18, y1 - 18):
                inst("SM_Favela_RebarColumn", "-", px, py, roof + 8, 0, (1, 1, rng.uniform(0.5, 0.9)), custom=(1, 1, 1, 1, 0), collide=False, cull=5000)
    elif r < 0.7:
        cube("Metal", x0 - 35, x1 + 35, y0 - 35, y1 + 35, roof + 60, roof + 64, (0.62, 0.5, 0.42), pitch=rng.uniform(4, 8), collide=False)
        cube(kind, x0, x1, y0, y0 + 14, roof, roof + 60, tint, peel, low, collide=False)
        cube(kind, x0, x1, y1 - 14, y1, roof, roof + 60, tint, peel, low, collide=False)
    if rng.random() < 0.5:
        inst("SM_Favela_WaterTank", "-", rng.uniform(x0 + 90, x1 - 90), rng.uniform(y0 + 90, y1 - 90), roof + 8, rng.uniform(0, 360),
             custom=(0.25, 0.45, 0.75, 1, 0), collide=False, cull=6000)
    if rng.random() < 0.5:
        inst("SM_Favela_SatelliteDish", "-", x0 + 40, y0 + 40, roof + 8, rng.uniform(-60, 60), collide=False, cull=3500)
    shop = rng.random() < 0.35
    for side, px, py in (("X", x1 + 70, my), ("x", x0 - 70, my), ("Y", mx, y1 + 70), ("y", mx, y0 - 70)):
        if W.in_street(px, py) or px < 13990 or (px > 23700 and abs(py) < 3000):
            facade(side, x0, x1, y0, y1, top, floors, shop)


def split(a, b, lo, hi):
    count = max(1, int(round((b - a) / rng.uniform(lo, hi))))
    w = rng.uniform(0.8, 1.2, count)
    e = a + (b - a) * np.concatenate([[0], np.cumsum(w) / w.sum()])
    return list(zip(e[:-1], e[1:]))


TERRACE = [14000, 15800, 16450, 18400, 19050, 21200, 21850, 23700]
for bx0, bx1, by0, by1 in W.BLOCKS:
    cuts = [bx0] + [t for t in TERRACE if bx0 < t < bx1] + [bx1]
    for a, b in zip(cuts[:-1], cuts[1:]):
        for p, q in split(by0, by1, 560, 760):
            for u, v in split(a, b, 420, 640):
                house(u, v, p, q)

# Stairs
for x0, x1, yc, w in W.STAIRS:
    z0, z1 = float(W.base(x0)), float(W.base(x1))
    n = 14
    for i in range(n):
        top = z0 + (z1 - z0) * i / n + 1
        cube("Concrete", x0 + (x1 - x0) * i / n, x0 + (x1 - x0) * (i + 1) / n + 1, yc - w / 2, yc + w / 2, top - 70, top, base=-9999)
    L["ao"].append(["rect", (x0 + x1) / 2, yc, (x1 - x0) / 2, w / 2, 0, 0.35])
    # Whatever the flight doesn't cover of the street is a wall.
    for sx0, sx1, sy0, sy1 in W.STREETS:
        if sx0 <= x0 and sx1 >= x1 and sy0 <= yc <= sy1:
            for lo, hi in ((sy0, yc - w / 2), (yc + w / 2, sy1)):
                if hi - lo > 5:
                    cube("Cinder", x0 - 10, x1 + 10, lo, hi, z1 - 50, z0 + 95, base=z1)

# Hillside above the streets: boxes with lit windows, only looked at.
for sgn in (-1, 1):
    for row in range(7):
        y = sgn * (3550 + row * 620) - 125
        x = 13900.0
        while x < 23900 - row * 250:
            w, d = rng.uniform(380, 620), rng.uniform(380, 520)
            z = H(x + w / 2, y)
            h = rng.uniform(320, 820)
            kind = rng.choice(["Stucco", "Brick", "Cinder"], p=[0.55, 0.35, 0.1])
            cube(kind, x, x + w, y - d / 2, y + d / 2, z - 260, z + h, STUCCO[rng.integers(len(STUCCO))] if kind == "Stucco" else brick_tint() if kind == "Brick" else (0.9, 0.9, 0.9), 1.0, z, collide=False)
            cube("Concrete", x - 10, x + w + 10, y - d / 2 - 10, y + d / 2 + 10, z + h, z + h + 14, collide=False)
            for front, yaw, wx, wy in ((True, -90 * sgn, x + w / 2, y - sgn * d / 2), (False, 0, x + w, y)):
                for f in range(int(h // 270)):
                    for o in (-0.27, 0.27):
                        if rng.random() < 0.62:
                            module("SM_Mis_WindowShutter", wx + (o * w if front else 0), wy + (0 if front else o * d), z + 80 + f * 270, yaw,
                                   lit=rng.uniform(0.5, 1.0) if rng.random() < 0.42 else 0, cull=0)
            x += w + rng.uniform(-10, 120)

# Entrance to the neighbourhood.
zf = 1000.0
for y in (-290, 290):
    cube("Concrete", 13900, 13960, y - 30, y + 30, zf - 40, zf + 430)
cube("Cinder", 13905, 13955, -330, 330, zf + 360, zf + 450)
L["texts"].append(dict(x=13902, y=0, z=zf + 405, yaw=180, text="ROCHA VELHA", size=62, color=[255, 190, 70]))
for x, y, yaw in ((13700, 620, 80), (13500, -700, 100)):
    prop("Car_RustedHatchback", x, y, yaw, ao=170)
for x, y, name in ((13350, 260, "SandbagWall"), (13350, -330, "OilDrum_Rusty"), (13420, -380, "TireStack"), (13150, 780, "TrashBags")):
    prop(name, x, y, 5, ao=70)

# Street furniture: cover where the fights are.
for name, x, y, yaw in (("Motorcycle_Old", 14500, 205, 8), ("BeerCrates", 14870, -205, 0), ("GasCylinder_LPG", 14820, -215, 0), ("PatioChair", 15480, 190, -70),
                        ("OilDrum_Rusty", 15640, -190, 0), ("CinderWall_Broken", 15250, 150, 90), ("TrashBags", 15060, -700, 0), ("BeerCrates", 15290, -1250, 90),
                        ("CinderWall_Broken", 16760, 620, 90), ("TrashBags", 16500, -620, 40), ("OilDrum_Rusty", 16890, -900, 0), ("TireStack", 16520, 1380, 0),
                        ("FoodStall", 17450, 1340, -90), ("Motorcycle_Old", 17150, 1010, 5), ("BeerCrates", 17900, 1015, 0), ("CinderWall_Broken", 18080, 1290, 5),
                        ("GasCylinder_LPG", 17300, -1480, 0), ("TrashBags", 18200, -1710, 60), ("OilDrum_Rusty", 17750, -1480, 0)):
    prop(name, x, y, yaw, z=float(W.base(x)), ao=65)
# Square: the radio, and things to hide behind.
zs = 500.0
RADIO = (20780.0, -330.0)
prop("TacticalTable", *RADIO, 180, z=zs, ao=90)
prop("FieldRadioStation", RADIO[0], RADIO[1], 180, z=zs + 88, tags=["Remove:Radio"])
prop("ControlCabinet", RADIO[0] + 190, RADIO[1] - 190, 180, z=zs, ao=90)
prop("Generator", RADIO[0] + 150, RADIO[1] + 190, 180, z=zs, ao=110)
for name, x, y, yaw in (("Car_RustedHatchback", 20100, 620, 65), ("FoodStall", 19500, -650, 90), ("SandbagWall", 20450, -520, 180), ("SandbagWall", 20450, -420, 180),
                        ("SandbagWall", 20450, -190, 180), ("TireStack", 19300, 420, 0), ("OilDrum_Rusty", 19360, 490, 0), ("CinderWall_Broken", 20150, 950, 60),
                        ("CinderWall_Broken", 20050, -1150, 100), ("BeerCrates", 20950, 900, 0), ("PatioChair", 20600, 1150, 30), ("PatioChair", 20720, 1260, 200),
                        ("JerseyBarrier", 20900, 260, 90), ("JerseyBarrier", 20350, 330, 20), ("TrashBags", 19250, -1650, 0), ("Motorcycle_Old", 19400, 1330, 0)):
    prop(name, x, y, yaw, z=zs, ao=75)
inst("SM_Favela_Banana", "-", 20000, -1500, zs + 80, 40, 1.0, collide=False)
inst("SM_Favela_Banana", "-", 20800, 1300, zs + 80, 160, 0.9, collide=False)
# Gate at the top of the last stairs, opened by the radio.
for y in (-126, 126):
    prop("Gate_BarbedWire", 21190, y, 0, z=zs, tags=["Remove:Radio"], cull=0)
cube("Concrete", 21150, 21230, -290, -235, zs - 20, zs + 300)
cube("Concrete", 21150, 21230, 235, 290, zs - 20, zs + 300)
for name, x, y, yaw in (("TrashBags", 22150, 205, 0), ("CinderWall_Broken", 22500, -150, 90), ("OilDrum_Rusty", 22900, 195, 0), ("TireStack", 22960, 200, 0),
                        ("Motorcycle_Old", 23250, -190, 0), ("CinderWall_Broken", 23350, 140, 80)):
    prop(name, x, y, yaw, z=250.0, ao=65)
for x, y, r in ((14300, -190, 90), (15700, 200, -90), (16930, 430, 180), (17700, 985, 90), (18330, 1410, -90), (19300, 400, 0), (20300, -1660, 90), (20400, 1390, -90),
                (21120, 330, 180), (21950, 205, -90), (22700, -205, 90), (23500, 205, -90), (16800, -1680, 90), (15180, -600, 0), (17900, -1470, -90)):
    z = float(W.base(x))
    prop("StreetLamp", x, y, r, z=z, cull=6000)
    light(x, y, z + 375, WARM if rng.random() < 0.8 else COLD, 0.85, 1050)
light(RADIO[0] - 60, RADIO[1], zs + 260, COLD, 0.7, 700)
# Wires and washing overhead.
for x, y0, y1, dz in ((14350, -270, 270, 520), (14900, -270, 270, 470), (15600, -270, 270, 560), (16700, 960, -300, 500), (17400, 940, 1460, 480), (18050, 940, 1460, 530),
                      (19300, -500, 1460, 620), (20200, -1760, 1460, 640), (22200, -270, 270, 500), (22900, -270, 270, 540), (23400, -270, 270, 480)):
    z = float(W.base(x)) + dz
    for k in range(2):
        a, b = (x + k * 45, y0, z + k * 25), (x + rng.uniform(-200, 200), y1, z + rng.uniform(-40, 60))
        ln = math.dist(a, b)
        inst("SM_Favela_Cable", "-", *a, math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])), (ln / 100, 1.6, 1.6),
             pitch=math.degrees(math.asin((b[2] - a[2]) / ln)), custom=(0, 0, 0, rng.random() * 6, 0), collide=False, cull=5000)
for x, y, yaw in ((14650, 0, 0), (15450, 0, 0), (17650, 1200, 0), (22450, 0, 0), (15180, -1000, 90)):
    module("SM_Mis_Laundry", x, y, float(W.base(x)) + 430, yaw, scale=(1, 1.7 if yaw == 0 else 1.15, 1))

# -------------------------------------------------------------------------------------------------- waterfront and pier
zw = 130.0
for name, x, y, yaw in (("BeachKiosk", 24450, 1500, 180), ("BeachKiosk", 24450, -1650, 170), ("JerseyBarrier", 24750, 260, 0), ("JerseyBarrier", 24750, -260, 0),
                        ("SandbagWall", 25250, 330, 180), ("SandbagWall", 25250, 430, 180), ("SandbagWall", 25250, -330, 180), ("SandbagWall", 25250, -430, 180),
                        ("SandbagWall", 25150, 620, 90), ("SandbagWall", 25150, -620, 90), ("OilDrum_Rusty", 24980, 560, 0), ("TireStack", 24960, -700, 0),
                        ("CrabPots", 25420, 520, 20), ("CrabPots", 25440, 640, 60), ("Anchor_Rusty", 25450, -540, 30), ("BoatRope_Coil", 25380, -300, 0),
                        ("Container20_Red", 24300, 2650, 35), ("Container20_Red", 24400, -2750, -20), ("PatioChair", 24700, 1380, 200), ("PatioChair", 24720, 1620, 160),
                        ("TrashBags", 24150, 620, 0), ("Motorcycle_Old", 24200, -700, 80)):
    prop(name, x, y, yaw, z=zw, ao=85, cull=7000)
for x, y, yaw in ((25950, 1500, 40), (26150, 2250, 75), (26000, -1700, -50)):
    prop("FishingBoat_Beached", x, y, yaw, roll=9, sink=12, cull=9000, ao=160)
for x, y, yaw, name in ((26000, 900, 20, "Driftwood"), (26250, -900, 100, "Driftwood"), (26600, 2700, 0, "Tetrapod"), (26550, -2800, 60, "Tetrapod"),
                        (26750, 3000, 30, "Tetrapod"), (26800, -3050, 10, "Rocks_Cluster"), (25900, -2500, 90, "LifeguardTower")):
    prop(name, x, y, yaw, cull=9000, ao=110)
for x, y in ((25350, 1050), (25420, 2000), (25330, -1100), (25430, -2100), (24150, 2250), (24200, -2350)):
    prop("PalmTree", x, y, float(rng.uniform(0, 360)), z=zw, cull=12000, ao=80)
for y in (-2300, -1250, -420, 420, 1250, 2300):
    prop("StreetLamp", 25480, y, 180, z=zw, cull=9000)
    light(25430, y, zw + 375, WARM, 0.8, 1100)
for i in range(10):
    inst("SM_Mis_Pier", "Pier", 25600 + i * 400, 0, 150, 0)
    if i % 3 == 2:
        prop("StreetLamp", 25600 + i * 400, 178, -90, z=150, scale=0.8, cull=9000)
        light(25600 + i * 400, 130, 150 + 300, WARM, 0.7, 900)
for name, x, y, yaw in (("CrabPots", 27200, -140, 0), ("BeerCrates", 27900, 140, 0), ("OilDrum_Rusty", 28350, -150, 0), ("BoatRope_Coil", 29200, -100, 0)):
    prop(name, x, y, yaw, z=150.0, cull=7000)
prop("Buoy", 29900, -700, 0, z=-25, cull=0)
prop("FishingBoat_Beached", 29020, 345, 180, z=-22, scale=1.05, tags=["Show:Boat"], hidden=True, cull=0)
light(29020, 330, 215, GREEN, 0.9, 900, ["Show:Boat"], hidden=True)


# --------------------------------------------------------------------------------------------------------- gameplay
def ground_point(x, y):
    """Walkable height: streets and squares follow the terraces, the bridge and the pier have decks."""
    z = 150.0 if x > 25350 else float(W.base(x)) if x > 13900 else 1008.0 if BR0[0] - 20 < x < BR1[0] + 20 and abs(y - bridge_y(x)) < 140 else H(x, y)
    return [float(x), float(y), z]


def zone(i, x, y, ext, name, objective, goal="None", point=None, seconds=0, prompt="", after="", event=""):
    L["zones"].append(dict(index=i, pos=[x, y, ground_point(x, y)[2] + 100], extent=list(ext), area=name, objective=objective, goal=goal,
                           point=point or [0, 0, 0], seconds=seconds, prompt=prompt, after=after, event=event))


START = (350.0, PY(350) - 60)
zone(0, *START, (900, 900, 500), "JUNGLE", "Reach the river")
zone(1, 10350, PY(10350), (350, 1400, 600), "RIO ESCURO", "Cross the bridge to the favela")
zone(2, 13750, 0, (300, 1500, 600), "ROCHA VELHA", "Go down through the favela")
zone(3, 16700, 0, (240, 1750, 500), "BECO DO SAPO", "Find the square with the radio")
zone(4, 19150, -150, (180, 1650, 500), "PRAÇA DA ANTENA", "Sabotage the radio", "Interact", [RADIO[0] - 40, RADIO[1], zs + 90], 3.5, "CUT THE RADIO",
     "Get through the gate to the water", "Radio")
zone(5, 24900, 0, (700, 1500, 500), "CAIS", "Hold the pier until the boat is here", "HoldOut", [25150.0, 0.0, zw + 120], 38, "BOAT INBOUND",
     "Run to the end of the pier", "Boat")
zone(6, 28950, 0, (450, 260, 350), "CAIS", "Get on the boat", "Interact", [29020.0, 150.0, 240.0], 1.8, "BOARD THE BOAT")

for i, (x, y, yaw) in enumerate(((*START, math.degrees(math.atan2(PY(900) - START[1], 550))), (10250, PY(10250), 0), (13450, 0, 0), (16550, 0, 0), (18950, 1200, 0),
                                 (24250, 0, 0), (28550, 0, 0))):
    p = ground_point(x, y)
    L["starts"].append(dict(index=i, pos=[p[0], p[1], p[2] + (125 if i == 4 else 100)], yaw=yaw))

TOWN = [["TacticalCap"], ["ChestRig"], ["TacticalCap", "ChestRig"], ["Headset", "ChestRig"], [], ["GasMask"]]


def guard(event, x, y, yaw, patrol=(), delay=0.0, sight=2300, leash=850, assault=False, name="SOLDADO", outfit=None):
    if 13900 < x < 24000 and any(a < x < b for a, b, *_ in W.STAIRS):
        raise SystemExit(f"guard on stairs at {x}")
    L["guards"].append(dict(event=event, pos=ground_point(x, y), yaw=yaw, patrol=[ground_point(*q) for q in patrol], delay=delay, sight=sight, leash=leash,
                            assault=assault, name=name, outfit=TOWN[rng.integers(len(TOWN))] if outfit is None else outfit))


def P(x, o=0):
    return float(x), PY(x) + o


guard("Zone0", *P(4300), 180, [P(4300), P(3500, 40), P(5200, -40)], 4, 1700, name="JUNGLE PATROL", outfit=["TacticalCap", "ChestRig"])
guard("Zone0", CAMP[0] - 60, CAMP[1] + 310, 200, (), 6, 1800, name="CAMP", outfit=["ChestRig"])
guard("Zone0", CAMP[0] + 350, CAMP[1] - 100, 180, [(CAMP[0] + 350, CAMP[1] - 100), (CAMP[0] - 600, CAMP[1] - 20), (CAMP[0] - 200, CAMP[1] + 60)], 8, 1800, name="CAMP", outfit=["TacticalCap"])
guard("Zone0", *P(8700), 180, [P(8700), P(9600), P(8000)], 14, 1700, name="JUNGLE PATROL", outfit=["Headset", "ChestRig"])
guard("Zone1", *P(12900, 60), 180, (), 0, 2300, name="BRIDGE", outfit=["ChestRig"])
guard("Zone1", *P(12650, -60), 180, [P(12650, -60), (BR0[0] + 500, bridge_y(BR0[0] + 500))], 1, 2100, name="BRIDGE", outfit=["TacticalCap", "ChestRig"])
guard("Zone1", 13600, -200, 180, [(13600, -200), (13600, 350)], 4, 2300, name="LOOKOUT")
guard("Zone2", 15000, 60, 180, [(15000, 60), (15600, -80)], 0, name="LOOKOUT")
guard("Zone2", 15180, -900, 90, [(15200, -400), (15200, -1500)], 2, 1500, name="ALLEY")
guard("Zone2", 16700, 500, -90, [(16700, 400), (16700, -900)], 3)
guard("Zone3", 18000, 1150, 180, [(18250, 1120), (17300, 1150)], 0)
guard("Zone3", 17900, -1600, 180, [(18200, -1600), (17200, -1600)], 1, 1600, name="ALLEY")
guard("Zone3", 20650, -330, 180, (), 5, 2600, name="RADIO MAN", outfit=["Headset", "ChestRig"])
guard("Zone3", 19700, 900, 180, [(19700, 900), (20500, 700)], 6.5)
guard("Zone3", 19700, -1000, 0, [(19700, -1000), (20700, -900)], 8)
guard("Radio", 22250, 40, 180, (), 1.0, assault=True)
guard("Radio", 22500, 60, 180, (), 2.2, assault=True)
guard("Radio", 23350, -40, 180, (), 4.0, name="LOOKOUT")
guard("Zone5", 24500, 2350, -60, (), 3, assault=True)
guard("Zone5", 24800, 2400, -60, (), 4.5, assault=True)
guard("Zone5", 24500, -2250, 60, (), 13, assault=True)
guard("Zone5", 24800, -2300, 60, (), 14.5, assault=True)
guard("Zone5", 23300, 30, 0, (), 24, assault=True)
guard("Zone5", 23100, -60, 0, (), 25.5, assault=True)

L["route"] = [ground_point(*P(x)) for x in range(700, 10900, 400)] + [ground_point(*BR0), ground_point((BR0[0] + BR1[0]) / 2, (BR0[1] + BR1[1]) / 2), ground_point(*BR1),
                                                                       ground_point(*P(12950)), ground_point(13500, 0)]
L["route"] += [ground_point(x, y) for x, y in ((14400, 0), (15250, -80), (15780, 0), (16480, 0), (16560, 300), (16560, 900), (16800, 1130), (17100, 1170), (17850, 1120), (18380, 1200),
                                               (19100, 1200), (19400, 900), (20300, 80), (20560, -40), (20640, -300), (20700, 0), (20950, 30), (21180, 0), (21880, 0), (22600, 60), (23500, -20),
                                               (24300, 0), (24900, 0), (25420, 0), (26500, -20), (27600, 0), (28700, 0), (29000, 80))]


def wall(x0, y0, x1, y1, z=700, h=1800):
    L["blockers"].append([(x0 + x1) / 2, (y0 + y1) / 2, z, math.degrees(math.atan2(y1 - y0, x1 - x0)), math.hypot(x1 - x0, y1 - y0) + 60, 80, h])


# Invisible walls: along the jungle valley, round the beach, and beside the pier where the water is deep.
xs = list(range(-1300, 13700, 600)) + [14100]
for s, lim in ((1, 2650), (-1, 2750)):
    for a, b in zip(xs[:-1], xs[1:]):
        wall(a, PY(a) + s * lim, b, PY(b) + s * lim, 1300)
    wall(23650, s * 2900, 27300, s * 2900, 300)
    wall(27300, s * 2900, 27300, s * 225, 100)
    wall(27300, s * 225, 29600, s * 225, 300, 700)
wall(-1300, -2800, -1300, 2800, 1500)
wall(29590, -260, 29590, 260, 300, 700)

# Decks: the pier meshes are all planks and posts, so a flat box carries the player. Low invisible rails keep bodies on the bridge.
BM = ((BR0[0] + BR1[0]) / 2, (BR0[1] + BR1[1]) / 2)
L["decks"] = [[BM[0], BM[1], 996, BYAW, BLEN + 30, 290, 20], [27400, 0, 140, 0, 4000, 400, 20]]
s_, c_ = math.sin(math.radians(BYAW)), math.cos(math.radians(BYAW))
for o in (-142, 142):
    L["blockers"].append([BM[0] - s_ * o, BM[1] + c_ * o, 1070, BYAW, BLEN - 60, 16, 170])

# Look of the level along X; AFPSMissionAtmosphere blends between these.
L["moods"] = [
    dict(x=0, fog=0.21, start=250, fogcolor=(0.017, 0.034, 0.040), key=0.55, keycolor=(0.42, 0.62, 1.0), sky=0.55, dawn=0.0, exposure=0.75, jungle=0.9, town=0.0, sea=0.0),
    dict(x=6500, fog=0.19, start=250, fogcolor=(0.017, 0.034, 0.040), key=0.60, keycolor=(0.42, 0.62, 1.0), sky=0.55, dawn=0.0, exposure=0.75, jungle=0.85, town=0.0, sea=0.0),
    dict(x=11500, fog=0.09, start=400, fogcolor=(0.018, 0.032, 0.044), key=0.75, keycolor=(0.45, 0.64, 1.0), sky=0.6, dawn=0.08, exposure=0.7, jungle=0.7, town=0.12, sea=0.0),
    dict(x=14500, fog=0.030, start=500, fogcolor=(0.022, 0.030, 0.048), key=0.75, keycolor=(0.50, 0.64, 1.0), sky=0.65, dawn=0.22, exposure=0.6, jungle=0.28, town=0.55, sea=0.0),
    dict(x=19500, fog=0.010, start=700, fogcolor=(0.045, 0.040, 0.058), key=0.85, keycolor=(0.66, 0.66, 0.95), sky=0.75, dawn=0.45, exposure=0.4, jungle=0.06, town=0.7, sea=0.10),
    dict(x=23800, fog=0.007, start=1200, fogcolor=(0.13, 0.085, 0.085), key=1.3, keycolor=(1.0, 0.70, 0.52), sky=0.95, dawn=0.78, exposure=0.1, jungle=0.0, town=0.35, sea=0.55),
    dict(x=28500, fog=0.006, start=1500, fogcolor=(0.24, 0.14, 0.11), key=2.0, keycolor=(1.0, 0.62, 0.40), sky=1.2, dawn=1.0, exposure=0.0, jungle=0.0, town=0.08, sea=0.95),
]


def cam(name, x, y, up, yaw, pitch=-6):
    p = ground_point(x, y)
    L["cameras"].append(dict(name=name, pos=[p[0], p[1], p[2] + up], yaw=yaw, pitch=pitch))


cam("Shot01_Crash", 500, PY(500) - 150, 190, 42, -2)
cam("Shot02_Path", 3000, PY(3000), 180, 25, -4)
cam("Shot03_Camp", CAMP[0] - 1250, CAMP[1] - 250, 210, 12, -5)
cam("Shot04_River", 10500, PY(10500) + 330, 260, -8, -8)
cam("Shot05_Edge", 12900, 250, 230, -3, 3)
cam("Shot06_Street", 14150, -100, 190, 2, 0)
cam("Shot07_Stairs", 15700, 60, 230, 0, -10)
cam("Shot08_Alley", 17000, 1150, 190, 3, 0)
cam("Shot09_Square", 18900, 1200, 330, -48, -8)
cam("Shot10_Gate", 20200, 100, 190, -3, -2)
cam("Shot11_Down", 21250, 0, 260, 0, -7)
cam("Shot12_Cais", 24000, -300, 230, 12, -3)
cam("Shot13_Pier", 25300, -60, 200, 2, -2)
cam("Shot14_BackAtTown", 28700, 60, 230, 180, 4)

with open(os.path.join(OUT, "layout.json"), "w", encoding="utf-8") as f:
    json.dump(L, f)
n = sum(len(v) for v in L["instances"].values())
print(f"{n} instances in {len(L['instances'])} groups, {len(trees)} trees, {len(L['props'])} props, {len(L['lights'])} lights, {len(L['guards'])} guards, "
      f"{len(L['blockers'])} blockers, {len(L['route'])} route points")
for k, v in sorted(L["instances"].items(), key=lambda kv: -len(kv[1]))[:30]:
    print(f"  {len(v):5d} {k}")
