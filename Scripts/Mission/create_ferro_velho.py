"""UE (headless): builds /Game/NobleFermi/Maps/L_Mission_FerroVelho, mission four: a container port, and three targets in any order.

  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\create_ferro_velho.py -Tag FerroVelho
  .\\Scripts\\Mission\\test_mission.ps1 -Map L_Mission_FerroVelho -Mode Tour      (or Play)

The design is in Docs/CAMPAIGN_MISSIONS.md, the models in Docs/MISSIONS_3_TO_5_ASSETS.md. Re-running rebuilds the level.
A model of this mission that has not been imported yet is replaced by something we have, or by a plain box (see stand_in).

   X -1200 ... 1500 the scrapyard and its fence | 2400 ... 6100 four walls of containers, two of them with a crane above
   X 6500 ... 12500 the port: tanks at +Y, the crane platform (9600) and the office (11000) at -Y, with a gap between them
   X 13300 the detonator | 13500 ... 17000 the open yard, with the sniper at (16700, 2550) | 18600 the gate

Events: Zone1 (maze), Zone2 (port), then in any order Found_Fuel, Found_Crane (-> CraneLanded: the bridge), ServerCopy -> Found_Server;
AllThree, Zone3 (yard), Blast (the tanks go up, the sniper wakes), Zone4 (weighbridge), GateOpen. SniperRifle: you took his gun.
"""
import os
import random
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib

import level_kit

importlib.reload(level_kit)
from level_kit import (CUBE, PLANE, V, blast, box, camera, climb_over, crane, daylight, find, finish, guard, keep_out, light, mesh, mood, noise, open_empty, prop,
                       put, room, sound, spawn, stairs, static, target, zone)

TAG, MAP = "FerroVelho", "/Game/NobleFermi/Maps/L_Mission_FerroVelho"
FAV, MIS = "/Game/Environment/Favela/Materials/MI_Favela_", "/Game/NobleFermi/Mission/Materials/MI_Mis_"
ASPHALT, CONCRETE, STEEL, DARK, TIN = FAV + "Asphalt", FAV + "Concrete", FAV + "Metal", FAV + "Dark", FAV + "RoofMetal"
YELLOW, WHITE, BLUE, PLATE, FLOOR = (f"/Game/NobleFermi/Mission/Materials/MI_Port_{n}" for n in ("Yellow", "White", "Blue", "Plate", "Ground"))
WARM, COLD, GREEN, RED = (1.0, 0.70, 0.40), (0.80, 0.90, 1.0), (0.35, 1.0, 0.55), (1.0, 0.12, 0.05)
CYLINDER = unreal.load_asset("/Engine/BasicShapes/Cylinder")
random.seed(4)

open_empty(MAP)
daylight()
SOUTH, NORTH = -2850, 2850
UP = 370.0  # the floor of the crane platform, the bridge and the office


def have(name):
    try:
        return bool(mesh("SM_" + name))
    except RuntimeError:
        return False


missing = set()


def port(name, x, y, floor, yaw=0.0, instead=None, size=None, material=CONCRETE, **more):
    """A model of this mission; until it is there, another one or a box of this size (along x, along y, height)."""
    if have(name):
        return prop(name, x, y, floor, yaw, **more)
    missing.add(name)
    if instead:
        return prop(instead, x, y, floor, yaw, **more)
    if size:
        a = static(CUBE, (x, y, floor + size[2] / 2), yaw, name + "_Box", material=material, scale=tuple(s / 100 for s in size), surface="Concrete", collide=more.get("collide", True))
        climb_over(a)
        return a


def blast_wall(x, y, yaw):
    """Two segments side by side: one is only 160 cm wide."""
    if not have("Port_BlastWall"):
        return port("Port_BlastWall", x, y, 0, yaw, size=(40, 320, 300))
    import math
    a = math.radians(yaw)
    for side in (-79, 79):
        port("Port_BlastWall", x - math.sin(a) * side, y + math.cos(a) * side, 0, yaw)


def ramp(x0, x1, y0, y1, z0, z1, material=STEEL):
    """A steel plate to walk up."""
    import math
    length, angle = math.hypot(x1 - x0, z1 - z0), math.atan2(z1 - z0, x1 - x0)
    return static(CUBE, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2 - 5), name="Ramp", folder="Ship", material=material, surface="Metal",
                  scale=(length / 100, (y1 - y0) / 100, 0.1), pitch=math.degrees(angle))


# ============================================================================================================== ground, sky, sea
for i in range(8):
    box(-3500 + i * 3000, -500 + i * 3000, SOUTH - 250, NORTH + 3000, -40, 0, ASPHALT if i < 2 else FLOOR, "Ground", "Concrete")
dome = static(mesh("SM_Mis_SkyDome"), (8000, 0, -300), name="SkyDome", folder="Sky", tags=["MissionSky"], scale=1.6, material=MIS + "SkyGrey", collide=False)
static(PLANE, (8000, -60000, -260), name="Sea", folder="Sky", tags=["MissionSky"], scale=(1300, 1138, 1), material=MIS + "RiverGrey", collide=False)
box(-3500, 20500, SOUTH - 290, SOUTH - 250, -400, 12, CONCRETE, "Quay", "Concrete")
static(mesh("SM_Mis_Island_0"), (26000, -30000, -300), name="Hill", folder="Sky", collide=False)
for i in range(24):  # bollards on the quay
    prop("Deck_Bollards", -2500 + i * 900, SOUTH - 190, 0, 90, climb=False)
