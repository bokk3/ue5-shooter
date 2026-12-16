# Missions three to five: asset list for Trellis

120 new models, 40 for each mission: Baía Brava, Ferro Velho, Rocha Velha ([the missions](CAMPAIGN_MISSIONS.md),
[missions six to eight](MISSIONS_6_TO_8_ASSETS.md)). **This is a proposal: nothing has been sent to the Asset Studio.** The owner approves the list first.

The owner asked for at least 40 unique models per mission, so that the missions after number eight can mix them. So wave 3 holds
things that fit in many places, not only in this mission. Anything may be used in another mission.

The prompts are in `Scripts/Trellis/prompts.py`, the sizes in `asset_specs.PLANNED`.

| Mission | Batch folder | Wave 1 | Wave 2 | Wave 3 | Server time | Download |
|---|---|---|---|---|---|---|
| 3 Baía Brava | `10_WildCoast` | 13 | 18 | 9 | 6 to 8 hours | 1.1 GB |
| 4 Ferro Velho | `11_ContainerPort` | 13 | 18 | 9 | 6 to 8 hours | 1.1 GB |
| 5 Rocha Velha | `12_FavelaHill` | 11 | 18 | 11 | 6 to 8 hours | 1.1 GB |
| **Total** | | **37** | **54** | **29** | **18 to 24 hours** | **3.3 GB** |

The estimate uses the first wave of mission two, on Ultra: 8.6 minutes and 27 MB per model on average. It leaves room for about four
models per mission that run into the 30-minute limit. Imported into Unreal they take about the same space again.

## Decide before sending

1. **`Port_SiteOffice`: build the office you fight in from kit parts.** In leg 4 you stand inside it with glass all around, and
   Trellis makes one closed block. This model is for the offices next to it that you cannot enter.
2. **`Port_ScrapPile`: a loose heap is the biggest risk in the list.** The prompt asks for one solid mound. If it fails, stack
   `Port_ScrapBale`, `Port_CrushedCar` and `Port_CarStack`; that may look better anyway.
3. **`Favela_CableCabin` is only the cabin.** The station around it, the cable and the pylon are long and hollow, so they come
   from kit parts. No leg of the mission names this place yet: the end of the rooftops (leg 4) is a good spot.
4. **The three radio parts of mission three have no model of their own.** They are hidden in `Coast_OutboardMotor` (ignition coil),
   `Coast_IceChest` (battery) and `Coast_LighthouseLamp` (copper wire).
5. **Every building and vehicle is closed.** Rooms you can enter stay kit parts.

## Mission 3: Baía Brava

### Wave 1: needed to play it (13)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Coast_LifeboatWreck` | big, L 850 cm | 0 | First picture: the lifeboat of mission two, broken. The hull is closed, you start beside it |
| `Coast_TrawlerWreck` | big, L 1800 cm | 1, 4 | HERO: the landmark in the fog, and the largest cover on the beach |
| `Coast_OutboardMotor` | prop, H 130 cm | 2 | Radio part 1: the ignition coil (hold E) |
| `Coast_IceChest` | prop, M 110 cm | 1, 2 | Radio part 2: the battery is kept dry in it. Elsewhere low cover |
| `Coast_LighthouseLamp` | prop, H 130 cm | 2 | Radio part 3: copper wire. Also a first hint at Farol, the lighthouse |
| `Coast_Buggy` | big, L 340 cm | 6 | GOAL: the way out |
| `Gear_ManpackRadio` | held, H 45 cm | 1-5 | The radio man (new enemy) carries it: stop him first |
| `Coast_PatrolTruck` | big, L 500 cm | 3, 5 | Brings the second group down the coast road |
| `Coast_FishingHut` | big, H 340 cm | 2 | Closed huts around the ones you can enter |
| `Coast_RowBoat` | big, L 380 cm | 1, 2 | Upside down on the sand: crawl-height cover |
| `Coast_SeaRock` | prop, H 260 cm | 1, 4 | Tall rock that stays dry longest |
| `Coast_RockSlab` | prop, M 320 cm | 1, 4 | Low rock to lie behind |
| `Coast_Bunker` | big, L 520 cm | 1, 5 | Old gun post: the strongest cover below the wall |

