"""UE (headless): builds /Game/NobleFermi/Maps/L_Mission_RochaVelha, mission five: the first favela again at noon, with somebody to bring down.

  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\create_rocha_velha.py -Tag RochaVelha
  .\\Scripts\\Mission\\test_mission.ps1 -Map L_Mission_RochaVelha -Mode Tour      (or Play)

The design is in Docs/CAMPAIGN_MISSIONS.md, the models in Docs/MISSIONS_3_TO_5_ASSETS.md. Re-running rebuilds the level.
Needs Saved/MissionArt/layout.json (make_layout.py): everything beyond X 15010 is mission one's own town, in the same place.
A model of this mission that has not been imported yet is replaced by something we have, or by a plain box (see fav).

You come from the sea and go up, towards -X:
   X 24300 ... 21850 market street (z 250) | 21200 ... 19050 the square (500) | 18400 ... 16450 the street of the water tank (750)
   the wrong house: X 16950 ... 17950, Y 334 ... 950 | the barber, where Tomé is: X 15280 ... 15800, Y -1450 ... -250 (1000)
   X 15280 ... 10850 the roofs (1250), with the street (1000) under them | 10800 ... 7300 the football pitch
   X 6900 ... 2650 down three flights | 2650 ... 600 the lower street (250) and the van

Events: Zone0..6, Called (the radio man in the square), Trap (the stove), Decoy (Tomé has repaired the core and comes along), Smoke (the tyres
burn), Away (he is in the van).
"""
import json
import math
import os
import random
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib

import level_kit

importlib.reload(level_kit)
import favela_kit

importlib.reload(favela_kit)
from favela_kit import Kit
from level_kit import (CUBE, V, box, camera, climb_over, daylight, door, find, finish, guard, keep_out, light, mesh, mood, noise, open_empty, prop, put, room, sound, spawn,
                       stairs, static, steam, zone)

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TAG, MAP = "RochaVelha", "/Game/NobleFermi/Maps/L_Mission_RochaVelha"
FAV, MIS = "/Game/Environment/Favela/Materials/MI_Favela_", "/Game/NobleFermi/Mission/Materials/MI_Mis_"
CONCRETE, COBBLE, DIRT, STEEL, DARK, TIN, WOOD, ASPHALT = (FAV + n for n in ("Concrete", "Cobble", "Dirt", "Metal", "Dark", "RoofMetal", "Wood", "Asphalt"))
WHITE, YELLOW, BLUE = (f"/Game/NobleFermi/Mission/Materials/MI_Port_{n}" for n in ("White", "Yellow", "Blue"))
WARM = (1.0, 0.78, 0.52)
CYLINDER = unreal.load_asset("/Engine/BasicShapes/Cylinder")
random.seed(5)
with open(os.path.join(ROOT, "Saved", "MissionArt", "layout.json"), encoding="utf-8") as f:
    ONE = json.load(f)

open_empty(MAP)
daylight()
kit = Kit(5)
TOP = 1000.0   # the ground on top of the hill
ROOF = 1250.0  # the roofs you walk over
missing = set()


def have(name):
    try:
        return bool(mesh("SM_" + name))
    except RuntimeError:
        return False


def fav(name, x, y, floor, yaw=0.0, instead=None, size=None, material=WOOD, **more):
    """A model of this mission; until it is there, another one or a box of this size (along x, along y, height)."""
    if have(name):
        return prop(name, x, y, floor, yaw, **more)
    missing.add(name)
    if instead:
        return prop(instead, x, y, floor, yaw, **more)
    if size:
        a = static(CUBE, (x, y, floor + size[2] / 2), yaw, name + "_Box", material=material, scale=tuple(s / 100 for s in size), surface="Wood", collide=more.get("collide", True))
        climb_over(a)
        return a


# ============================================================================================================== mission one's town
BARBER, WRONG = (15280, 15800, -1450, -250), (16950, 17950, 334, 950)
taken = kit.reuse(ONE, 15010, without=((15350, 15800, -1450, -250), WRONG))
kit.reuse_props(ONE, 15350, 25450, leave_out=("SandbagWall", "ControlCabinet", "Generator", "Gate_BarbedWire", "FieldRadioStation", "TacticalTable", "Anchor_Rusty"),
                without=((20250, 21200, -700, 0), WRONG, (16700, 16820, 500, 700), (17300, 17600, 1200, 1450), (23200, 23500, -250, 250), (22400, 22600, -250, 0), (21950, 23700, -260, -200), (17600, 18000, 955, 1100), (18000, 18200, 1200, 1400), (17100, 17200, 950, 1100), (20300, 20400, 250, 400), (15450, 15700, -250, -150)))
unreal.log(f"[{TAG}] {taken} parts of mission one")
for cx in range(6, 12):
    for cy in range(3):
        name = f"SM_Mis_Terrain_{cx:02d}_{cy}"
        if have(name[3:]):
            static(mesh(name), (-3000 + cx * 3000 + 1500, -9000 + cy * 6000 + 3000, 0), name=name[7:], folder="Terrain", surface="Sand" if cx >= 9 else "Concrete" if cy == 1 else None)

# ============================================================================================================== sky, sea, and the hill on top
static(mesh("SM_Mis_SkyDome"), (12000, 0, 0), name="SkyDome", folder="Sky", tags=["MissionSky"], scale=1.6, material=MIS + "SkyNoon", collide=False)
static(mesh("SM_Mis_Sea"), (25000, 0, 0), name="Sea", folder="Sky", tags=["MissionSky"], material=MIS + "WaterNoon", collide=False)
static(mesh("SM_Mis_Island_0"), (43000, -9500, -100), name="Sugarloaf", folder="Sky", collide=False)
static(mesh("SM_Mis_Island_1"), (52000, 12000, -100), 60, "IslandFar", "Sky", collide=False)


def ground(x0, x1, y0, y1, z, material, deep=600):
    for a in range(int(x0), int(x1), 3000):
        box(a, min(a + 3000, x1), y0, y1, z - deep, z, material, "Ground", "Concrete")


ground(10800, 15012, -5200, 5200, TOP - 1, DIRT)
ground(6900, 10800, -5200, 5200, TOP - 1, DIRT)
box(10800, 15012, -250, 250, TOP - 3, TOP, COBBLE, "Street", "Concrete")
box(15000, 15012, -250, 250, TOP - 3, TOP, COBBLE, "Street", "Concrete")
ground(5100, 6900, -5200, 5200, 750, COBBLE)
ground(3300, 5100, -5200, 5200, 500, CONCRETE)
ground(-3000, 3300, -5200, 5200, 250, ASPHALT)
for side in (-1, 1):
    kit.hillside(10900 if side > 0 else 12000, 14900, side, TOP, rows=6, near=3100)  # on the left there is the cable car
    kit.hillside(6400, 10800, side, TOP, rows=6, near=2900)
    kit.hillside(300, 6300, side, 500, rows=6, near=2900)
