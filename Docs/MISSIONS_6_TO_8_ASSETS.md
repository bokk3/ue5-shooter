# Missions six to eight: asset list for Trellis

120 new models, 40 for each mission: Pista 9, Câmara Zero, Maré Cheia ([the missions](CAMPAIGN_MISSIONS.md),
[missions three to five](MISSIONS_3_TO_5_ASSETS.md)). **This is a proposal: nothing has been sent to the Asset Studio.** The owner approves the list first.

The owner asked for at least 40 unique models per mission, so that the missions after number eight can mix them. So wave 3 holds
things that fit in many places, not only in this mission. Anything may be used in another mission.

The prompts are in `Scripts/Trellis/prompts.py`, the sizes in `asset_specs.PLANNED`.

| Mission | Batch folder | Wave 1 | Wave 2 | Wave 3 | Server time | Download |
|---|---|---|---|---|---|---|
| 6 Pista 9 | `13_JungleAirstrip` | 13 | 16 | 11 | 6 to 8 hours | 1.1 GB |
| 7 Câmara Zero | `14_DamLab` | 14 | 16 | 10 | 6 to 8 hours | 1.1 GB |
| 8 Maré Cheia | `15_OilRig` | 13 | 16 | 11 | 6 to 8 hours | 1.1 GB |
| **Total** | | **40** | **48** | **32** | **18 to 24 hours** | **3.3 GB** |

The estimate uses the first wave of mission two, on Ultra: 8.6 minutes and 27 MB per model on average. It leaves room for about four
models per mission that run into the 30-minute limit. Imported into Unreal they take about the same space again.

## Decide before sending

1. **`Air_CargoPlane` is only the body.** Wings, tail and propellers are kit parts, as the mission page already says.
2. **Rooms you fight in are kit parts:** the control tower, the lift, the living quarters. `Air_TowerCab`, `Lab_LiftCabin` and
   `Rig_QuartersModule` are for the outside.
3. **Now and then in mission seven.** The console and the desk come as a clean and a ruined model. The two are made separately, so they
   match in size but not in every detail. The rest gets its "now" look from water, dirt and light in Unreal.
4. **Two weapons are in the list:** `Air_MountedGun` and `Air_GrenadeLauncher`. They are models only; using them needs code.
5. **Missions six to eight are still a proposal.** If the story changes, hold back wave 1 of that mission; waves 2 and 3 stay useful.

## Mission 6: Pista 9

### Wave 1: needed to play it (13)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Air_CargoPlane` | big, L 2400 cm | 3, 4 | HERO: the body of the plane; wings, tail and propellers are kit parts |
| `Air_PropEngine` | big, L 420 cm | 3, 4 | GOAL: one of the three ways to stop the plane |
| `Air_PlaneWheel` | prop, H 135 cm | 4 | GOAL: the second way, shoot the tyres |
| `Air_ArmyTruck` | big, L 760 cm | 1, 4 | GOAL: the third way, a truck in its path |
| `Air_TowerCab` | big, H 420 cm | 5 | The top of the control tower from outside; the room you defend is kit parts |
| `Air_TowerConsole` | prop, M 230 cm | 5 | Cover under the windows |
| `Air_FuelTruck` | big, L 700 cm | 2 | GOAL: what blows up best |
| `Air_FuelBladder` | prop, M 420 cm | 2 | Bursts and spreads the fire |
| `Air_LogBunker` | big, L 460 cm | 1 | Trench end: go around it |
| `Air_MountedGun` | prop, H 140 cm | 5 | The fixed gun in the tower |
| `Air_GrenadeLauncher` | held, L 76 cm | 1-5 | The grenadier's weapon, yours if you get it |
| `Gear_GrenadierVest` | held, H 50 cm | 1-5 | Tells you who throws you out of cover |
| `Air_MapCase` | prop, M 42 cm | 3 | GOAL: the flight plan |

