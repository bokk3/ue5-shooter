"""UE (headless): builds /Game/NobleFermi/Maps/L_Mission_BaiaBrava, mission three: hunted on a beach, at dawn, with a pistol.

  python Scripts/Mission/make_coast.py                                                         (only when bay.py changed)
  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\import_coast.py -Tag Coast                (the same)
  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\create_baia_brava.py -Tag BaiaBrava
  .\\Scripts\\Mission\\test_mission.ps1 -Map L_Mission_BaiaBrava -Mode Tour      (or Play)

The design is in Docs/CAMPAIGN_MISSIONS.md, the models in Docs/MISSIONS_3_TO_5_ASSETS.md, the shape of the ground in bay.py.
Re-running rebuilds the level.

   X 2000 the wreck | 4000 ... 9500 the beach, trawler at 6600 | 10000 ... 13500 fishing huts | 17000 lifeguard tower, on a sandbank
   X 20000 stairs up the sea wall | 19000 ... 23000 the hold-out, on the coast road | 25500 the buggy

Events, in order: Zone1 (beach), Zone2 (huts), Found_Coil, Found_Battery, Found_Wire, PartsFound, Zone3 (tower), BaseCalled (the tide comes in),
Zone4, Zone5 (sea wall), PickupHere (the sun), Zone6, Driven. RadioCall only when the radio man gets through. Armed: you took a rifle.
"""
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib

import bay
import level_kit

importlib.reload(bay)
importlib.reload(level_kit)
from level_kit import (V, box, camera, climb_over, daylight, find, finish, guard, keep_out, light, mesh, mood, noise, open_empty, prop, put, room, sound, spawn,
                       stairs, static, water, zone)

TAG, MAP = "BaiaBrava", "/Game/NobleFermi/Maps/L_Mission_BaiaBrava"
FAV = "/Game/Environment/Favela/Materials/MI_Favela_"
MIS = "/Game/NobleFermi/Mission/Materials/MI_Mis_"
CONCRETE, WOOD, TIN, DARK = FAV + "Concrete", FAV + "Wood", FAV + "RoofMetal", FAV + "Dark"
ROAD = bay.ROAD
WARM, COLD, HEAD, RED = (1.0, 0.66, 0.34), (0.70, 0.86, 1.0), (1.0, 0.93, 0.78), (1.0, 0.10, 0.04)
z = bay.height

open_empty(MAP)
daylight()


def on(name, x, y, yaw=0.0, sink=6.0, **more):
    """On the sand, a little into it."""
    return prop(name, x, y, z(x, y) - sink, yaw, **more)


def many(name, places, **more):
    for x, y, yaw in places:
        on(name, x, y, yaw, **more)


def lying(name, x, y, yaw=0.0):
    """On its back in the sand: what the sea threw out."""
    m = mesh("SM_" + name)
    return static(m, (x, y, z(x, y) - m.get_bounding_box().min.x - 3), yaw, name, collide=False, pitch=90)


# ============================================================================================================== ground
for cx in range(11):
    for cy in range(3):
        static(mesh(f"SM_Bay_Terrain_{cx:02d}_{cy}"), (bay.X0 + cx * 3000 + 1500, bay.Y0 + cy * 6000 + 3000, 0), name=f"Terrain_{cx}_{cy}", folder="Terrain", surface="Sand")
dome = static(mesh("SM_Mis_SkyDome"), (13000, 0, -200), name="SkyDome", folder="Sky", tags=["MissionSky"], scale=1.6, collide=False)
put(dome.static_mesh_component, force_mip_streaming=True)  # or the clouds are blocks
static(mesh("SM_Mis_Island_0"), (30000, -32000, -100), name="Sugarloaf", folder="Sky", collide=False)