for row, x in enumerate((-300, -1000, -1800, -2700)):  # and where the lower street ends
    for y in range(-5200, 5200, 620):
        kit.house(x - 420, x, y, y + random.uniform(480, 600), 250 + 260 * row, random.choice((2, 3)), "X", deep=600)

# ============================================================================================================== 0: market street
SHADES = (MIS + "ClothRed", MIS + "Canvas", MIS + "Cloth")


def stall(x, y, z, yaw, shade):
    """A table with fruit under a cloth on four poles."""
    a = math.radians(yaw)
    fav("Favela_MarketCrates", x + 165, y, z, yaw, instead="BeerCrates", climb=False)
    static(CUBE, (x, y, z + 42), yaw, "StallTable", material=WOOD, scale=(0.9, 2.2, 0.84), surface="Wood")
    for u in (-70, 70):
        for v in (-125, 125):
            static(CYLINDER, (x + u * math.cos(a) - v * math.sin(a), y + u * math.sin(a) + v * math.cos(a), z + 115), name="Pole", material=STEEL, scale=(0.05, 0.05, 2.3), collide=False)
    static(CUBE, (x, y, z + 232), yaw, "Shade", material=shade, scale=(1.9, 2.9, 0.03), collide=False, pitch=6)
    for i in range(9):  # fruit
        u, v = random.uniform(-34, 34), random.uniform(-95, 95)
        static(unreal.load_asset("/Engine/BasicShapes/Sphere"), (x + u * math.cos(a) - v * math.sin(a), y + u * math.sin(a) + v * math.cos(a), z + 92), name="Fruit",
               material=random.choice((YELLOW, MIS + "ClothRed", MIS + "Canvas")), scale=random.uniform(0.13, 0.22), collide=False)


for x, y, yaw, shade in ((23350, -170, 90, 0), (22900, -170, 90, 1), (22550, 175, 90, 2), (22250, -170, 90, 0), (21930, 175, 90, 1)):
    stall(x, y, 250, yaw, SHADES[shade])


def laundry(x, y0, y1, z):
    """Washing over the street."""
    m = mesh("SM_Mis_Laundry")
    b = m.get_bounding_box()
    long_x = (b.max.x - b.min.x) > (b.max.y - b.min.y)
    long = max(b.max.x - b.min.x, b.max.y - b.min.y)
    s = (y1 - y0) / long
    kit.inst("SM_Mis_Laundry", "Module", x, (y0 + y1) / 2, z - b.max.z, 90 if long_x else 0, (s, 1.0, 1.0) if long_x else (1.0, s, 1.0), custom=(0.8, 0.75, 0.6, 0.0, random.random()), collide=False, cull=8000)


for x, z in ((23000, 640), (22420, 700), (22050, 660)):
    laundry(x, -245, 245, z)
for x, z in ((14300, 1480), (12700, 1500), (11500, 1460)):
    laundry(x, -245, 245, z)
laundry(20300, -1700, -900, 820)

# the square: music, tables in the shade, and what is left of the mast
fav("Favela_SoundSystem", 19200, -900, 500, 0, size=(90, 340, 260), material=DARK, climb=False)
noise("Samba", (19260, -900, 640), "Samba_Loop", volume=0.75, radius=5200)
prop("FieldRadioStation", 20780, -330, 500, 160, material=DARK, climb=False)
for i in range(9):  # the mast fell over the square
    static(CUBE, (20700 - i * 120, -250 - i * 62, 530 + abs(4 - i) * 5), 207, "Mast", material=DARK, scale=(1.3, 0.35, 0.35), surface="Metal", roll=i * 7)
static(CYLINDER, (20800, -330, 501), name="Burnt", material=DARK, scale=(5, 5, 0.01), collide=False)
for x, y in ((20250, 1000), (20600, 1200), (19750, 900), (19600, -1300)):
    prop("PatioChair", x, y - 110, 500, 90)
    prop("PatioChair", x + 90, y + 80, 500, 210)
    static(CYLINDER, (x, y, 538), name="Table", material=WHITE, scale=(0.9, 0.9, 0.76), surface="Wood")
    static(CYLINDER, (x, y, 640), name="ParasolPole", material=STEEL, scale=(0.05, 0.05, 2.6), collide=False)
    static(unreal.load_asset("/Engine/BasicShapes/Cone"), (x, y, 770), name="Parasol", material=random.choice(SHADES), scale=(2.6, 2.6, 0.5), collide=False)
for x, y, yaw in ((20500, -140, 90), (19900, 300, 10), (19650, -350, 80), (20150, -700, 0)):  # cover
    fav("Favela_Planter", x, y, 500, yaw, size=(170, 80, 85), material=CONCRETE)
fav("Favela_Minibus", 19900, -1450, 500, 80, instead="Coast_PatrolTruck", climb=False)

# ============================================================================================================== 1-2: the water tank, and the wrong house
TX, TY = 16700, 1180  # you see it from the top of the stairs
for u in (-70, 70):
    for v in (-70, 70):
        static(CYLINDER, (TX + u, TY + v, 750 + 230), name="TankLeg", material=STEEL, scale=(0.14, 0.14, 4.6), surface="Metal")
box(TX - 110, TX + 110, TY - 110, TY + 110, 1205, 1218, STEEL, "TankFloor")
prop("WaterTank_Blue", TX, TY, 1218, 0, climb=False, scale=1.5)

