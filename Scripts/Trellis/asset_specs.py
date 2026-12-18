"""How each Trellis model is oriented, scaled and imported (read by clean_assets.py and import_assets.py).

Trellis models come normalized to ~1 m in glTF space (+Y up, the source image's view at +Z) with an arbitrary yaw.
Each spec names, in those glTF axes, the model's forward (becomes UE +X: muzzle, vehicle nose, the face a prop
shows) and up (becomes UE +Z), and one real-world dimension in cm that sets the scale.

fwd / up: "+X" "-Z" ... a glTF axis; "pca:+X+Y" the longest axis, signed toward the hint (blades lying at an
          angle); "pca_h:+X" the longest horizontal axis (boats yawed off-axis). up "flat:+Y" = the thinnest axis
          (sheets generated tilted).
size:     ("L"|"W"|"H"|"M", cm) after orienting: UE X length, Y width, Z height, or the largest of the three.
kind:     held   - weapons, attachments, gear: pivot at the bounds centre, no collision, no Nanite
          pickup - items lying in the world: pivot bottom centre, box collision, no Nanite
          prop   - world props: pivot bottom centre, convex collision, Nanite
          big    - buildings, vehicles, structures: pivot bottom centre, complex-as-simple collision, Nanite
"""

S = {}


def spec(name, kind, size, fwd="+Z", up="+Y", note=""):
    S[name] = {"kind": kind, "size": size, "fwd": fwd, "up": up, "note": note}


# 01 Weapons (barrel along UE +X)
spec("NF98_Carbine", "held", ("L", 84), fwd="+Z", note="has a magazine baked in")
spec("VK74_Rifle", "held", ("L", 94), fwd="+X", note="has a magazine baked in")
spec("Falcon50_Sniper", "held", ("L", 145), fwd="+X", note="has a magazine baked in")
spec("Breacher12_Shotgun", "held", ("L", 100), fwd="+X", note="box magazine instead of a tube")
spec("Apex9_SMG", "held", ("L", 68), fwd="-Z", note="has a magazine baked in")
spec("Spectre45_Pistol", "held", ("L", 21), fwd="-Z")
spec("Kestrel357_Revolver", "held", ("L", 24), fwd="+Z")
spec("M67_FragGrenade", "held", ("H", 9))
spec("Stun9_Flashbang", "held", ("H", 13))
spec("Machete", "held", ("L", 60), fwd="pca:+X+Y")
spec("Stiletto", "held", ("L", 24), fwd="pca:+X+Y", note="a folding knife, not a stiletto")
spec("Mag_NF98_30", "held", ("H", 19), fwd="+Z")
spec("Mag_VK74_30", "held", ("H", 21), fwd="-Z")
spec("Mag_Falcon50_5", "held", ("H", 15), fwd="+Z", note="three magazines side by side, not one box magazine")
spec("Mag_Apex9_30", "held", ("H", 22), fwd="-X")
spec("Mag_Spectre45_8", "held", ("H", 13), fwd="+X")
# Made by fit_guns.py out of the guns above, so clean_assets.py reports them as missing: that is fine.
for _name in ("VK74_Magazine", "Falcon50_Magazine", "Breacher12_Magazine", "Apex9_Magazine"):
    spec(_name, "held", ("H", 0), note="cut off the gun by fit_guns.py")
spec("ShotgunShell_12ga", "held", ("H", 7))
spec("Sheath_Machete", "held", ("H", 60))
spec("Sheath_Knife", "held", ("H", 30))

# 02 Attachments (muzzle direction along UE +X)
spec("RedDot", "held", ("L", 7), fwd="+Z")
spec("Scope_8x", "held", ("L", 36), fwd="+X")
spec("Suppressor_Rifle", "held", ("L", 18), fwd="-Z")
spec("Suppressor_Pistol", "held", ("L", 16), fwd="+Y", up="+Z")
spec("Bipod", "held", ("H", 25))
spec("Flashlight", "held", ("L", 14), fwd="+Y", up="+Z")
spec("IronSight_Rear", "held", ("L", 5), fwd="+X")
spec("IronSight_Front", "held", ("L", 4.5), fwd="+X")
spec("IronSight_Canted", "held", ("L", 5), fwd="+X")
spec("Mag_Drum_50", "held", ("H", 19), fwd="-X", up="-Z", note="a curved stick magazine, not a drum; generated lying down")
spec("Mag_Pistol_Extended_33", "held", ("H", 25))
spec("Sling", "held", ("M", 40))
spec("Holographic", "held", ("L", 12), fwd="+Z", note="a closed tube sight with a round lens, not an open window")
spec("Scope_4x", "held", ("L", 30), fwd="+X")
spec("Magnifier_3x", "held", ("M", 9), fwd="+Z")
spec("LaserModule", "held", ("L", 10), fwd="+Z")
spec("MuzzleBrake", "held", ("L", 6), fwd="+X", note="a plain tube with one slot per side")