for x0 in range(-3500, 20500, 2000):  # the wall on the land side
    box(x0, x0 + 1990, NORTH, NORTH + 40, 0, 420, CONCRETE, "PortWall", "Concrete")
# a port goes on behind its wall: stacks of containers as far as you can see, and floodlights along the wall
for x in range(-3000, 20000, 640):
    for level in range(random.choice((2, 3, 3, 4, 5))):
        a = prop("Container20_Red", x, NORTH + 520 + random.uniform(-60, 60), level * 262, random.choice((0, 180)), climb=False, collide=False, material=random.choice((None, None, BLUE, WHITE, YELLOW)))
for x in range(-2000, 19000, 1900):
    prop("Floodlight", x, NORTH - 90, 0, -90, climb=False)
# lanes and parking bays, painted on the concrete
for x in range(6600, 17600, 500):
    for y in (-420, 420):
        box(x, x + 280, y - 8, y + 8, 0, 0.6, YELLOW, "Line", "Concrete", collide=False)
for x in range(13600, 17600, 420):
    box(x - 6, x + 6, SOUTH + 80, SOUTH + 640, 0, 0.6, WHITE, "Line", "Concrete", collide=False)
for x, y, w, l in ((7000, -1200, 300, 180), (8700, 700, 420, 200), (10600, -300, 260, 330), (12700, 200, 360, 190), (13900, -500, 300, 260), (15900, 700, 430, 210), (17200, -1000, 260, 240), (400, -1100, 330, 240), (1900, 300, 180, 260)):
    for grow, turn in ((1.0, 0), (0.8, 35), (0.75, 70)):  # rain water: three plates on top of each other make a rough edge
        static(mesh("SM_Mis_Puddle") if have("Mis_Puddle") else CYLINDER, (x, y, 0.4), turn, "Puddle", material=FAV + "Puddle", scale=(w * grow / 100, l * grow / 100, 0.004), collide=False)
keep_out(-1500, -1400, SOUTH - 200, NORTH, -200, 2500)
keep_out(-1500, 20500, SOUTH - 60, SOUTH, -200, 2500)
keep_out(-1500, 20500, NORTH - 20, NORTH + 40, -200, 2500)
keep_out(19300, 19400, SOUTH - 200, NORTH, -200, 2500)
noise("Water", (8000, SOUTH - 300, 0), "Sea_Loop", volume=0.30, radius=9000)

# ============================================================================================================== 0: the scrapyard
for x, y, yaw in ((-900, 900, 20), (-500, -900, 75), (300, -1500, 10), (-200, 1700, -35), (700, 1500, 95), (950, -700, 160)):
    port("Port_CrushedCar", x, y, 0, yaw, instead="Car_RustedHatchback")
for x, y, yaw in ((-700, 2000, 0), (200, -2300, 120), (1000, 2200, 200)):
    port("Port_ScrapPile", x, y, -20, yaw, size=(420, 340, 190), material=TIN, climb=False)
port("Port_DumpTruck", 200, 2350, 0, 8, instead="MilitaryJeep")
BALES = [(1330, 480), (1330, 605), (1330, 730), (1455, 480), (1455, 605), (1455, 730)]
for x, y in BALES + [(-100, 1000), (30, 1020), (-60, 1140), (500, -300), (620, -280)]:
    port("Port_ScrapBale", x, y, 0, random.choice((0, 90, 180)), size=(120, 120, 118), material=TIN, climb=(x, y) not in BALES)
for x, y in BALES:
    port("Port_ScrapBale", x, y, 118, random.choice((0, 90, 180)), size=(120, 120, 118), material=TIN, climb=False)
box(1260, 1640, 470, 740, 232, 244, STEEL, "Plank", "Metal")
ramp(700, 1262, 500, 710, 0, 244)
ramp(1638, 2180, 500, 710, 244, 0)
prop("TireStack", 820, 250, 0)
prop("OilDrum_Rusty", 1100, 900, 0)
prop("OilDrum_Rusty", 1170, 860, 0, 60)
prop("CraneHook", 900, -2000, 0, climb=False)

# The fence, with a drain under it at Y -1700: low enough that you have to crouch.
DRAIN = -1700
fence = mesh("SM_ChainLinkFence").get_bounding_box()
long = max(fence.max.x - fence.min.x, fence.max.y - fence.min.y)
turned = 0 if (fence.max.y - fence.min.y) > (fence.max.x - fence.min.x) else 90
y = SOUTH + long / 2
while y < NORTH - long / 2 + 5:
    if abs(y - DRAIN) > long / 2 + 80 and abs(y - 605) > long / 2 + 140:
        prop("ChainLinkFence", 1560, y, 0, turned, climb=False)
    y += long
keep_out(1545, 1575, SOUTH, DRAIN - 90, 0, 700)
keep_out(1545, 1575, DRAIN + 90, 465, 0, 700)
keep_out(1545, 1575, 745, NORTH, 0, 700)
for side in (-1, 1):
    box(1360, 1760, DRAIN + side * 85 - 10, DRAIN + side * 85 + 10, 0, 135, CONCRETE, "Drain", "Concrete")