# The sea is one sheet that comes up over the sand. It stands at Z -200, so that everything on the beach can float.
sea = water("Sea", -27000, 53000, -62000, 18000, -200, [("BaseCalled", 310, 42), ("Zone5", 385, 70)], depth=200, surge=7, push=unreal.Vector2D(0.08, 0.40))
# The open water of mission one, which mirrors the dawn; the atmosphere finds it by its tag.
sea.surface.set_material(0, unreal.load_asset(MIS + "River"))
put(sea.surface, force_mip_streaming=True)
sea.set_editor_property("tags", list(sea.get_editor_property("tags")) + ["MissionSky"])
noise("Surf", (17000, -3600, 60), "Sea_Loop", volume=0.5, radius=9000)

# ============================================================================================================ sea wall
for i in range(11):
    x = -3000 + i * 3000
    box(x, x + 3000, bay.WALL_Y0, bay.WALL_Y1, -50, ROAD, CONCRETE, "SeaWall", "Concrete")
    for k in range(2):
        box(x + 750 + k * 1500 - 45, x + 750 + k * 1500 + 45, bay.WALL_Y0 - 35, bay.WALL_Y0, -50, ROAD - 30, CONCRETE, "Buttress", "Concrete")
GAP = (20150, 20450)  # in the parapet, at the top of the stairs
for a, b in ((14000, GAP[0]), (GAP[1], 27000)):
    count = max(1, round((b - a) / 380))
    for i in range(count):
        x0, x1 = a + (b - a) * i / count, a + (b - a) * (i + 1) / count
        piece = box(x0 + 4, x1 - 4, 2505, 2555, ROAD, ROAD + 92, CONCRETE, "Parapet", "Concrete")
        if 18500 < x0 < 23500:
            climb_over(piece)
STAIR_Y = (2270, 2470)
stairs(19250, 20150, *STAIR_Y, z(19250, 2370), ROAD, CONCRETE)
box(20150, 20450, STAIR_Y[0], 2505, 100, ROAD, CONCRETE, "Landing", "Concrete")
box(19250, 20450, STAIR_Y[0] - 22, STAIR_Y[0], 100, ROAD - 250, CONCRETE, "StairFoot", "Concrete")
for i in range(5):  # posts of a handrail that is long gone
    x = 19350 + i * 200
    box(x - 4, x + 4, STAIR_Y[0] - 14, STAIR_Y[0] - 6, z(x, 2300), z(19250, 2370) + (x - 19250) / 900 * (ROAD - z(19250, 2370)) + 90, DARK, "Post")
box(20400, 20450, STAIR_Y[0], 2505, ROAD, ROAD + 92, CONCRETE, "Parapet", "Concrete")

# Where the level ends, for people.
keep_out(400, 500, -5200, 2600, -300, 1500)
keep_out(400, 27000, -4700, -4600, -600, 1500)
keep_out(23800, 23900, -5200, 2500, -300, 1500)
keep_out(16300, 16400, 2500, 4400, 300, 1800)
keep_out(26900, 27000, 2400, 4400, 300, 1800)
keep_out(16300, 27000, 3980, 4080, 300, 1800)

# ============================================================================================================ 0: the wreck
prop("Coast_LifeboatWreck", 2000, -1900, z(2000, -1900) - 80, 24, roll=-7)
for name, x, y, yaw in (("Escape_LifeVest", 2350, -1350, 20), ("Escape_LifeVest", 2900, -700, 130), ("Escape_LifeVest", 1500, -1300, 70)):
    lying(name, x, y, yaw)
many("OilDrum_Rusty", ((2700, -2300, 0), (3300, -1500, 40), (4700, -2600, 80)), tags=["Floats"])
many("Coast_RockSlab", ((3350, -300, 30), (5000, -1500, 110), (5500, 700, 200), (8100, -700, 75), (14700, 300, 20), (18700, -700, 140)), sink=22)
many("Coast_SeaRock", ((1100, -500, 0), (4250, -950, 70), (7900, 900, 160), (8900, -1500, 220), (15300, -3000, 40), (18400, -2500, 190), (19100, 600, 300)), sink=25)
many("Driftwood", ((3000, 400, 25), (4600, 250, 140), (9300, 200, 70), (15800, -2100, 10), (19700, 1500, 100)))
many("Rocks_Cluster", ((1300, 1300, 0), (6000, 2100, 90), (9200, 2000, 200), (14700, 1900, 45), (21800, 1700, 130), (600, -2800, 200)), sink=15)
light((2350, -1650, z(2350, -1650) + 190), RED, 0.5, 700, tags=["Tube"], name="WreckLight")
find("Log", "SHIP'S LOG", "RuggedLaptop", 930, 1500, z(930, 1500), 40)