# 03 Operator gear (front along UE +X, as worn)
spec("PlateCarrier", "held", ("H", 50))
spec("ChestRig", "held", ("H", 48))
spec("KneePad", "held", ("H", 28), note="has a helmet-like dome on top")
spec("ElbowPad", "held", ("H", 20))
spec("AssaultBackpack", "held", ("H", 48))
spec("NVG_QuadTube", "held", ("W", 23), note="generated on a helmet")
spec("NVG_Binocular", "held", ("W", 23), note="generated on a helmet")
spec("Headset", "held", ("W", 20))
spec("Goggles", "held", ("W", 19))
spec("ShootingGlasses", "held", ("W", 15))
spec("Helmet_HighCut_Tan", "held", ("L", 27))
spec("Helmet_HighCut_Black", "held", ("L", 27))
spec("TacticalCap", "held", ("L", 28))
spec("GasMask", "held", ("H", 25))
spec("Radio", "held", ("H", 22))
spec("ArmorPlate", "held", ("H", 30))
spec("ArmorShard", "pickup", ("M", 12))
spec("Glove", "held", ("H", 24))

# 04 Gameplay items
spec("AmmoCrate", "pickup", ("M", 80))
spec("AmmoCan", "pickup", ("M", 30))
spec("FirstAidKit", "pickup", ("M", 25), fwd="+X")
spec("ArmorPlateBag", "pickup", ("H", 45))
spec("AirdropCrate", "pickup", ("M", 120))
spec("FermiDecoy", "pickup", ("M", 18))
spec("TimeBubbleGrenade", "held", ("H", 10))
spec("TeleportBeacon", "pickup", ("H", 30))
spec("C4Charge", "pickup", ("H", 20), note="dynamite sticks, not a C4 brick")
spec("Claymore", "pickup", ("H", 22), note="a lantern-like cylinder, not a claymore")
spec("SmokeGrenade", "held", ("H", 15))
spec("DeployableShield", "prop", ("H", 110))
spec("ReconDrone", "pickup", ("M", 40))
spec("CapturePointBeacon", "prop", ("H", 250), note="looks like a street lamp")
spec("BombDevice", "pickup", ("M", 50))
spec("WeaponRack", "prop", ("H", 150), note="spiked bars rather than a rack")
spec("LoadoutLocker", "prop", ("H", 190))
spec("RuggedLaptop", "pickup", ("M", 36))
spec("FieldRadioStation", "prop", ("M", 60))
spec("TacticalTable", "prop", ("M", 150))

# 05 Favela
spec("House_BrickSmall", "big", ("H", 560))
spec("House_TwoStory", "big", ("H", 650))
spec("CinderWall_Broken", "prop", ("H", 200))
spec("RoofSheet_Rusty", "prop", ("M", 240), up="flat:+Y")
spec("WaterTank_Blue", "prop", ("H", 150))
spec("UtilityPole_Wires", "prop", ("H", 900))
spec("Staircase_Concrete", "big", ("H", 300), fwd="+X")
spec("Door_MetalWeathered", "prop", ("H", 210))
spec("Window_Barred", "prop", ("H", 150))
spec("Column_Rebar", "prop", ("H", 300))
spec("SatelliteDish", "prop", ("M", 80))
spec("ACUnit_Rusty", "prop", ("M", 90), note="mostly untextured grey, messy surface")
spec("PatioChair", "prop", ("H", 85))
spec("BeerCrates", "prop", ("H", 120))
spec("GasCylinder_LPG", "prop", ("H", 60))
spec("TrashBags", "prop", ("H", 70))
spec("Clothesline", "prop", ("H", 200))
spec("FoodStall", "big", ("H", 240))
spec("Motorcycle_Old", "prop", ("L", 190))
spec("Car_RustedHatchback", "big", ("L", 380))

