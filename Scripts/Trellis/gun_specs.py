"""How each Trellis gun is fitted to the operator. Read by fit_guns.py (Blender) and setup_guns.py (Unreal).

All numbers are in metres in Blender's space of the cleaned model (clean_assets.py): +X to the muzzle, +Z up, and the right
side of the gun on -Y. Measure them in an open Blender (Docs/BLENDER_AND_UNREAL_MCP.md).

  asset     the weapon data asset. None: fitted, but not on a weapon
  grip      middle of the upper half of the pistol grip. fit_guns.py moves the gun so that this lands on HELD_AT, the one
            point where AFPSCharacter::AttachWeaponToOperatorHand holds every gun
  cut       the built-in magazine: what hangs together below the plane (point, tilt), starting from the lowest point between x0
            and x1. tilt is dz/dx of the edge of the magazine well. depth is how far the hole goes up into the gun.
            wall: an extra cut across at this x, when the trigger guard connects the magazine to the grip
  magazine  the separate model, and where its origin goes in the space of the gun
            tilt (degrees, top forward) and size make it fit. well is its pivot, the edge of the magazine well, when that is not
            the cut
  own_magazine  or: keep the magazine that was cut off under this name. It always fits. The separate models of these guns do
            not: two curve the wrong way and one is three magazines in a row
  trim      a second cut for something the first one leaves behind
  scale     makes the whole gun smaller around the grip
  finish    instead of FINISH
  muzzle, optic, eject, left_hand   points on the gun
"""

HELD_AT = (-0.1056, 0.0, -0.0704)  # WeaponGripPoint in FPSCharacter.cpp, in metres

FINISH = (0.35, 0.45)  # coated steel and plastic: share of the metal that stays, lowest roughness

GUNS = {
    "NF98_Carbine": {
        "asset": "DA_W01_NF98",
        "grip": (-0.150, 0.0035, -0.035),
        "cut": {"point": (0.0, 0.0, -0.0115), "tilt": 0.17, "x0": -0.0435, "x1": 0.075, "depth": 0.035},
        "magazine": {"name": "Mag_NF98_30", "at": (0.014, 0.0035, -0.0845)},
        "muzzle": (0.422, 0.0035, 0.087),
        "optic": (-0.015, 0.0035, 0.128),
        "eject": (-0.005, -0.030, 0.078),
        "left_hand": (0.180, 0.0035, 0.045),
    },
    "VK74_Rifle": {
        "asset": "DA_W02_VK74",
        "grip": (-0.170, 0.0135, 0.018),
        "cut": {"point": (0.0, 0.0135, 0.0550), "tilt": 0.15, "x0": -0.055, "x1": 0.075, "depth": 0.025},
        "own_magazine": "VK74_Magazine",
        "muzzle": (0.472, 0.0136, 0.094),
        "optic": (0.080, 0.0135, 0.150),
        "eject": (-0.010, -0.020, 0.110),
        "left_hand": (0.165, 0.0135, 0.066),
    },
    "Falcon50_Sniper": {
        "asset": "DA_W03_Falcon50",
        "grip": (-0.300, 0.0, -0.030),
        "scale": 0.8,  # 145 cm was made for a .50 rifle; the Falcon-50 is a marksman's rifle of 116 cm
        "cut": {"point": (0.0, 0.0, 0.0215), "tilt": 0.2, "x0": -0.150, "x1": -0.035, "depth": 0.035},
        "trim": {"point": (0.0, 0.0, 0.0522), "tilt": 0.0, "x0": 0.15, "x1": 0.50, "depth": 0.0},  # the open bipod
        "own_magazine": "Falcon50_Magazine",
        "muzzle": (0.727, 0.0, 0.126),
        "optic": (-0.110, 0.0, 0.245),
        "eject": (-0.110, -0.040, 0.110),
        "left_hand": (0.145, 0.0, 0.055),
    },
    "Breacher12_Shotgun": {
        "asset": "DA_W04_Breacher12",
        "grip": (-0.190, 0.0, 0.005),
        "cut": {"point": (0.0, 0.0, 0.0440), "tilt": 0.05, "wall": -0.0725, "x0": -0.065, "x1": 0.040, "depth": 0.025},
        "own_magazine": "Breacher12_Magazine",
        "muzzle": (0.502, 0.0, 0.114),
        "optic": (0.080, 0.0, 0.145),
        "eject": (-0.025, -0.032, 0.105),
        "left_hand": (0.170, 0.0, 0.053),
    },
    "Apex9_SMG": {
        "asset": None,  # the owner keeps the Apex-9 a pistol (16 December 2026). This model is a submachine gun
        "grip": (-0.080, 0.0, -0.012),
        "cut": {"point": (0.0, 0.0, -0.0068), "tilt": 0.17, "x0": 0.027, "x1": 0.120, "depth": 0.030},
        "own_magazine": "Apex9_Magazine",
        "muzzle": (0.342, 0.0, 0.082),
        "optic": (0.030, 0.0, 0.127),
        "eject": (0.045, -0.028, 0.085),
        "left_hand": (0.180, 0.0, 0.050),
    },
    "Spectre45_Pistol": {  # the model has a second grip under the barrel: cut and trim take that off
        "asset": "DA_W06_Spectre45",
        "grip": (-0.068, 0.0, 0.002),
        "cut": {"point": (0.0, 0.0, 0.0245), "tilt": 0.0, "wall": 0.0113, "x0": 0.020, "x1": 0.070, "depth": 0.0},
        "trim": {"point": (0.0, 0.0, -0.0085), "tilt": 0.0, "x0": 0.004, "x1": 0.0120, "depth": 0.0},
        "magazine": {"name": "Mag_Spectre45_8", "at": (-0.0627, 0.0, -0.0278), "tilt": 12, "size": (0.85, 1.0, 0.72),
                     "well": (-0.0705, 0.0, -0.0646)},
        "muzzle": (0.107, 0.0, 0.050),
        "optic": (-0.040, 0.0, 0.063),
        "eject": (-0.005, -0.015, 0.055),
        "left_hand": (-0.060, 0.0, -0.010),
    },
    "Kestrel357_Revolver": {
        "asset": "DA_W07_Kestrel357",
        "grip": (-0.080, 0.0, -0.012),
        "finish": (0.9, 0.05),  # stainless steel
        "muzzle": (0.122, 0.0, 0.050),
        "optic": (0.0, 0.0, 0.062),
        "eject": (-0.010, -0.018, 0.040),
        "left_hand": (-0.070, 0.0, -0.020),
    },
}