# ================================================================================================ 1: the beach at low tide
prop("Coast_TrawlerWreck", 6600, -700, z(6600, -700) - 150, 152, roll=9)
many("Tetrapod", ((5900, 1500, 0), (6150, 1750, 130), (5800, 1850, 250), (9000, -300, 30), (9250, -480, 200)), sink=20)
prop("Coast_Bunker", 8300, 2050, z(8300, 2050) - 45, 265)
many("Coast_RowBoat", ((4000, 1100, 35), (9700, -900, 80)))
many("CrabPots", ((6000, -1900, 15), (7250, 300, 60), (10200, -300, 100)), tags=["Floats"])
many("Buoy", ((5200, -2900, 0), (7600, -2500, 0), (13000, -2600, 0)), tags=["Floats"], sink=14)
many("DuneFence", ((3000, 1900, 0), (4300, 2050, 4), (7000, 2250, -3)))
on("Anchor_Rusty", 7350, -1550, 60)
on("BoatRope_Coil", 6950, 250, 0)
light((6450, -250, z(6450, -250) + 260), COLD, 0.35, 900, name="TrawlerLight")

# ======================================================================================================== 2: fishing huts
H = 250


def hut(x, y, wide, deep, door, window=True):
    """Planks, with a door and a window towards the sea (-Y). door: how far from the middle. Returns its floor."""
    floor = max(z(x + sx * wide / 2, y + sy * deep / 2) for sx in (-1, 1) for sy in (-1, 1)) + 8
    x0, x1, y0, y1, t = x - wide / 2, x + wide / 2, y - deep / 2, y + deep / 2, 12
    box(x0 - 15, x1 + 15, y0 - 130, y1 + 15, floor - 60, floor, WOOD, "HutFloor", "Wood")
    # Steps from the sand up to the porch, low enough to walk up.
    low = z(x + door, y0 - 180)
    count = math.ceil((floor - low) / 20) - 1
    for i in range(count):
        top = floor - (floor - low) * (i + 1) / (count + 1)
        box(x + door - 90, x + door + 90, y0 - 130 - 38 * (i + 1), y0 - 130 - 38 * i, top - 50, top, WOOD, "HutStep", "Wood")
    for a, b, c, d in ((x0, x0 + t, y0, y1), (x1 - t, x1, y0, y1), (x0, x1, y1 - t, y1)):
        box(a, b, c, d, floor, floor + H, WOOD, "HutWall", "Wood")
    d0, d1 = x + door - 60, x + door + 60
    w0, w1 = (x0 + 70, x0 + 190) if door > 0 else (x1 - 190, x1 - 70)
    edges = sorted([(d0, d1, floor, floor + 210)] + ([(w0, w1, floor + 95, floor + 190)] if window else []))
    at = x0
    for a, b, low, high in edges:
        box(at, a, y0, y0 + t, floor, floor + H, WOOD, "HutWall", "Wood")
        if low > floor:
            box(a, b, y0, y0 + t, floor, low, WOOD, "HutWall", "Wood")
        box(a, b, y0, y0 + t, high, floor + H, WOOD, "HutWall", "Wood")
        at = b
    box(at, x1, y0, y0 + t, floor, floor + H, WOOD, "HutWall", "Wood")
    box(x0 - 40, x1 + 40, y0 - 150, y1 + 40, floor + H, floor + H + 10, TIN, "HutRoof")
    for px in (x0 - 5, x1 + 5):
        box(px - 6, px + 6, y0 - 125, y0 - 113, floor, floor + H, WOOD, "HutPost", "Wood")
    return floor