### Wave 2: turns it into a place (18)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Coast_NetPile` | prop, M 180 cm | 1, 2 | Low cover between the huts and the boats |
| `Coast_FlareGun` | held, L 24 cm | 3, 5 | Lies in the lifeguard tower; marks the pick-up |
| `Coast_CoveredBoat` | big, L 540 cm | 2 | Boats put away for the winter |
| `Coast_JetSki` | prop, L 300 cm | 2, 4 | Lifted by the water in leg 4 |
| `Coast_QuadBike` | prop, L 210 cm | 1, 5 | Left by a searcher, lights still on |
| `Coast_SeaMine` | prop, M 115 cm | 1 | An old one, or is it? |
| `Coast_NavBuoy` | prop, H 300 cm | 1, 4 | Torn loose by the storm; floats away with the tide |
| `Coast_SeaStatue` | prop, H 240 cm | 2 | The fishermen's shrine: a quiet spot |
| `Coast_FallenPalm` | prop, L 620 cm | 1, 4 | Long low cover |
| `Coast_RootStump` | prop, M 170 cm | 1 | Looks like a man in the fog |
| `Coast_ConcreteCube` | prop, M 160 cm | 4, 5 | Foot of the sea wall |
| `Coast_FishTable` | prop, M 190 cm | 2 | Low cover outside the huts |
| `Coast_SmokeOven` | prop, H 200 cm | 2 | Still warm: shows up in heat vision |
| `Coast_PlasticBarrel` | prop, H 95 cm | 1, 2, 4 | Rolls and floats when the water comes |
| `Coast_WashedCrate` | prop, M 110 cm | 0, 1 | Cargo of the sunken ship |
| `Coast_WoodBed` | prop, M 200 cm | 2 | Slept in an hour ago |
| `Coast_Cupboard` | prop, H 190 cm | 2 | Tall cover inside a hut |
| `Coast_PocketRadio` | prop, M 32 cm | 2 | The radio that is playing |

### Wave 3: details and variety (9)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Coast_OilLantern` | prop, H 36 cm | 2 | Warm light in a window |
| `Coast_DinnerPlate` | prop, M 30 cm | 2 | Dinner on the table |
| `Coast_CampStove` | prop, M 60 cm | 2 | A pot still on it |
| `Coast_FishCrate` | prop, M 80 cm | 1, 2 | Placed in rows near the boats |
| `Coast_PlatformScale` | prop, H 125 cm | 2 | Where the catch was weighed |
| `Coast_Gull` | held, W 115 cm | 0, 1 | Hangs still in the air when the core pulses |
| `Coast_WhaleSkull` | prop, M 240 cm | 1 | A find off the route |
| `Coast_HandLamp` | held, L 24 cm | 1, 3 | The light you see before the man |
| `Gear_BoonieHat` | held, L 33 cm | 1-5 | The searchers |

## Mission 4: Ferro Velho

### Wave 1: needed to play it (13)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Port_TractorTruck` | big, L 580 cm | 3 | GOAL: the truck you drop a container on |
| `Port_ReachStacker` | big, L 1100 cm | 1, 5 | HERO: the machine that towers over the yard, cover from the sniper |
| `Port_ScrapBale` | prop, M 120 cm | 0, 5 | Stackable cover; built once, placed everywhere |
| `Port_ScrapPile` | big, M 500 cm | 0 | The way in over the scrap |
| `Port_CraneCab` | big, H 240 cm | 3 | GOAL: take the controls (hold E, from outside) |
| `Port_ServerRack` | prop, H 200 cm | 4 | GOAL: copy the server, then hold out next to it |
| `Port_WeighBooth` | big, H 260 cm | 6 | Cover at the gate against the first heavy |
| `Gear_HeavyHelmet` | held, H 32 cm | 6 | Tells you at a glance that this one is different |
| `Port_FuelTank` | big, L 560 cm | 2 | GOAL: one of the tanks you put a charge on |
| `Port_BlastWall` | prop, H 300 cm | 1, 5 | Tall shadow to run to, safe from the sniper |
| `Port_DumpTruck` | big, L 760 cm | 0, 5 | Parked across a lane: a wall on wheels |
| `Port_CrushedCar` | prop, L 430 cm | 0, 5 | Low cover, one model in many turns |
| `Gear_HeavyVest` | held, H 78 cm | 6 | The heavy: thick from neck to thigh |