W0, W1, S0, S1 = WRONG
H0, CEIL = 750.0, 1010.0
PLASTER, TILE = (0.62, 0.66, 0.58), (0.80, 0.78, 0.70)
BACK = (590, 690)    # the back door
FRONT = (17700, 17800)
MID = 17300
box(W0, W1, S0, S1, H0 - 60, H0 + 3, FAV + "Cobble", "Floor", "Concrete")
kit.wall(W0, W1, S1 - 20, S1, H0, CEIL, [(17080, 17180, H0 + 100, H0 + 200), (17430, 17550, H0 + 95, H0 + 205), (*FRONT, H0, H0 + 205)], tint=PLASTER)
kit.wall(W0, W0 + 20, S0, S1 - 20, H0, CEIL, [(*BACK, H0, H0 + 205)], tint=PLASTER)
kit.wall(W0 + 20, W1, S0, S0 + 20, H0, CEIL, tint=PLASTER)
kit.wall(W1 - 20, W1, S0 + 20, S1 - 20, H0, CEIL, tint=PLASTER)
kit.wall(MID - 8, MID + 8, S0 + 20, S1 - 20, H0, CEIL, [(570, 670, H0, H0 + 210)], tint=TILE)
kit.cube("Concrete", W0 - 8, W1 + 8, S0, S1 + 8, CEIL, CEIL + 22)
for x0, x1, floors in ((W0, 17480, 2), (17480, W1, 1)):  # people live above it
    kit.cube("Stucco", x0, x1, S0, S1, CEIL + 22, CEIL + 22 + floors * 275, kit.rng.choice(favela_kit.STUCCO), 1.1, H0)
    kit.facade("Y", x0, x1, S0, S1, CEIL + 22 - 275, floors + 1, first=1)
    kit.facade("x", x0, x1, S0, S1, CEIL + 22 - 275, floors + 1, first=1) if x0 == W0 else None
    kit.cube("Concrete", x0 - 10, x1 + 10, S0 - 10, S1 + 10, CEIL + 22 + floors * 275, CEIL + 46 + floors * 275)
for x in (17130, 17490):
    kit.module("WindowBars", x, S1, H0 + 95, 90)
kit.module("Awning", 17600, S1, H0 + 225, 90)
leaf = mesh("SM_Door_MetalWeathered")
door("DOOR", sum(FRONT) / 2, S1 - 10, H0 + 3, -90, 100, 200, leaf=leaf, starts_open=True, close_event="Trap")
door("BACK DOOR", W0 + 10, sum(BACK) / 2, H0 + 3, 180, 100, 200, leaf=leaf, locked=True, unlock_event="Trap")
# the bar in front
fav("Favela_BarCounter", 17480, 560, H0 + 3, 0, size=(60, 260, 105), climb=False)
for y in (470, 570, 670):
    static(CYLINDER, (17560, y, H0 + 38), name="Stool", material=DARK, scale=(0.36, 0.36, 0.7), surface="Wood")
prop("Crew_Fridge", 17370, 420, H0 + 3, 0, climb=False)
fav("Favela_PoolTable", 17760, 520, H0 + 3, 0, size=(150, 260, 84), material=MIS + "Canvas")
prop("Crew_CRTTV", 17338, 820, H0 + 196, 0, climb=False)
box(17310, 17366, 775, 865, H0 + 188, H0 + 196, WOOD, "Shelf", "Wood")
prop("BeerCrates", 17880, 860, H0 + 3, 90)
# the kitchen behind it: somebody left in the middle of cooking
STOVE = (17040, 870)
fav("Favela_GasStove", *STOVE, H0 + 3, -90, instead="Crew_Stove", climb=False)
static(CYLINDER, (STOVE[0], STOVE[1], H0 + 103), name="Pan", material=DARK, scale=(0.32, 0.32, 0.1), collide=False)
steam("Pan", (STOVE[0] - 25, STOVE[0] + 25, STOVE[1] - 25, STOVE[1] + 25, H0 + 105, H0 + 190), num_puffs=6, max_density=0.10, fog_density=0.02)
prop("GasCylinder_LPG", 17120, 900, H0 + 3, 0, climb=False)
fav("Favela_KitchenSink", 17210, 890, H0 + 3, -90, size=(120, 60, 90), material=WHITE, climb=False)
fav("Favela_KitchenTable", 17130, 480, H0 + 3, 0, instead="TacticalTable", climb=False)
fav("Favela_IronBed", 17240, 400, H0 + 3, 0, size=(90, 100, 50), material=MIS + "Cloth", climb=False)
prop("FoldingChair", 17010, 420, H0 + 3, 40, climb=False)
light((17650, 640, CEIL - 40), WARM, 1.1, 700, name="BarLight")
light((17100, 620, CEIL - 40), WARM, 0.8, 600, name="KitchenLight")

# ============================================================================================================== 3: the barber, where he really is
B0, B1, C0, C1 = BARBER
UPPER = ROOF - 24
PINK, GREEN = (0.78, 0.48, 0.48), (0.45, 0.62, 0.48)
PART, STAIR = -860, -1255   # the wall to the back room; the edge of the stairs
box(B0, B1, C0, C1, TOP - 60, TOP + 3, COBBLE, "Floor", "Concrete")
kit.wall(B0, B1, C1 - 20, C1, TOP, UPPER, [(15500, 15600, TOP, TOP + 205)], tint=PINK)
kit.wall(B0, B1, C0, C0 + 20, TOP, UPPER, tint=PINK)
kit.wall(B0, B0 + 20, C0 + 20, C1 - 20, TOP, UPPER, tint=PINK)
kit.wall(B1 - 20, B1, C0 + 20, C1 - 20, TOP, UPPER, tint=PINK)
kit.wall(B0 + 20, B1 - 20, PART - 8, PART + 8, TOP, UPPER, [(15640, 15740, TOP, TOP + 205)], tint=GREEN)
kit.cube("Concrete", B0 - 8, B1 + 8, STAIR, C1 + 8, UPPER, ROOF)           # the roof, open above the stairs
kit.cube("Concrete", B0 - 8, B0 + 75, C0 - 8, STAIR, UPPER, ROOF)
kit.cube("Concrete", 15690, B1 + 8, C0 - 8, STAIR, UPPER, ROOF)
stairs(15680, B0 + 70, C0 + 20, STAIR - 5, TOP + 3, ROOF, CONCRETE)
kit.cube("Cinder", 15480, 15700, STAIR - 8, STAIR + 8, ROOF, ROOF + 70, (0.9, 0.9, 0.9))
kit.cube("Cinder", 15690, 15706, C0, STAIR, ROOF, ROOF + 70, (0.9, 0.9, 0.9))
door("BARBER'S DOOR", 15550, C1 - 10, TOP + 3, -90, 100, 200, leaf=leaf)
door("BACK ROOM", 15690, PART, TOP + 3, -90, 100, 200, material=WOOD)
kit.module("Shutter", 15380, C1, TOP, 90)
kit.module("Awning", 15550, C1, TOP + 225, 90)
fav("Favela_BarberChair", 15430, -480, TOP + 3, 180, instead="Bridge_CaptainChair", climb=False)
fav("Favela_BarberChair", 15430, -680, TOP + 3, 180, instead="Bridge_CaptainChair", climb=False)
static(mesh("SM_Mis_Pane") if have("Mis_Pane") else CUBE, (B0 + 24, -580, TOP + 150), name="Mirror", material=MIS + "Glass", scale=(0.04, 3.2, 1.1), collide=False)
box(B0 + 22, B0 + 62, -760, -400, TOP + 78, TOP + 84, WHITE, "Counter", "Wood")
prop("FoldingChair", 15740, -380, TOP + 3, 180, climb=False)
prop("FoldingChair", 15740, -470, TOP + 3, 180, climb=False)
prop("PottedPlant", 15340, -300, TOP + 3, 0, climb=False)
# his workshop: the core on the bench
prop("Workbench", 15400, -960, TOP + 3, 0, climb=False)
prop("Hold_FermiCore", 15400, -960, TOP + 100, 0, climb=False, scale=0.45, collide=False, tags=["Remove:Decoy"])
prop("RuggedLaptop", 15470, -930, TOP + 95, 200, climb=False, collide=False)
fav("Favela_IronBed", 15348, -1155, TOP + 3, 0, size=(90, 190, 50), material=MIS + "Cloth", climb=False)
prop("Crew_CoffeePot", 15340, -1000, TOP + 95, 0, climb=False, collide=False)
light((15540, -560, UPPER - 30), WARM, 0.9, 650, name="BarberLight")
light((15420, -1000, UPPER - 30), (0.75, 0.9, 1.0), 1.1, 600, name="BenchLight")
TOME = (15530, -1040)
spawn(unreal.FPSMissionCompanion, (TOME[0], TOME[1], TOP + 100), 80, "Tome", "Mission", appear_event="Trap", join_event="Decoy", safe_event="Away",
      outfit=["AssaultBackpack"])