### Wave 2: turns it into a place (16)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Air_BaggageTug` | big, L 320 cm | 3, 4 | Small cover that can drive |
| `Air_RunwayLight` | prop, H 35 cm | 2, 4 | Go out one after the other |
| `Air_RadarDish` | prop, H 320 cm | 1, 5 | Turns on the hill |
| `Air_LightPlane` | big, L 780 cm | 3 | In the hangar: fight under its wings |
| `Air_CrashedPlane` | big, L 950 cm | 1 | They did not all make it. A find |
| `Air_GiantTree` | big, H 1500 cm | 0, 1 | The tree line |
| `Air_MossLog` | prop, L 520 cm | 1 | Long low cover between the trees |
| `Air_MossRock` | prop, M 280 cm | 0, 1 | Natural cover on the ridge |
| `Air_TermiteMound` | prop, H 175 cm | 0, 1 | A man-high pillar of red earth |
| `Air_CargoPod` | prop, M 205 cm | 3, 4 | Cover that belongs to a plane |
| `Air_NettedCargo` | prop, M 270 cm | 3, 4 | Waiting to be loaded |
| `Air_GroundPower` | prop, M 250 cm | 3 | Hums until you cut it |
| `Air_BoardingStairs` | big, H 310 cm | 3, 4 | A way up on the plane |
| `Air_Compressor` | prop, M 160 cm | 3 | Low cover in the hangar |
| `Air_FieldTent` | big, L 520 cm | 1 | The camp at the tree line |
| `Air_DrumPump` | prop, H 135 cm | 2 | Drips on the ground |

### Wave 3: details and variety (11)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Air_FireCart` | prop, H 135 cm | 3, 5 | Shoot it: a white cloud |
| `Air_WheelChock` | prop, M 45 cm | 3, 4 | Under the wheels of the light plane |
| `Air_PilotSeat` | prop, H 125 cm | 3 | Taken out for repair |
| `Air_FlarePot` | prop, H 28 cm | 2, 4 | Small fires along the runway after the lights go |
| `Air_ParachutePack` | prop, M 60 cm | 3 | On the bench in the hangar |
| `Air_Binoculars` | prop, M 20 cm | 0, 5 | Left on the ledge where you start |
| `Air_Mortar` | prop, H 120 cm | 1 | Aimed at the ridge; nobody reaches it in time |
| `Air_FieldPot` | prop, H 75 cm | 1 | Coffee for twenty |
| `Air_GiantFern` | prop, H 130 cm | 0, 1 | Undergrowth |
| `Gear_FlightHelmet` | held, L 30 cm | 3, 4 | The pilots |
| `Gear_FaceWrap` | held, H 32 cm | 1-5 | The men at the airstrip |

## Mission 7: Câmara Zero

### Wave 1: needed to play it (14)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Lab_RingSegment` | big, M 340 cm | 4, 5 | HERO: one piece, placed in a circle around the core |
| `Lab_Turbine` | big, H 520 cm | 5 | HERO: fills the hall |
| `Lab_GeneratorDrum` | big, M 640 cm | 5 | The round islands you fight between |
| `Lab_Console` | prop, M 230 cm | 1-5 | Then: the clean one |
| `Lab_ConsoleRuined` | prop, M 230 cm | 1-5 | Now: the same one after the flood |
| `Lab_BlastDoor` | big, H 280 cm | 1-4 | Jammed now, open then |
| `Lab_VaultDoor` | big, M 250 cm | 3 | GOAL: opens with the code |
| `Lab_KeypadLock` | prop, H 26 cm | 3 | Where you enter the code |
| `Lab_CodeBoard` | prop, M 230 cm | 3 | The code is written on it, then |
| `Lab_ArchiveShelf` | prop, H 215 cm | 3 | Rows to sneak between |
| `Lab_LiftCabin` | big, H 270 cm | 0 | The lift that stops too early, from outside |
| `Lab_BrokenSlab` | prop, M 330 cm | 1, 5 | Now: cover that was the ceiling then |
| `Lab_WarningLamp` | prop, H 30 cm | 2-6 | Turns when the accident begins |
| `Gear_LabHelmet` | held, L 30 cm | 2, 4 | The guards of then |