### Wave 2: turns it into a place (18)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Port_SiteOffice` | big, L 600 cm | 4 | Offices you cannot enter, next to the real one |
| `Port_CarCrusher` | big, L 600 cm | 0 | Tells you what this yard does; tall cover at the fence |
| `Port_GrabClaw` | prop, H 220 cm | 0, 1 | Hangs over the scrap on a cable from kit parts |
| `Gear_WeldingMask` | held, H 30 cm | 1-5 | The rushers of the scrapyard |
| `Port_Excavator` | big, L 780 cm | 0 | Stands over the scrap |
| `Port_Tugboat` | big, L 1900 cm | 1, 5 | Fills the water side of the port |
| `Port_ShipPropeller` | prop, M 260 cm | 0, 1 | Leans against the fence |
| `Port_CarStack` | big, M 440 cm | 0, 1 | Walls of the scrapyard |
| `Port_CableDrum` | prop, H 160 cm | 1, 5 | Round cover |
| `Port_BulkBag` | prop, H 115 cm | 1, 5 | Soft cover, placed in rows |
| `Port_GiantTire` | prop, M 185 cm | 0, 1 | From the loader: low round cover |
| `Port_Transformer` | prop, H 215 cm | 2 | Takes the lights with it when you blow it up |
| `Port_PortableToilet` | prop, H 230 cm | 1, 6 | A guard comes out of it |
| `Port_Dumpster` | prop, M 200 cm | 1, 5 | Chest-high cover |
| `Port_WeldingMachine` | prop, H 95 cm | 0, 3 | Sparks next to the first guard |
| `Port_TorchCart` | prop, H 145 cm | 0, 2 | Shoot it: it burns |
| `Port_FilingCabinet` | prop, H 135 cm | 4 | Cover between the desks |
| `Port_OfficeSofa` | prop, M 205 cm | 4 | The boss's corner |

### Wave 3: details and variety (9)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Port_Safe` | prop, H 115 cm | 4 | A find: what the Companhia pays |
| `Port_VendingMachine` | prop, H 185 cm | 4, 6 | Lights a dark corner |
| `Port_Photocopier` | prop, H 115 cm | 4 | Waist-high office cover |
| `Port_Monitor` | prop, M 52 cm | 4 | The last picture: a name on this screen |
| `Port_SecurityCamera` | prop, M 38 cm | 0-6 | Turns along the fence |
| `Port_TrafficCone` | prop, H 75 cm | 1, 6 | Marks the crane lane |
| `Port_EngineBlock` | prop, M 80 cm | 0 | In the scrap, and on a pallet |
| `Port_DogKennel` | prop, H 95 cm | 0, 6 | Empty, with a chain |
| `Gear_EarDefenders` | held, W 20 cm | 3 | The crane crew |

## Mission 5: Rocha Velha

### Wave 1: needed to play it (11)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Favela_Van` | big, L 480 cm | 6 | GOAL: get Tomé in. The model is closed; the two back doors that shut in the last picture are kit parts |
| `Favela_CableCabin` | big, H 330 cm | 4 | HERO: the landmark on the hill you walk towards |
| `Favela_SoundSystem` | prop, H 220 cm | 0 | Where the music comes from, and tall cover in the street |
| `Gear_ShoulderBag` | held, M 40 cm | 3-6 | Tomé wears it: you can pick him out in a fight. The strap over his shoulder is a separate strip |
| `Favela_HouseTall` | big, H 980 cm | 0, 4 | Makes the hill higher than in mission one |
| `Favela_CornerShop` | big, H 420 cm | 0, 6 | The market street |
| `Favela_Chapel` | big, H 900 cm | 1, 5 | You see it from everywhere on the hill |
| `Favela_Minibus` | big, L 620 cm | 0, 6 | Blocks the street: go around it |
| `Favela_BurntCar` | big, L 400 cm | 0, 6 | What is left of the first night |
| `Favela_RoofReservoir` | prop, H 190 cm | 1, 4 | Cover on every second roof |
| `Favela_Planter` | prop, M 170 cm | 0, 5 | Waist-high cover on the square |

### Wave 2: turns it into a place (18)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Favela_MarketCrates` | prop, M 60 cm | 0 | Colour in the market street, placed in rows |
| `Favela_PoolTable` | prop, M 230 cm | 2 | Cover when the trap shuts in the wrong house |
| `Favela_BarberChair` | prop, H 120 cm | 3 | The right house is a closed barber shop; Tomé repairs the core here |
| `Favela_ArcadeCabinet` | prop, H 175 cm | 0, 2 | A bar you pass; its screen is the only light inside |
| `Favela_Barbecue` | prop, H 105 cm | 4 | Still smoking on a roof: somebody just left |
| `Favela_Scooter` | prop, L 185 cm | 0, 6 | Parked along the steps |
| `Favela_PhoneHood` | prop, H 205 cm | 0 | You know where you are when you see it |
| `Favela_CoconutCart` | prop, M 180 cm | 0 | Colour at the first corner |
| `Favela_ChestFreezer` | prop, M 135 cm | 0, 2 | Low cover in front of a shop |
| `Favela_BarCounter` | prop, M 260 cm | 2 | The trap: they stand up behind it |
| `Favela_Jukebox` | prop, H 150 cm | 2 | Stops playing when the trap shuts |
| `Favela_RoofSofa` | prop, M 195 cm | 4 | Somebody's terrace |
| `Favela_GasStove` | prop, H 105 cm | 2 | Food on the stove |
| `Favela_KitchenSink` | prop, M 150 cm | 2, 3 | A kitchen in one piece |
| `Favela_Wardrobe` | prop, H 200 cm | 2, 3 | Tomé's first hiding place |
| `Favela_IronBed` | prop, M 200 cm | 2, 3 | Bedroom |
| `Favela_PaddlingPool` | prop, M 280 cm | 4 | Splash through it; the water reacts |
| `Favela_PigeonLoft` | prop, H 195 cm | 4 | The birds fly up and give you away |