# ============================================================================================================== 4: over the roofs
kit.cube("Cinder", 15700, B1 + 8, -300, -258, ROOF, ROOF + 60, (0.9, 0.9, 0.9))
ROOFS = {"B": (14400, 15000, -1000, -250), "C": (13800, 14390, -1000, -250), "D": (12900, 13500, -1000, -250), "E": (12300, 12890, -1750, -700), "F": (11300, 12000, -1750, -900)}
for name, (x0, x1, y0, y1) in ROOFS.items():
    kit.low(x0, x1, y0, y1, TOP, ROOF, {"B": "XY", "C": "xY", "D": "XY", "E": "x", "F": "XxY"}[name])


def planks(x0, x1, y0, y1):
    for i in range(4):
        w = (y1 - y0) / 4
        box(x0 - 45, x1 + 45, y0 + i * w + 3, y0 + (i + 1) * w - 3, ROOF, ROOF + 6, WOOD, "Plank", "Wood")


planks(15000, B0, -700, -540)
planks(13500, 13800, -720, -560)
planks(12000, 12300, -1360, -1200)
stairs(11300, 10880, -1200, -1000, ROOF, TOP, CONCRETE)
box(10880, 11300, -1220, -1200, TOP, TOP + 60, CONCRETE, "StairSide", "Concrete")
# low walls along the street side, with gaps to look through
for x0, x1, y in ((14400, 14620, -270), (14760, 15000, -270), (13800, 14080, -270), (14200, 14390, -270), (12900, 13120, -270), (13260, 13500, -270), (12300, 12520, -720), (12680, 12890, -720), (11300, 11560, -920), (11700, 12000, -920)):
    kit.cube("Cinder", x0, x1, y, y + 20, ROOF, ROOF + 75, (0.9, 0.88, 0.85), collide=True)
for x, y, yaw in ((14700, -820, 0), (13950, -450, 90), (13080, -340, 0), (12750, -1500, 90), (11850, -1600, 0)):
    prop("WaterTank_Blue", x, y, ROOF, yaw, climb=False)
for x, y, yaw in ((14520, -480, 30), (13420, -340, 200), (12400, -1050, 140), (11450, -1650, 70)):
    prop("SatelliteDish", x, y, ROOF, yaw, climb=False)
for x, y, yaw in ((14200, -900, 0), (12440, -800, 90), (11600, -1000, 0)):
    prop("ACUnit_Rusty", x, y, ROOF, yaw)
prop("Clothesline", 13960, -890, ROOF, 0, climb=False)
prop("Clothesline", 12600, -1650, ROOF, 0, climb=False)
fav("Favela_PigeonLoft", 14850, -340, ROOF, 0, size=(150, 110, 150), climb=False)
fav("Favela_RoofSofa", 13350, -930, ROOF, 0, size=(200, 85, 80), material=MIS + "ClothRed")
fav("Favela_PaddlingPool", 11450, -1450, ROOF, 0, size=(220, 220, 30), material=BLUE, climb=False)
fav("Favela_Barbecue", 12960, -940, ROOF, 0, instead="OilDrum_Rusty")
fav("Favela_RoofReservoir", 12400, -1640, ROOF, 0, size=(140, 140, 120), material=CONCRETE, climb=False)
prop("PatioChair", 14150, -380, ROOF, 250)
prop("BeerCrates", 14480, -900, ROOF, 0)

# the houses around them, and the street below
kit.row(14400, 14900, -1750, -1010, TOP, "", floors=2)
kit.row(13560, 14390, -1750, -1010, TOP, "", floors=3)
kit.row(12900, 13500, -1750, -1010, TOP, "", floors=2)
kit.house(12300, 12890, -690, -250, TOP, 1, "XxY", things=0)
kit.house(11300, 12000, -890, -250, TOP, 1, "XxY", things=0)
kit.row(10900, 14800, 250, 840, TOP, "y")
kit.row(10900, 14800, 850, 1500, TOP, "")
kit.row(10900, 14700, 1510, 2400, TOP, "")
kit.row(10900, 14880, -2500, -1760, TOP, "Y")
kit.house(14890, 15120, -2325, -1755, TOP, 2, "Y", things=0)
kit.cube("Cinder", 14795, 14885, 252, 300, TOP - 50, TOP + 420, (0.9, 0.88, 0.85))
kit.house(10840, 11290, -1750, -1300, TOP, 2, "XY")
for x, y, yaw, what in ((14750, 190, 0, "Motorcycle_Old"), (13650, 160, 80, "TrashBags"), (13300, -190, 0, "BeerCrates"), (11250, 180, 0, "GasCylinder_LPG")):
    prop(what, x, y, TOP, yaw, climb=False)