box(1360, 1760, DRAIN - 95, DRAIN + 95, 130, 155, CONCRETE, "DrainTop", "Concrete")
box(1440, 1680, DRAIN - 130, DRAIN + 130, 155, 420, CONCRETE, "DrainWall", "Concrete")
find("Papers", "SCRAP DEALER'S BOOK", "RuggedLaptop", -1000, -2300, 0, 40)

# ============================================================================================================== 1: the container maze
CELL = 620.0
HIGH = mesh("SM_Container20_Red").get_bounding_box()
H = HIGH.max.z - HIGH.min.z


def containers(x, cell, levels, shift=0.0):
    """A cell of a wall: containers that stand across, up to three high."""
    y = (cell - 4) * CELL
    for level in range(levels):
        kind = random.choice(("Container20_Red", "Container20_Red", "Container20_Reefer"))
        if kind == "Container20_Reefer":  # half as long
            for half in (-152, 152):
                prop(kind, x, y + half, level * H, random.choice((90, 270)), climb=False)
        else:
            prop(kind, x + (random.uniform(-14, 14) if level else 0), y + shift, level * H, random.choice((90, 270)), climb=False)


WALLS = ((2400, (6,), None), (3700, (), (2, 5)), (5000, (), (3, 7)), (6100, (4,), None))
for x, gaps, swap in WALLS:
    for cell in range(9):
        if cell not in gaps and cell not in (swap or ()):
            containers(x, cell, 3 if (cell + int(x / 100)) % 3 == 0 else 2)
for x, (low, high), phase in ((3700, (2, 5), 0.0), (5000, (3, 7), 13.0)):
    ya, yb = (low - 4) * CELL, (high - 4) * CELL
    beam, travel = 1290.0, 3 * H + 45
    crane(f"Maze{x}", (x, ya, 0), (x, yb, 0), "Container20_Red", travel, beam + 350, yaw=90, steel=YELLOW, rest_seconds=10, lift_seconds=6, move_seconds=8, phase=phase)
    for side in (-210, 210):  # two beams, and legs that stand between the walls
        box(x + side - 22, x + side + 22, SOUTH + 250, NORTH - 250, beam + 370, beam + 440, YELLOW, "CraneBeam", "Metal")
        for leg in (SOUTH + 250, NORTH - 250):
            box(x + side - 22, x + side + 22, leg - 22, leg + 22, 0, beam + 370, YELLOW, "CraneLeg", "Metal")
    light((x, (ya + yb) / 2, beam + 300), WARM, 2.0, 2400, name="CraneLight")
noise("Crane", (4350, 0, 900), "Engine_Loop", volume=0.30, radius=4000)
for x, y, yaw in ((3050, -1500, 90), (4330, 2300, 90)):
    prop("Forklift", x, y, 0, yaw, climb=False)
for x, y in ((2950, 1900), (3150, -300), (4450, -1500), (4160, 900), (5780, 900), (5600, -1300)):
    prop("Pallet_Boxes", x, y, 0, random.choice((0, 20, 90)), climb=True)
for x, y, yaw in ((3080, 2450, 90), (4370, 250, 88), (5560, 2250, 5), (5580, -300, 95)):
    prop("JerseyBarrier", x, y, 0, yaw)
for x, y in ((1900, 1700), (4300, -2300), (5550, -2400)):
    light((x, y, 420), WARM, 1.2, 1300, tags=["Tube"] if y < -2350 else [], name="LaneLight")
find("Manifest", "BILL OF LADING", "Crew_DuffelBag", 5560, 2500, 0, 60)

# ============================================================================================================== 2: the tanks
TANKS = ((7700, 2150), (8500, 2150), (9300, 2150))
for x, y in TANKS:
    prop("StorageTank", x, y, 0, random.choice((0, 90, 180)), climb=False)
for x in (7800, 8600):
    port("Port_FuelTank", x, 1330, 0, 0, size=(540, 200, 210), material=WHITE, climb=False)
for x in (7250, 9900):
    prop("JerseyBarrier", x, 1500, 0, 90)
    prop("HazardBollard", x, 1150, 0)
for x, y in ((8200, 1650), (9100, 1500), (9150, 1580)):
    prop("OilDrum_Rusty", x, y, 0)
prop("Pipe_Valve", 8190, 1330, 0, 90)
static(mesh("SM_C4Charge"), (8180, 1300, 112), 90, "Charge", tags=["Show:Found_Fuel"], collide=False).set_actor_hidden_in_game(True)
light((8180, 1280, 130), RED, 0.5, 260, tags=["Show:Found_Fuel", "Alarm"], hidden=True, name="ChargeLight")
target("Fuel", (8180, 1240, 110), "CHARGE SET", "PLACE THE CHARGE", 2, seconds=4, marker="FUEL")
for x, y in ((7250, 1750), (9800, 1800)):
    light((x, y, 480), COLD, 1.6, 1800, name="TankLight")

# ------------------------------------------------------------------------------------------------------ the crane platform and the bridge
Y0, Y1 = -2300, -1700
stairs(8300, 9250, Y0 + 180, Y1 - 180, 0, UP, PLATE)
box(9250, 9890, Y0, Y1, UP - 35, UP, PLATE, "Platform", "Metal")
for x in (9290, 9850):
    for y in (Y0 + 40, Y1 - 40):
        box(x - 18, x + 18, y - 18, y + 18, 0, UP - 35, YELLOW, "PlatformLeg", "Metal")