# 06 Favela / Coastal
spec("OilDrum_Rusty", "prop", ("H", 88))
spec("ChainLinkFence", "prop", ("H", 190))
spec("StreetLamp", "prop", ("H", 400))
spec("PottedPlant", "prop", ("H", 110))
spec("FishingBoat_Beached", "big", ("L", 500), fwd="pca_h:+X")
spec("Pier_Section", "big", ("M", 400))
spec("Seawall_Stairs", "big", ("H", 250))
spec("Tetrapod", "prop", ("M", 250))
spec("LifeguardTower", "big", ("H", 350))
spec("BeachKiosk", "big", ("H", 300), note="roof floats above the counter, posts missing")
spec("Rocks_Cluster", "prop", ("M", 300))
spec("Driftwood", "prop", ("L", 300))
spec("PalmTree", "prop", ("H", 900))
spec("Buoy", "prop", ("H", 100))
spec("Anchor_Rusty", "prop", ("H", 120))
spec("CrabPots", "prop", ("H", 150), note="a shelf of crabs rather than stacked pots")
spec("DuneFence", "prop", ("H", 110))
spec("TireStack", "prop", ("H", 90))
spec("BoatRope_Coil", "prop", ("M", 60))
spec("SandbagWall", "prop", ("H", 90))

# 07 Industrial
spec("Container20_Red", "big", ("L", 606), fwd="+X")
spec("JerseyBarrier", "prop", ("H", 81), fwd="+X")
spec("HescoBarrier", "prop", ("H", 100))
spec("Forklift", "big", ("H", 220))
spec("Pallet", "prop", ("M", 120))
spec("Generator", "prop", ("M", 250))
spec("StorageTank", "big", ("H", 600))
spec("Pipe_Valve", "prop", ("H", 120))
spec("Catwalk", "big", ("H", 110))
spec("ControlCabinet", "prop", ("H", 200))
spec("IBeamStack", "prop", ("H", 120))
spec("Scaffolding", "big", ("H", 400))
spec("Staircase_Steel", "big", ("H", 300), fwd="-X")
spec("CraneHook", "prop", ("H", 150))
spec("Gate_BarbedWire", "prop", ("H", 250))
spec("Floodlight", "prop", ("M", 60))
spec("HazardBollard", "prop", ("H", 110), note="two bollards")
spec("Pallet_Boxes", "prop", ("M", 120), note="an empty pallet; the version with boxes kept timing out on the server")

# 08 Range / Hangar
spec("Target_Silhouette", "prop", ("H", 180))
spec("Target_Paper", "prop", ("H", 170))
spec("Target_Popper", "prop", ("H", 90))
spec("ShootHouse_Panel", "big", ("H", 240))
spec("ShootingBench", "prop", ("M", 180))
spec("DistanceMarker", "prop", ("H", 180))
spec("TireBarricade", "prop", ("M", 110), note="one large tyre")
spec("VaultBox", "prop", ("H", 75))
spec("Workbench", "prop", ("M", 180))
spec("ToolChest", "prop", ("M", 70))
spec("WeaponDisplayStand", "prop", ("H", 120))
spec("ArmorMannequinStand", "prop", ("H", 185))
spec("WeaponCases", "prop", ("H", 80))
spec("TransportHelicopter", "big", ("M", 1950))
spec("MilitaryJeep", "big", ("L", 340))
spec("JerryCan", "prop", ("H", 47))
spec("Whiteboard_Map", "prop", ("M", 180))
spec("CeilingLight", "prop", ("M", 60))
spec("FoldingChair", "prop", ("H", 85))
spec("SandbagStack", "prop", ("H", 90))

# Generated, but the wrong object: not imported, regenerate.
REJECTED = {
    "Speedloader_357": "a revolver with a speedloader, not a speedloader",
    "BattleBelt": "a full vest, not a belt",
    "DropLegHolster": "a pair of trousers, not a holster",
    "Container40_Blue": "a near-cube box, not a 40 ft container",
    "FlashHider": "a birdcage, then a stepped tube with a loose end cap; no prongs",
    "Grip_Vertical": "a pistol-like receiver, then a pistol; 'grip' prompts give pistols",
    "Grip_Angled": "a pistol twice; 'grip' prompts give pistols",
    "Container_Open": "a short box with doors on its long side; the regenerate timed out at 30 min",
}