A = hut(10600, 1250, 560, 440, 120)     # dinner on the table, a radio playing
B = hut(12000, 1500, 520, 420, -110)    # nets and lamps
many("Coast_FishingHut", ((11300, 2000, 268), (12750, 1150, 285), (9900, 1800, 262), (13500, 1950, 275)), sink=12)
prop("Crew_MessTable", 10480, 1330, A, 90, climb=False)
prop("Crew_CoffeePot", 10480, 1330, A + 90, 30, collide=False)
prop("FieldRadioStation", 10760, 1420, A + 4, -110)
noise("HutRadio", (10760, 1420, A + 60), "Town_Loop", volume=0.35, radius=1100)
light((10520, 1300, A + 200), WARM, 0.7, 800, tags=["Flicker"], name="HutLight")
light((12000, 1560, B + 200), WARM, 0.45, 700, name="HutLight")
prop("PatioChair", 10350, 1250, A, 30, climb=False)
many("Coast_RowBoat", ((11200, 250, 15), (13100, 100, 160)))
many("CrabPots", ((12500, 700, 30), (9700, 900, 80), (12750, 650, 10)), tags=["Floats"])
many("BeerCrates", ((10150, 900, 20),))
many("FishingBoat_Beached", ((11500, -700, 200),))
on("Clothesline", 13050, 800, 80, climb=False)
on("OilDrum_Rusty", 12370, 1150, 0, tags=["Floats"])
find("Battery", "DRY BATTERY", "Coast_IceChest", 10820, 1190, A, 180, zone=2, vanishes=False)
find("Wire", "COPPER WIRE", "Coast_LighthouseLamp", 12120, 1560, B, 0, zone=2, vanishes=False)
find("Coil", "IGNITION COIL", "Coast_OutboardMotor", 11750, -150, z(11750, -150) - 24, 200, zone=2, vanishes=False)
find("Bag", "CAPTAIN'S BAG", "Crew_DuffelBag", 13650, 2260, z(13650, 2260), 60)

# =================================================================================================== 3: the lifeguard tower
TOWER = (17000, -2500)
T = z(*TOWER)
on("LifeguardTower", 17000, -2650, -90)
prop("TacticalTable", 16980, -2260, z(16980, -2260) - 4, 0, climb=False)
prop("FieldRadioStation", 16980, -2260, z(16980, -2260) + mesh("SM_TacticalTable").get_bounding_box().max.z - mesh("SM_TacticalTable").get_bounding_box().min.z - 4, 90,
     climb=False, collide=False)
many("SandbagWall", ((16500, -2350, 80), (17420, -2300, 100), (17000, -1900, 0)))
many("Buoy", ((16300, -1900, 0),), tags=["Floats"], sink=14)
light((17000, -2300, T + 300), WARM, 0.6, 900, name="TowerLight")
many("PalmTree", ((14300, 2150, 0), (9500, 2300, 80), (21700, 2100, 150), (3600, 2250, 200), (19000, 2050, 260)), climb=False)

# ================================================================================================== 4: back over the sand
many("Tetrapod", ((19200, -100, 0), (20900, 900, 70), (21150, 1100, 200), (20800, 1250, 320), (18000, 1500, 100)), sink=20)
prop("Coast_Bunker", 22000, 1500, z(22000, 1500) - 40, 250)
many("CrabPots", ((18700, 1200, 0), (20300, 1000, 45)), tags=["Floats"])
on("Pier_Section", 22900, -600, 0, climb=False)

# ======================================================================================== 5: the coast road, from the top
for i in range(8):
    prop("StreetLamp", 17200 + i * 1350, 3880, ROAD, -90, climb=False)
    if i in (2, 3, 4, 6):
        light((17200 + i * 1350, 3760, ROAD + 380), WARM, 1.0, 1500, tags=["Tube"] if i == 4 else [], name="StreetLight")
for name, x, y, yaw in (("Car_RustedHatchback", 19300, 3250, 12), ("Car_RustedHatchback", 22600, 3000, 190), ("JerseyBarrier", 18600, 2850, 90), ("JerseyBarrier", 18620, 3120, 84),
                        ("JerseyBarrier", 23300, 3500, 95), ("JerseyBarrier", 23320, 3250, 88), ("SandbagWall", 20900, 2850, 90), ("SandbagWall", 19800, 3500, 100),
                        ("SandbagStack", 21700, 3450, 0), ("BeachKiosk", 21100, 3800, -90), ("Coast_RowBoat", 21950, 2780, 5), ("AmmoCrate", 20300, 3600, 10)):
    prop(name, x, y, ROAD, yaw)