for a, b, c, d in ((9250, 9890, Y0, Y0 + 8), (9250, 9890, Y1 - 8, Y1), (9250, 9258, Y0, Y0 + 180), (9250, 9258, Y1 - 180, Y1)):
    box(a, b, c, d, UP + 92, UP + 100, YELLOW, "Rail", "Metal")
    box(a, b, c, d, UP + 45, UP + 50, YELLOW, "Rail", "Metal")
    keep_out(a, b, c, d, UP, UP + 130)
box(9880, 9890, Y0, Y1, UP, UP + 100, YELLOW, "Barrier", "Metal", tags=["Remove:CraneLanded"])  # nobody walks off before the bridge is there
port("Port_CraneCab", 9560, Y0 + 130, UP, 90, size=(190, 180, 230), material=YELLOW, climb=False, scale=0.85)
target("Crane", (9560, Y0 + 300, UP + 105), "CONTAINER DROPPED", "TAKE THE CONTROLS", 2, seconds=4, marker="CRANE")
light((9560, Y0 + 330, UP + 260), WARM, 0.8, 900, name="CabLight")

BRIDGE = (10210, -2000)
TRUCK = UP - H
port("Port_TractorTruck", BRIDGE[0] + (105 if have("Port_TractorTruck") else 0), BRIDGE[1], 0, 0, instead="Coast_PatrolTruck", climb=False)
crane("Bridge", (BRIDGE[0], 900, 0), (BRIDGE[0], BRIDGE[1], TRUCK), "Container20_Red", 900, 1640, yaw=0, steel=YELLOW, drop_event="Found_Crane", landed_event="CraneLanded")
for side in (-160, 160):
    box(BRIDGE[0] + side - 22, BRIDGE[0] + side + 22, SOUTH + 200, 1500, 1660, 1730, YELLOW, "CraneBeam", "Metal")
    for leg in (SOUTH + 200, 1500):
        box(BRIDGE[0] + side * 1.9 - 25, BRIDGE[0] + side * 1.9 + 25, leg - 25, leg + 25, 0, 1660, YELLOW, "CraneLeg", "Metal")
box(BRIDGE[0] - 330, BRIDGE[0] + 330, SOUTH + 178, SOUTH + 222, 1640, 1662, YELLOW, "CraneHead", "Metal")
box(BRIDGE[0] - 330, BRIDGE[0] + 330, 1478, 1522, 1640, 1662, YELLOW, "CraneHead", "Metal")

# ------------------------------------------------------------------------------------------------------ the office: glass all around
OX0, OX1, OY0, OY1, CEIL = 10740, 11620, -2480, -1560, UP + 285
box(10530, OX1 + 160, OY0 - 60, OY1 + 60, UP - 35, UP, PLATE, "OfficeFloor", "Metal")
for x in (10600, 11150, 11700):
    for y in (OY0, OY1):
        box(x - 22, x + 22, y - 22, y + 22, 0, UP - 35, WHITE, "OfficeLeg", "Metal")


def glass_wall(x0, x1, y0, y1, gap=None):
    """Low wall, an open row of windows, beam. You can shoot in and out, not climb. gap: a doorway (from, to) along the wall."""
    along_x = x1 - x0 > y1 - y0
    a0, a1 = (x0, x1) if along_x else (y0, y1)
    for p, q in ([(a0, gap[0]), (gap[1], a1)] if gap else [(a0, a1)]):
        rect = (p, q, y0, y1) if along_x else (x0, x1, p, q)
        mid = (p, q, (y0 + y1) / 2 - 2, (y0 + y1) / 2 + 2) if along_x else ((x0 + x1) / 2 - 2, (x0 + x1) / 2 + 2, p, q)
        box(*rect, UP, UP + 88, WHITE, "OfficeWall", "Metal")
        keep_out(*mid, UP + 88, UP + 215)
        count = max(1, round((q - p) / 220))
        for i in range(count + 1):
            at = p + (q - p) * i / count
            post = (at - 5, at + 5, y0, y1) if along_x else (x0, x1, at - 5, at + 5)
            box(*post, UP + 88, UP + 215, WHITE, "OfficePost", "Metal")
    box(x0, x1, y0, y1, UP + 215, CEIL, WHITE, "OfficeBeam", "Metal")


glass_wall(OX0, OX0 + 14, OY0, OY1, gap=(-2065, -1935))
glass_wall(OX1 - 14, OX1, OY0, OY1, gap=(-1765, -1635))
glass_wall(OX0, OX1, OY0, OY0 + 14)
glass_wall(OX0, OX1, OY1 - 14, OY1)
box(OX0 - 40, OX1 + 40, OY0 - 40, OY1 + 40, CEIL, CEIL + 14, PLATE, "OfficeRoof", "Metal")
for a, b, c, d in ((10530, OX0, OY0 - 60, OY0 - 52), (10530, OX0, OY1 + 52, OY1 + 60), (10530, 10538, OY0 - 60, -2130), (10530, 10538, -1870, OY1 + 60)):
    box(a, b, c, d, UP + 92, UP + 100, WHITE, "Rail", "Metal")
    keep_out(a, b, c, d, UP, UP + 130)
