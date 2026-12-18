"""UE (headless): builds favela streets from the same parts as mission one (make_layout.py). Import it from a map script, do not run it.

Everything goes into a Kit first: houses, steps, walls with openings. flush() then makes one AFPSMissionInstances per mesh and
material. reuse() takes over a part of mission one's town as it stands, so the same hill comes back without a copy of its generator.
"""
import random

import unreal

from level_kit import CUBE, V, R, climb_over, mesh, spawn, static

FAVELA = "/Game/Environment/Favela/Materials/MI_Favela_"
FLOOR = 275.0
STUCCO = [(0.80, 0.42, 0.28), (0.85, 0.66, 0.30), (0.35, 0.55, 0.62), (0.75, 0.72, 0.64), (0.45, 0.62, 0.48), (0.78, 0.48, 0.48), (0.42, 0.45, 0.66), (0.88, 0.80, 0.58), (0.60, 0.34, 0.30)]
PAINT = [(0.25, 0.42, 0.5), (0.5, 0.2, 0.14), (0.2, 0.36, 0.24), (0.6, 0.5, 0.2), (0.45, 0.45, 0.45), (0.16, 0.2, 0.34)]
YAW = {"X": 0, "x": 180, "Y": 90, "y": -90}  # which way a wall faces: X and Y along the axis, x and y against it
OUT = {"X": (1, 0), "x": (-1, 0), "Y": (0, 1), "y": (0, -1)}


