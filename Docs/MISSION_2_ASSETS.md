# Mission two: CARGA NEGRA, asset list for Trellis

60 new models in three waves. The prompts are in `Scripts/Trellis/prompts.py` (batch `09_CargoShip`) and the sizes in
`asset_specs.py`. **57 of the 60 are made** and imported into `Content/NobleFermi/Generated/09_CargoShip`. Still missing:
`Deck_MooringWinch`, `Engine_Turbocharger` and `Crew_Accordion` (in `asset_specs.PLANNED`). Some came out different from the prompt:
`Container20_Tank` is a small steel box container, `Container20_Reefer` is half as long as a real one, `Deck_LifeRaft` is an open raft
and `Escape_LifeVest` is a raincoat.

The level is `L_Mission_CargaNegra`, built by `Scripts/Mission/create_carga_negra.py`. It has ten legs instead of seven: the valve
and the breaker each have their own, and so do the stairwell on the way back and the lifeboat.

## The mission

Mission one ends with you boarding a boat at dawn. Mission two picks up the next night: that radio in the favela was
guiding a freighter, and it is now 40 km offshore in a storm. Board it, stop it, and find out what it carries.

Mission one is one long walk outdoors. Mission two should beat it on four points:

- **Inside and outside.** Rain and wind on deck, then a steel door shuts and you hear only the engine and your steps.
- **Everything moves.** Lamps, coats and life rings swing with the roll of the ship, mugs slide, water comes over the rail.
- **You change the ship.** Stop it and the alarm starts. Open the valve and the engine room fills with steam. Pull the
  breaker and you fight in the dark with night vision. Take the core and the ship starts to sink.
- **You go back through rooms you know**, now tilted, flooded and lit red.

| Leg | Place | Objective | What makes it stick |
|---|---|---|---|
| 0 | Boarding boat | Get on board | The black hull rises over you in a lightning flash |
| 1 | Container deck | Reach the crew quarters unseen | A searchlight sweeps between the containers |
| 2 | Crew quarters | Go up to the bridge | Silence, a TV with static, food still warm |
| 3 | Bridge | Stop the ship (hold E) | The storm through the windows; the alarm starts here |
| 4 | Engine room | Open the valve, pull the breaker | The main engine fills the room; then steam, then dark |
| 5 | Cargo hold | Take the core | The containment pod, cyan light in cold fog |
| 6 | Way out | Reach the lifeboat, hold out, launch | The same corridors tilted and flooded; you drop off the stern |

## Wave 1: needed to play it (23)