stairs(12700, OX1 + 160, -1790, -1610, 0, UP, PLATE)
port("Port_ServerRack", 11250, OY0 + 75, UP, 90, instead="ControlCabinet", climb=False)
port("Port_ServerRack", 11360, OY0 + 75, UP, 90, instead="ControlCabinet", climb=False)
prop("Hold_LabTerminal", 11130, OY0 + 70, UP, 90, climb=False)
target("Server", (11250, OY0 + 190, UP + 110), "SERVER COPIED", "COPY THE SERVER", 2, seconds=3, marker="SERVER", stay=35, radius=780, stay_prompt="COPYING  //  STAY WITH IT",
       stay_text="GET BACK TO THE SERVER", start="ServerCopy")
for x, y, yaw in ((10980, -1800, 0), (11480, -2050, 90), (10950, -2250, 90)):
    prop("Workbench", x, y, UP, yaw)
    prop("FoldingChair", x + 90, y + 60, UP, yaw + 160, climb=False)
prop("Whiteboard_Map", 10800, OY1 - 60, UP, -90, climb=False)
prop("Crew_CoffeePot", 10980, -1800, UP + 92, 20, collide=False)
light((11180, -2020, CEIL - 20), COLD, 1.4, 1300, name="OfficeLight")
light((11250, OY0 + 160, UP + 190), GREEN, 0.35, 400, name="ServerLight")
prop("Ship_AlarmBeacon", OX0 + 60, OY1 - 60, CEIL, hang=True, collide=False, climb=False)
light((OX0 + 80, OY1 - 90, CEIL - 40), RED, 3.0, 1500, tags=["Show:ServerCopy", "Alarm"], hidden=True, name="AlarmLight")
noise("Alarm", (11200, -2000, CEIL + 100), "Alarm_Loop", volume=0.55, radius=5000, start_event="ServerCopy", stop_event="Blast")
find("Names", "PAY LIST", "RuggedLaptop", 11480, -2050, UP + 92, 160)

# ------------------------------------------------------------------------------------------------------ the rest of the port
for x, y, yaw, high in ((6700, -2450, 0, 3), (7450, -2450, 0, 2), (12900, 2450, 0, 3), (12300, 2450, 0, 2), (11300, 2450, 0, 3), (12950, -2500, 0, 2), (13700, -2550, 0, 3), (9700, 250, 90, 1)):
    for level in range(high):
        prop("Container20_Red", x, y, level * H, yaw + random.choice((0, 180)), climb=False, material=random.choice((None, BLUE, WHITE)))
prop("Scaffolding", 11650, 2350, 0, 0, climb=False)
prop("ToolChest", 9300, -1180, 0, 200)
prop("Generator", 7350, 1080, 0, 0)
prop("Pallet", 8850, 900, 0, 15, climb=False)
prop("Floodlight", 7100, -600, 0, 200, climb=False)
prop("Floodlight", 12700, -300, 0, 30, climb=False)
port("Port_ReachStacker", 7400, -900, 0, 35, instead="Forklift", climb=False)
port("Port_ReachStacker", 12300, 1500, 0, 200, instead="Forklift", climb=False)
for x, y, yaw, high in ((8900, 150, 0, 2), (8900, -150, 0, 1), (10900, 650, 90, 2), (11700, 100, 0, 1), (12100, -700, 90, 2), (7100, -2200, 90, 2)):
    for level in range(high):
        prop(random.choice(("Container20_Red", "Container20_Tank")), x, y, level * H, yaw, climb=False)
for x, y, yaw in ((7650, 300, 90), (8230, -700, 60), (9700, 500, 0), (10100, -1100, 90), (11200, -900, 0), (12600, 600, 90), (9000, -1250, 0)):
    prop("JerseyBarrier", x, y, 0, yaw)
for x, y in ((7600, 500), (9500, -900), (11300, 1300), (12500, -1400), (9850, 1000)):
    prop("Pallet_Boxes", x, y, 0, random.choice((0, 30, 90)), climb=True)
prop("IBeamStack", 11900, 2100, 0, 10)
prop("Generator", 12400, -2450, 0, 0)
prop("ControlCabinet", 9100, Y0 - 150, 0, 90, climb=False)
for x in (7000, 10400, 13000):
    prop("UtilityPole_Wires", x, 2600, 0, 90, climb=False)

# ============================================================================================================== 3: the yard
blast_wall(13420, 800, 0)
prop("TacticalTable", 13300, 800, 0, 90, climb=False)
static(mesh("SM_RuggedLaptop"), (13300, 800, 92), 180, "Detonator", collide=False)
#                     a wall is never further than a sprint from the last one, and always square to the man on the tower
SHADOWS = ((13900, 300), (14150, -600), (14700, -1250), (15100, -300), (15600, -1200), (15950, -2100), (16250, -700), (16800, -1500), (17000, -300))
SNIPER = (16750, 2550, 620.0)
import math
for x, y in SHADOWS:
    yaw = math.degrees(math.atan2(SNIPER[1] - y, SNIPER[0] - x))
    blast_wall(x, y, yaw)
