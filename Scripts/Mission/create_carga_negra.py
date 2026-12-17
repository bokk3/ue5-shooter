"""UE (headless): builds /Game/NobleFermi/Maps/L_Mission_CargaNegra, mission two: a freighter in a storm.

  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\create_carga_negra.py -Tag CargaNegra
  .\\Scripts\\Mission\\test_mission.ps1 -Map L_Mission_CargaNegra -Mode Tour      (or Play)

The design is in Docs/CAMPAIGN_MISSIONS.md, the models in Docs/MISSION_2_ASSETS.md. Re-running rebuilds the level.

The bow is at -X, you go aft (+X), port is -Y, and sea level is Z 0. Three floors: the bridge (B), the main deck with the crew
quarters (D) and the engine room with the hold (E).

   bow                    containers                     | lobby  mess/galley/cabins | aft corridor   | stern, lifeboat
   X -900 ... 0 ................................... 7000 | 7350 ............... 8250 | 8500 .... 10700 | ... 12200
   below deck:                         hold 4600 ................... 8000 | tunnel 8600 | engine 10700

Events, in order: Zone1 (on deck), Zone2 (crew), Zone3 (bridge), ShipStopped (alarm), Zone4 (engine room), SteamOn, Zone5,
PowerOff (dark), Zone6 (hold), CoreTaken (the ship lists and floods), Zone7, Zone8 (stern), BoatReady, Zone9, Launched.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib

import level_kit

importlib.reload(level_kit)
from level_kit import (CUBE, PLANE, V, box, camera, daylight, door, find, finish, guard, light, mesh, mood, noise, open_empty, prop, put, room, searchlight, sound, spawn, stairs,
                       static, steam, water, zone)

TAG, MAP = "CargaNegra", "/Game/NobleFermi/Maps/L_Mission_CargaNegra"
FAV, MIS = "/Game/Environment/Favela/Materials/MI_Favela_", "/Game/NobleFermi/Mission/Materials/MI_Mis_"
STEEL, PAINT, DARK = FAV + "Metal", MIS + "Paint", FAV + "Dark"
B, D, E = 1330, 1000, 400  # floors: bridge, main deck, engine room and hold
W = 20  # thickness of a wall

open_empty(MAP)
daylight()


def wall_x(x, y0, y1, z0, z1, gaps=()):
    """A wall across the ship at x. gaps: the middle of each door opening of 100 x 200."""
    a, b, at = x - W / 2, x + W / 2, y0
    for gap in sorted(gaps):
        box(a, b, at, gap - 50, z0, z1, PAINT, "Wall")
        box(a, b, gap - 50, gap + 50, z0 + 200, z1, PAINT, "Wall")
        at = gap + 50
    box(a, b, at, y1, z0, z1, PAINT, "Wall")


def wall_y(y, x0, x1, z0, z1, gaps=()):
    a, b, at = y - W / 2, y + W / 2, x0
    for gap in sorted(gaps):
        box(at, gap - 50, a, b, z0, z1, PAINT, "Wall")
        box(gap - 50, gap + 50, a, b, z0 + 200, z1, PAINT, "Wall")
        at = gap + 50
    box(at, x1, a, b, z0, z1, PAINT, "Wall")


# ============================================================================================================ the ship
# Hull: shells along the sides, because the hold and the engine room are inside.
for y0, y1 in ((-905, -880), (880, 905)):
    box(0, 12200, y0, y1, -300, D - 30, DARK, "Hull")
box(12180, 12200, -900, 900, -300, D - 30, DARK, "Hull")
box(0, 3500, -880, 880, -300, D - 32, DARK, "Hull")  # nothing in there
static(CUBE, (0, 0, (D - 302) / 2), 45, "Bow", "Ship", scale=(12.73, 12.73, (D + 298) / 100), material=STEEL, surface="Metal")  # a square on its corner
for side in (-1, 1):
    static(CUBE, (-450, side * 450, D + 57), side * 45, "Bulwark", "Ship", scale=(12.73, 0.16, 1.15), material=PAINT, surface="Metal")

# Main deck, with a hole for the stairs down.
box(0, 8500, -900, 900, D - 30, D, STEEL, "Deck")
box(8500, 8960, -900, -800, D - 30, D, STEEL, "Deck")
box(8500, 8960, -500, 900, D - 30, D, STEEL, "Deck")
box(8960, 12200, -900, 900, D - 30, D, STEEL, "Deck")
# Bulwarks; the gap at X 340 to 460 is where the gangway comes up, and the one in the stern is for the lifeboat.
box(0, 340, -908, -892, D, D + 115, PAINT, "Bulwark")
box(460, 7000, -908, -892, D, D + 115, PAINT, "Bulwark")
box(0, 7000, 892, 908, D, D + 115, PAINT, "Bulwark")
for y in (-900, 900):
    box(10700, 12200, y - 8, y + 8, D, D + 115, PAINT, "Bulwark")
box(12184, 12200, -900, -260, D, D + 115, PAINT, "Bulwark")
box(12184, 12200, 260, 900, D, D + 115, PAINT, "Bulwark")

# The gangway down the side.
box(2000, 2280, -1150, -960, 155, 175, STEEL, "Gangway")
stairs(2000, 460, -1075, -965, 175, D, STEEL)
box(330, 460, -1080, -900, D - 20, D, STEEL, "Gangway")
for i in range(12):
    x, z = 2000 - i * 135, 175 + i * 72
    box(x - 4, x + 4, -1084, -1076, z, z + 105, PAINT, "Post", collide=False)

# ---- crew quarters, between the deck and the bridge's floor
TOP = B - 30
wall_x(7000, -900, 900, D, TOP, [-500])
for y in (-890, 890):
    wall_y(y, 7000, 10700, D, TOP)
wall_x(10700, -900, 900, D, TOP, [0])
for y in (-660, -340):
    wall_y(y, 7000, 7350, D, TOP)
wall_x(7350, -880, 880, D, TOP, [-500])
wall_y(-150, 7350, 8250, D, TOP, [7800])
wall_y(350, 7350, 8250, D, TOP)
wall_x(8250, -880, 880, D, TOP, [-500, 100, 600])
wall_x(8500, -880, 880, D, TOP, [-650, 0])
wall_y(-160, 8510, 10700, D, TOP, [10000])
wall_y(160, 8510, 10700, D, TOP, [9350])
wall_x(9750, -490, -160, D, TOP)  # store
wall_x(10300, -490, -160, D, TOP)
wall_y(-490, 9750, 10300, D, TOP)

# ---- stairs up: from a lobby off the aft corridor, forward to the bridge
wall_y(490, 8510, 9500, D, TOP)
wall_x(9500, 160, 490, D, TOP)
stairs(9200, 8584, 170, 480, D, B, STEEL)
box(7000, 8584, -900, 900, TOP, B, STEEL, "UpperDeck")
box(8584, 9060, -900, 170, TOP, B, STEEL, "UpperDeck")
box(8584, 9060, 480, 900, TOP, B, STEEL, "UpperDeck")
box(9060, 10700, -900, 900, TOP, B, STEEL, "UpperDeck")
for y in (160, 490):
    wall_y(y, 8410, 9070, B, B + 290)
wall_x(9070, 150, 500, TOP, B + 290)
box(8400, 9080, 150, 500, B + 290, B + 310, PAINT, "Roof")

# ---- bridge: windows all round the front
for x0, x1, y0, y1 in ((6990, 7010, -700, 700), (7000, 8400, -710, -690), (7000, 8400, 690, 710)):
    box(x0, x1, y0, y1, B, B + 95, PAINT, "Wall")
    box(x0, x1, y0, y1, B + 225, B + 290, PAINT, "Wall")
for i in range(7):
    y = -700 + i * 1400 / 6
    box(6990, 7010, y - 9, y + 9, B + 95, B + 225, PAINT, "WindowPost")
for side in (-700, 700):
    for i in range(1, 5):
        x = 7000 + i * 1400 / 6
        box(x - 9, x + 9, side - 10, side + 10, B + 95, B + 225, PAINT, "WindowPost")
    box(7930, 8400, side - 10, side + 10, B + 95, B + 225, PAINT, "Wall")
wall_x(8400, -710, 710, B, B + 290, [340])
box(6960, 8410, -730, 730, B + 290, B + 310, PAINT, "Roof")

# ---- stairs down
wall_y(-810, 8500, 9900, E, D)
wall_y(-490, 8500, 9900, E, D, [9760])
for y in (-810, -490):
    wall_y(y, 8510, 8970, D, TOP)
wall_x(8960, -810, -490, D, TOP)
wall_x(9900, -820, -480, E, D - 30)
stairs(8500, 9620, -800, -500, D, E, STEEL)

# ---- engine room, tunnel and hold
box(3500, 12180, -880, 880, E - 30, E, STEEL, "Floor")
wall_y(-480, 8600, 10700, E, D - 30, [9760])
wall_y(850, 8600, 10700, E, D - 30)
wall_x(8600, -480, 850, E, D - 30, [200])
wall_x(10700, -480, 850, E, D - 30)
for y in (50, 350):
    wall_y(y, 8000, 8600, E, E + 280)
box(7990, 8610, 40, 360, E + 280, E + 300, PAINT, "Ceiling")
wall_x(8000, -850, 850, E, D - 30, [200])
wall_x(4600, -850, 850, E, D - 30)
for y in (-850, 850):
    wall_y(y, 4600, 8000, E, D - 30)
for x in (5400, 6200, 7000):  # ribs, beams and two rows of pillars
    for y in (-832, 832):
        box(x - 15, x + 15, y - 12, y + 12, E, D - 30, DARK, "Rib")
    for y in (-420, 420):
        box(x - 18, x + 18, y - 18, y + 18, E, D - 30, STEEL, "Pillar")
    box(x - 15, x + 15, -840, 840, D - 60, D - 30, DARK, "Beam")

# ========================================================================================================= sea and sky
static(PLANE, (5500, 0, 0), name="Sea", folder="Sky", tags=["MissionSky", "Horizon"], scale=(1600, 1600, 1), material=MIS + "River", collide=False)
static(mesh("SM_Mis_SkyDome"), (5500, 0, -200), name="SkyDome", folder="Sky", tags=["MissionSky"], scale=1.6, collide=False)
spawn(unreal.FPSMissionShipMotion, (5500, 0, 0), 180, name="ShipMotion", folder="Mission", roll=3.2, creaks=[sound(f"Creak_{i}") for i in range(4)],
      changes=[put(unreal.FPSMissionShipChange(), event="ShipStopped", roll=5, seconds=12),
               put(unreal.FPSMissionShipChange(), event="CoreTaken", list_roll=9, list_pitch=-3, roll=2.5, seconds=40)])

# ============================================================================================================== lights
WARM, COLD, RED, CYAN, GREEN = (1.0, 0.66, 0.34), (0.70, 0.86, 1.0), (1.0, 0.06, 0.03), (0.15, 0.85, 1.0), (0.25, 1.0, 0.45)
DOOR = mesh("SM_Ship_WatertightDoor")


def lamp(x, y, ceiling, color=WARM, power=0.5, radius=900, tags=(), until="PowerOff"):
    """Hangs on a cable and swings, and its light with it. Goes out on that event."""
    a = prop("CeilingLight", x, y, ceiling, hang=True, tags=["Sway"])
    light((x, y, ceiling - 45), color, power, radius, tags=list(tags) + ([f"Remove:{until}"] if until else []), name="LampLight", parent=a)


def cage(x, y, ceiling, color=WARM, power=0.45, radius=800, tags=(), until="PowerOff"):
    """A caged lamp, fixed to the ceiling."""
    static(mesh("SM_Ship_BulkheadLight"), (x, y, ceiling), name="BulkheadLight", roll=180, collide=False)
    light((x, y, ceiling - 40), color, power, radius, tags=list(tags) + ([f"Remove:{until}"] if until else []), name="CageLight")


def alarm(x, y, z, on="ShipStopped", radius=1500, spin=False):
    """A red light that starts with the alarm; spin: one that turns."""
    prop("Ship_AlarmBeacon", x, y, z, collide=False)
    if spin:
        a = light((x, y, z + 12), RED, 12, 1800, tags=["Spin:220", f"Show:{on}"], hidden=True, name="Beacon", cls=unreal.SpotLight, pitch=-15)
        put(a.light_component, outer_cone_angle=24, inner_cone_angle=8)
    else:
        light((x, y, z + 30), RED, 0.8, radius, tags=["Alarm", f"Show:{on}"], hidden=True, name="AlarmLight")


def stick(name, x, y, z, yaw, **more):
    """On a wall: z is its underside."""
    return prop(name, x, y, z, yaw, climb=False, collide=False, **more)


def crate(x, y, floor, yaw=0.0):
    """The model is an open crate, so it stands upside down: closed, and you can climb on it."""
    m = mesh("SM_Hold_WoodCrate")
    b = m.get_bounding_box()
    a = static(m, (x, y, floor + b.max.z), yaw, "Crate", roll=180)
    level_kit.ledge(x, y, floor, (b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z), yaw, a, "Ledge_Crate")


# ================================================================================================= 0: the boarding boat
prop("Boat_BoardingRIB", 2650, -1075, 40, 180, collide=False)
box(2275, 3010, -1150, -1000, 130, 150, STEEL, "BoatFloor").set_actor_hidden_in_game(True)  # the boat is thin and curved: you stand on this
for x0, x1, y0, y1 in ((2275, 3010, -1165, -1150), (3000, 3015, -1165, -985), (2400, 3010, -1000, -985)):
    box(x0, x1, y0, y1, 150, 260, STEEL, "BoatRail").set_actor_hidden_in_game(True)
prop("Buoy", 3300, -1500, -60, 20, collide=False)
light((2050, -1010, 420), WARM, 0.5, 900, name="GangwayLight")

# ================================================================================================ 1: the container deck
for x, y, yaw, kind, high in ((1250, -480, 0, "Container20_Red", 0), (1300, 470, 0, "Container20_Reefer", 0), (2150, 0, 4, "Container20_Red", 0),
                              (2850, -520, 0, "Container20_Reefer", 0), (2800, 500, 0, "Container20_Red", 1), (4350, -500, 0, "Container20_Red", 1),
                              (4400, 480, 0, "Container20_Tank", 0), (5050, 30, -3, "Container20_Red", 0), (5750, -480, 0, "Container20_Tank", 1),
                              (5800, 500, 0, "Container20_Red", 0), (6450, 0, 90, "Container20_Reefer", 0)):
    prop(kind, x, y, D, yaw)
    if high:
        prop(kind, x + 15, y - 8, D + 259, yaw + 2)
prop("Deck_Crane", 3650, 0, D, 180)
for x, y, yaw in ((750, -620, 0), (760, 640, 0), (6750, 640, 0), (11000, -780, 0), (11000, 780, 0), (12000, 700, 0)):
    prop("Deck_Bollards", x, y, D, yaw, climb=True)
for x, y in ((650, 250), (1900, -800), (1900, 800), (3300, 800), (4900, -800), (6700, -150)):
    prop("Deck_VentCowl", x, y, D, 180)
for x, y, yaw in ((1750, -250, 12), (3450, -500, -20), (4700, 330, 8), (5450, 620, 85), (6250, -650, 20), (3250, 330, 40)):
    crate(x, y, D, yaw)
for x, y in ((900, 0), (5450, -150)):
    prop("Ship_DeckHatch", x, y, D)
prop("Pallet_Boxes", 2350, 730, D, 15)
prop("Deck_LifeRaft", 6100, 790, D, 0)
prop("BoatRope_Coil", 560, 500, D, 0, collide=False)
prop("Anchor_Rusty", -250, 0, D, 90)
prop("CraneHook", 3000, 0, D + 560, hang=True, tags=["Sway"])
for x, y in ((1600, -870), (3000, 870), (4600, -870), (6000, 870)):
    light((x, y, D + 260), COLD, 0.55, 1250, name="DeckLight", tags=["Tube"] if x == 3000 else [])
light((6930, -500, D + 240), WARM, 0.8, 900, name="DoorLight")
for y in (-200, 250):
    stick("Ship_LifeRing", 6985, y, D + 110, 180, tags=["Sway"])
stick("Ship_PAHorn", 6975, -620, D + 230, 180)
# On the roof of the bridge, black against the lightning.
prop("Deck_RadarBar", 7600, 0, B + 310, 180, tags=["Spin:40"], collide=False)
for y in (-450, 450):
    prop("Deck_SatDome", 8100, y, B + 310, 0, collide=False)
searchlight("Bridge", (6950, 0, B + 350), 180, 11, sweep=15, period=13, cone=6.5, range=5200)
searchlight("Crane", (3330, 0, D + 520), 180, 17, sweep=24, period=9, cone=8, range=3600)
box(3330, 3560, -12, 12, D + 440, D + 460, STEEL, "LightArm")

# ================================================================================================== 2: crew quarters
for i in range(3):
    stick("Crew_Oilskin", 7085 + i * 70, -642, D + 95, 90, tags=["Sway"])
prop("Ship_Extinguisher", 7310, -370, D, 180)
cage(7175, -500, TOP, power=0.35)
# mess
prop("Crew_MessTable", 7600, -330, D, 0, climb=True)
prop("Crew_MessTable", 7680, -700, D, 4, climb=True)
box(7380, 7500, -880, -760, D, D + 110, DARK, "TVStand")
prop("Crew_CRTTV", 7440, -820, D + 110, 60)
light((7490, -760, D + 140), (0.55, 0.75, 1.0), 0.35, 600, tags=["Tube", "Remove:PowerOff"], name="TVLight")
prop("Crew_CoffeePot", 7600, -330, D + 90, 30, tags=["Slides"], collide=False)
prop("BeerCrates", 8170, -820, D, 0)
prop("FoldingChair", 8050, -300, D, 200)
lamp(7650, -500, TOP, power=0.35, radius=800)
lamp(8050, -550, TOP, power=0.35, radius=800, tags=["Tube"])
# galley
prop("Crew_Stove", 7410, 120, D, 0)
prop("Crew_Fridge", 7410, 280, D, 0)
box(7650, 7950, 80, 150, D, D + 92, STEEL, "Counter")
prop("GasCylinder_LPG", 7400, -90, D)
light((7470, 120, D + 150), (1.0, 0.45, 0.12), 0.3, 420, tags=["Flicker", "Remove:PowerOff"], name="StoveLight")
cage(7850, 100, TOP, COLD, 0.4)
# cabins
for x in (7480, 7900):
    prop("Crew_BunkBed", x, 800, D, 0)
stick("Crew_WallShrine", 7372, 480, D + 110, 0)
light((7420, 480, D + 150), (1.0, 0.5, 0.18), 0.22, 380, tags=["Flicker"], name="Candles")  # the only light that stays on
find("Bag", "FIRST MATE'S BAG", "Crew_DuffelBag", 7700, 650, D, 35)
find("Laptop", "COMPANHIA LAPTOP", "RuggedLaptop", 8200, -560, B, 160)
find("Rounds", "CRATE MANIFEST", "WeaponCases", 4760, 700, E, 20)
prop("LoadoutLocker", 8190, 830, D, -90)
cage(7850, 560, TOP, power=0.25, radius=600, tags=["Tube"])
# corridors
stick("Ship_HoseReel", 8290, -250, D + 70, 0)
prop("Ship_Extinguisher", 8280, 330, D)
for y in (-650, 0, 620):
    cage(8375, y, TOP, power=0.4)
for x in (8800, 9500, 10250):
    cage(x, 0, TOP, power=0.4, tags=["Tube"] if x == 9500 else [])
prop("Pallet_Boxes", 10150, -400, D, 90)
prop("AmmoCrate", 9830, -420, D, 10)
prop("TrashBags", 8440, 800, D)
cage(9350, 320, TOP, power=0.4)
for x, y, spin in ((8375, -300, True), (9100, 0, False), (10500, 0, True)):
    alarm(x, y, TOP - 30, spin=spin)
stick("Ship_PAHorn", 8480, 300, D + 220, 180)

# ======================================================================================================= 3: the bridge
prop("Bridge_Helm", 7300, 0, B, 0)
prop("Bridge_Console", 7110, -330, B, 0, climb=True)
prop("Bridge_Console", 7110, 330, B, 0, climb=True)
prop("Bridge_Radar", 7250, 190, B, 0)
prop("Bridge_Telegraph", 7290, -190, B, 0)
prop("Bridge_CaptainChair", 7520, -260, B, 160)
prop("Bridge_ChartTable", 7900, 480, B, -90, climb=True)
prop("Bridge_VHFRadio", 7130, -420, B + 88, 0, collide=False)
prop("Whiteboard_Map", 8330, -400, B, 180)
prop("ControlCabinet", 8330, -620, B, 180)
light((7330, 190, B + 130), GREEN, 0.35, 520, tags=["Tube"], name="RadarLight")
light((7200, -330, B + 130), CYAN, 0.2, 480, name="ConsoleLight")
light((7900, 420, B + 220), WARM, 0.3, 520, tags=["Remove:PowerOff"], name="ChartLight")
alarm(8300, 0, B + 260, spin=True)
cage(8480, 320, B + 290, power=0.3)

# ==================================================================================================== 4, 5: engine room
box(9240, 10060, 170, 530, E, E + 22, DARK, "EngineBed")
prop("Engine_MainDiesel", 9650, 350, E + 22, 0, tags=["Heat:0.9"])
box(10025, 10690, 330, 370, E + 65, E + 105, STEEL, "Shaft")
prop("Engine_ShaftBearing", 10350, 350, E + 10, 0)
prop("Engine_Boiler", 10250, -130, E, 90, climb=False, tags=["Heat:0.7"])
prop("Engine_ControlDesk", 9250, -320, E, 90, climb=False)
prop("Engine_FuelPump", 9100, 120, E, 90, climb=True)
prop("Engine_FuelPump", 10050, 700, E, 0, climb=True)
prop("Engine_PipeManifold", 8900, 800, E + 40, -90, collide=False)
stick("Engine_ValveWheel", 8900, 822, E + 100, -90)
box(8890, 8910, 825, 845, E + 120, E + 140, STEEL, "ValveStem")
for x in (9250, 9350):
    stick("Engine_GaugePanel", x, 833, E + 130, -90)
stick("Engine_BreakerSwitch", 10670, 560, E + 110, 180)
prop("ControlCabinet", 10640, 700, E, 180)
prop("Generator", 8850, -300, E, 0)
for x, y in ((8680, 740), (8745, 660)):
    prop("OilDrum_Rusty", x, y, E, tags=["Floats"], surface="Metal")
prop("Workbench", 9950, 805, E, -90)
prop("ToolChest", 10500, -400, E, 90)
for x, y in ((8900, 300), (9500, -200), (10400, 250), (9700, 720)):
    lamp(x, y, D - 30, power=0.75, radius=1150)
light((8900, 760, E + 190), WARM, 0.35, 420, tags=["Remove:SteamOn"], name="ValveLight")
light((10620, 560, E + 210), RED, 0.35, 420, tags=["Remove:PowerOff"], name="BreakerLight")
for x, y, spin in ((9400, 800, False), (10600, -300, True), (8700, -100, False)):
    alarm(x, y, E + 380, spin=spin)
cage(9760, -650, D - 30, power=0.5)
cage(8700, -650, TOP, power=0.4)
alarm(9300, -700, D - 60)
alarm(8300, 200, E + 240, "PowerOff", 700)
prop("Engine_PipeManifold", 8300, 80, E + 140, 90, collide=False)

# ======================================================================================================== 6: the hold
for x, y, yaw, high in ((7550, -350, 5, 0), (7300, 480, -12, 1), (6900, -160, 30, 0), (6650, 620, 0, 1), (6500, -560, 8, 1), (6050, 180, -6, 0), (5750, -480, 20, 0)):
    crate(x, y, E, yaw)
    if high:
        crate(x + 10, y + 12, E + 137, yaw + 14)
prop("Container20_Red", 7000, -700, E, 0)
prop("Container20_Reefer", 6100, 690, E, 0)
prop("Hold_CoveredCar", 5650, 560, E, 15)
prop("Forklift", 7650, 620, E, 200)
for x, y, yaw in ((6300, -220, 0), (6300, -160, 40), (6350, -190, 80), (7450, 60, 20), (7500, 20, 70)):
    prop("Hold_CoffeeSack", x, y, E, yaw, tags=["Floats"])
for x, y in ((7200, 200), (6000, -650), (5500, 250), (7800, -500)):
    prop("OilDrum_Rusty", x, y, E, tags=["Floats"], surface="Metal")
for x, y in ((6750, 250), (5900, -100)):
    prop("Pallet", x, y, E, 30, tags=["Floats"], collide=False)
# The laboratory at the far end.
for y in (-420, 420):
    prop("Hold_ContainmentPod", 4850, y, E, 0)
    light((4980, y, E + 190), CYAN, 0.7, 700, name="PodLight")
box(4960, 5140, -90, 90, E, E + 60, DARK, "Pedestal")
prop("Hold_CoreCradle", 5050, 0, E + 60, 0, climb=False)
prop("Hold_FermiCore", 5050, 0, E + 86, 0, climb=False, tags=["Remove:CoreTaken", "Spin:14"])
light((5050, 0, E + 190), CYAN, 1.5, 1500, tags=["Remove:CoreTaken"], name="CoreLight")
prop("Hold_LabTerminal", 5180, 260, E, -60, climb=False)
for y in (-680, -590, 590, 680):
    prop("Hold_CryoUnit", 4700, y, E, 0)
for i in range(4):
    stick("Hold_HazmatSuit", 4645, -230 + i * 150, E + 60, 0, tags=["Sway"])
for x, y in ((7600, 200), (6600, 0), (5800, 0)):
    lamp(x, y, D - 60, COLD, 0.55, 1100, until=None, tags=["Tube"] if x == 6600 else [])  # on their own generator
for x, y, spin in ((7300, 800, False), (5300, -800, False), (6300, 0, True)):
    alarm(x, y, D - 90, "CoreTaken", spin=spin)

# ================================================================================================ 8, 9: stern, lifeboat
prop("Escape_Lifeboat", 11650, 0, D + 55, 0)
for x in (11350, 11900):
    box(x - 20, x + 20, -150, 150, D, D + 75, STEEL, "Cradle")
for y in (-95, 95):
    box(11200, 12230, y - 10, y + 10, D, D + 20, STEEL, "Rail")
for x, y, yaw in ((10950, -420, 10), (10980, 400, -8), (11300, -650, 80), (11400, 640, 15), (11900, -560, 0)):
    crate(x, y, D, yaw)
prop("Deck_LifeRaft", 11850, 760, D, 90)
for y in (-250, 250):
    stick("Ship_LifeRing", 10715, y, D + 110, 0, tags=["Sway"])
    light((10800, y * 3, D + 260), WARM, 0.6, 1100, name="SternLight")
for x, y in ((11150, 330), (11180, -330)):
    prop("Escape_LifeVest", x, y, D, 30, climb=False, collide=False)
alarm(10740, 0, D + 250, spin=True)
light((11300, 260, D + 190), GREEN, 0.6, 600, tags=["Show:BoatReady"], hidden=True, name="BoatReadyLight")

# ===================================================================================================== weather and rooms
storm = mood(fog=0.10, start=250, fog_color=(0.014, 0.022, 0.030), key=0.45, sky=0.42, exposure=0.8, sea=0.9, rain=1, lightning=1)
put(spawn(unreal.FPSMissionAtmosphere, (0, 0, 0), name="Atmosphere", folder="Atmosphere"), moods=[storm], sea_loop=sound("Storm_Loop"), tension_loop=sound("Tension_Loop"),
    combat_loop=sound("Combat_Loop"), lightning_every=11, thunder=[sound(f"Thunder_{i}") for i in range(3)], title="CARGA NEGRA", subtitle="02:40  //  40 KM OFF THE COAST")

hall = mood(fog=0.015, fog_color=(0.020, 0.016, 0.011), sky=0.16, exposure=0.7, sea=0.10)
quiet = mood(fog=0.012, fog_color=(0.016, 0.014, 0.012), sky=0.13, exposure=0.7, sea=0.06)
dim = mood(fog=0.03, fog_color=(0.016, 0.004, 0.003), sky=0.17, exposure=0.8, sea=0.10)
bridge = mood(fog=0.02, fog_color=(0.008, 0.016, 0.020), sky=0.15, exposure=0.8, sea=0.45, lightning=0.7)
engine = mood(fog=0.03, fog_color=(0.026, 0.020, 0.012), sky=0.22, exposure=0.7, sea=0.02)
hold = mood(fog=0.07, fog_color=(0.008, 0.020, 0.026), sky=0.20, exposure=0.8, sea=0.05)
sinking = mood(fog=0.06, fog_color=(0.020, 0.005, 0.004), sky=0.17, exposure=0.8, sea=0.12)
dark = [("PowerOff", dim, 0.4)]
hull = dict(loop=sound("Hull_Loop"), loop_volume=0.5)
room("Lobby", (7000, 7350, -670, -330, D - 30, B), hall, dark, **hull)
room("Mess", (7350, 8250, -880, -150, D - 30, B), quiet, dark, **hull)
room("Galley", (7350, 8250, -150, 350, D - 30, B), quiet, dark, **hull)
room("Cabins", (7350, 8250, 350, 880, D - 30, B), quiet, dark, **hull)
room("Cross", (8250, 8500, -880, 880, D - 30, B), hall, dark, **hull)
room("Aft", (8500, 10700, -160, 160, D - 30, B), hall, dark, **hull)
room("Store", (9750, 10300, -490, -160, D - 30, B), hall, dark, **hull)
room("StairsUp", (8500, 9500, 160, 490, D - 30, B + 300), hall, dark, priority=1, **hull)
room("Landing", (8400, 8500, 160, 490, B - 10, B + 300), hall, dark, priority=1, **hull)
room("Bridge", (7000, 8400, -700, 700, B - 10, B + 300), bridge, dark, sees_outside=True, loop=sound("Hull_Loop"), loop_volume=0.2)
room("StairsDown", (8500, 9900, -820, -480, E - 30, B), hall, dark, priority=1, **hull)
room("Engine", (8600, 10700, -480, 850, E - 30, D - 20), engine, dark, loop=sound("Hull_Loop"), loop_volume=0.25)
room("Tunnel", (8000, 8600, 40, 360, E - 30, E + 300), dim, (), **hull)
room("Hold", (4600, 8000, -850, 850, E - 30, D - 20), hold, [("CoreTaken", sinking, 3)], **hull)

door("DECK DOOR", 7000, -500, D, leaf=DOOR, close_after=7)
door("CREW QUARTERS", 7350, -500, D, leaf=DOOR)
door("GALLEY", 7800, -150, D, 90, leaf=DOOR)
door("MESS", 8250, -500, D, leaf=DOOR)
door("GALLEY EXIT", 8250, 100, D, leaf=DOOR)
door("CABINS", 8250, 600, D, leaf=DOOR)
door("AFT CORRIDOR", 8500, 0, D, leaf=DOOR)
door("STORE", 10000, -160, D, -90, leaf=DOOR)
door("STAIRS UP", 9350, 160, D, 90, leaf=DOOR)
door("BRIDGE", 8400, 340, B, 180, leaf=DOOR)
door("STAIRS DOWN", 8500, -650, D, leaf=DOOR, locked=True, unlock_event="ShipStopped")
door("ENGINE ROOM", 9760, -480, E, 90, leaf=DOOR)
door("SHAFT TUNNEL", 8600, 200, E, 180, leaf=DOOR, locked=True, unlock_event="PowerOff")
door("CARGO HOLD", 8000, 200, E, 180, leaf=DOOR)
door("STERN DECK", 10700, 0, D, leaf=DOOR, locked=True, unlock_event="CoreTaken", close_after=9)

noise("Engine", (9650, 350, E + 150), "Engine_Loop", volume=0.9, radius=4800, stop_event="PowerOff", fade_seconds=2.5)
noise("Valve", (8900, 780, E + 100), "Valve", start_event="SteamOn", radius=2500)
noise("Steam", (8900, 780, E + 120), "Steam_Loop", start_event="SteamOn", stop_event="PowerOff", volume=0.8, radius=2800, fade_seconds=1.5)
noise("Breaker", (10660, 560, E + 120), "Breaker", start_event="PowerOff", radius=0, ignore_walls=True)
noise("Alarm", (8375, 0, D + 200), "Alarm_Loop", start_event="ShipStopped", stop_event="PowerOff", volume=0.30, radius=0, ignore_walls=True, fade_seconds=1.0)
noise("AlarmSinking", (9000, 0, D + 200), "Alarm_Loop", start_event="CoreTaken", volume=0.35, radius=0, ignore_walls=True, fade_seconds=1.0)
noise("FloodHold", (5000, 600, E + 100), "Flood_Loop", start_event="CoreTaken", volume=0.9, radius=3400, fade_seconds=3)
noise("FloodEngine", (9000, 700, E + 100), "Flood_Loop", start_event="CoreTaken", volume=0.8, radius=2600, fade_seconds=8)
steam("Engine", (8610, 10690, -470, 840, E, D - 30), start_event="SteamOn", stop_event="PowerOff", clear_seconds=14, fill_seconds=9, num_puffs=90,
      leaks=[(8900, 790, E + 130), (9250, 790, E + 250), (9650, 560, E + 300)])
water("Hold", 4610, 7990, -840, 840, E, [("CoreTaken", 80, 45)])
water("Tunnel", 8010, 8590, 60, 340, E, [("CoreTaken", 55, 45)])
water("Engine", 8610, 10690, -470, 840, E, [("CoreTaken", 50, 55)])

# ========================================================================================================= the mission
zone(0, (2640, -1060, 250), (450, 250, 300), "ALONGSIDE", "Get on board", (2700, -1075, 255), start_yaw=180)
zone(1, (650, 0, D + 150), (650, 890, 300), "CONTAINER DECK", "Reach the crew quarters unseen", (470, -780, D + 100), start_yaw=40)
zone(2, (7180, -500, D + 130), (165, 155, 160), "CREW QUARTERS", "Go up to the bridge", (7120, -500, D + 100))
zone(3, (7700, 0, B + 130), (690, 690, 160), "BRIDGE", "Stop the ship", (8330, 340, B + 100), "Interact", (7400, 0, B + 90), 4, "STOP THE SHIP",
     "Go down to the engine room", "ShipStopped", start_yaw=180)
zone(4, (9650, 190, E + 250), (1040, 650, 300), "ENGINE ROOM", "Open the steam valve", (9760, -390, E + 100), "Interact", (8900, 730, E + 90), 3, "OPEN THE VALVE",
     "Pull the main breaker, on the far side", "SteamOn", start_yaw=90)
zone(5, (10430, 330, E + 250), (260, 500, 300), "SWITCHBOARD", "Pull the main breaker", (10450, 120, E + 100), "Interact", (10600, 560, E + 90), 2, "PULL THE BREAKER",
     "Through the shaft tunnel to the hold", "PowerOff", start_yaw=60)
zone(6, (7780, 0, E + 250), (210, 840, 300), "CARGO HOLD", "Find out what they carry", (7900, 200, E + 100), "Interact", (5160, 0, E + 90), 4, "TAKE THE CORE",
     "Get out, the ship is going down", "CoreTaken", start_yaw=180)
zone(7, (9100, -650, 800), (600, 155, 520), "STAIRWELL", "Reach the lifeboat at the stern", (9760, -700, E + 100), start_yaw=180)
zone(8, (11450, 0, D + 150), (740, 890, 300), "STERN DECK", "Hold out until the lifeboat is ready", (10800, -250, D + 100), "HoldOut", (11150, -250, D + 90), 45,
     "THE LIFEBOAT IS POWERING UP", "Launch the lifeboat", "BoatReady", stay_text="GET BACK TO THE LIFEBOAT")
zone(9, (11450, 0, D + 150), (740, 890, 300), "LIFEBOAT", "Launch the lifeboat", (11050, -300, D + 100), "Interact", (11300, 250, D + 90), 2, "LAUNCH THE LIFEBOAT", "", "Launched")

ENGINEERS, HAZMAT = ("Headset", "ChestRig"), ("GasMask", "PlateCarrier")
# deck (6)
guard("Zone0", 1900, -680, D, patrol=((1900, -680, D), (900, -300, D)))
guard("Zone0", 2500, 700, D, patrol=((2500, 700, D), (1300, 720, D)))
guard("Zone0", 3350, -650, D, patrol=((3350, -650, D), (4300, -200, D)), name="BOSUN")
guard("Zone1", 4800, 700, D, patrol=((4800, 700, D), (6300, 250, D)))
guard("Zone1", 5400, -700, D, patrol=((5400, -700, D), (6600, -300, D)))
guard("Zone1", 6800, -380, D, sight=1700, name="DOORMAN")
# crew quarters and bridge (6)
guard("Zone2", 7850, -450, D, 200, sight=1100, leash=700, name="OFF WATCH", outfit=())
guard("Zone2", 7600, 200, D, 180, sight=900, leash=700, name="COOK", outfit=())
guard("Zone2", 8380, 720, D, -90, sight=1800, rusher=True, name="FIRST MATE", outfit=("PlateCarrier",))
guard("Zone2", 9700, 0, D, 180, patrol=((9700, 0, D), (8700, 0, D)))
guard("Zone2", 7650, -380, B, 0, sight=1500, leash=700, name="CAPTAIN", outfit=())
guard("Zone2", 7800, 250, B, 180, sight=1500, leash=700, name="HELMSMAN", outfit=("Headset",))
# after the alarm: two come for you, three wait below (5)
guard("ShipStopped", 10400, 0, D, delay=2, assault=True)
guard("ShipStopped", 10500, 60, D, delay=5, assault=True)
guard("ShipStopped", 9760, -650, E, 180, delay=7, sight=1800, name="STOKER", outfit=ENGINEERS)
guard("ShipStopped", 9050, -120, E, 20, delay=8, sight=1600, name="ENGINEER", outfit=ENGINEERS)
guard("ShipStopped", 10300, 640, E, 200, delay=9, sight=1600, patrol=((10300, 640, E), (9300, 620, E)), name="ENGINEER", outfit=ENGINEERS)
# steam (2)
guard("SteamOn", 10550, -50, E, delay=4, assault=True, name="STOKER", outfit=("GasMask",))
guard("SteamOn", 9650, -650, E, delay=9, rusher=True, assault=True, name="CHIEF", outfit=("GasMask", "PlateCarrier"))
# dark: the tunnel and the hold (5)
guard("PowerOff", 8150, 200, E, 0, delay=2, sight=1200, name="GUARD", outfit=HAZMAT)
guard("PowerOff", 7200, -420, E, 0, delay=4, sight=1700, patrol=((7200, -420, E), (7200, 300, E)), outfit=HAZMAT, name="HOLD GUARD")
guard("PowerOff", 6400, 350, E, 0, delay=5, sight=1700, patrol=((6400, 350, E), (6200, -250, E)), outfit=HAZMAT, name="HOLD GUARD")
guard("PowerOff", 5500, -250, E, 0, delay=6, sight=1900, outfit=HAZMAT, name="TECHNICIAN")
guard("PowerOff", 5350, 330, E, 0, delay=7, sight=1900, outfit=HAZMAT, name="TECHNICIAN")
# the way back (5)
guard("CoreTaken", 7850, -350, E, delay=5, assault=True)
guard("CoreTaken", 7850, 400, E, delay=8, rusher=True, assault=True, outfit=("PlateCarrier",))
guard("CoreTaken", 9600, -300, E, delay=18, sight=1500, outfit=ENGINEERS)
guard("Zone7", 8380, 500, D, -90, rusher=True, outfit=("PlateCarrier",))
guard("Zone7", 10200, 0, D, 180, sight=2000)
# the stern: through the one door, and from the roof (6)
guard("Zone8", 9800, 0, D, delay=4, assault=True)
guard("Zone8", 9700, 60, D, delay=8, assault=True)
guard("Zone8", 10600, -600, B, 0, delay=14, sight=2400, leash=60, name="LOOKOUT")
guard("Zone8", 10600, 600, B, 0, delay=17, sight=2400, leash=60, name="LOOKOUT")
guard("Zone8", 9800, 0, D, delay=24, assault=True)
guard("Zone8", 9700, 0, D, delay=31, rusher=True, assault=True, outfit=("PlateCarrier",))

# Where the bot walks. It goes back over its own steps twice: from the bridge, and from the hold.
to_bridge = ((8375, -480, D), (8375, 0, D), (8650, 0, D), (9350, 0, D), (9350, 330, D), (9150, 330, D), (8560, 330, B), (8300, 340, B), (7900, 120, B))
to_hold = ((9600, -330, E), (9000, 20, E), (8700, 200, E), (8450, 200, E), (7900, 200, E), (7400, 280, E), (6850, 350, E), (6300, -40, E), (5600, 50, E))
route = [(2500, -1070, 150), (2130, -1020, 175), (1950, -1020, 200), (1200, -1020, 600), (500, -1020, 980), (400, -990, D), (400, -760, D), (900, -250, D), (1650, 230, D),
         (2550, 230, D), (3000, 0, D), (3150, -300, D), (3950, -300, D), (4750, -250, D), (5450, -280, D), (6100, -230, D), (6800, -500, D), (7100, -500, D), (7460, -500, D),
         (7900, -500, D), (8150, -500, D), *to_bridge, (7450, 0, B), *to_bridge[::-1], (8375, -650, D), (8600, -650, D), (9700, -650, E), (9760, -400, E),
         (9600, -330, E), (9000, 20, E), (8750, 300, E), (8800, 600, E), (8900, 720, E), (9200, 620, E), (10150, 590, E), (10590, 560, E), (10150, 590, E), (9200, 620, E),
         (8750, 450, E), *to_hold[2:], (5220, 0, E), *to_hold[::-1], (9760, -400, E), (9750, -650, E), (8600, -650, D), (8375, -650, D), (8375, 0, D), (8650, 0, D),
         (9700, 0, D), (10600, 0, D), (10850, 0, D), (11100, -260, D), (11000, 0, D), (11230, 300, D)]
spawn(unreal.FPSMissionRoute, (0, 0, 0), name="Route", folder="Mission", points=[V(*p) for p in route])

# ----------------------------------------------------------------------------------------- pictures, in this order
camera("Shot01_Boat", (3000, -1120, 290), 172, 6, wait=3)
camera("Shot02_HullLightning", (3700, -2300, 420), 150, 8, late="Lightning")
camera("Shot03_Deck", (350, -300, D + 190), 8, -2, wait=2)
camera("Shot04_DeckLightning", (2400, -700, D + 210), 15, 4, late="Lightning")
camera("Shot05_Lobby", (7030, -420, D + 165), -30, -6)
camera("Shot06_Mess", (8200, -220, D + 190), 215, -12)
camera("Shot07_Cabins", (8200, 400, D + 180), 150, -10)
camera("Shot08_Aft", (8540, 0, D + 165), 0, -3)
camera("Shot09_Bridge", (8250, -350, B + 190), 160, -8, wait=2)
camera("Shot10_BridgeView", (7500, 120, B + 165), 180, -6, late="Lightning")
camera("Shot11_Alarm", (8540, 0, D + 165), 0, -3, raises=["ShipStopped"], wait=2)
camera("Shot12_StairsDown", (8540, -650, D + 170), 0, -25)
camera("Shot13_Engine", (9700, -420, E + 300), 70, -12)
camera("Shot14_Valve", (9150, 560, E + 170), 130, -8)
camera("Shot15_Steam", (9700, -420, E + 300), 70, -12, raises=["SteamOn"], wait=8)
camera("Shot16_Dark", (9700, -420, E + 300), 70, -12, raises=["PowerOff"], wait=14)
camera("Shot17_Hold", (7900, 500, E + 280), 200, -10)
camera("Shot18_Core", (5750, -250, E + 190), 160, -8)
camera("Shot19_CoreTaken", (5750, -250, E + 190), 160, -8, raises=["CoreTaken"], wait=4)
camera("Shot20_HoldFlooded", (7900, 500, E + 280), 200, -10, wait=40)
camera("Shot21_EngineFlooded", (9700, -420, E + 300), 70, -12)
camera("Shot22_Stern", (10800, -650, D + 260), 35, -10, raises=["BoatReady"], wait=2)

finish(TAG, MAP)