for x, y, yaw in ((17100, 3350, 8), (25000, 3650, 178)):
    prop("Coast_PatrolTruck", x, y, ROAD, yaw)
    for side in (-70, 70):
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        a = light((x + 262 * c - side * s, y + 262 * s + side * c, ROAD + 85), HEAD, 40, 2600, tags=["Show:Zone5"], hidden=True, name="Headlight", cls=unreal.SpotLight, pitch=-3, yaw=yaw)
        put(a.light_component, outer_cone_angle=24, inner_cone_angle=9)
for x, y, s in ((16800, 4500, 0), (18300, 4700, 60), (19900, 4450, 120), (21500, 4800, 10), (23000, 4500, 200), (24600, 4650, 90), (26200, 4450, 300)):
    prop("PalmTree", x, y, z(x, y) - 10, s, climb=False)
find("Orders", "TYPED ORDERS", "RuggedLaptop", 17600, 3650, ROAD, 200)

# ============================================================================================================ 6: the buggy
prop("Coast_Buggy", 25900, 3050, ROAD, 8, climb=False)
light((25900, 3050, ROAD + 230), WARM, 0.5, 700, name="BuggyLight")

# =============================================================================================================== the legs
zone(0, (2000, -1200, 300), (1200, 2500, 700), "THE WRECK", "Get away from the wreck", (2450, -1250, z(2450, -1250) + 100), start_yaw=35)
zone(1, (4300, -500, 300), (500, 4200, 800), "LOW TIDE", "Cross the beach unseen", (3700, -250, z(3700, -250) + 100), start_yaw=10)
zone(2, (11500, 200, 300), (1900, 3200, 800), "FISHING HUTS", "Find parts for a radio", (9750, 350, z(9750, 350) + 100), goal="Collect", point=(11500, 900, 200), event="PartsFound",
     after="Take the parts to the lifeguard tower", start_yaw=20)
zone(3, (17000, -2200, 300), (1100, 1000, 800), "LIFEGUARD TOWER", "Call Base", (15900, -2200, z(15900, -2200) + 100), goal="Interact", point=(16980, -2260, T + 80), seconds=5,
     prompt="CALL BASE", event="BaseCalled", after="They heard you, and the tide is coming in. Get to the sea wall", start_yaw=0)
zone(4, (18900, -300, 300), (450, 3500, 800), "RISING WATER", "Climb the stairs of the sea wall", (18700, 1600, z(18700, 1600) + 100), start_yaw=50)
zone(5, (20900, 3200, ROAD + 250), (2300, 700, 320), "SEA WALL", "Hold the road until the pick-up", (20300, 2900, ROAD + 100), goal="HoldOut", point=(20900, 3200, ROAD + 120), seconds=75, prompt="HOLD THE ROAD",
     stay_text="GET BACK UP TO THE ROAD", event="PickupHere", after="Get in the buggy, down the road", start_yaw=60)
zone(6, (25300, 3200, ROAD + 250), (900, 750, 400), "COAST ROAD", "Drive", (24200, 3100, ROAD + 100), goal="Interact", point=(25850, 3130, ROAD + 90), seconds=1.5,
     prompt="START THE BUGGY", event="Driven")