class Kit:
    def __init__(self, seed=5):
        self.rng = random.Random(seed)
        self.groups = {}

    # ------------------------------------------------------------------------------------------------ the parts
    def inst(self, name, material, x, y, z, yaw=0.0, scale=1.0, pitch=0.0, roll=0.0, custom=(), collide=True, cull=0):
        s = scale if isinstance(scale, tuple) else (scale,) * 3
        self.groups.setdefault(f"{name}|{material}|{int(collide)}|{cull}", []).append([float(v) for v in (x, y, z, pitch, yaw, roll, *s, *custom)])

    def cube(self, material, x0, x1, y0, y1, z0, z1, tint=(1, 1, 1), peel=1.0, base=None, collide=True, pitch=0.0, cull=0):
        self.inst("Cube", material, (x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2, 0, ((x1 - x0) / 100, (y1 - y0) / 100, (z1 - z0) / 100), pitch=pitch,
                  custom=(*tint, peel, z0 if base is None else base), collide=collide, cull=cull)

    def module(self, name, x, y, z, yaw, paint=None, cull=7000):
        self.inst("SM_Mis_" + name, "Module", x, y, z, yaw, custom=(*(paint or self.rng.choice(PAINT)), 0.0, self.rng.random()), collide=False, cull=cull)

    def part(self, name, x, y, z, yaw=0.0, scale=1.0, custom=(), cull=5000):
        self.inst("SM_Favela_" + name, "-", x, y, z, yaw, scale, custom=custom, collide=False, cull=cull)

    def clay(self):
        k = self.rng.uniform(0.7, 1.0)
        return 0.52 * k, 0.86 * k * self.rng.uniform(0.9, 1.1), 1.0 * k

    def skin(self):
        """A wall material with its tint."""
        kind = self.rng.choices(("Stucco", "Brick", "Cinder", "Concrete"), (0.56, 0.28, 0.10, 0.06))[0]
        return kind, self.rng.choice(STUCCO) if kind == "Stucco" else self.clay() if kind == "Brick" else (self.rng.uniform(0.75, 1.05),) * 3

    def facade(self, side, x0, x1, y0, y1, base, floors, shop=False, first=0):
        """Doors and windows along one wall. first: the lowest floor that gets them."""
        along_y = side in "Xx"
        length = (y1 - y0) if along_y else (x1 - x0)
        slots = max(1, int(length // 190))
        door, yaw, rng = self.rng.randrange(slots), YAW[side], self.rng
        for f in range(first, floors):
            for i in range(slots):
                s = length * (i + 0.5) / slots
                x, y = ((x1 if side == "X" else x0), y0 + s) if along_y else (x0 + s, (y1 if side == "Y" else y0))
                z = base + f * FLOOR
                if f == 0:
                    if i == door and shop and length > 330:
                        self.module("Shutter", x, y, z, yaw)
                        if rng.random() < 0.6:
                            self.module("Awning", x, y, z + 235, yaw)
                    elif i == door:
                        self.module("Door", x, y, z, yaw)
                    elif rng.random() < 0.75:
                        self.module("WindowBars", x, y, z + 95, yaw)
                else:
                    r = rng.random()
                    if r < 0.16:
                        self.module("Balcony", x, y, z + 12, yaw)
                        self.module("Door", x, y, z + 12, yaw)
                    elif r < 0.85:
                        self.module(rng.choice(("WindowShutter", "WindowShutter", "WindowBars")), x, y, z + 90, yaw)
                        if rng.random() < 0.22:
                            self.part("WindowAC", x + OUT[side][0] * 2, y + OUT[side][1] * 2, z + 55, yaw, custom=(1, 1, 1, 1, 0), cull=4500)

    def roof_things(self, x0, x1, y0, y1, roof, many=1.0):
        rng = self.rng
        if rng.random() < 0.35 * many:
            for px in (x0 + 18, x1 - 18):
                for py in (y0 + 18, y1 - 18):
                    self.part("RebarColumn", px, py, roof - 2, 0, (1.0, 1.0, rng.uniform(0.5, 0.9)), custom=(1, 1, 1, 1, 0))
        if rng.random() < 0.6 * many:
            self.part("WaterTank", rng.uniform(x0 + 90, x1 - 90), rng.uniform(y0 + 90, y1 - 90), roof - 2, rng.uniform(0, 360), custom=(0.25, 0.45, 0.75, 1, 0), cull=8000)
        if rng.random() < 0.5 * many:
            self.part("SatelliteDish", x0 + 40, y0 + 40, roof - 2, rng.uniform(-60, 60), cull=3500)

    def house(self, x0, x1, y0, y1, base, floors=None, faces="", deep=60, things=1.0):
        """faces: the sides that get doors and windows, e.g. "Xy"."""
        rng = self.rng
        floors = floors or rng.choices((1, 2, 3, 4), (0.2, 0.42, 0.3, 0.08))[0]
        kind, tint = self.skin()
        peel = rng.uniform(0.4, 1.7)
        self.cube(kind, x0, x1, y0, y1, base - deep, base + FLOOR, tint, peel, base)
        for f in range(1, floors):
            same = rng.random() < 0.7
            self.cube(kind if same else "Brick", x0, x1, y0, y1, base + f * FLOOR, base + (f + 1) * FLOOR, tint if same else self.clay(), peel, base)
            self.cube("Concrete", x0 - 9, x1 + 9, y0 - 9, y1 + 9, base + f * FLOOR - 12, base + f * FLOOR + 10, collide=False)
        roof = base + floors * FLOOR + 10
        self.cube("Concrete", x0 - 12, x1 + 12, y0 - 12, y1 + 12, roof - 24, roof)
        self.roof_things(x0, x1, y0, y1, roof, things)
        shop = rng.random() < 0.35
        for side in faces:
            self.facade(side, x0, x1, y0, y1, base, floors, shop)
        return roof

    def row(self, x0, x1, y0, y1, base, faces, widths=(420, 640), floors=None, deep=60):
        """Houses next to each other along X."""
        count = max(1, round((x1 - x0) / self.rng.uniform(*widths)))
        parts = [self.rng.uniform(0.8, 1.2) for _ in range(count)]
        x = x0
        for p in parts:
            w = (x1 - x0) * p / sum(parts)
            self.house(x, x + w, y0, y1, base, floors, faces, deep)
            x += w

    def low(self, x0, x1, y0, y1, base, roof, faces="", tint=None):
        """A house with a flat roof at exactly this height, to walk on."""
        kind, own = self.skin()
        self.cube(kind, x0, x1, y0, y1, base - 60, roof - 24, tint or own, self.rng.uniform(0.6, 1.4), base)
        self.cube("Concrete", x0 - 8, x1 + 8, y0 - 8, y1 + 8, roof - 24, roof)
        for side in faces:
            self.facade(side, x0, x1, y0, y1, base, 1, False)

    def wall(self, x0, x1, y0, y1, z0, z1, holes=(), material="Stucco", tint=(0.75, 0.72, 0.64), peel=0.9):
        """A wall with openings. holes: (from, to, bottom, top) along the long side, in world numbers."""
        along_x = (x1 - x0) > (y1 - y0)
        a0, a1 = (x0, x1) if along_x else (y0, y1)

        def piece(a, b, lo, hi):
            if b - a > 1 and hi - lo > 1:
                self.cube(material, *((a, b, y0, y1) if along_x else (x0, x1, a, b)), lo, hi, tint, peel, z0)
        at = a0
        for lo, hi, bottom, top in sorted(holes):
            piece(at, lo, z0, z1)
            piece(lo, hi, z0, bottom)
            piece(lo, hi, top, z1)
            at = hi
        piece(at, a1, z0, z1)

    def steps(self, x0, x1, y0, y1, z0, z1, count=14, deep=70):
        """A flight along X from height z0 at x0 to z1 at x1, as in mission one: steps you really walk on."""
        for i in range(count):
            a, b = x0 + (x1 - x0) * i / count, x0 + (x1 - x0) * (i + 1) / count
            top = z0 + (z1 - z0) * (i + (1 if z1 > z0 else 0)) / count + 1
            self.cube("Concrete", a, b + 1, y0, y1, top - deep, top, base=-9999)

    def hillside(self, x0, x1, side, base, rows=7, near=2700, rise=230):
        """Houses on the slopes next to the town: only looked at."""
        rng = self.rng
        for row in range(rows):
            y, x = side * (near + row * 620), x0 + rng.uniform(0, 200)
            while x < x1:
                w, d, h = rng.uniform(380, 620), rng.uniform(380, 520), rng.uniform(320, 820)
                z = base + row * rise + rng.uniform(-40, 60)
                kind, tint = self.skin()
                self.cube(kind, x, x + w, y - d / 2, y + d / 2, z - 320, z + h, tint, 1.0, z, collide=False)
                self.cube("Concrete", x - 10, x + w + 10, y - d / 2 - 10, y + d / 2 + 10, z + h, z + h + 14, collide=False)
                for f in range(int(h // 270)):
                    for o in (-0.27, 0.27):
                        if rng.random() < 0.6:
                            self.module("WindowShutter", x + w / 2 + o * w, y - side * d / 2, z + 80 + f * 270, -90 * side, cull=0)
                if rng.random() < 0.3:
                    self.part("WaterTank", x + w / 2, y, z + h + 10, rng.uniform(0, 360), custom=(0.25, 0.45, 0.75, 1, 0), cull=0)
                x += w + rng.uniform(-10, 120)

    # ------------------------------------------------------------------------------------------ mission one's town
    def reuse(self, layout, x_min, without=()):
        """Takes over what stands beyond x_min in mission one's layout.json, except the houses with their middle in one of
        these rectangles (x0, x1, y0, y1). Nobody is home at noon: no lit windows. Returns the number of parts."""
        houses = set()
        for key, items in layout["instances"].items():
            name, material, collide, _ = key.split("|")
            if name == "Cube" and collide == "1" and material in ("Stucco", "Brick", "Cinder", "Concrete"):
                for i in items:
                    if i[8] > 2.5 and 3.5 < i[6] < 9 and 4.5 < i[7] < 9:
                        houses.add((i[0] - i[6] * 50, i[0] + i[6] * 50, i[1] - i[7] * 50, i[1] + i[7] * 50))

        def gone(h):
            x, y = (h[0] + h[1]) / 2, (h[2] + h[3]) / 2
            return x < x_min or any(a < x < b and c < y < d for a, b, c, d in without)

        def inside(x, y, rects, pad):
            return any(a - pad < x < b + pad and c - pad < y < d + pad for a, b, c, d in rects)
        dead, alive = [h for h in houses if gone(h)], [h for h in houses if not gone(h)]
        total = 0
        for key, items in layout["instances"].items():
            for i in items:
                x, y = i[0], i[1]
                if inside(x, y, dead, 45) and not inside(x, y, alive, 1):
                    continue
                if x < x_min and not inside(x, y, alive, 50):
                    continue
                if key.split("|")[1] == "Module":
                    i = i[:12] + [0.0] + i[13:]
                self.groups.setdefault(key, []).append(i)
                total += 1
        return total

    def reuse_props(self, layout, x_min, x_max, leave_out=(), without=()):
        """Mission one's things on the street, except these names and what stands in these rectangles."""
        for i, p in enumerate(layout["props"]):
            if not x_min < p["x"] < x_max or p["tags"] or p["hidden"] or p["name"] in leave_out or any(a < p["x"] < b and c < p["y"] < d for a, b, c, d in without):
                continue
            m = mesh("SM_" + p["name"])
            low = m.get_bounding_box().min.z * p["scale"]
            climb_over(static(m, (p["x"], p["y"], p["z"] - (low if abs(low) > 3 else 0)), p["yaw"], f"{p['name']}_{i}", scale=p["scale"], pitch=p["pitch"], roll=p["roll"]))

    # ------------------------------------------------------------------------------------------------ into the level
    def flush(self):
        total = 0
        for key, items in self.groups.items():
            name, material, collide, cull = key.split("|")
            a = spawn(unreal.FPSMissionInstances, (0, 0, 0), name=f"{name}_{material}_{collide}", folder="Instances")
            c = a.get_editor_property("instances")
            c.set_static_mesh(CUBE if name == "Cube" else mesh(name))
            if name == "Cube":
                c.set_material(0, unreal.load_asset(FAVELA + material))
                c.set_editor_property("component_tags", ["Concrete"])
            c.set_editor_property("cast_shadow", False)
            c.set_collision_profile_name("BlockAll" if collide == "1" else "NoCollision")
            if int(cull):
                c.set_cull_distances(int(int(cull) * 0.8), int(cull))
            numbers = len(items[0]) - 9
            a.add_copies([unreal.Transform(location=V(*i[0:3]), rotation=R(pitch=i[3], yaw=i[4], roll=i[5]), scale=V(*i[6:9])) for i in items], numbers, [v for i in items for v in i[9:]])
            total += len(items)
        self.groups = {}
        return total