### Wave 3: details and variety (11)

| Asset | Kind, size | Leg | What it does in the mission |
|---|---|---|---|
| `Favela_OldFridge` | prop, H 165 cm | 2, 3 | Tall cover in a kitchen |
| `Favela_WashingMachine` | prop, H 98 cm | 1, 4 | Shaking on a roof |
| `Favela_SewingMachine` | prop, H 105 cm | 3 | Next to the barber chair |
| `Favela_Oscilloscope` | prop, M 42 cm | 3 | Tomé measures the core with it |
| `Favela_SambaDrum` | prop, H 70 cm | 0 | Beside the sound system |
| `Favela_Guitar` | prop, M 100 cm | 3, 4 | Somebody plays until you come in |
| `Favela_Football` | prop, M 22 cm | 5 | Rolls when you run into it |
| `Favela_SleepingDog` | prop, M 75 cm | 0, 1 | Sleeps through everything |
| `Favela_Rooster` | prop, H 48 cm | 0, 1 | Crows as you pass |
| `Favela_BananaPlant` | prop, H 280 cm | 1, 4 | Green between the houses |
| `Favela_MangoTree` | prop, H 650 cm | 0, 5 | Shade at the edge of the pitch |

Where a leg or a role is not in [CAMPAIGN_MISSIONS.md](CAMPAIGN_MISSIONS.md), it is a suggestion.

## Most likely to need a second try

| Asset | Risk | Fallback |
|---|---|---|
| `Port_ScrapPile` | Many loose parts, may time out | Bales and car wrecks, stacked by the script |
| `Coast_NetPile` | Thin threads, may time out or look like a rock | Leave out; `CrabPots` and `BoatRope_Coil` exist |
| `Port_ReachStacker` | Boom comes out short or bent | Keep the vehicle, build boom and container frame from boxes |
| `Coast_TrawlerWreck` | Mast breaks off, hull open at the bottom | Build the mast from kit parts, sink the hull into the sand |
| `Port_GrabClaw` | Claws spread or melt together | `CraneHook` exists |
| `Favela_CableCabin` | Comes with a cable or a second cabin | Ask for the cabin only, build the arm from boxes |
| `Favela_MarketCrates`, `Favela_CoconutCart`, `Coast_FishCrate` | Loose fruit or fish | Ask for a closed crate, or `BeerCrates` |
| `Gear_HeavyHelmet`, `Gear_WeldingMask` | A head inside | Ask again with "empty, seen from the front" |
| `Coast_Gull`, `Favela_Rooster`, `Favela_SleepingDog` | Animals are new for this pipeline | Leave out; none is needed to play |
| `Favela_BananaPlant`, `Favela_MangoTree` | Leaves melt together | `PottedPlant` and `PalmTree` exist |
| `Port_TorchCart`, `Coast_QuadBike`, `Favela_Scooter` | Thin frame parts break up | Ask again, or leave out |

## Generate it, after approval

One wave at a time: the server takes 25 models per batch at most. Finish the mission before it first, because `fetch --wait` waits for
everything in the queue.

```powershell
python -I Scripts\Trellis\studio.py submit --list m3-wave1
python -I -u Scripts\Trellis\studio.py fetch --wait --name m3-wave1
python -I Scripts\Trellis\sort_packs.py SourceArt\Trellis --merge SourceArt\Trellis\_downloads\m3-wave1
```

**Do not use `submit --missing`.** After the next `--merge` it counts every model on this page as missing and would send them all.

Then check, add a `spec()` line and import, as in [Scripts/Trellis](../Scripts/Trellis/README.md). No prompt asks for text or logos:
signs and labels are put on in Unreal.