### Wave 2: turns it into a place (16)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Lab_SampleFridge` | prop, H 200 cm | 2, 4 | Its light is the only clean thing now |
| `Lab_Desk` | prop, M 170 cm | 2, 3 | Then: neat |
| `Lab_DeskRuined` | prop, M 170 cm | 1, 3 | Now: collapsed on one side |
| `Lab_OfficeChair` | prop, H 95 cm | 2, 3 | Floats now, rolls then |
| `Lab_RobotArm` | prop, H 210 cm | 4 | Hangs still in the frozen hall |
| `Lab_PipeBend` | big, M 520 cm | 5, 6 | Where the water comes in |
| `Lab_TapeComputer` | prop, H 188 cm | 2, 3 | Reels turn then, stand still now |
| `Lab_BatteryCabinet` | prop, H 180 cm | 1 | GOAL: where you bring back the power |
| `Lab_FumeCabinet` | prop, H 235 cm | 2, 4 | Tall cover with a glow in it |
| `Lab_GloveBox` | prop, M 160 cm | 2, 4 | Something moved in there |
| `Lab_DeconBooth` | big, H 235 cm | 2, 4 | Cleans you, then |
| `Lab_SpecimenTank` | prop, H 225 cm | 1, 4 | Murky now, clear then |
| `Lab_LaserEmitter` | prop, H 175 cm | 4 | Its beam hangs in the air |
| `Lab_MagnetCoil` | prop, M 210 cm | 4, 5 | Cover around the core |
| `Lab_Centrifuge` | prop, H 98 cm | 2 | Still spinning |
| `Lab_LockerRuined` | prop, H 185 cm | 1 | Now: what the water left of the changing room |

### Wave 3: details and variety (10)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Lab_Microscope` | prop, H 42 cm | 2 | On a bench |
| `Lab_DeskLamp` | prop, H 42 cm | 2, 3 | The light over the code |
| `Lab_RotaryPhone` | prop, M 25 cm | 2, 3 | Rings then. Pick it up |
| `Lab_TapeRecorder` | prop, M 46 cm | 2, 3 | A find: the last recording |
| `Lab_FileBundle` | prop, M 36 cm | 3 | Wet paper now |
| `Lab_WaterCooler` | prop, H 130 cm | 2 | Bubbles when the ground shakes |
| `Lab_WallClock` | prop, M 42 cm | 1-5 | Stopped now, at the minute it happened |
| `Lab_GeigerCounter` | prop, M 28 cm | 1, 4 | Ticks near the core |
| `Lab_FilmProjector` | prop, M 52 cm | 3 | Shows what they were proud of |
| `Gear_EchoMask` | held, H 27 cm | 1, 5 | The echo soldiers of now |

## Mission 8: Maré Cheia

### Wave 1: needed to play it (13)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Rig_CoreRing` | big, H 520 cm | 5, 6 | HERO: the machine around the second core |
| `Rig_DrillFloor` | big, M 900 cm | 1, 2 | HERO: the middle of the platform; the tower above it is kit parts |
| `Rig_LegNode` | prop, M 340 cm | 0-6 | One joint, used everywhere on the legs |
| `Rig_MudPump` | big, L 480 cm | 2 | GOAL: stop two of these |
| `Rig_StopLever` | prop, H 75 cm | 2 | GOAL: hold E to stop a pump |
| `Rig_ControlDesk` | prop, M 260 cm | 4, 5 | Farol's side of the radio |
| `Rig_RadioTransmitter` | prop, H 200 cm | 5 | The voice from mission one comes from here |
| `Rig_CorePedestal` | prop, M 260 cm | 6 | GOAL: sink it or take it |
| `Rig_BlowoutPreventer` | big, H 440 cm | 1, 2 | A pillar of steel to fight around |
| `Rig_QuartersModule` | big, L 900 cm | 1, 4 | Stack of three makes the living quarters from outside |
| `Rig_BlastWall` | prop, H 290 cm | 1-4 | The wall on every deck |
| `Rig_PipeBundle` | prop, L 620 cm | 1, 2 | Long cover; rolls when the platform leans |
| `Rig_HeliFuelUnit` | prop, M 220 cm | 3 | Explodes: do not stand next to it |

