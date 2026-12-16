# Noble Fermi: the campaign in eight missions

This is the design for the missions in [ROADMAP_SINGLE_PLAYER.md](ROADMAP_SINGLE_PLAYER.md). Mission one exists and mission two
is being built. Missions three to eight are a proposal: change whatever you do not like before its phase starts.

- [The eight at a glance](#the-eight-at-a-glance)
- [The story](#the-story)
- [What every mission must have](#what-every-mission-must-have)
- [How to build a mission](#how-to-build-a-mission)
- Act 1: [1 Maré Escura](#1-maré-escura), [2 Carga Negra](#2-carga-negra)
- Act 2: [3 Baía Brava](#3-baía-brava), [4 Ferro Velho](#4-ferro-velho), [5 Rocha Velha](#5-rocha-velha)
- Act 3: [6 Pista 9](#6-pista-9), [7 Câmara Zero](#7-câmara-zero), [8 Maré Cheia](#8-maré-cheia)

---

## The eight at a glance

| | Mission | Place and time | How you play it | Only in this mission | Minutes |
|---|---|---|---|---|---|
| 1 | **Maré Escura** (dark tide) | Jungle and favela, night to dawn | Sneak in, shoot your way out | Night jungle | 8 |
| 2 | **Carga Negra** (black cargo) | Freighter in a storm, night | Board, sabotage, escape | A ship that tilts and floods | 11½ |
| 3 | **Baía Brava** (wild bay) | Beach and fishing huts, foggy dawn | Hunted, with only a pistol | The tide comes in | 9½ |
| 4 | **Ferro Velho** (scrapyard) | Container port, grey afternoon | Three targets in your own order | An open yard with no fixed route | 10½ |
| 5 | **Rocha Velha** (old rock) | The favela of mission one, hot midday | Climb up, bring someone down | A person to protect, and a helicopter | 9½ |
| 6 | **Pista 9** (runway 9) | Jungle airstrip, golden evening | A loud attack, then defend | Stop a plane that is leaving | 10 |
| 7 | **Câmara Zero** (chamber zero) | Laboratory under a dam, no daylight | Same rooms in two times | Switching between now and then | 10 |
| 8 | **Maré Cheia** (high tide) | Oil platform, storm to sunrise | Everything you have learned | The platform comes apart | 12 |
| | | | | **Total** | **81** |

The minutes are for someone playing it the first time. The floor for the whole campaign is 60.

Light, weather and pace change every time on purpose: dark jungle, black storm, white fog, grey daylight, hard sun, orange evening,
artificial light, storm again and then sunrise. A picture of any mission should tell you which one it is.

---

## The story

You are **Noble**, one operator with a radio. On the other end is **Base**.

**Act 1, the cargo.** Somebody in a favela guides ships past the coast guard by radio. You cut the radio (1). Its last message was for
a freighter. You board it in a storm and find a machine in a glass pod: the **Fermi core**, an object that slows down time around
it. You take it, and the ship goes down (2).

**Act 2, the buyer.** You wash ashore with the core on your back, and it is damaged. Around you, time stutters. The people who lost
it want it back (3). Their trail leads to a container port, and to a company that does not exist on paper: **a Companhia** (4). One of
their engineers, **Tomé**, has run away and is hiding in the same favela where it began. You get him out. He tells you there is a
second core, and repairs yours (5).

**Act 3, the machine.** The second core leaves from a jungle airstrip. You stop the plane, but the core is already gone (6). Under
an old dam you find where the cores were made, and what happened to the people who made them (7). On a platform at sea they switch
the second core on. The man on the radio of mission one, **Farol** (lighthouse), is there. You end it, in the same kind of night
as it began (8).

**The core is also how you get your abilities**, if [decision 3](ROADMAP_SINGLE_PLAYER.md#12-open-decisions) is yes:

| From mission | You get | Why |
|---|---|---|
| 3 | Dive with the time bubble | The damaged core reacts when you jump |
| 5 | Decoy | Tomé repairs it: it can now replay where you were |
| 7 | Phase-swap with the decoy | You learn it in the laboratory, from their own soldiers |

The code for all three exists already.

---

## What every mission must have

- **Six or seven legs** with a checkpoint each, 250 to 450 metres of route and 20 to 35 enemies. Mission one, as the measure, has
  7 legs, 290 metres and 24 guards.
- **One thing no other mission has** (the table above), and one new enemy or objective at most. New things are introduced alone
  first, then mixed.
- **A quiet moment** somewhere in the middle, with something to look at.
- **A turn:** after it, the place is not the same as before. Lights out, water, alarm, daylight.
- **At least two ways** through every fight of more than three guards.
- **Three things to find** off the route, each with two lines of story. Optional, counted on the end screen.
- **A first picture and a last picture.** The first view sets the mood, the last one leads to the next mission.
- **A co-op thought:** would it still work with two players? Nothing is built for it, but nothing may make it impossible.

---

## How to build a mission

1. **Read its page here**, and the rules in [AGENTS.md](../AGENTS.md).
2. **Grey box.** A script `Scripts/Mission/create_<name>.py` on top of `level_kit.py`: rooms, floors, zones, guards, bot route. Boxes
   in the real size of the models that come later.
3. **The bot plays it** to the end: `.\Scripts\Mission\test_mission.ps1 -Map L_Mission_<Name> -Mode Play`.
4. **The owner plays it.** Time, deaths and where it was boring. Change the layout now, while it is cheap.
5. **Models.** Write the prompts, generate, check every picture, import ([Scripts/Trellis](../Scripts/Trellis/README.md)). First what you need to
   play, then what makes it a place.
6. **Dress and light it**, room by room. Then sound, then the radio lines.
7. **Tour pictures**, side by side with the pictures of the mission before it. It must not be worse.
8. **Play it again from the menu** with a stopwatch. Only then is it done.

Text on signs and labels is put on in Unreal. Long, hollow, thin or repeating shapes are built from kit pieces, not asked from Trellis.

---

## 1. Maré Escura

**Exists:** `L_Mission_MareEscura`. Night jungle, over a bridge, through the favela, sabotage the radio, hold the pier, boat out at dawn.

The level is good. What it needs is the better hands from phase 1 and a few changes, in phase 3:

| Leg | Now | Change |
|---|---|---|
| 0 Jungle | Reach the river | First takedown: a guard with his back to you next to the path. Radio line about who you are |
| 1 Rio Escuro | Cross the bridge | A second way: wade under it |
| 2, 3 Favela | Down to the square | Doors that open, two rooms you can walk through |
| 4 Praça da Antena | Cut the radio | You hear Farol's voice before you cut it, talking to a ship |
| 5 Cais | Hold the pier | Fairer: 5 of the 8 deaths in the only complete run were here. More cover, guards arrive in groups with a pause |
| 6 Cais | Get on the boat | End on the sea at dawn, with a ship's lights at the horizon |

---

## 2. Carga Negra

Design, models and set pieces: [MISSION_2_ASSETS.md](MISSION_2_ASSETS.md). The time budget for its legs:

| Leg | Place | Minutes |
|---|---|---|
| 0 | Boarding boat | ½ |
| 1 | Container deck | 2 |
| 2 | Crew quarters | 1½ |
| 3 | Bridge | 1½ |
| 4 | Engine room | 2½ |
| 5 | Cargo hold | 1½ |
| 6 | Way out | 2 |

- **New enemy:** the rusher with a shotgun, in the crew quarters where the corridors are narrow. His `Breacher12_Shotgun` is yours
  after that.
- **New code:** the sweeping searchlight on the deck.
- **This mission sets the quality bar** for all others. Take the time for it.

---

## 3. Baía Brava

*You wake up on the sand with a pistol. They are already looking for you.*

**First picture:** white fog, a broken lifeboat, and lights moving in the distance. **Last picture:** from the top of the sea wall,
the bay filling up with water.

| Leg | Place | Objective | What makes it stick | Minutes |
|---|---|---|---|---|
| 0 | The wreck | Crawl out, find your pistol | Every few seconds the core pulses, and drops and gulls hang still for a moment | 1 |
| 1 | Low tide | Cross the beach unseen | Flashlight beams in the fog. You see the light long before the man | 2 |
| 2 | Fishing huts | Find three parts for the radio, in any order | Nobody home, a radio playing, dinner on the table | 1½ |
| 3 | Lifeguard tower | Call Base (hold E) | They hear the call too. From now on they know where you are | 1 |
| 4 | Back over the sand | Reach the sea wall before the water | The way you came is gone. Waves push you around | 1 |
| 5 | Sea wall stairs | Hold out until the pick-up | First dive with the time bubble, over the wall, in the middle of their fire | 2½ |
| 6 | Coast road | Get in the buggy | Sun breaks through | ½ |

- **Enemies (22):** searchers with flashlights (new), guards, and a radio man (new) who calls a second group unless you stop him.
- **Guns:** start with `Spectre45_Pistol`, take the `VK74_Rifle` from the first man you get.
- **New code:** collect objective, flashlight guards who start out searching, start gear per mission. The rising tide is `AFPSMissionWater`.
- **Use again:** `Tetrapod`, `Rocks_Cluster`, `Driftwood`, `FishingBoat_Beached`, `LifeguardTower`, `BeachKiosk`, `CrabPots`, `Buoy`,
  `BoatRope_Coil`, `Anchor_Rusty`, `DuneFence`, `Pier_Section`, `Seawall_Stairs`, `PalmTree`, `SandbagWall`, `StreetLamp`, `FieldRadioStation`
- **New models (40), the key ones:** `Coast_LifeboatWreck`, `Coast_TrawlerWreck` (hero: the landmark in the middle of the beach), `Coast_OutboardMotor`,
  `Coast_IceChest`, `Coast_NetPile`, `Coast_FlareGun`, `Coast_LighthouseLamp`, `Coast_Buggy`.
  Prompts and sizes: [MISSIONS_3_TO_5_ASSETS.md](MISSIONS_3_TO_5_ASSETS.md#mission-3-baía-brava)
- **Co-op thought:** the tide and the radio parts are shared. Works with two.

---

## 4. Ferro Velho

*Three things in this port keep the Companhia running. You decide which goes first.*

**First picture:** over the fence, cranes and stacked containers under a low grey sky. **Last picture:** black smoke over the port, and a
name on a screen: Tomé.

| Leg | Place | Objective | What makes it stick | Minutes |
|---|---|---|---|---|
| 0 | The fence | Get in | Through a drain, or over the scrap | 1 |
| 1 | Container maze | Reach the yard | A crane carries containers over your head and opens and closes the way | 2 |
| 2 | Fuel tanks | Place a charge | Quiet: one spark and everybody knows | 1½ |
| 3 | Crane | Take the controls (hold E) | You drop a container on their truck. It is now your bridge to the office | 1½ |
| 4 | Site office | Copy the server, hold out while it runs | Glass all around you | 1½ |
| 5 | The yard | Blow it up and get out | The sniper on the crane wakes up. You run from shadow to shadow | 1½ |
| 6 | Weighbridge | Get past the gate | The first heavy, between you and the street | 1½ |

Legs 2, 3 and 4 can be done in any order. What you did first changes the rest: power off, fire, or alarm.

- **Enemies (28):** guards, rushers, a sniper (new) with a visible beam, a heavy (new) at the gate.
- **Guns:** the sniper's `Falcon50_Sniper` is yours if you climb up to him.
- **New code:** objectives in any order, charges, a moving crane as a set piece.
- **Use again:** `Container20_Red`, `Forklift`, `CraneHook`, `StorageTank`, `Catwalk`, `Staircase_Steel`, `Scaffolding`, `Gate_BarbedWire`, `ChainLinkFence`,
  `JerseyBarrier`, `HazardBollard`, `Floodlight`, `IBeamStack`, `Pallet`, `Generator`, `ControlCabinet`, `Car_RustedHatchback`, `RuggedLaptop`, `C4Charge`, `TireStack`,
  and from mission two `Container20_Reefer`, `Container20_Tank`, `Deck_Searchlight`, `Deck_Bollards`
- **New models (40), the key ones:** `Port_SiteOffice`, `Port_TractorTruck`, `Port_ReachStacker` (hero), `Port_CarCrusher`, `Port_ScrapPile`, `Port_ScrapBale`, `Port_GrabClaw`,
  `Port_CraneCab`, `Port_ServerRack`, `Port_WeighBooth`, `Gear_WeldingMask`, `Gear_HeavyHelmet`.
  Prompts and sizes: [MISSIONS_3_TO_5_ASSETS.md](MISSIONS_3_TO_5_ASSETS.md#mission-4-ferro-velho)
- **Co-op thought:** splitting up over the three targets is the obvious thing to do. The alarm is shared.

---

## 5. Rocha Velha

*The favela from the first night. Now it is noon, and everybody is watching from behind the shutters.*

**First picture:** the square from mission one in hard sunlight, with laundry and music, and the burnt-out radio mast. **Last picture:** the van's
back doors closing on the hill.

| Leg | Place | Objective | What makes it stick | Minutes |
|---|---|---|---|---|
| 0 | Market street | Go up the hill | You know this street. It looks nothing like it did | 1 |
| 1 | The stairs | Reach the blue water tank | Straight up, with guards above you on the roofs | 1½ |
| 2 | The wrong house | Find Tomé | Open door, food on the stove, and a trap | 1 |
| 3 | The right house | Talk to Tomé | Quiet. He repairs the core, and you get the decoy | 1 |
| 4 | Rooftops | Bring Tomé across | Send the decoy one way, go the other way with him | 2½ |
| 5 | Football pitch | Cross the open ground | The helicopter hangs above you. Smoke, and its light searching through it | 1½ |
| 6 | Down the steps | Get him in the van | Running downhill, everything at once | 1 |

- **Enemies (24):** guards, rushers, radio men, and the helicopter (new), which you cannot shoot down here.
- **Tomé:** follows, ducks when there is shooting, waits when you tell him. If he is hit too often he goes down, and you have time to get him
  up again. He never blocks a door and never runs ahead.
- **Guns:** `Apex9_SMG`, good in the narrow streets.
- **New code:** companion, helicopter with a searchlight, smoke that blocks sight (`AFPSMissionSteam` does that already), daylight moods.
- **Use again:** the whole favela kit of mission one, `House_BrickSmall`, `House_TwoStory`, `WaterTank_Blue`, `SatelliteDish`, `ACUnit_Rusty`, `Clothesline`,
  `FoodStall`, `BeerCrates`, `PatioChair`, `GasCylinder_LPG`, `Motorcycle_Old`, `UtilityPole_Wires`, `Staircase_Concrete`, `RoofSheet_Rusty`, `SmokeGrenade`, `TransportHelicopter`
- **New models (40), the key ones:** `Favela_Van`, `Favela_CableCabin` (hero: an abandoned cable car station on the hill), `Favela_SoundSystem`, `Favela_MarketCrates`,
  `Favela_PoolTable`, `Favela_BarberChair`, `Favela_ArcadeCabinet`, `Favela_Barbecue`, `Gear_ShoulderBag`.
  Prompts and sizes: [MISSIONS_3_TO_5_ASSETS.md](MISSIONS_3_TO_5_ASSETS.md#mission-5-rocha-velha)
- **Co-op thought:** Tomé follows whoever called him last.

---

## 6. Pista 9

*No more sneaking. The second core leaves in ten minutes.*

**First picture:** from the ridge, a runway cut through the jungle, orange light, a plane with its engines starting. **Last picture:** the empty
cradle in the burning plane, and an old dam on the pilot's map.

| Leg | Place | Objective | What makes it stick | Minutes |
|---|---|---|---|---|
| 0 | The ridge | Mark the targets with the drone | You see the whole mission at once and plan it | 1 |
| 1 | Tree line | Break through | Trenches, sandbags and smoke between the trees | 2 |
| 2 | Fuel dump | Blow it up | The explosion takes out the runway lights. Night falls early | 1½ |
| 3 | Hangar | Find the flight plan | Fighting between crates and under the wings | 1½ |
| 4 | Runway | Stop the plane | It is rolling. Three ways: the engine, the tyres, or a truck in its path | 1 |
| 5 | Control tower | Hold out | From every side. You place the shields and mines yourself | 2½ |
| 6 | Helipad | Take the helicopter | The airstrip burning below you | ½ |

- **Enemies (34):** guards, rushers, snipers, heavies, and a grenadier (new) who throws you out of cover.
- **Guns:** free choice from the crates in leg 1. A fixed machine gun in the tower.
- **New code:** marking with the drone, stop-it-in-time objective, placing a `Claymore` and a `DeployableShield`.
- **Use again:** the jungle of mission one, the hangar shell, `MilitaryJeep`, `TransportHelicopter`, `HescoBarrier`, `SandbagWall`, `SandbagStack`, `JerseyBarrier`,
  `AirdropCrate`, `AmmoCrate`, `AmmoCan`, `WeaponCases`, `WeaponRack`, `JerryCan`, `OilDrum_Rusty`, `Generator`, `Floodlight`, `TacticalTable`, `Whiteboard_Map`, `ReconDrone`
- **New models (40), the key ones:** `Air_CargoPlane` (hero: ask Trellis for the body, build the wings from kit pieces), `Air_PropEngine`, `Air_TowerCab`, `Air_FuelTruck`,
  `Air_FuelBladder`, `Air_BaggageTug`, `Air_RunwayLight`, `Air_RadarDish`, `Air_MountedGun`.
  Prompts and sizes: [MISSIONS_6_TO_8_ASSETS.md](MISSIONS_6_TO_8_ASSETS.md#mission-6-pista-9)
- **Co-op thought:** marking with the drone and the three ways to stop the plane were made for two.

---

## 7. Câmara Zero

*The same corridor, twice. Once with the lights on.*

**First picture:** an elevator opens into black water. **Last picture:** daylight at the end of the spillway tunnel, and on the sea a platform with a
blue light.

You switch between **now** (dark, flooded, broken) and **then** (clean, lit, the day of the accident) at fixed places: the anchors. A door that is
jammed now is open then. A bridge that is there now has not fallen yet then.

| Leg | Place | Objective | What makes it stick | Minutes |
|---|---|---|---|---|
| 0 | Elevator | Go down | The lift stops too early | ½ |
| 1 | Lower level, now | Find the power | Knee-deep water, one torch, nobody | 1½ |
| 2 | Lower level, then | Cross the same rooms | Lights, music, guards who never saw the flood coming | 1½ |
| 3 | Archive | Open the vault | The code is on a board that burned long ago. Go and read it | 1½ |
| 4 | Frozen hall | Walk to the core | Time stands still: bullets, glass and fire hang in the air, and you walk between them. Then you touch it | 1½ |
| 5 | Turbine hall | Survive | Now and then change places every twenty seconds, and your cover with them | 2 |
| 6 | Spillway | Run | The dam gives way behind you | 1½ |

- **Enemies (20):** guards then, and echo soldiers (new) now, who send out their own decoy. From them you learn the phase-swap.
- **New code:** switching between two versions of a room. The tags `Show:` and `Remove:` and the room moods already do half of it. Plus the frozen
  hall as a set piece.
- **Fewest new rooms of all missions**, because you see each one twice. Put that time into the light.
- **Use again:** `ControlCabinet`, `Pipe_Valve`, `Generator`, `LoadoutLocker`, `CeilingLight`, `Catwalk`, `Staircase_Steel`, `StorageTank`, `ToolChest`, and from mission
  two `Hold_ContainmentPod`, `Hold_FermiCore`, `Hold_CoreCradle`, `Hold_LabTerminal`, `Hold_CryoUnit`, `Hold_HazmatSuit`, `Engine_GaugePanel`, `Engine_PipeManifold`,
  `Engine_BreakerSwitch`, `Ship_WatertightDoor`
- **New models (40), the key ones:** `Lab_RingSegment` (hero: one piece, placed in a circle around the core), `Lab_Turbine` (hero), `Lab_Console`, `Lab_SampleFridge`, `Lab_BlastDoor`,
  `Lab_WarningLamp`, `Lab_Desk`, `Lab_OfficeChair`, `Lab_RobotArm`, `Gear_LabHelmet`.
  Prompts and sizes: [MISSIONS_6_TO_8_ASSETS.md](MISSIONS_6_TO_8_ASSETS.md#mission-7-câmara-zero)
- **Co-op thought:** everybody switches together. The time of the level is one value on the server.

---

## 8. Maré Cheia

*It began at sea, at night. So it ends there.*

**First picture:** the platform on its legs in the lightning, seen from the same boat as in mission two. **Last picture:** sunrise on calm water.

| Leg | Place | Objective | What makes it stick | Minutes |
|---|---|---|---|---|
| 0 | The boat | Get on the ladder | Waves lift you six metres. Jump at the right moment | 1 |
| 1 | Lower deck | Go up | Quiet or loud, your choice, with everything you have | 2 |
| 2 | The pumps | Stop two pumps, in any order | Each one that stops makes the platform groan and lean | 2 |
| 3 | Helideck | Clear it | The helicopter from Rocha Velha. This time you can bring it down | 2 |
| 4 | Living quarters | Reach the core room | Power out, doors shut, echo soldiers in the dark | 1½ |
| 5 | Core room | Stop Farol | Time breaks up. You open a door and stand in the jungle, the ship, the favela | 2 |
| 6 | The choice | Sink the core, or take it with you | Run over a platform that falls apart, and jump | 1½ |

- **Two endings** of half a minute each, from the last choice: the sea closes over the blue light, or the light is in your bag as the sun comes up.
- **Enemies (34):** all kinds, in new combinations. No new ones.
- **New code:** nothing large. The tilting comes from `AFPSMissionShipMotion`, the water from `AFPSMissionWater`. The rooms from earlier missions are small copies,
  built by their own scripts.
- **Use again:** `Catwalk`, `Staircase_Steel`, `StorageTank`, `Pipe_Valve`, `Generator`, `CraneHook`, `Scaffolding`, `Container20_Red`, `Floodlight`, `TransportHelicopter`,
  and from mission two `Boat_BoardingRIB`, `Ship_WatertightDoor`, `Ship_BulkheadLight`, `Ship_AlarmBeacon`, `Ship_PAHorn`, `Deck_Crane`, `Engine_ControlDesk`, `Engine_ValveWheel`,
  `Escape_Lifeboat`, `Hold_FermiCore`
- **New models (40), the key ones:** `Rig_CoreRing` (hero), `Rig_DrillFloor` (hero), `Rig_LegNode` (one joint, used everywhere), `Rig_MudPump`, `Rig_PressureVessel`, `Rig_ControlDesk`, `Rig_FlareTip`,
  `Rig_SuitLocker`, `Gear_SquadHelmet`.
  Prompts and sizes: [MISSIONS_6_TO_8_ASSETS.md](MISSIONS_6_TO_8_ASSETS.md#mission-8-maré-cheia)
- **Co-op thought:** the last choice counts once. Both have to agree.

---

## If eight is not enough

Cheap extras, only after the campaign is finished:

- **Training** on `L_Range` before mission one: five minutes to learn the keys. Most of it exists.
- **Night version** of a finished mission: other mood, other guards, same level.
- **Time trial** per mission with the best time on the mission page.
