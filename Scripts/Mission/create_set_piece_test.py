"""UE (headless): builds /Game/NobleFermi/Maps/L_Mission_SetPieces, a small ship made of boxes that uses every mission set piece.

  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\create_set_piece_effects.py -Tag SetPieceFX
  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\create_set_piece_test.py -Tag SetPieces
  .\\Scripts\\Mission\\test_mission.ps1 -Map L_Mission_SetPieces -Mode Tour      (or Play)

Deck in the storm -> corridor -> stairs down -> engine room (open the valve: steam) -> hold (pull the breaker: dark, alarm, the
ship lists and the hold floods) -> hold out -> won. The bow is +X, sea level is Z 0. Re-running rebuilds the level.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib

import level_kit

importlib.reload(level_kit)
from level_kit import PLANE, box, camera, daylight, door, finish, guard, light, mood, noise, open_empty, prop, put, room, sound, spawn, static, steam, water, zone, mesh, V

TAG, MAP = "SetPieces", "/Game/NobleFermi/Maps/L_Mission_SetPieces"
FAV, MIS = "/Game/Environment/Favela/Materials/MI_Favela_", "/Game/NobleFermi/Mission/Materials/MI_Mis_"
STEEL, FLOOR, PAINT, DARK = FAV + "Metal", FAV + "Asphalt", MIS + "Paint", FAV + "Dark"
D, L = 1000, 700  # floor of the deck and of the lower deck
W = 20  # half of this wall lies on each side of its line

open_empty(MAP)
daylight()


def wall_x(x, y0, y1, z0, z1, gap=None, floor=None, material=PAINT):
    """A wall across the ship, with a door opening of 100 x 200 around y = gap."""
    a, b = x - W / 2, x + W / 2
    if gap is None:
        box(a, b, y0, y1, z0, z1, material, "Wall")
        return
    floor = z0 if floor is None else floor
    box(a, b, y0, gap - 50, z0, z1, material, "Wall")
    box(a, b, gap + 50, y1, z0, z1, material, "Wall")
    box(a, b, gap - 50, gap + 50, floor + 200, z1, material, "Wall")


def wall_y(y, x0, x1, z0, z1, material=PAINT):
    box(x0, x1, y - W / 2, y + W / 2, z0, z1, material, "Wall")


# ------------------------------------------------------------------------------------------------------------ the ship
box(-700, 2600, -900, 900, D - 30, D, STEEL, "Deck")
for y in (-900, 900):
    box(-700, 2600, y - 8, y + 8, D, D + 115, PAINT, "Bulwark")
box(-708, -692, -900, 900, D, D + 115, PAINT, "Bulwark")
box(-700, 7000, -900, 900, -300, L - 30, DARK, "Hull")
box(-700, 2600, -900, 900, L - 30, D - 30, DARK, "Hull")

box(2600, 3600, -160, 160, D - 30, D, FLOOR, "Floor")                       # corridor
wall_x(2600, -900, 900, D, D + 420, gap=0)
for y in (-160, 160):
    wall_y(y, 2610, 4400, D, D + 250)
box(2610, 4410, -170, 170, D + 250, D + 270, PAINT, "Ceiling")
wall_x(3600, -150, 150, D, D + 250, gap=0)
for i in range(20):                                                          # stairs down
    box(3610 + i * 28, 3638 + i * 28, -150, 150, D - 15 * (i + 1) - 30, D - 15 * (i + 1), STEEL, "Step")
for y in (-160, 160):
    wall_y(y, 3610, 4400, L - 30, D)
box(4170, 4400, -150, 150, L - 30, L, FLOOR, "Floor")

box(4400, 5700, -520, 520, L - 30, L, STEEL, "Floor")                       # engine room
wall_x(4400, -520, 520, L, D + 270, gap=0)
for y in (-520, 520):
    wall_y(y, 4400, 7000, L, D + 150)
box(4400, 7000, -530, 530, D + 150, D + 170, STEEL, "Ceiling")
wall_x(5700, -510, 510, L, D + 150, gap=-250)
box(5700, 7000, -520, 520, L - 30, L, STEEL, "Floor")                       # hold
wall_x(7000, -520, 520, L, D + 150)

# ---------------------------------------------------------------------------------------------------------- sea and sky
static(PLANE, (3000, 0, 0), name="Sea", folder="Sky", tags=["MissionSky", "Horizon"], scale=(1600, 1600, 1), material=MIS + "River", collide=False)
static(mesh("SM_Mis_SkyDome"), (3000, 0, -200), name="SkyDome", folder="Sky", tags=["MissionSky"], scale=1.6, collide=False)
ship = spawn(unreal.FPSMissionShipMotion, (3000, 0, 0), name="ShipMotion", folder="Mission", creaks=[sound(f"Creak_{i}") for i in range(4)],
             changes=[put(unreal.FPSMissionShipChange(), event="PowerOff", list_roll=8, list_pitch=2, roll=2.5, seconds=25)])

# --------------------------------------------------------------------------------------------------------------- props
WARM, COLD, RED = (1.0, 0.66, 0.34), (0.70, 0.86, 1.0), (1.0, 0.06, 0.03)


def lamp(x, y, ceiling, color=WARM, power=0.5, radius=900, tags=(), dies=True):
    """Hangs on a cable and swings; its light swings along."""
    gone = ["Remove:PowerOff"] if dies else []
    a = prop("CeilingLight", x, y, ceiling, hang=True, tags=["Sway"])
    light((x, y, ceiling - 45), color, power, radius, tags=list(tags) + gone, name="LampLight", parent=a)


prop("Container20_Red", 900, -480, D, 0)
prop("Container20_Red", 1800, 430, D, 12)
prop("Container20_Red", 300, 520, D, 90)
for i, (x, y) in enumerate(((700, 120), (1500, -250), (2250, 250))):
    prop("Pallet_Boxes", x, y, D, 25 * i)
crane = prop("CraneHook", 1250, 60, D + 420, hang=True, tags=["Sway"])
for x, y in ((400, -880), (1500, 880), (2560, -300), (2560, 300)):
    light((x, y * 0.97, D + 260), WARM if x > 2000 else COLD, 0.7, 1300, name="DeckLight", tags=["Tube"] if x == 1500 else [])

lamp(2850, 0, D + 250, power=0.45)
lamp(3350, 0, D + 250, power=0.45, tags=["Tube"])
lamp(4000, 0, D + 250, COLD, 0.5)
prop("BeerCrates", 3200, 105, D, 5, tags=["Slides"])

prop("StorageTank", 5450, 350, L - 180, 0)  # sunk through the floor: it is made for outdoors
prop("Generator", 5050, 120, L, 90)
box(4800, 5300, -60, 60, L, L + 70, DARK, "EngineBed")
prop("ControlCabinet", 4480, 400, L, 0)
prop("Pipe_Valve", 5000, -455, L, 90)
prop("OilDrum_Rusty", 4560, -420, L)
prop("Workbench", 4700, 440, L, 180)
lamp(4750, -250, D + 150, power=0.7, radius=1100)
lamp(5350, -150, D + 150, power=0.7, radius=1100)

prop("ControlCabinet", 5790, 130, L, 0)
for x, y, yaw in ((6150, 250, 10), (6500, -300, 60), (6750, 150, 85)):
    prop("Pallet_Boxes", x, y, L, yaw)
for x, y in ((6000, -120), (6300, 60), (6420, 330), (6650, -100), (6850, -380)):
    prop("OilDrum_Rusty", x, y, L, tags=["Floats"], surface="Metal")
for x, y in ((6250, -380), (6600, 400)):
    prop("Pallet", x, y, L, 30, tags=["Floats"], collide=False)
lamp(6000, 0, D + 150, COLD, 0.6, 1100)
lamp(6600, 0, D + 150, COLD, 0.6, 1100)
light((6350, 480, D + 60), RED, 0.9, 1500, tags=["Alarm", "Show:PowerOff"], hidden=True, name="AlarmLight")
light((5200, 480, D + 60), RED, 0.9, 1500, tags=["Alarm", "Show:PowerOff"], hidden=True, name="AlarmLight")
beacon = light((6350, 0, D + 120), RED, 14, 1800, tags=["Spin:220", "Show:PowerOff"], hidden=True, name="Beacon", cls=unreal.SpotLight, pitch=-18)
put(beacon.light_component, outer_cone_angle=24, inner_cone_angle=8)

# -------------------------------------------------------------------------------------------------------- light and sound
storm = mood(fog=0.11, start=200, fog_color=(0.014, 0.022, 0.030), key=0.45, sky=0.42, exposure=0.8, sea=0.9, rain=1, lightning=1)
put(spawn(unreal.FPSMissionAtmosphere, (0, 0, 0), name="Atmosphere", folder="Atmosphere"), moods=[storm], sea_loop=sound("Storm_Loop"), tension_loop=sound("Tension_Loop"),
    combat_loop=sound("Combat_Loop"), lightning_every=11, thunder=[sound(f"Thunder_{i}") for i in range(3)], title="PROEFDEK", subtitle="TEST LEVEL  //  MISSION SET PIECES")

hall = mood(fog=0.015, fog_color=(0.020, 0.016, 0.011), sky=0.16, exposure=0.7, sea=0.10, lightning=0.0)
dim = mood(fog=0.03, fog_color=(0.016, 0.004, 0.003), sky=0.10, exposure=0.7, sea=0.10)
engine = mood(fog=0.03, fog_color=(0.026, 0.020, 0.012), sky=0.22, exposure=0.7, sea=0.02)
hold = mood(fog=0.05, fog_color=(0.010, 0.018, 0.022), sky=0.14, exposure=0.7, sea=0.05)
out = [("PowerOff", dim, 0.4)]
hull = dict(loop=sound("Hull_Loop"), loop_volume=0.55)
room("Corridor", (2600, 3600, -170, 170, D - 30, D + 270), hall, out, **hull)
room("Stairs", (3600, 4400, -170, 170, L - 30, D + 270), hall, out, **hull)
room("Engine", (4400, 5700, -530, 530, L - 30, D + 170), engine, out, loop=sound("Hull_Loop"), loop_volume=0.25)
room("Hold", (5700, 7010, -530, 530, L - 30, D + 170), hold, out, **hull)

door("WATERTIGHT DOOR", 2600, 0, D, material=PAINT, close_after=7)
door("STAIRWELL", 3600, 0, D, material=PAINT)
door("ENGINE ROOM", 4400, 0, L, material=PAINT)
door("HOLD", 5700, -250, L, material=PAINT, locked=True, unlock_event="SteamOn")

noise("Engine", (5050, 0, L + 120), "Engine_Loop", volume=0.9, radius=4200, stop_event="PowerOff", fade_seconds=2.5)
noise("Valve", (5000, -440, L + 100), "Valve", start_event="SteamOn", radius=2500)
noise("Steam", (5000, -440, L + 120), "Steam_Loop", start_event="SteamOn", stop_event="PowerOff", volume=0.8, radius=2500, fade_seconds=1.5)
noise("Breaker", (5790, 130, L + 120), "Breaker", start_event="PowerOff", radius=0, ignore_walls=True)
noise("Alarm", (6350, 480, D + 60), "Alarm_Loop", start_event="PowerOff", volume=0.35, radius=0, ignore_walls=True, fade_seconds=1.0)
noise("Flood", (6950, 300, L + 100), "Flood_Loop", start_event="PowerOff", volume=0.9, radius=2800, fade_seconds=3)
steam("Engine", (4410, 5690, -510, 510, L, D + 150), start_event="SteamOn", stop_event="PowerOff", leaks=[(5000, -440, L + 110), (5300, -440, L + 250)], fill_seconds=6)
water("Hold", 5710, 6990, -510, 510, L, [("PowerOff", 75, 30)])

# ------------------------------------------------------------------------------------------------------------- the mission
zone(0, (0, 0, D + 150), (600, 900, 300), "FOREDECK", "Get out of the storm", (-450, 0, D + 100))
zone(1, (3100, 0, D + 120), (480, 160, 150), "CREW PASSAGE", "Go down to the engine room", (2750, 0, D + 100))
zone(2, (4700, 0, L + 150), (280, 500, 250), "ENGINE ROOM", "Open the steam valve", (4480, 0, L + 100), "Interact", (5000, -330, L + 90), 3, "OPEN THE VALVE",
     "Find the breaker in the hold", "SteamOn")
zone(3, (5900, 0, L + 150), (180, 500, 250), "CARGO HOLD", "Pull the breaker", (5800, -250, L + 100), "Interact", (5880, 130, L + 90), 2, "PULL THE BREAKER",
     "Get to the far end", "PowerOff")
zone(4, (6750, 0, L + 150), (330, 500, 250), "FAR END", "Hold out", (6000, -250, L + 100), "HoldOut", (6750, -150, L + 90), 22, "HOLD OUT", "", "Saved",
     stay_text="GET BACK TO THE FAR END")
guard("Zone0", 2050, -150, D, patrol=((2050, -150, D), (1500, 300, D)))
guard("Zone0", 3450, 0, D, patrol=((3450, 0, D), (2400, 0, D)), name="BOSUN")       # comes out through the door
guard("Zone2", 5450, -300, L, sight=1500, name="ENGINEER", outfit=("Headset", "ChestRig"))
guard("SteamOn", 6100, -250, L, delay=5, assault=True, name="STOKER", outfit=("GasMask",))  # opens the hold door, into the steam
guard("PowerOff", 4300, 0, L, delay=1, assault=True, name="CAPTAIN")  # has to find his way: two doors, and around the engine
spawn(unreal.FPSMissionRoute, (0, 0, 0), name="Route", folder="Mission", points=[V(*p) for p in (
    (0, 0, D), (1000, 0, D), (2100, 0, D), (2450, 0, D), (2750, 0, D), (3450, 0, D), (3750, 0, D - 60), (4250, 0, L), (4550, 0, L), (4700, -250, L), (5000, -330, L),
    (5550, -250, L), (5850, -250, L), (5880, 60, L), (6000, 0, L), (6450, 180, L), (6750, -150, L))])

# --------------------------------------------------------------------------------------- pictures (Shot... in this order)
camera("Shot01_Deck", (-500, -200, D + 190), 8, -2, wait=3)
camera("Shot02_Lightning", (-500, -200, D + 190), 8, -2, late="Lightning")
camera("Shot03_OverTheSide", (1300, 600, D + 260), 70, -8, wait=2)
camera("Shot04_Corridor", (2680, 0, D + 165), 0, -3)
camera("Shot05_Stairs", (3680, 0, D + 140), 0, -22)
camera("Shot06_Engine", (4470, -380, L + 190), 35, -5)
camera("Shot07_Steam5s", (4470, -380, L + 190), 35, -5, raises=["SteamOn"], wait=5)
camera("Shot08_SteamFull", (4470, -380, L + 190), 35, -5, wait=6)
camera("Shot09_RoofOverEngine", (4600, 300, D + 330), 150, -8)  # right above the steam: here it has to be the open storm again
camera("Shot10_Hold", (5790, 400, L + 230), -20, -8)
camera("Shot11_Alarm", (5790, 400, L + 230), -20, -8, raises=["PowerOff"], wait=2)
camera("Shot12_Flooding", (5790, 400, L + 230), -20, -8, wait=14)
camera("Shot13_Flooded", (5790, 400, L + 230), -20, -8, wait=16)
camera("Shot14_UnderWater", (6300, 0, L + 40), 20, 5)
camera("Shot15_EngineDark", (4470, -380, L + 190), 35, -5)
camera("Shot16_CorridorDark", (2680, 0, D + 165), 0, -3)

finish(TAG, MAP)