### Wave 2: turns it into a place (16)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Rig_PressureVessel` | big, L 560 cm | 1, 2 | Splits the pump deck in two |
| `Rig_FlareTip` | prop, H 320 cm | 1-6 | The flame you see from the boat |
| `Rig_SuitLocker` | prop, H 200 cm | 4 | Coats and somebody behind them |
| `Gear_SquadHelmet` | held, L 30 cm | 1-5 | Farol's own men |
| `Rig_MudTank` | big, L 540 cm | 2 | High ground in the pump room |
| `Rig_ShaleShaker` | prop, M 310 cm | 2 | Shakes until you stop the pump |
| `Rig_GasCompressor` | big, M 380 cm | 2 | Hot: shows up in heat vision |
| `Rig_FanUnit` | prop, M 260 cm | 1, 3 | Blows the rain sideways |
| `Rig_DivingBell` | prop, H 270 cm | 1 | A find: who went down, and for what |
| `Rig_UnderwaterRobot` | prop, M 210 cm | 1 | Still wet |
| `Rig_FluidTote` | prop, H 118 cm | 1, 2 | Leaks when hit |
| `Rig_FireCannon` | prop, H 130 cm | 3 | Sprays the deck once the alarm goes |
| `Rig_CanteenCounter` | prop, M 300 cm | 4 | The only long cover in the canteen |
| `Rig_SatelliteDish` | prop, H 310 cm | 1, 5 | Where the signal goes |
| `Rig_TurbineModule` | big, L 620 cm | 1, 2 | Screams, then goes quiet |
| `Rig_HoseDrum` | prop, M 220 cm | 1, 3 | Round cover |

### Wave 3: details and variety (11)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Rig_DrillBit` | prop, H 48 cm | 1, 2 | On a stand, polished |
| `Rig_PipeWrench` | prop, M 92 cm | 2 | Jammed in a door. Somebody tried |
| `Rig_EmergencyPhone` | prop, H 62 cm | 1, 4 | Farol calls you on it |
| `Rig_BasketStretcher` | prop, M 215 cm | 4 | Used |
| `Rig_ExerciseBike` | prop, H 125 cm | 4 | Its wheel still turns |
| `Rig_BrassLighthouse` | prop, H 32 cm | 5 | A find: on Farol's desk |
| `Rig_FarolChair` | prop, H 135 cm | 5 | Empty when you come in |
| `Rig_NavLantern` | prop, H 48 cm | 0-3 | The light at every corner of the platform |
| `Rig_MusselCluster` | prop, M 130 cm | 0 | Covers the legs at the waterline |
| `Gear_OffshoreHelmet` | held, L 31 cm | 1, 2 | The crew |
| `Gear_Rebreather` | held, M 48 cm | 0, 6 | What you came up the ladder with |

Where a leg or a role is not in [CAMPAIGN_MISSIONS.md](CAMPAIGN_MISSIONS.md), it is a suggestion.

## Most likely to need a second try

| Asset | Risk | Fallback |
|---|---|---|
| `Air_CargoPlane` | Comes with wings, or too short | Build the body from kit parts, use `Air_CrashedPlane` as a wreck |
| `Air_MountedGun`, `Air_Mortar` | Thin legs and barrel | Ask again with "on a solid steel block" |
| `Air_LightPlane` | Wings bend or come out short | Ask for the body only, wings from kit parts |
| `Air_GiantFern` | Leaves melt together | Leave out; the jungle of mission one has plants |
| `Lab_ArchiveShelf` | Many boxes, may time out | A closed `Port_FilingCabinet` in rows |
| `Lab_RobotArm` | Joints come loose | Ask for it folded flat |
| `Rig_CoreRing`, `Lab_RingSegment` | Ring comes out as a disc, or the arc as a full circle | Place whatever piece is good in a circle |
| `Rig_DrillFloor` | Many parts, may time out | Ask for the turntable only, build the block from kit parts |
| `Rig_PipeBundle`, `Rig_MusselCluster` | Repeating small shapes, may time out | Pipes from kit parts; leave the mussels out |
| `Rig_FluidTote`, `Rig_ExerciseBike` | Thin cage or frame | Leave out |
| `Gear_EchoMask`, `Gear_FaceWrap`, `Gear_FlightHelmet` | A head inside | Ask again with "empty, seen from the front" |

## Generate it, after approval

One wave at a time: the server takes 25 models per batch at most. Finish the mission before it first, because `fetch --wait` waits for
everything in the queue.

```powershell
python -I Scripts\Trellis\studio.py submit --list m6-wave1
python -I -u Scripts\Trellis\studio.py fetch --wait --name m6-wave1
python -I Scripts\Trellis\sort_packs.py SourceArt\Trellis --merge SourceArt\Trellis\_downloads\m6-wave1
```

**Do not use `submit --missing`.** After the next `--merge` it counts every model on this page as missing and would send them all.

Then check, add a `spec()` line and import, as in [Scripts/Trellis](../Scripts/Trellis/README.md). No prompt asks for text or logos:
signs and labels are put on in Unreal.