fav("Favela_BurntCar", 13000, 130, TOP, 10, instead="Car_RustedHatchback")  # in the street
fav("Favela_Planter", 14200, -60, TOP, 90, size=(170, 80, 85), material=CONCRETE)
fav("Favela_Planter", 12150, 60, TOP, 90, size=(170, 80, 85), material=CONCRETE)
prop("CinderWall_Broken", 11550, -60, TOP, 90)
for x, y in ((14500, 225), (12600, 225), (11000, 225)):
    prop("UtilityPole_Wires", x, y, TOP, 90, climb=False)
# the cable car that never ran: you see it from every roof
fav("Favela_CableCabin", 11050, -3050, TOP, 20, size=(900, 700, 900), material=CONCRETE, climb=False)
for x, y in ((11900, -2900), (13700, -3200)):
    static(CYLINDER, (x, y, TOP + 700), name="Pylon", material=STEEL, scale=(0.9, 0.9, 14), collide=False)

# ============================================================================================================== 5: the pitch
P0, P1, PY = 7300, 10800, 1600
box(P0, P1, -PY, PY, TOP - 3, TOP, FAV + "Sand", "Pitch", "Sand")
for x0, x1, y0, y1 in ((P0 + 150, P1 - 350, -PY + 250, -PY + 262), (P0 + 150, P1 - 350, PY - 262, PY - 250), (P0 + 150, P0 + 162, -PY + 250, PY - 250), (P1 - 362, P1 - 350, -PY + 250, PY - 250), (8944, 8956, -PY + 250, PY - 250)):
    box(x0, x1, y0, y1, TOP, TOP + 0.6, WHITE, "Line", "Concrete", collide=False)
for x in (P0 + 156, P1 - 356):  # goals
    for y in (-180, 180):
        static(CYLINDER, (x, y, TOP + 110), name="GoalPost", material=WHITE, scale=(0.1, 0.1, 2.2), surface="Metal")
    static(CYLINDER, (x, 0, TOP + 220), name="GoalBar", material=WHITE, scale=(0.1, 0.1, 3.7), roll=90, surface="Metal")
for x, y, yaw in ((9950, -650, 20), (9300, 620, 80), (8500, -640, 100), (7950, 700, 10)):
    fav("Favela_BurntCar", x, y, TOP, yaw, instead="Car_RustedHatchback")
for x, y, yaw in ((10050, 250, 90), (9550, -100, 80), (8900, -800, 90), (8800, 150, 95), (8100, 100, 90), (7700, -500, 80)):
    fav("Favela_Planter", x, y, TOP, yaw, instead="JerseyBarrier")