# ============================================================================================== light, weather and sound
FOG = (0.135, 0.165, 0.195)
put(spawn(unreal.FPSMissionAtmosphere, (0, 0, 0), name="Atmosphere", folder="Atmosphere"),
    moods=[mood(x=0, fog=0.55, start=250, fog_color=FOG, key=0.5, key_color=(0.72, 0.82, 1.0), sky=0.9, dawn=0.42, exposure=0.25, sea=0.8),
           mood(x=9000, fog=0.48, start=300, fog_color=FOG, key=0.55, key_color=(0.75, 0.84, 1.0), sky=0.95, dawn=0.5, exposure=0.22, sea=0.6),
           mood(x=15000, fog=0.32, start=350, fog_color=(0.16, 0.175, 0.19), key=0.7, key_color=(0.86, 0.86, 0.95), sky=1.0, dawn=0.6, exposure=0.2, sea=0.9),
           mood(x=21000, fog=0.15, start=500, fog_color=(0.21, 0.18, 0.17), key=1.0, key_color=(1.0, 0.82, 0.68), sky=1.05, dawn=0.75, exposure=0.12, sea=0.8)],
    sea_loop=sound("Sea_Loop"), tension_loop=sound("Tension_Loop"), combat_loop=sound("Combat_Loop"), title="BAÍA BRAVA", subtitle="05:26  //  SOMEWHERE ON THE COAST")
before = mood(fog=0.13, start=600, fog_color=(0.21, 0.18, 0.17), key=1.0, key_color=(1.0, 0.82, 0.68), sky=1.05, dawn=0.75, exposure=0.12, sea=0.6)
sun = mood(fog=0.012, start=1500, fog_color=(0.34, 0.22, 0.15), key=2.4, key_color=(1.0, 0.72, 0.46), sky=1.25, dawn=1.0, exposure=0.0, sea=0.7)
room("Road", (16000, 27500, 2480, 5000, ROAD - 60, ROAD + 2500), before, [("PickupHere", sun, 9)])

# =============================================================================================================== the enemy
SEARCH, HUNTER, HEAVY = ("TacticalCap", "ChestRig"), ("Headset", "ChestRig"), ("Helmet_HighCut_Black", "PlateCarrier")


def man(event, x, y, yaw=180, patrol=(), **more):
    high = y > bay.WALL_Y0
    guard(event, x, y, ROAD if high else z(x, y), yaw, patrol=[(px, py, ROAD if py > bay.WALL_Y0 else z(px, py)) for px, py in patrol], **more)


# the beach: lamps in the fog (6), and the radio man behind them
man("Zone0", 4700, -300, patrol=((4700, -300), (4500, 900), (5200, 1200)), sight=1900, lamp=True, name="SEARCHER", outfit=SEARCH)
man("Zone0", 5600, -1800, patrol=((5600, -1800), (4600, -2000)), sight=1900, lamp=True, name="SEARCHER", outfit=SEARCH)
man("Zone1", 7400, 1300, patrol=((7400, 1300), (6200, 1200), (7000, 600)), sight=1900, lamp=True, name="SEARCHER", outfit=SEARCH)
man("Zone1", 7900, -1700, patrol=((7900, -1700), (6800, -2300)), sight=1900, lamp=True, name="SEARCHER", outfit=SEARCH)
man("Zone1", 9000, 500, sight=1600, calls="RadioCall", name="RADIO MAN", outfit=("Headset", "ManpackRadio"))
man("Zone1", 8800, 1400, patrol=((8800, 1400), (9100, -900)), delay=2, sight=1900, lamp=True, name="SEARCHER", outfit=SEARCH)
for i, (x, y) in enumerate(((13600, 400), (13900, 800), (13700, -300))):
    man("RadioCall", x, y, delay=3 + 2 * i, assault=True, name="HUNTER", outfit=HUNTER)
# the huts: nobody home, until you have what you came for (2)
man("PartsFound", 14200, 900, patrol=((14200, 900), (13300, 300)), delay=1, sight=1900, lamp=True, name="SEARCHER", outfit=SEARCH)
man("PartsFound", 15300, 200, patrol=((15300, 200), (15000, 1300)), delay=3, sight=1900, lamp=True, name="SEARCHER", outfit=SEARCH)
# they heard the call: along the beach behind you, and one on the stairs (4)
man("BaseCalled", 14300, -1300, 0, delay=4, assault=True, name="HUNTER", outfit=HUNTER)
man("BaseCalled", 14100, 900, 0, delay=7, assault=True, name="HUNTER", outfit=HUNTER)
man("BaseCalled", 20700, 1700, 200, delay=2, sight=2000, name="SEARCHER", outfit=SEARCH)
man("Zone4", 20700, 3000, -120, delay=1, sight=2200, leash=500, name="LOOKOUT", outfit=SEARCH)
# the road, from both trucks (9)
for delay, x, y, more in ((3, 17500, 3300, {}), (6, 17500, 3000, {}), (14, 24600, 3300, {}), (18, 24600, 3000, dict(rusher=True, outfit=HEAVY, name="BREACHER")),
                          (30, 17500, 3200, {}), (34, 24600, 3400, {}), (44, 17500, 3100, dict(rusher=True, outfit=HEAVY, name="BREACHER")), (50, 24600, 3100, {}), (58, 17500, 3300, {})):
    man("Zone5", x, y, 0 if x < 20000 else 180, delay=delay, **dict(dict(assault=True, name="HUNTER", outfit=HUNTER), **more))