# 09 Cargo ship (mission two)
spec("Boat_BoardingRIB", "big", ("L", 750), fwd="+Z")
spec("Deck_Searchlight", "prop", ("H", 95), fwd="+Z")
spec("Deck_Bollards", "prop", ("H", 75), fwd="+Z")
spec("Container20_Reefer", "big", ("H", 259), fwd="+X", note="came out half as long as a real one: a 10-foot box")
spec("Container20_Tank", "big", ("H", 259), fwd="+X", note="not a tank but a small steel box container")
spec("Deck_Crane", "big", ("H", 1400), fwd="+X")
spec("Deck_RadarBar", "prop", ("M", 240), fwd="+Z", note="a dish")
spec("Deck_SatDome", "prop", ("H", 170), fwd="+Z")
spec("Deck_VentCowl", "prop", ("H", 190), fwd="+X")
spec("Deck_LifeRaft", "prop", ("M", 300), fwd="+X", note="an open raft, not the white barrel")
spec("Ship_WatertightDoor", "prop", ("H", 190), fwd="+Z", note="with its frame, so it is thick: flatten it when it is the leaf of a door")
spec("Ship_BulkheadLight", "prop", ("H", 28), fwd="+Z")
spec("Ship_AlarmBeacon", "prop", ("H", 22), fwd="+Z")
spec("Ship_LifeRing", "prop", ("M", 75), fwd="+Z")
spec("Ship_Extinguisher", "prop", ("H", 60), fwd="+Z")
spec("Ship_HoseReel", "prop", ("H", 80), fwd="+Z")
spec("Ship_Porthole", "prop", ("M", 50), fwd="+Z")
spec("Ship_PAHorn", "prop", ("M", 35), fwd="+Z")
spec("Ship_DeckHatch", "prop", ("M", 95), fwd="+Z")
spec("Crew_BunkBed", "prop", ("H", 180), fwd="+Z")
spec("Crew_MessTable", "prop", ("M", 230), fwd="+X")
spec("Crew_Stove", "prop", ("H", 110), fwd="+Z")
spec("Crew_Fridge", "prop", ("H", 190), fwd="+Z")
spec("Crew_CRTTV", "prop", ("M", 55), fwd="+Z")
spec("Crew_Oilskin", "prop", ("H", 110), fwd="+Z")
spec("Crew_WallShrine", "prop", ("H", 60), fwd="+Z")
spec("Crew_CoffeePot", "prop", ("H", 22), fwd="+X")
spec("Crew_DuffelBag", "prop", ("M", 80), fwd="+Z")
spec("Bridge_Helm", "prop", ("H", 120), fwd="-Z", note="the wheel is on the front: you stand at its +X")
spec("Bridge_Console", "prop", ("M", 240), fwd="+Z")
spec("Bridge_Radar", "prop", ("H", 135), fwd="-Z")
spec("Bridge_Telegraph", "prop", ("H", 115), fwd="+Z")
spec("Bridge_CaptainChair", "prop", ("H", 140), fwd="+Z")
spec("Bridge_ChartTable", "prop", ("M", 150), fwd="+Z")
spec("Bridge_VHFRadio", "prop", ("M", 30), fwd="+Z")
spec("Engine_MainDiesel", "big", ("L", 750), fwd="+Z")
spec("Engine_ControlDesk", "prop", ("M", 200), fwd="+Z")
spec("Engine_Boiler", "big", ("L", 380), fwd="+X")
spec("Engine_ValveWheel", "prop", ("M", 60), fwd="+Z")
spec("Engine_BreakerSwitch", "prop", ("H", 60), fwd="+Z")
spec("Engine_PipeManifold", "prop", ("M", 180), fwd="+Z")
spec("Engine_FuelPump", "prop", ("M", 120), fwd="+Z")
spec("Engine_GaugePanel", "prop", ("M", 90), fwd="+Z")
spec("Engine_ShaftBearing", "prop", ("H", 130), fwd="+Z")
spec("Hold_WoodCrate", "prop", ("M", 180), fwd="+X")
spec("Hold_ContainmentPod", "big", ("H", 320), fwd="+Z")
spec("Hold_FermiCore", "prop", ("M", 60), fwd="+Z")
spec("Hold_CoreCradle", "prop", ("M", 170), fwd="+Z", note="a flat dish")
spec("Hold_LabTerminal", "prop", ("H", 130), fwd="+Z")
spec("Hold_CryoUnit", "prop", ("H", 210), fwd="+Z")
spec("Hold_CoveredCar", "big", ("L", 440), fwd="+X")
spec("Hold_CoffeeSack", "prop", ("M", 75), fwd="+Z")
spec("Hold_HazmatSuit", "prop", ("H", 180), fwd="+Z")
spec("Escape_Lifeboat", "big", ("L", 850), fwd="+Z")
spec("Escape_LifeVest", "prop", ("M", 75), fwd="+Z", note="a raincoat with stripes")
spec("Gear_WatchCap", "held", ("L", 25), fwd="+Z")
spec("Gear_HardHat", "held", ("L", 29), fwd="+Z")