for x in range(P0, P1 - 600, 620):  # the crowd has gone home; a low wall and houses behind it
    for side in (-1, 1):
        if (x // 620) % 3:
            box(x, x + 560, side * PY - 10, side * PY + 10, TOP, TOP + 95, CONCRETE, "PitchWall", "Concrete")
kit.row(P0 - 300, P1, PY + 120, PY + 760, TOP, "y")
kit.row(P0 - 300, P1, -PY - 760, -PY - 120, TOP, "Y")
for x, y in ((8000, 1500), (10000, 1500), (8000, -1500), (10000, -1500)):
    prop("Floodlight", x, y, TOP, -90 if y > 0 else 90, climb=False)
# the stand: a roof to hide under, and the tyres
box(10270, 10790, 180, 700, TOP + 262, TOP + 272, TIN, "StandRoof", "Metal")
for x, y in ((10290, 200), (10290, 680), (10770, 200), (10770, 680)):
    static(CYLINDER, (x, y, TOP + 131), name="StandPost", material=STEEL, scale=(0.1, 0.1, 2.62), surface="Metal")
for i in range(3):
    box(10560 + i * 70, 10630 + i * 70, 330, 690, TOP, TOP + 45 + i * 40, CONCRETE, "StandStep", "Concrete")
TYRES = (10420, 120)
for dx, dy in ((0, 0), (-110, 40), (-60, -100)):
    prop("TireStack", TYRES[0] + dx, TYRES[1] + dy, TOP, 0, climb=False)
for dx, dy, s in ((0, 0, 1.6), (-110, 40, 1.3), (-60, -100, 1.5)):
    flame = static(mesh("SM_Mis_Flame"), (TYRES[0] + dx, TYRES[1] + dy, TOP + 40), random.uniform(0, 360), "Flame", "Fire", ["Show:Smoke"], scale=s, collide=False)
    flame.set_actor_hidden_in_game(True)
light((TYRES[0] - 50, TYRES[1], TOP + 180), (1.0, 0.45, 0.14), 4.0, 1200, tags=["Show:Smoke", "Flicker"], hidden=True, name="TyreFire")
noise("TyreFire", (TYRES[0], TYRES[1], TOP + 60), "Steam_Loop", volume=0.35, radius=2500, start_event="Smoke", pitch=0.7)
BLACK = unreal.LinearColor(0.10, 0.095, 0.09, 1)
for i, (x0, x1, y0, y1) in enumerate(((9150, 10330, -650, 560), (7950, 8850, -420, 900))):  # two clouds, and daylight between them
    steam(f"Tyres{i}", (x0, x1, y0, y1, TOP, TOP + 420), start_event="Smoke", fill_seconds=5 + 3 * i, color=BLACK, num_puffs=46, max_density=0.9, fog_density=0.9)

# ============================================================================================================== 6: down
kit.steps(6250, 6900, -250, 250, 750, TOP)
for y0, y1 in ((-PY - 100, -250), (250, PY + 100)):
    kit.row(6260, 6890, y0, y1, 750, "x", widths=(600, 700), floors=2)
T = (5100, 6250)
kit.house(5420, 5940, -330, 430, 750, 2, "XxYy")                       # an island: left or right of it
kit.row(*T, PY - 150, PY + 500, 750, "y")
kit.row(*T, -PY - 500, -PY + 150, 750, "Y")
kit.steps(4450, 5100, 700, 1100, 500, 750)
kit.steps(4450, 5100, -1150, -850, 500, 750)
for y0, y1 in ((-PY - 500, -1150), (-850, 700), (1100, PY + 500)):
    for a, b in ((y0, (y0 + y1) / 2), ((y0 + y1) / 2, y1)):
        kit.house(4460, 5090, a, b, 500, 2, "x", deep=80)
kit.row(3300, 4450, PY - 100, PY + 600, 500, "y")
kit.row(3300, 4450, -PY - 600, -PY + 100, 500, "Y")
kit.steps(2650, 3300, -250, 250, 250, 500)
for y0, y1 in ((-PY - 600, -250), (250, PY + 600)):
    for a, b in ((y0, (y0 + y1) / 2), ((y0 + y1) / 2, y1)):
        kit.house(2660, 3290, a, b, 250, 2, "x", deep=80)
kit.row(1000, 2650, 620, 1250, 250, "y")
kit.row(0, 2650, -1250, -620, 250, "Y")
for x, y, z, yaw, what in ((5700, 1250, 750, 80, "Car_RustedHatchback"), (5300, -900, 750, 0, "CinderWall_Broken"), (6050, -700, 750, 90, "BeerCrates"), (3700, 1050, 500, 100, "Car_RustedHatchback"),
                           (3800, -600, 500, 90, "CinderWall_Broken"), (4250, -100, 500, 0, "TrashBags"), (3500, 750, 500, 0, "TireStack"), (2100, -350, 250, 10, "Car_RustedHatchback"),
                           (2350, 420, 250, 0, "TrashBags"), (1750, 480, 250, 5, "Motorcycle_Old"), (600, -450, 250, 20, "Container20_Red")):
    prop(what, x, y, z, yaw)
for x, y, z, yaw in ((5750, -900, 750, 90), (4150, 900, 500, 90), (3900, -150, 500, 90), (2250, 60, 250, 90)):
    fav("Favela_Planter", x, y, z, yaw, size=(170, 80, 85), material=CONCRETE)
laundry(5300, 440, 1440, 1150)
fav("Favela_Chapel", 600, 900, 250, -90, instead="House_BrickSmall", climb=False)

# The van. Its back doors are real ones: the last thing you see is how they shut.
VX, VY, VZ = 1100, 0, 250
if have("Favela_Van"):
    prop("Favela_Van", VX, VY, VZ, 180, climb=False)
else:
    missing.add("Favela_Van")
    for x0, x1, y0, y1, z0, z1, material in ((VX - 160, VX + 200, VY - 100, VY + 100, 45, 55, STEEL), (VX - 160, VX + 200, VY - 100, VY - 94, 45, 235, WHITE), (VX - 160, VX + 200, VY + 94, VY + 100, 45, 235, WHITE),
                                             (VX - 160, VX + 200, VY - 100, VY + 100, 235, 243, WHITE), (VX - 168, VX - 160, VY - 100, VY + 100, 45, 243, WHITE), (VX - 290, VX - 168, VY - 98, VY + 98, 45, 150, WHITE),
                                             (VX - 240, VX - 168, VY - 92, VY + 92, 150, 215, DARK), (VX - 245, VX - 168, VY - 95, VY + 95, 215, 226, WHITE), (VX + 200, VX + 212, VY - 100, VY + 100, 40, 52, DARK)):
        box(x0, x1, y0, y1, VZ + z0, VZ + z1, material, "Van", "Metal")
    for x in (VX - 220, VX + 110):
        for y in (VY - 92, VY + 92):
            static(CYLINDER, (x, y, VZ + 34), name="Wheel", material=DARK, scale=(0.68, 0.68, 0.22), roll=90)
for side, turn in ((-1, -105.0), (1, 105.0)):
    a = spawn(unreal.FPSMissionDoor, (VX + 203, VY + side * 98, VZ + 55), 0, f"Door_Van{side}", "Mission", door_name="VAN", open_sound=sound("Door_Open"), close_sound=sound("Door_Close"), starts_open=True,
              guards_open=False, close_event="Away", locked=True, open_rotation=unreal.Rotator(roll=0, pitch=0, yaw=turn), move_seconds=1.2)
    a.set_leaf(CUBE, unreal.Transform(location=V(0, -side * 48, 90), rotation=unreal.Rotator(), scale=V(0.05, 0.96, 1.8)), unreal.load_asset(WHITE))
noise("Van", (VX - 200, VY, VZ + 60), "Engine_Loop", volume=0.35, radius=2200, start_event="Zone6", pitch=1.5)

print_count = kit.flush()
unreal.log(f"[{TAG}] {print_count} parts in the favela kit")

# ============================================================================================================== where you cannot go
for x0, x1, y0, y1, z0, z1 in ((24850, 24950, -3000, 3000, 0, 2500), (23700, 25000, 2500, 2560, 0, 2500), (23700, 25000, -2560, -2500, 0, 2500),
                               (P0 - 400, P1 + 100, PY + 20, PY + 60, TOP, 3000), (P0 - 400, P1 + 100, -PY - 60, -PY - 20, TOP, 3000), 
                               (-50, 0, -1300, 1300, 200, 2500), (0, 1000, 1260, 1290, 200, 2500), (P0 - 400, P0, 270, 300, TOP, 2500), (P0 - 400, P0, -300, -270, TOP, 2500)):
    keep_out(x0, x1, y0, y1, z0, z1)
for side in (-1, 1):  # between the last houses of the pitch and the steps
    box(6890, P0 + 10, side * 300 - 15, side * 300 + 15, TOP, TOP + 260, CONCRETE, "SideWall", "Concrete")
    box(P0 - 10, P0 + 10, min(side * 300, side * PY), max(side * 300, side * PY), TOP, TOP + 260, CONCRETE, "EndWall", "Concrete")

# ============================================================================================================== three things to find
find("Photo", "PHOTO OF THE FIRST NIGHT", "FirstAidKit", 20930, 1150, 500, 30)
find("Pigeon", "PIGEON RING", "AmmoCan", 14930, -860, ROOF, 10)
find("Ticket", "CABLE CAR TICKET", "ToolChest", 5200, -1250, 750, 60, scale=0.6)

# ============================================================================================================== the helicopter
heli = spawn(unreal.FPSMissionHelicopter, (16500, 5200, 3000), 200, "Helicopter", "Mission", rotor_loop=sound("Rotor_Loop"), leave_event="Away")
heli.set_look(mesh("SM_TransportHelicopter"), 0.0, unreal.load_asset(STEEL))
put(heli, stations=[put(unreal.FPSHelicopterStation(), event=e, points=[V(*p) for p in points], hunts=hunts) for e, points, hunts in (
    ("Zone4", ((16000, 1800, 2350), (12500, 1200, 2250), (9000, 600, 2400), (9500, -3200, 2600), (14000, -3400, 2500)), False),
    ("Zone5", ((9300, -300, 2350), (8300, 900, 2350), (8600, -1000, 2350)), True),
    ("Zone6", ((5600, 900, 2050), (4700, -900, 2000), (3000, 500, 1850), (2100, -600, 1800)), True))])

# ============================================================================================================== the legs
zone(0, (23900, 0, 400), (700, 2400, 500), "MARKET STREET", "Go up the hill", (24300, 0, 230), start_yaw=180)
zone(1, (20850, -100, 650), (330, 1650, 350), "PRAÇA DA ANTENA", "Reach the blue water tank", (21050, 0, 600), start_yaw=180)
zone(2, (17850, 1200, 880), (420, 260, 260), "THE BLUE TANK", "Find Tomé. He lives behind the bar", (18250, 1200, 850), goal="Interact", point=(STOVE[0] + 25, STOVE[1] - 70, H0 + 100), seconds=1.5,
     prompt="LOOK IN THE PAN", event="Trap", after="It is a trap. Get out through the back, and up", start_yaw=180)
zone(3, (15400, -750, 1120), (400, 1000, 220), "THE BARBER", "Somebody is home at the barber's", (15720, 0, 1100), goal="Interact", point=(TOME[0], TOME[1], TOP + 110), seconds=4, prompt="TALK TO TOMÉ",
     event="Decoy", after="Take Tomé over the roofs", start_yaw=180)
zone(4, (14900, -700, 1250), (330, 1050, 320), "THE ROOFS", "Bring Tomé across. Send the decoy one way and go the other", (15600, -500, ROOF + 100), start_yaw=180)
zone(5, (10600, -300, 1120), (230, 1350, 260), "THE PITCH", "Light the tyres, and cross in the smoke", (10830, -1050, 1100), goal="Interact", point=(TYRES[0] + 30, TYRES[1] + 60, TOP + 60), seconds=2,
     prompt="LIGHT THE TYRES", event="Smoke", after="Run through the smoke, from cover to cover", start_yaw=170)
zone(6, (6950, 0, 1100), (260, 290, 400), "DOWN THE STEPS", "Get Tomé in the van", (7080, 0, 1100), goal="Interact", point=(VX + 290, VY, VZ + 100), seconds=2, prompt="GET TOMÉ IN THE VAN", event="Away",
     needs_companion=True, start_yaw=180)

# ============================================================================================================== light and sound
NOON = dict(fog_color=(0.36, 0.40, 0.42), key_color=(1.0, 0.92, 0.78), dawn=0.6)
put(spawn(unreal.FPSMissionAtmosphere, (0, 0, 0), name="Atmosphere", folder="Atmosphere"),
    moods=[mood(x=1500, fog=0.035, start=2500, key=3.2, sky=1.25, exposure=-0.15, town=0.5, **NOON),
           mood(x=9000, fog=0.04, start=2500, key=3.4, sky=1.25, exposure=-0.2, town=0.25, **NOON),
           mood(x=14000, fog=0.035, start=2500, key=3.2, sky=1.25, exposure=-0.15, town=0.5, **NOON),
           mood(x=24000, fog=0.03, start=2500, key=3.2, sky=1.25, exposure=-0.15, town=0.7, sea=0.4, **NOON)],
    sea_loop=sound("Sea_Loop"), town_loop=sound("Town_Loop"), tension_loop=sound("Tension_Loop"), combat_loop=sound("Combat_Loop"), title="ROCHA VELHA",
    subtitle="12:05  //  THE SAME HILL, NINE DAYS LATER")
INSIDE = dict(fog_color=(0.30, 0.30, 0.28), key_color=(1.0, 0.92, 0.78), dawn=0.6)
room("WrongHouse", (W0, W1, S0, S1, H0, CEIL), mood(fog=0.02, start=600, key=0.55, sky=0.65, exposure=0.15, town=0.2, **INSIDE), sees_outside=True)
room("Barber", (B0, B1, C0, C1, TOP, UPPER), mood(fog=0.02, start=600, key=0.55, sky=0.7, exposure=0.15, town=0.15, **INSIDE), sees_outside=True)

# ============================================================================================================== what is said
LINES = (("Zone0", 8, 4.5, "FAROL  //  RADIO", "Midday, and not a shutter open. They know somebody is coming."),
         ("Zone1", 2, 4.5, "FAROL  //  RADIO", "The engineer is still on this hill. He lives behind a bar, under the blue tank."),
         ("Zone2", 1.5, 4, "FAROL  //  RADIO", "Leave the door open for our guest."),
         ("Trap", 0.3, 4, "FAROL  //  RADIO", "There he is. Close it."),
         ("Zone3", 2, 4, "SOMEBODY BEHIND THE SHUTTER", "Psst. Here. The barber's."),
         ("Decoy", 0.5, 4, "TOMÉ", "You are wearing my core. And it stutters. Hold still."),
         ("Decoy", 5, 4.5, "TOMÉ", "There. It remembers where you were, and it can play that back."),
         ("Decoy", 10, 4.5, "TOMÉ", "Up the stairs, over the roofs. I know the way. You go first."),
         ("Zone4", 4, 4.5, "TOMÉ", "Men on the next roof. Let them shoot at the other you."),
         ("Zone5", 1.5, 4.5, "TOMÉ", "A helicopter. For me? Those tyres burn black. Light them."),
         ("Smoke", 1, 4, "TOMÉ", "Now! Before the wind takes it."),
         ("Zone6", 1, 4.5, "TOMÉ", "The van is at the bottom. All the way down."),
         ("Away", 0.5, 5, "TOMÉ", "There is a second core. And it leaves tonight, from Pista 9."))
spawn(unreal.FPSMissionLines, (0, 0, 0), name="Lines", folder="Mission",
      lines=[put(unreal.FPSMissionLine(), event=e, delay=float(d), seconds=float(s), speaker=unreal.Text(who), text=unreal.Text(what)) for e, d, s, who, what in LINES])

# ============================================================================================================== the enemy
LOOK, HUNTER, RUSH, RADIO = ("TacticalCap", "ChestRig"), ("Headset", "ChestRig"), ("Goggles", "PlateCarrier"), ("TacticalCap", "ManpackRadio")


def man(event, x, y, floor, yaw=0, patrol=(), **more):
    guard(event, x, y, floor, yaw, patrol=[(px, py, floor) for px, py in patrol], **dict(dict(name="LOOKOUT", outfit=LOOK), **more))


hunt = dict(assault=True, name="HUNTER", outfit=HUNTER)
rush = dict(assault=True, rusher=True, name="RUNNER", outfit=RUSH)
# market street (2) and the square (3, one with a radio), with a man on a roof above the stairs
man("Zone0", 22700, 20, 250, patrol=((22700, 20), (22150, 30)), sight=1900)
man("Zone0", 22050, -20, 250, sight=2200, delay=1)
man("Zone0", 20450, 700, 500, patrol=((20450, 700), (20050, -300)), sight=2200, delay=2)
man("Zone0", 19700, -500, 500, sight=2200, delay=3)
man("Zone1", 19350, 800, 500, sight=2200, name="RADIO MAN", outfit=RADIO, calls="Called")
man("Zone1", 18720, 500, 1023, sight=2600, leash=250, delay=1)
man("Called", 18100, 1250, 750, 0, delay=2, **hunt)
man("Called", 18000, 1100, 750, 0, delay=5, **rush)
# the street of the tank (1), and the trap (3): through the back door
man("Zone1", 17350, 1180, 750, patrol=((17350, 1180), (16800, 1000)), sight=2000, delay=3)
man("Trap", 16700, 300, 750, 60, delay=0.5, **hunt)
man("Trap", 16600, -400, 750, 60, delay=2, **hunt)
man("Trap", 16800, -900, 750, 90, delay=6, **rush)
# the roofs (4) and the street below them (3)
man("Zone4", 14550, -700, ROOF, sight=2000, leash=350)
man("Zone4", 13200, -600, ROOF, sight=2400, leash=350, delay=1)
man("Zone4", 12550, -1200, ROOF, patrol=((12550, -1200), (12550, -850)), sight=2400, leash=350, delay=2)
man("Zone4", 11650, -1400, ROOF, sight=2400, leash=350, delay=3, name="RADIO MAN", outfit=RADIO, calls="Called2")
man("Zone4", 13700, 0, TOP, patrol=((13700, 0), (12500, -20)), sight=2400, delay=4)
man("Zone4", 11300, 0, TOP, patrol=((11300, -150), (12000, -170)), sight=2400, delay=5)
man("Called2", 11000, -700, TOP, 0, delay=2, **rush)
# the pitch (3): they come out of the smoke
man("Zone5", 8300, -500, TOP, sight=2600, delay=1)
man("Smoke", 7500, 500, TOP, 0, delay=4, **hunt)
man("Smoke", 7500, -700, TOP, 0, delay=9, **rush)
# down (4)
man("Zone6", 5700, 750, 750, patrol=((5700, 750), (6090, 600), (6090, -500)), sight=2200)
man("Zone6", 4000, -250, 500, sight=2200, delay=1)
man("Zone6", 3700, 600, 500, delay=8, **hunt)
man("Zone6", 2300, -150, 250, delay=12, **rush)

# Where the bot walks.
route = [(23700, 60, 250), (22800, 20, 250), (22100, 0, 250), (21850, 0, 250), (21150, 0, 500), (20800, 100, 500), (20200, 80, 500), (19750, 60, 500), (19500, 700, 500), (19250, 1050, 500), (19050, 1200, 500), (18350, 1200, 750), (17900, 1150, 750), (17750, 1050, 750),
         (17750, 800, 750), (17600, 790, 750), (17430, 760, 750), (17370, 620, 750), (17200, 620, 750), (17090, 720, 750), (17090, 650, 750), (16860, 640, 750), (16700, 300, 750), (16600, 0, 750), (16450, 0, 750), (15750, 0, 1000), (15550, -130, 1000),
         (15550, -420, 1000), (15690, -740, 1000), (15690, -940, 1000), (15730, -1150, 1000), (15735, -1340, 1000), (15330, -1340, ROOF), (15340, -1150, ROOF), (15400, -640, ROOF), (15250, -600, ROOF), (14960, -600, ROOF),
         (14300, -620, ROOF), (13850, -660, ROOF), (13450, -660, ROOF), (12950, -780, ROOF), (12700, -1000, ROOF), (12350, -1300, ROOF), (11950, -1300, ROOF), (11700, -1150, ROOF), (11320, -1100, ROOF), (10860, -1100, TOP),
         (10700, -500, TOP), (10560, 80, TOP), (10350, -150, TOP), (9750, -350, TOP), (9200, -250, TOP), (8800, -150, TOP), (8300, -140, TOP), (7600, 0, TOP), (7050, 0, TOP), (6900, 0, TOP), (6220, 0, 750), (6080, 600, 750),
         (5250, 850, 750), (5100, 900, 750), (4420, 900, 500), (4300, 650, 500), (3500, 0, 500), (3300, 0, 500), (2620, 0, 250), (2450, -120, 250), (1450, 0, 250)]
spawn(unreal.FPSMissionRoute, (0, 0, 0), name="Route", folder="Mission", points=[V(*p) for p in route])

# ---------------------------------------------------------------------------------------- pictures, in this order
camera("Shot01_Market", (23600, 60, 420), 180, 4, wait=3)
camera("Shot02_Square", (21100, 300, 680), 190, 2)
camera("Shot03_Mast", (20200, 700, 660), -50, 0)
camera("Shot04_Tank", (18350, 1200, 920), 180, 6)
camera("Shot05_Bar", (17850, 880, 915), 215, -6)
camera("Shot06_Stove", (17230, 620, 915), 125, -10)
camera("Shot07_Trap", (17000, 420, 915), 70, -6, raises=["Trap"], wait=2)
camera("Shot08_Barber", (15700, -300, 1165), 225, -4)
camera("Shot09_Tome", (15700, -900, 1165), 215, -8, wait=2)
camera("Shot10_Street", (15200, 0, 1170), 180, 4)
camera("Shot11_Roofs", (15500, -900, ROOF + 170), 172, -4, raises=["Zone4"], wait=3)
camera("Shot12_Planks", (13900, -800, ROOF + 170), 168, -8)
camera("Shot13_Cable", (12700, -1300, ROOF + 170), 225, 6)
camera("Shot14_Pitch", (10830, -900, 1180), 160, 4, raises=["Zone5"], wait=4)
camera("Shot15_Smoke", (10750, -700, 1200), 160, 6, raises=["Smoke"], wait=9)
camera("Shot16_Above", (11200, 900, 1900), 195, -22, wait=2)
camera("Shot17_Down", (7050, 0, 1180), 180, -10)
camera("Shot18_Terrace", (6150, 900, 930), 190, -4, raises=["Zone6"], wait=2)
camera("Shot19_Lower", (3350, 0, 680), 180, -10)
camera("Shot20_Van", (1700, 130, 400), 190, -6)

if missing:
    unreal.log(f"[{TAG}] stand-ins for: {', '.join(sorted(missing))}")
finish(TAG, MAP)
