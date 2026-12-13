"""Shape and layout of the mission level "Mare Escura", in Unreal units (cm; X forward along the mission, Y right, Z up).

Used by make_meshes.py (terrain), make_textures.py (ground mask) and make_layout.py (placements). Pure numpy.

  x -3000 .. 13600   night jungle: helicopter wreck, guarded camp, river with a bridge
  x 13600 .. 23700   favela on four terraces going down to the sea, with a square (radio) on the third
  x 23700 .. 25600   waterfront
  x 25600 ..         beach, sea and pier
"""
import numpy as np

X0, X1, Y0, Y1 = -3000, 33000, -9000, 9000
SEA = 0.0
RIVER_X = 11700.0
RIVER_Z = 775.0
CAMP_X = 6800.0
HALF_STREET = 250.0

_BX = [-3000, 0, 3000, 6000, 7600, 10600, 13600, 15800, 16450, 18400, 19050, 21200, 21850, 23600, 24000, 25600, 28500, 33000]
_BZ = [1420, 1400, 1300, 1180, 1180, 1000, 1000, 1000, 750, 750, 500, 500, 250, 250, 130, 130, -320, -600]

# Stair flights (x range from _BX, y centre, width).
STAIRS = [(15800, 16450, 0, 420), (15800, 16450, -1600, 280), (18400, 19050, 1200, 420), (18400, 19050, -1600, 280),
          (21200, 21850, 0, 420)]

# Streets and squares of the favela (x0, x1, y0, y1): everything else between y -2950 and 2700 is houses.
STREETS = [(13000, 16450, -250, 250), (15000, 15350, -1750, 0), (15000, 16450, -1750, -1450),
           (16450, 16950, -1750, 1450), (16950, 19050, 950, 1450), (16950, 19050, -1750, -1450),
           (19050, 21200, -1750, 1450), (21200, 23700, -250, 250)]
BLOCKS = [(14000, 16450, 250, 1450), (14000, 18400, 1450, 2700), (18400, 21200, 1450, 2700), (14000, 15000, -1750, -250),
          (15350, 16450, -1450, -250), (14000, 18400, -2950, -1750), (18400, 21200, -2950, -1750), (16950, 19050, -1450, 950),
          (21200, 23700, 250, 1450), (21200, 23700, 1450, 2700), (21200, 23700, -1750, -250), (21200, 23700, -2950, -1750)]


def smooth(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def path_y(x):
    x = np.asarray(x, float)
    w = smooth(0, 1800, x) * (1 - smooth(11000, 13200, x))
    return w * (1050 * np.sin(x / 1750) + 230 * np.sin(x / 760 + 1))


def path_dist(x, y):
    """Distance to the jungle path (exact enough for gentle curves)."""
    d = 5.0
    slope = (path_y(np.asarray(x) + d) - path_y(np.asarray(x) - d)) / (2 * d)
    return np.abs(np.asarray(y) - path_y(x)) / np.sqrt(1 + slope ** 2)


def base(x):
    return np.interp(x, _BX, _BZ)


_rng = np.random.default_rng(7)
_LAT = _rng.random((256, 256))


def vnoise(x, y):
    """Smooth value noise, period 256."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    xi, yi = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - xi, y - yi
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    g = lambda i, j: _LAT[i & 255, j & 255]
    return (g(xi, yi) * (1 - fx) * (1 - fy) + g(xi + 1, yi) * fx * (1 - fy) + g(xi, yi + 1) * (1 - fx) * fy + g(xi + 1, yi + 1) * fx * fy)


def fbm(x, y, octaves=4):
    s, a, n = 0.0, 0.5, 0.0
    for o in range(octaves):
        s = s + a * vnoise(np.asarray(x) * 2 ** o + 17 * o, np.asarray(y) * 2 ** o + 31 * o)
        n += a
        a *= 0.5
    return s / n


def river(x, y):
    """1 in the river bed, 0 on the banks."""
    c = RIVER_X + 0.16 * np.asarray(y) + 160 * np.sin(np.asarray(y) / 900)
    return 1 - smooth(260, 760, np.abs(np.asarray(x) - c))


def height(x, y):
    x, y = np.asarray(x, float), np.asarray(y, float)
    z = base(x)
    jungle = 1 - smooth(12600, 14000, x)
    d = path_dist(x, y)
    off = smooth(120, 700, d)
    camp = 1 - smooth(800, 1300, np.hypot(x - CAMP_X, y - path_y(CAMP_X)))
    bumps = (fbm(x / 620, y / 620) - 0.5) * 230 + (fbm(x / 190 + 40, y / 190, 2) - 0.5) * 46
    ridge = smooth(2300, 4300, d) * 1250 + smooth(1100, 2400, d) * 90
    g = river(x, y) * jungle
    z = z + jungle * (bumps * off * (1 - camp) + ridge * (1 - 0.85 * g)) - 330 * g
    # A shallow rut where people walk.
    z = z - jungle * 14 * (1 - smooth(60, 170, d)) * (1 - g)
    hill = (smooth(13000, 14200, x) * (1 - smooth(23700, 25600, x)))
    z = z + hill * np.clip(np.abs(y + 125) - 3000, 0, None) * 0.46 * (0.85 + 0.3 * fbm(x / 1400, y / 1400, 2))
    sand = smooth(25000, 26200, x)
    z = z + sand * ((fbm(x / 520, y / 520, 3) - 0.5) * 60) * (1 - smooth(26800, 28000, x))
    # Headlands close the bay at both ends of the beach.
    z = z + smooth(24200, 25400, x) * smooth(3600, 6500, np.abs(y)) * 900 * (1 - smooth(27500, 31000, x)) * (0.6 + 0.8 * fbm(x / 800, y / 800, 3))
    return z


def normal(x, y, e=20.0):
    dx = (height(np.asarray(x) + e, y) - height(np.asarray(x) - e, y)) / (2 * e)
    dy = (height(x, np.asarray(y) + e) - height(x, np.asarray(y) - e)) / (2 * e)
    n = np.stack([-dx, -dy, np.ones_like(dx)], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


def in_street(x, y, pad=0.0):
    return any(a - pad <= x <= b + pad and c - pad <= y <= d + pad for a, b, c, d in STREETS)