# Where the bot walks: along the wall side of the beach, past the three parts, over the channel and back.
path = [(2700, -900), (3300, 100), (4200, 1500), (5000, 1250), (6500, 1150), (7500, 1500), (8900, 1750), (9400, 1300), (9600, 700), (10150, 600), (10720, 700), (10720, 1060), (10720, 700),
        (11300, 450), (11650, -30), (11650, 700), (11890, 1080), (11890, 1330), (12000, 1450), (11890, 1330), (11890, 1080), (12200, 900), (13000, 450), (14000, 0), (15000, -1400), (15900, -2100),
        (16250, -2150), (16720, -2120), (17200, -1650), (17900, -1200), (18800, -900), (19500, 300), (19000, 1500), (18900, 2370), (19200, 2370)]
route = [(x, y, z(x, y)) for x, y in path] + [(19700, 2370, 330), (20300, 2370, ROAD), (20300, 2800, ROAD), (20900, 3150, ROAD), (21500, 3150, ROAD), (22100, 3350, ROAD), (22900, 3350, ROAD),
                                              (23100, 2950, ROAD), (23600, 2900, ROAD), (24800, 3000, ROAD), (25600, 3250, ROAD)]
spawn(unreal.FPSMissionRoute, (0, 0, 0), name="Route", folder="Mission", points=[V(*p) for p in route])

# ---------------------------------------------------------------------------------------- pictures, in this order
camera("Shot01_Wreck", (2900, -1100, z(2900, -1100) + 160), 215, -4, wait=3)
camera("Shot02_Fog", (3400, -300, z(3400, -300) + 165), 8, 0)
camera("Shot03_Trawler", (5300, 500, z(5300, 500) + 170), -38, 6)
camera("Shot04_Bunker", (7300, 1300, z(7300, 1300) + 170), 35, 2)
camera("Shot05_Huts", (9500, 300, z(9500, 300) + 190), 32, 0)
camera("Shot06_HutInside", (10730, 1080, A + 165), 130, -10)
camera("Shot07_Motor", (11450, -420, z(11450, -420) + 160), 42, -8)
camera("Shot08_Lamps", (11900, 1330, B + 160), 60, -14)
camera("Shot09_Tower", (15600, -1700, z(15600, -1700) + 180), -22, 4)
camera("Shot10_Radio", (16700, -2000, T + 170), -45, -12)
camera("Shot11_Wall", (19000, 900, z(19000, 900) + 170), 50, 6)
camera("Shot12_Tide", (18100, -1300, z(18100, -1300) + 250), 40, -6, raises=["BaseCalled"], wait=40)
camera("Shot13_Stairs", (18900, 2100, z(18900, 2100) + 190), 15, 4)
camera("Shot14_Road", (20400, 2800, ROAD + 180), 160, -4, raises=["Zone5"], wait=3)
camera("Shot15_RoadEast", (20500, 3000, ROAD + 180), 8, -3)
camera("Shot16_Sun", (22300, 2900, ROAD + 190), 10, 0, raises=["PickupHere"], wait=11)
camera("Shot17_Bay", (20700, 2800, ROAD + 330), -120, -12, wait=30)
camera("Shot18_Buggy", (25300, 3450, ROAD + 170), -32, -8)

finish(TAG, MAP)