for x, y, yaw in ((14400, 900, 10), (15500, 500, 80), (16400, 300, 150)):
    port("Port_CrushedCar", x, y, 0, yaw, instead="Car_RustedHatchback")
port("Port_DumpTruck", 14800, -2350, 0, 5, instead="MilitaryJeep")
for x, y in ((14300, -1900), (15300, 1400), (16600, -2400)):
    port("Port_ScrapBale", x, y, 0, 0, size=(120, 120, 118), material=TIN)
prop("Container20_Red", 14900, 2300, 0, 0, climb=False)
for x, high in ((15700, 2), (16350, 3), (17050, 2)):
    for level in range(high):
        prop("Container20_Red", x, -2600, level * H, 0, climb=False, material=random.choice((None, BLUE, WHITE)))
prop("IBeamStack", 15000, 1500, 0, 70)
prop("Pallet_Boxes", 16000, 1300, 0, 20)
prop("Container20_Reefer", 14000, 2250, 0, 0, climb=False)
# his tower: stairs on the side that he doesn't look at
stairs(15050, 16400, 2560, 2720, 0, SNIPER[2], PLATE)
box(16400, 17000, 2380, 2740, SNIPER[2] - 30, SNIPER[2], PLATE, "SniperFloor", "Metal")
for x in (16430, 16970):
    for y in (2410, 2710):
        box(x - 18, x + 18, y - 18, y + 18, 0, SNIPER[2] - 30, WHITE, "SniperLeg", "Metal")
for a, b, c, d in ((16400, 17000, 2380, 2388), (16992, 17000, 2380, 2740), (16400, 17000, 2732, 2740)):
    box(a, b, c, d, SNIPER[2], SNIPER[2] + 75, WHITE, "SniperRail", "Metal")
static(CUBE, (16700, 2560, SNIPER[2] + 260), name="SniperRoof", material=TIN, scale=(6.4, 4.0, 0.1))
for x in (16430, 16970):
    for y in (2410, 2710):
        box(x - 8, x + 8, y - 8, y + 8, SNIPER[2], SNIPER[2] + 260, WHITE, "SniperPost", "Metal")
find("Letters", "SNIPER'S LETTERS", "AmmoCan", 16920, 2660, SNIPER[2], 30)

# the tanks go up
blast("Tanks", "Blast", ((8180, 1300, 120), (7700, 2100, 260), (8500, 2100, 300), (9300, 2100, 280), (8600, 1330, 150), (8300, 2000, 600)), smoke_at=(8400, 2000, 100), delay=0.9)
for x, y, s in ((7750, 1900, 3.2), (8350, 1850, 4.2), (8900, 1950, 3.6), (9300, 1800, 2.8), (8150, 1350, 2.6)):
    f = static(mesh("SM_Mis_Flame"), (x, y, 0), random.uniform(0, 360), "Flame", "Fire", ["Show:Blast"], scale=s, collide=False)
    f.set_actor_hidden_in_game(True)
for x in (7800, 8500, 9200):
    light((x, 1800, 350), (1.0, 0.45, 0.14), 9.0, 3200, tags=["Show:Blast", "Flicker"], hidden=True, name="TankFire")
noise("Fire", (8400, 1900, 200), "Storm_Loop", volume=0.35, radius=5000, start_event="Blast")

# ============================================================================================================== 4: the weighbridge
GATE = 18600
box(17700, 18350, -330, 130, 0, 10, PLATE, "Scale", "Metal")
port("Port_WeighBooth", 18000, 480, 0, -90, size=(260, 230, 250), material=WHITE, climb=False)
port("Port_WeighBooth", 17500, -1500, 0, 90, size=(260, 230, 250), material=WHITE, climb=False)
for x, y, yaw in ((17300, 500, 80), (17450, -700, 95), (17900, -900, 10), (18150, 1100, 90), (18000, -1900, 60)):
    prop("JerseyBarrier", x, y, 0, yaw)
for x, y in ((17650, 1500), (18250, -700)):
    prop("SandbagWall", x, y, 0, 90)
prop("Car_RustedHatchback", 18100, 1900, 0, 70)
for y0, y1 in ((SOUTH, -480), (280, NORTH)):
    box(GATE, GATE + 30, y0, y1, 0, 380, CONCRETE, "GateWall", "Concrete")
gate = mesh("SM_Gate_BarbedWire").get_bounding_box()
gate_long = max(gate.max.x - gate.min.x, gate.max.y - gate.min.y)
prop("Gate_BarbedWire", GATE + 15, -100, 0, 0 if (gate.max.y - gate.min.y) > (gate.max.x - gate.min.x) else 90, climb=False, scale=760 / gate_long, tags=["Remove:GateOpen"])
keep_out(GATE, GATE + 30, -480, 280, 0, 900)
light((GATE - 60, 320, 330), COLD, 2.0, 1500, name="GateLight")
light((18000, 480, 320), WARM, 1.2, 1200, name="BoothLight")
prop("ControlCabinet", GATE - 60, 340, 0, 180, climb=False)
for x in range(19000, 20400, 600):
    prop("StreetLamp", x, 400, 0, -90, climb=False)
prop("House_TwoStory", 20300, 900, 0, 180, climb=False)
prop("House_BrickSmall", 20300, -900, 0, 180, climb=False)