# 10 Wild coast (mission three)
spec("Coast_LifeboatWreck", "big", ("L", 850), fwd="+X")
spec("Coast_TrawlerWreck", "big", ("L", 1800), fwd="+X")
spec("Coast_RowBoat", "big", ("L", 380), fwd="pca_h:+X")
spec("Coast_OutboardMotor", "prop", ("H", 130))
spec("Coast_IceChest", "prop", ("M", 110))
spec("Coast_LighthouseLamp", "prop", ("H", 130))
spec("Coast_FishingHut", "big", ("H", 340))
spec("Coast_Buggy", "big", ("L", 340))
spec("Coast_PatrolTruck", "big", ("L", 500))
spec("Gear_ManpackRadio", "held", ("H", 45))
spec("Coast_SeaRock", "prop", ("H", 260))
spec("Coast_RockSlab", "prop", ("M", 320))
spec("Coast_Bunker", "big", ("L", 520))

# 11 Container port (mission four)
spec("Port_ScrapPile", "big", ("M", 500))
spec("Port_CrushedCar", "big", ("L", 430), note="an ordinary old saloon car, not crushed")
spec("Port_DumpTruck", "big", ("L", 760))
spec("Port_TractorTruck", "big", ("L", 760))
spec("Port_ReachStacker", "big", ("L", 700), fwd="+X", note="a lorry with a crane arm")
spec("Port_CraneCab", "big", ("H", 240), fwd="+X")
spec("Port_BlastWall", "prop", ("H", 300), note="160 cm wide")
spec("Port_FuelTank", "big", ("L", 560))
spec("Port_ServerRack", "prop", ("H", 200))
spec("Gear_HeavyHelmet", "held", ("H", 45), note="with a neck guard below it")
spec("Gear_HeavyVest", "held", ("H", 100), note="with a plate hanging from it")