Every room, every objective and the cover you fight from.

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Boat_BoardingRIB` | big, L 750 cm | 0 | You start in it, slamming against the hull |
| `Ship_WatertightDoor` | prop, H 190 cm | 0-6 | Closes off every compartment; swings open on an event |
| `Ship_BulkheadLight` | prop, M 28 cm | 0-6 | The light source in every corridor: warm, dead or flickering |
| `Ship_AlarmBeacon` | prop, H 22 cm | 4-6 | Spins red once the alarm goes off |
| `Deck_Searchlight` | prop, H 95 cm | 1 | Sweeps the deck; step into the beam and the guards know |
| `Deck_MooringWinch` | prop, M 260 cm | 1 | Chest-high cover on the open deck |
| `Deck_Bollards` | prop, H 75 cm | 1 | Low cover along the rail |
| `Container20_Reefer` | big, L 606 cm | 1, 5 | Breaks up the red containers; the unit end hums and glows |
| `Crew_BunkBed` | prop, H 180 cm | 2 | Makes a steel box read as a cabin; hide behind it |
| `Crew_MessTable` | prop, M 200 cm | 2 | Centre of the mess room fight |
| `Bridge_Helm` | prop, H 120 cm | 3 | GOAL: stop the ship (hold E) |
| `Bridge_Console` | prop, M 240 cm | 3 | Cover under the bridge windows |
| `Bridge_Radar` | prop, H 135 cm | 3 | Green sweep lights the dark bridge |
| `Engine_MainDiesel` | big, L 750 cm | 4 | HERO: fills the engine room, you fight around it |
| `Engine_ControlDesk` | prop, M 200 cm | 4 | Cover facing the engine |
| `Engine_Boiler` | big, L 380 cm | 4 | Splits the room in two flanks |
| `Engine_ValveWheel` | prop, M 45 cm | 4 | GOAL: turns while you hold E and steam fills the room |
| `Engine_BreakerSwitch` | prop, H 60 cm | 4 | Kills the lights: night vision and heat take over |
| `Hold_WoodCrate` | prop, M 180 cm | 5 | Stackable cover; built once, placed everywhere |
| `Hold_ContainmentPod` | big, H 320 cm | 5 | HERO: what the ship was really carrying |
| `Hold_FermiCore` | prop, M 60 cm | 5 | GOAL: the thing you take with you |
| `Hold_CoreCradle` | prop, H 120 cm | 5 | Holds the core; sits empty after you take it |
| `Escape_Lifeboat` | big, L 850 cm | 6 | HERO: the way out, dropped off the stern |

## Wave 2: turns rooms into places (28)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Container20_Tank` | big, L 606 cm | 1 | A round silhouette between the boxes |
| `Deck_Crane` | big, H 1400 cm | 1 | Looms over the deck in each lightning flash |
| `Deck_RadarBar` | prop, M 240 cm | 1, 3 | Turns above the bridge |
| `Deck_SatDome` | prop, H 170 cm | 1, 3 | Roofline of the bridge |
| `Deck_VentCowl` | prop, H 190 cm | 1 | Row along the deck; light and steam come out |
| `Deck_LifeRaft` | prop, M 140 cm | 1, 6 | White barrel by the rail |
| `Ship_LifeRing` | prop, M 75 cm | 1, 6 | Swings on the wall with the ship's roll |
| `Ship_Extinguisher` | prop, H 60 cm | 2-5 | Shoot it: a white cloud that blinds |
| `Ship_HoseReel` | prop, H 80 cm | 2, 4 | Corridor wall, every ship has them |
| `Ship_Porthole` | prop, M 50 cm | 2, 3 | Lightning flashes through it |
| `Ship_PAHorn` | prop, M 35 cm | 1-6 | The alarm and the captain's voice come from here |
| `Ship_DeckHatch` | prop, M 95 cm | 1, 4 | Way down into the engine room |
| `Crew_Stove` | prop, H 110 cm | 2 | Galley; a pot still on the fire |
| `Crew_Fridge` | prop, H 190 cm | 2 | Tall cover in the galley |
| `Crew_CRTTV` | prop, M 55 cm | 2 | Static is the only light in the mess |
| `Crew_Oilskin` | prop, H 110 cm | 2 | Row of coats that all lean with the roll |
| `Bridge_Telegraph` | prop, H 115 cm | 3 | Rings to FULL ASTERN when you stop the ship |
| `Bridge_CaptainChair` | prop, H 140 cm | 3 | Spins when somebody is shot out of it |
| `Bridge_ChartTable` | prop, M 150 cm | 3 | The map shows where the cargo was going |
| `Engine_PipeManifold` | prop, M 180 cm | 4 | Pipe ends and corners meet here |
| `Engine_FuelPump` | prop, M 120 cm | 4 | Low cover that is on fire later |
| `Engine_GaugePanel` | prop, M 90 cm | 4 | Needles in the red after the sabotage |
| `Engine_Turbocharger` | prop, M 170 cm | 4 | Glows in heat vision |
| `Hold_LabTerminal` | prop, H 130 cm | 5 | Opens the pod; a log to read |
| `Hold_CryoUnit` | prop, H 210 cm | 5 | Breathes cold fog over the floor |
| `Hold_CoveredCar` | big, L 440 cm | 5 | Smuggled car as cover |
| `Hold_CoffeeSack` | prop, M 75 cm | 5 | Stacked by the layout script into walls that leak beans |
| `Escape_LifeVest` | prop, M 55 cm | 6 | Floats in the rising water |

## Wave 3: the crew's story (9)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Crew_WallShrine` | prop, H 60 cm | 2 | Candles still burning in an empty cabin |
| `Crew_CoffeePot` | prop, H 22 cm | 2, 3 | Slides across the table with the roll |
| `Crew_DuffelBag` | prop, M 80 cm | 2 | Someone was packing to leave |
| `Crew_Accordion` | prop, M 45 cm | 2 | On a bunk; the radio plays the same tune |
| `Bridge_VHFRadio` | prop, M 30 cm | 3 | A voice answers when you get close |
| `Engine_ShaftBearing` | prop, H 130 cm | 4 | The spinning shaft runs through it |
| `Hold_HazmatSuit` | prop, H 180 cm | 5 | Hanging in a row: they knew it was dangerous |
| `Gear_WatchCap` | held, L 25 cm | 1-6 | Deck crew guards |
| `Gear_HardHat` | held, L 29 cm | 4 | Engine room guards |

## Already imported, use again