# ============================================================================================================== the legs
zone(0, (0, 0, 200), (1400, 2800, 600), "THE FENCE", "Get into the port", (-900, 100, 100), start_yaw=10)
zone(1, (2080, 1000, 150), (330, 1800, 400), "CONTAINER MAZE", "Find a way through. Watch the cranes", (1950, 1100, 100), start_yaw=0)
zone(2, (6650, 0, 200), (330, 2700, 500), "THE PORT", "Hit the three targets, in any order", (6500, 0, 100), goal="Collect", point=(9600, -600, 200), event="AllThree",
     after="Get to the detonator, in the yard", start_yaw=0)
zone(3, (13250, 600, 150), (420, 900, 400), "THE YARD", "Blow it up", (12950, 500, 100), goal="Interact", point=(13290, 720, 100), seconds=1.5, prompt="BLOW IT UP", event="Blast",
     after="Get out. He can't hit what he can't see: run from wall to wall", start_yaw=0)
zone(4, (17500, -300, 200), (350, 2600, 500), "WEIGHBRIDGE", "Get past the gate", (17150, -450, 100), goal="Interact", point=(GATE - 90, 230, 100), seconds=3, prompt="OPEN THE GATE",
     event="GateOpen", start_yaw=0)

# ============================================================================================================== light and sound
GREY = (0.17, 0.195, 0.22)
DAY = dict(fog_color=GREY, key_color=(0.88, 0.93, 1.0), dawn=0.7)
put(spawn(unreal.FPSMissionAtmosphere, (0, 0, 0), name="Atmosphere", folder="Atmosphere"),
    moods=[mood(x=0, fog=0.10, start=600, key=1.5, sky=1.15, exposure=0.0, sea=0.25, town=0.25, **DAY),
           mood(x=7000, fog=0.11, start=600, key=1.4, sky=1.15, exposure=0.0, sea=0.5, town=0.1, **DAY),
           mood(x=14000, fog=0.12, start=500, key=1.3, sky=1.1, exposure=0.0, sea=0.35, town=0.15, **DAY),
           mood(x=18000, fog=0.14, start=500, key=1.2, sky=1.05, exposure=0.0, sea=0.2, town=0.4, **DAY)],
    sea_loop=sound("Sea_Loop"), town_loop=sound("Town_Loop"), tension_loop=sound("Tension_Loop"), combat_loop=sound("Combat_Loop"), title="FERRO VELHO", subtitle="15:40  //  THE PORT OF THE COMPANHIA")
room("Office", (OX0, OX1, OY0, OY1, UP, CEIL), mood(fog=0.02, start=600, key=0.9, sky=0.85, exposure=0.1, sea=0.15, **DAY), [("ServerCopy", mood(fog=0.02, start=600, key=0.8, sky=0.7, exposure=0.1, sea=0.1, **DAY), 1)], sees_outside=True)

# ============================================================================================================== the enemy
HUNTER, RUSH = ("Headset", "ChestRig"), ("Goggles", "PlateCarrier")
HEAVY = ("HeavyHelmet", "HeavyVest") if have("Gear_HeavyHelmet") and have("Gear_HeavyVest") else ("Helmet_HighCut_Black", "PlateCarrier", "GasMask", "KneePad_L", "KneePad_R")


def man(event, x, y, yaw=180, patrol=(), floor=0.0, **more):
    guard(event, x, y, floor, yaw, patrol=[(px, py, floor) for px, py in patrol], **dict(dict(name="YARD HAND", outfit=("TacticalCap", "ChestRig")), **more))


hunt = dict(assault=True, name="HUNTER", outfit=HUNTER)
rush = dict(assault=True, rusher=True, name="WELDER", outfit=RUSH)
# behind the fence (2), and in the maze (4)
man("Zone0", 1950, -1000, patrol=((1950, -1000), (1950, 200)), sight=1700)
man("Zone0", 2050, 2200, patrol=((2050, 2200), (2000, 1500)), sight=1700)
man("Zone1", 3050, 1600, patrol=((3050, 1600), (3050, -800)), sight=1900)
man("Zone1", 4350, 1500, patrol=((4350, 1500), (4350, -700)), sight=1900)
man("Zone1", 4350, -1900, 90, sight=1600, delay=1)
man("Zone1", 5560, 1400, patrol=((5560, 1400), (5560, -900)), sight=1900, delay=2)
# the port (9): the tanks, the crane, the office
man("Zone2", 7500, 900, patrol=((7500, 900), (9500, 900)), sight=2200)
man("Zone2", 9600, 1750, patrol=((9600, 1750), (9600, 900)), sight=2000, delay=1)
man("Zone2", 8300, 1850, 270, sight=1500, delay=2)
man("Zone2", 8700, -1100, patrol=((8700, -1100), (7900, -1500)), sight=2200, delay=1)
man("Zone2", 9700, -1850, 180, floor=UP, sight=2200, leash=250, delay=3, name="CRANE CREW")
man("Zone2", 10210, -1560, 90, sight=1800, leash=500, delay=4, name="DRIVER")
man("Zone2", 11000, -2100, 180, floor=UP, sight=1900, leash=350, delay=5, name="CLERK")
man("Zone2", 11450, -1800, patrol=((11450, -1800), (11000, -1750)), floor=UP, sight=1900, leash=350, delay=6, name="CLERK")
man("Zone2", 12000, -300, patrol=((12000, -1200), (11500, 1000)), sight=2200, delay=7)
# a container falls out of the sky: everybody who is left comes to look
man("CraneLanded", 12300, 900, delay=3, **hunt)
man("CraneLanded", 7000, 1900, delay=5, unless="Found_Fuel", **hunt)
# the server calls for help: over the bridge if it is there, up the stairs if not
for delay, x, y, more in ((3, 12900, -1700, hunt), (7, 12900, -600, hunt), (13, 12800, -1700, rush), (19, 12900, -900, hunt)):
    man("ServerCopy", x, y, delay=delay, **more)