# Missions two to eight (Docs/MISSION_2_ASSETS.md, MISSIONS_3_TO_5_ASSETS.md, MISSIONS_6_TO_8_ASSETS.md): kind and real size.
# Nothing reads this: once a model has been rendered and checked, turn its row into a spec() above with the facing the
# render shows, and delete it here.
PLANNED = {
    "Deck_MooringWinch": ("prop", ("M", 260)),
    "Engine_Turbocharger": ("prop", ("M", 170)),
    "Crew_Accordion": ("prop", ("M", 45)),
    "Coast_NetPile": ("prop", ("M", 180)),
    "Coast_FlareGun": ("held", ("L", 24)),
    "Port_ScrapBale": ("prop", ("M", 120)),
    "Port_WeighBooth": ("big", ("H", 260)),
    "Port_SiteOffice": ("big", ("L", 600)),
    "Port_CarCrusher": ("big", ("L", 600)),
    "Port_GrabClaw": ("prop", ("H", 220)),
    "Gear_WeldingMask": ("held", ("H", 30)),
    "Favela_Van": ("big", ("L", 480)),
    "Favela_CableCabin": ("big", ("H", 330)),
    "Favela_SoundSystem": ("prop", ("H", 220)),
    "Gear_ShoulderBag": ("held", ("M", 40)),
    "Favela_MarketCrates": ("prop", ("M", 60)),
    "Favela_PoolTable": ("prop", ("M", 230)),
    "Favela_BarberChair": ("prop", ("H", 120)),
    "Favela_ArcadeCabinet": ("prop", ("H", 175)),
    "Favela_Barbecue": ("prop", ("H", 105)),
    "Coast_CoveredBoat": ("big", ("L", 540)),
    "Coast_JetSki": ("prop", ("L", 300)),
    "Coast_QuadBike": ("prop", ("L", 210)),
    "Coast_SeaMine": ("prop", ("M", 115)),
    "Coast_NavBuoy": ("prop", ("H", 300)),
    "Coast_SeaStatue": ("prop", ("H", 240)),
    "Coast_FallenPalm": ("prop", ("L", 620)),
    "Coast_RootStump": ("prop", ("M", 170)),
    "Coast_ConcreteCube": ("prop", ("M", 160)),
    "Coast_FishTable": ("prop", ("M", 190)),
    "Coast_SmokeOven": ("prop", ("H", 200)),
    "Coast_PlasticBarrel": ("prop", ("H", 95)),
    "Coast_WashedCrate": ("prop", ("M", 110)),
    "Coast_WoodBed": ("prop", ("M", 200)),
    "Coast_Cupboard": ("prop", ("H", 190)),
    "Coast_PocketRadio": ("prop", ("M", 32)),
    "Coast_OilLantern": ("prop", ("H", 36)),
    "Coast_DinnerPlate": ("prop", ("M", 30)),
    "Coast_CampStove": ("prop", ("M", 60)),
    "Coast_FishCrate": ("prop", ("M", 80)),
    "Coast_PlatformScale": ("prop", ("H", 125)),
    "Coast_Gull": ("held", ("W", 115)),
    "Coast_WhaleSkull": ("prop", ("M", 240)),
    "Coast_HandLamp": ("held", ("L", 24)),
    "Gear_BoonieHat": ("held", ("L", 33)),
    "Port_Excavator": ("big", ("L", 780)),
    "Port_Tugboat": ("big", ("L", 1900)),
    "Port_ShipPropeller": ("prop", ("M", 260)),
    "Port_CarStack": ("big", ("M", 440)),
    "Port_CableDrum": ("prop", ("H", 160)),
    "Port_BulkBag": ("prop", ("H", 115)),
    "Port_GiantTire": ("prop", ("M", 185)),
    "Port_Transformer": ("prop", ("H", 215)),
    "Port_PortableToilet": ("prop", ("H", 230)),
    "Port_Dumpster": ("prop", ("M", 200)),
    "Port_WeldingMachine": ("prop", ("H", 95)),
    "Port_TorchCart": ("prop", ("H", 145)),
    "Port_FilingCabinet": ("prop", ("H", 135)),
    "Port_OfficeSofa": ("prop", ("M", 205)),
    "Port_Safe": ("prop", ("H", 115)),
    "Port_VendingMachine": ("prop", ("H", 185)),
    "Port_Photocopier": ("prop", ("H", 115)),
    "Port_Monitor": ("prop", ("M", 52)),
    "Port_SecurityCamera": ("prop", ("M", 38)),
    "Port_TrafficCone": ("prop", ("H", 75)),
    "Port_EngineBlock": ("prop", ("M", 80)),
    "Port_DogKennel": ("prop", ("H", 95)),
    "Gear_EarDefenders": ("held", ("W", 20)),
    "Favela_HouseTall": ("big", ("H", 980)),
    "Favela_CornerShop": ("big", ("H", 420)),
    "Favela_Chapel": ("big", ("H", 900)),
    "Favela_Minibus": ("big", ("L", 620)),
    "Favela_BurntCar": ("big", ("L", 400)),
    "Favela_RoofReservoir": ("prop", ("H", 190)),
    "Favela_Planter": ("prop", ("M", 170)),
    "Favela_Scooter": ("prop", ("L", 185)),
    "Favela_PhoneHood": ("prop", ("H", 205)),
    "Favela_CoconutCart": ("prop", ("M", 180)),
    "Favela_ChestFreezer": ("prop", ("M", 135)),
    "Favela_BarCounter": ("prop", ("M", 260)),
    "Favela_Jukebox": ("prop", ("H", 150)),
    "Favela_RoofSofa": ("prop", ("M", 195)),
    "Favela_GasStove": ("prop", ("H", 105)),
    "Favela_KitchenSink": ("prop", ("M", 150)),
    "Favela_Wardrobe": ("prop", ("H", 200)),
    "Favela_IronBed": ("prop", ("M", 200)),
    "Favela_PaddlingPool": ("prop", ("M", 280)),
    "Favela_PigeonLoft": ("prop", ("H", 195)),
    "Favela_OldFridge": ("prop", ("H", 165)),
    "Favela_WashingMachine": ("prop", ("H", 98)),
    "Favela_SewingMachine": ("prop", ("H", 105)),
    "Favela_Oscilloscope": ("prop", ("M", 42)),
    "Favela_SambaDrum": ("prop", ("H", 70)),
    "Favela_Guitar": ("prop", ("M", 100)),
    "Favela_Football": ("prop", ("M", 22)),
    "Favela_SleepingDog": ("prop", ("M", 75)),
    "Favela_Rooster": ("prop", ("H", 48)),
    "Favela_BananaPlant": ("prop", ("H", 280)),
    "Favela_MangoTree": ("prop", ("H", 650)),
    "Air_CargoPlane": ("big", ("L", 2400)),
    "Air_PropEngine": ("big", ("L", 420)),
    "Air_PlaneWheel": ("prop", ("H", 135)),
    "Air_ArmyTruck": ("big", ("L", 760)),
    "Air_TowerCab": ("big", ("H", 420)),
    "Air_TowerConsole": ("prop", ("M", 230)),
    "Air_FuelTruck": ("big", ("L", 700)),
    "Air_FuelBladder": ("prop", ("M", 420)),
    "Air_LogBunker": ("big", ("L", 460)),
    "Air_MountedGun": ("prop", ("H", 140)),
    "Air_GrenadeLauncher": ("held", ("L", 76)),
    "Gear_GrenadierVest": ("held", ("H", 50)),
    "Air_MapCase": ("prop", ("M", 42)),
    "Air_BaggageTug": ("big", ("L", 320)),
    "Air_RunwayLight": ("prop", ("H", 35)),
    "Air_RadarDish": ("prop", ("H", 320)),
    "Air_LightPlane": ("big", ("L", 780)),
    "Air_CrashedPlane": ("big", ("L", 950)),
    "Air_GiantTree": ("big", ("H", 1500)),
    "Air_MossLog": ("prop", ("L", 520)),
    "Air_MossRock": ("prop", ("M", 280)),
    "Air_TermiteMound": ("prop", ("H", 175)),
    "Air_CargoPod": ("prop", ("M", 205)),
    "Air_NettedCargo": ("prop", ("M", 270)),
    "Air_GroundPower": ("prop", ("M", 250)),
    "Air_BoardingStairs": ("big", ("H", 310)),
    "Air_Compressor": ("prop", ("M", 160)),
    "Air_FieldTent": ("big", ("L", 520)),
    "Air_DrumPump": ("prop", ("H", 135)),
    "Air_FireCart": ("prop", ("H", 135)),
    "Air_WheelChock": ("prop", ("M", 45)),
    "Air_PilotSeat": ("prop", ("H", 125)),
    "Air_FlarePot": ("prop", ("H", 28)),
    "Air_ParachutePack": ("prop", ("M", 60)),
    "Air_Binoculars": ("prop", ("M", 20)),
    "Air_Mortar": ("prop", ("H", 120)),
    "Air_FieldPot": ("prop", ("H", 75)),
    "Air_GiantFern": ("prop", ("H", 130)),
    "Gear_FlightHelmet": ("held", ("L", 30)),
    "Gear_FaceWrap": ("held", ("H", 32)),
    "Lab_RingSegment": ("big", ("M", 340)),
    "Lab_Turbine": ("big", ("H", 520)),
    "Lab_GeneratorDrum": ("big", ("M", 640)),
    "Lab_Console": ("prop", ("M", 230)),
    "Lab_ConsoleRuined": ("prop", ("M", 230)),
    "Lab_BlastDoor": ("big", ("H", 280)),
    "Lab_VaultDoor": ("big", ("M", 250)),
    "Lab_KeypadLock": ("prop", ("H", 26)),
    "Lab_CodeBoard": ("prop", ("M", 230)),
    "Lab_ArchiveShelf": ("prop", ("H", 215)),
    "Lab_LiftCabin": ("big", ("H", 270)),
    "Lab_BrokenSlab": ("prop", ("M", 330)),
    "Lab_WarningLamp": ("prop", ("H", 30)),
    "Gear_LabHelmet": ("held", ("L", 30)),
    "Lab_SampleFridge": ("prop", ("H", 200)),
    "Lab_Desk": ("prop", ("M", 170)),
    "Lab_DeskRuined": ("prop", ("M", 170)),
    "Lab_OfficeChair": ("prop", ("H", 95)),
    "Lab_RobotArm": ("prop", ("H", 210)),
    "Lab_PipeBend": ("big", ("M", 520)),
    "Lab_TapeComputer": ("prop", ("H", 188)),
    "Lab_BatteryCabinet": ("prop", ("H", 180)),
    "Lab_FumeCabinet": ("prop", ("H", 235)),
    "Lab_GloveBox": ("prop", ("M", 160)),
    "Lab_DeconBooth": ("big", ("H", 235)),
    "Lab_SpecimenTank": ("prop", ("H", 225)),
    "Lab_LaserEmitter": ("prop", ("H", 175)),
    "Lab_MagnetCoil": ("prop", ("M", 210)),
    "Lab_Centrifuge": ("prop", ("H", 98)),
    "Lab_LockerRuined": ("prop", ("H", 185)),
    "Lab_Microscope": ("prop", ("H", 42)),
    "Lab_DeskLamp": ("prop", ("H", 42)),
    "Lab_RotaryPhone": ("prop", ("M", 25)),
    "Lab_TapeRecorder": ("prop", ("M", 46)),
    "Lab_FileBundle": ("prop", ("M", 36)),
    "Lab_WaterCooler": ("prop", ("H", 130)),
    "Lab_WallClock": ("prop", ("M", 42)),
    "Lab_GeigerCounter": ("prop", ("M", 28)),
    "Lab_FilmProjector": ("prop", ("M", 52)),
    "Gear_EchoMask": ("held", ("H", 27)),
    "Rig_CoreRing": ("big", ("H", 520)),
    "Rig_DrillFloor": ("big", ("M", 900)),
    "Rig_LegNode": ("prop", ("M", 340)),
    "Rig_MudPump": ("big", ("L", 480)),
    "Rig_StopLever": ("prop", ("H", 75)),
    "Rig_ControlDesk": ("prop", ("M", 260)),
    "Rig_RadioTransmitter": ("prop", ("H", 200)),
    "Rig_CorePedestal": ("prop", ("M", 260)),
    "Rig_BlowoutPreventer": ("big", ("H", 440)),
    "Rig_QuartersModule": ("big", ("L", 900)),
    "Rig_BlastWall": ("prop", ("H", 290)),
    "Rig_PipeBundle": ("prop", ("L", 620)),
    "Rig_HeliFuelUnit": ("prop", ("M", 220)),
    "Rig_PressureVessel": ("big", ("L", 560)),
    "Rig_FlareTip": ("prop", ("H", 320)),
    "Rig_SuitLocker": ("prop", ("H", 200)),
    "Gear_SquadHelmet": ("held", ("L", 30)),
    "Rig_MudTank": ("big", ("L", 540)),
    "Rig_ShaleShaker": ("prop", ("M", 310)),
    "Rig_GasCompressor": ("big", ("M", 380)),
    "Rig_FanUnit": ("prop", ("M", 260)),
    "Rig_DivingBell": ("prop", ("H", 270)),
    "Rig_UnderwaterRobot": ("prop", ("M", 210)),
    "Rig_FluidTote": ("prop", ("H", 118)),
    "Rig_FireCannon": ("prop", ("H", 130)),
    "Rig_CanteenCounter": ("prop", ("M", 300)),
    "Rig_SatelliteDish": ("prop", ("H", 310)),
    "Rig_TurbineModule": ("big", ("L", 620)),
    "Rig_HoseDrum": ("prop", ("M", 220)),
    "Rig_DrillBit": ("prop", ("H", 48)),
    "Rig_PipeWrench": ("prop", ("M", 92)),
    "Rig_EmergencyPhone": ("prop", ("H", 62)),
    "Rig_BasketStretcher": ("prop", ("M", 215)),
    "Rig_ExerciseBike": ("prop", ("H", 125)),
    "Rig_BrassLighthouse": ("prop", ("H", 32)),
    "Rig_FarolChair": ("prop", ("H", 135)),
    "Rig_NavLantern": ("prop", ("H", 48)),
    "Rig_MusselCluster": ("prop", ("M", 130)),
    "Gear_OffshoreHelmet": ("held", ("L", 31)),
    "Gear_Rebreather": ("held", ("M", 48)),
}