- **Deck:** Container20_Red, CraneHook, BoatRope_Coil, Anchor_Rusty, Floodlight, CrabPots, Buoy
- **Crew:** LoadoutLocker, TrashBags, BeerCrates, FoldingChair, CeilingLight (as the swinging lamp)
- **Engine room:** Generator, Pipe_Valve, ControlCabinet, StorageTank, OilDrum_Rusty, Workbench, ToolChest, Staircase_Steel,
  Catwalk, GasCylinder_LPG, JerryCan
- **Hold:** Forklift, Pallet, AmmoCrate, WeaponCases, AirdropCrate, RuggedLaptop, MilitaryJeep
- **Guards:** all the fitted wearables. GasMask suits the hold crew.

## Do not ask Trellis for these

Long, hollow, thin or repeating shapes come out wrong or time out (Container_Open, Container40_Blue). The mission scripts
already build this sort of thing as meshes and instanced boxes:

- hull, deck, walls, floors, door frames, window frames and the bridge roof
- railings, ladders, cable trays, straight pipes, chains and lashing rods
- the inside of an open container, the lifeboat ramp and the propeller shaft
- signs and labels: the image model writes nonsense, so put text on in Unreal

Rain already exists in the game: `AFPSWeatherManager` has a North Sea storm setting.

## Code the mission needs besides assets

Built, for any mission level (`FPSMissionSetPieces.h`; place them from a map script with `Scripts/Mission/level_kit.py`).
They react to mission events, work for more than one player (section 7 of the roadmap), and are all used in the small test ship `L_Mission_SetPieces`
(`Scripts/Mission/create_set_piece_test.py`).

| Piece | What it does |
|---|---|
| `AFPSMissionRoom` | Light, fog and sound per room instead of along X, and a new look on an event (lights out, alarm) |
| `AFPSMissionDoor` | Opens with E, by a guard or on an event; stops sight and bullets; keeps the storm out. Guards walk from room to room through them |
| `AFPSMissionSteam` | Fills a room; neither you nor the guards see through it |
| `AFPSMissionWater` | Rises on an event, slows you down, lifts what is tagged `Floats` |
| `AFPSMissionSound` | An engine, alarm or leak at a spot, muffled by walls |
| `AFPSMissionShipMotion` | Rolls the sea, the camera and what is tagged `Sway` or `Slides`, and can make the ship list. The floor stays level |
| `AFPSMissionSearchlight` | Sweeps a beam; a player who stays in it is called out, first to look, then to fight. Cover and steam stop it |
| `AFPSMissionAtmosphere` | Also rain, lightning with thunder, failing tubes, alarm lights and turning beacons |

The sounds come from `Scripts/Mission/make_storm_audio.py`. The rolling camera has its own switch in the settings.

The rusher with a shotgun is `rusher=True` on a guard in `level_kit.py`. Still to do: extinguishers that go off when shot, the three things to
find, radio lines, and caps and hard hats for the crew.

## Generate it

Wave 1 runs on Ultra (30k faces, 4K textures). Waves 2 and 3 run on High (20k, 2K), because the import keeps at most 2K.
The server does one model at a time. The last 115 Ultra models took 7 minutes each on average, so count on about
3 hours for wave 1 and 7 hours for everything. Expect roughly 750 MB to download for wave 1 and 400 MB for the rest.

```powershell
python -I Scripts\Trellis\studio.py submit --list m2-wave1
python -I -u Scripts\Trellis\studio.py fetch --wait --name m2-wave1
python -I Scripts\Trellis\sort_packs.py SourceArt\Trellis --merge SourceArt\Trellis\_downloads\m2-wave1
python -I Scripts\Trellis\studio.py submit --list m2-wave2 m2-wave3 --quality High
```

Do not use `submit --missing` in between: after the first `--merge` it also counts waves 2 and 3 as missing.

**Check every model before it goes in** (`render_views.py`, then `sheet.py`). Then move its row from `PLANNED` to a
`spec()` line with the facing the render shows, and run `clean_assets.py` and `import_assets.py` as usual.

Most likely to need a second try, and what to do then:

| Asset | Risk | Fallback |
|---|---|---|
| `Engine_MainDiesel` | Many parts, may time out | Ask for "one cylinder section" and place six in a row |
| `Deck_Crane` | Boom comes out short or bent | Keep the pedestal and cab, build the boom from boxes |
| `Container20_Tank` | Thin frame breaks up | Ask for the tank only, build the frame from boxes |
| `Crew_MessTable` | Four loose stools | Ask for the table only, generate one stool |
| `Hold_HazmatSuit`, `Crew_Oilskin` | A person inside, or cloth with holes | Leave out; neither is needed to play |
| `Hold_CoreCradle` | Comes with a sphere in it | Use it as one piece and swap it for an empty one on pickup |