man("ServerCopy", 8200, -1400, 0, delay=10, only_if="CraneLanded", **hunt)
# the yard (3) and the man on the tower
guard("Blast", SNIPER[0], SNIPER[1], SNIPER[2], 215, sight=9000, leash=100, assault=True, sniper=True, name="SNIPER", outfit=("TacticalCap", "ChestRig"))
man("Blast", 15200, -2000, 180, delay=3, sight=2600)
man("Blast", 16200, -300, 180, delay=4, sight=2600)
man("Blast", 16900, -1900, 180, delay=8, **hunt)
# the gate: the heavy, and two who stay close to him
man("Zone4", 18200, -100, 180, delay=0, assault=True, heavy=True, name="HEAVY", outfit=HEAVY)
man("Zone4", 18300, 900, 180, delay=1, sight=2600)
man("Zone4", 18300, -1200, 180, delay=2, sight=2600)

# Where the bot walks: over the scrap, through the maze, then fuel, crane, office, and from wall to wall.
route = [(0, 300, 0), (560, 605, 0), (1262, 605, 244), (1640, 605, 244), (2100, 605, 0), (2080, 1240, 0), (2400, 1240, 0), (3050, 1240, 0), (3050, 620, 0), (3700, 620, 0), (4350, 620, 0),
         (4350, 1860, 0), (5000, 1860, 0), (5560, 1860, 0), (5560, 0, 0), (6100, 0, 0), (6700, 0, 0), (7300, 700, 0), (8180, 1080, 0), (8180, 700, 0), (7900, -100, 0), (7800, -1700, 0), (8200, -2000, 0), (9300, -2000, UP),
         (9560, -1950, UP), (9800, -2000, UP), (10210, -2000, UP), (10620, -2000, UP), (10850, -2000, UP), (11250, -2180, UP), (11300, -1850, UP), (11560, -1700, UP), (11760, -1700, UP), (12750, -1700, 0), (12900, -600, 0),
         (13200, 600, 0), (13600, 450, 0), (13850, 200, 0), (13950, -650, 0), (14080, -700, 0), (14600, -1400, 0), (14920, -1420, 0), (15000, -450, 0), (15380, -1350, 0), (15550, -1330, 0), (15850, -1400, 0), (16150, -850, 0), (16480, -900, 0), (16900, -450, 0), (17500, -300, 0), (18350, 100, 0)]
spawn(unreal.FPSMissionRoute, (0, 0, 0), name="Route", folder="Mission", points=[V(*p) for p in route])

# ---------------------------------------------------------------------------------------- pictures, in this order
camera("Shot01_Fence", (-900, 0, 170), 12, 4, wait=3)
camera("Shot02_Over", (1450, 605, 244 + 165), 0, -4)
camera("Shot03_Drain", (1000, -1700, 130), 0, 0)
camera("Shot04_Maze", (3050, 1800, 170), -90, 6)
camera("Shot05_Crane", (4350, -100, 170), 150, 18, wait=6)
camera("Shot06_Port", (6400, 100, 300), 0, 2)
camera("Shot07_Tanks", (7300, 700, 170), 40, 4)
camera("Shot08_Charge", (8180, 1000, 160), 90, -8, raises=["Found_Fuel"], wait=1)
camera("Shot09_Platform", (8600, -1200, 170), -25, 12)
camera("Shot10_Gap", (9500, -1800, UP + 165), -15, -6)
camera("Shot11_Office", (10600, -1250, 200), -50, 12)
camera("Shot12_Inside", (10850, -1700, UP + 165), -35, -6)
camera("Shot13_Alarm", (11500, -1650, UP + 165), 215, -6, raises=["ServerCopy"], wait=3)
camera("Shot14_Bridge", (9500, -1850, UP + 165), -8, -8, raises=["Found_Crane"], wait=7)
camera("Shot15_BridgeSide", (10200, -900, 170), -90, 8)
camera("Shot16_Yard", (13500, 500, 180), -8, 5)
camera("Shot17_Smoke", (12900, 1900, 180), 178, 12, raises=["Blast"], wait=9)
camera("Shot18_Tower", (15900, 1300, 170), 55, 18)
camera("Shot19_View", (16500, 2500, SNIPER[2] + 165), 215, -10, wait=14)
camera("Shot20_Gate", (17200, -300, 170), 4, 3)
camera("Shot21_Heavy", (17900, -100, 150), 0, -6, raises=["Zone4"], wait=1.5)

if missing:
    unreal.log(f"[{TAG}] stand-ins for: {', '.join(sorted(missing))}")
finish(TAG, MAP)
