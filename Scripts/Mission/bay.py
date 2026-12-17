"""The ground of Baía Brava, mission three. Used by make_coast.py (the mesh) and create_baia_brava.py (what stands on it), so this is plain
Python: Unreal's own has no numpy.

The beach runs along X; the sea is at -Y, the land at +Y. Z 0 is low tide.

   y  -4600 ... -3500   shallow sea              y  2500 ... 2720   the sea wall, 330 cm high
   y  -3500 ...  2500   sand, going up slowly    y  2720 ... 3900   the coast road
                                                 y  3900 ...        dunes and scrub
   x  13800 ... 19800   a sandbank (the lifeguard tower) behind a channel that fills up first
"""
import math

X0, X1, Y0, Y1 = -3000, 30000, -9000, 9000
WALL_Y0, WALL_Y1, ROAD_Y1 = 2500, 2720, 3900
ROAD = 500.0


def step(a, b, v):
    t = min(1.0, max(0.0, (v - a) / (b - a)))
    return t * t * (3 - 2 * t)


def height(x, y):
    if y >= 2700:
        dunes = step(ROAD_Y1, 9000, y) * 620 + step(ROAD_Y1, 4600, y) * (70 * math.sin(x / 900 + 1.3 * math.sin(y / 800)) + 40 * math.sin(x / 370 + y / 500))
        return ROAD - 4 + dunes
    if y < -3500:
        z = (y + 3500) * 0.07
    elif y < 1500:
        z = (y + 3500) * 0.030
    else:
        z = 150 + (y - 1500) * 0.02
    ripple = 9 * math.sin(x / 310 + 1.3 * math.sin(y / 420)) + 7 * math.sin(y / 260 + x / 700) + 10 * math.sin(x / 1300 - y / 1700)
    z += ripple * step(-5000, -3000, y) * (1 - step(2000, 2500, y))
    along = step(13600, 14600, x) * (1 - step(19200, 20200, x))
    channel = step(-1900, -1400, y) * (1 - step(-300, 400, y)) * along
    bank = step(-3700, -3000, y) * (1 - step(-1900, -1400, y)) * along
    return z * (1 - channel) - 25 * channel + (85 - z) * 0.9 * bank
