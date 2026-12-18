# Noble Fermi: single-player roadmap

**Goal:** a game you can start, play for over an hour and finish. Eight missions, one story, saved progress, and basic
actions (aim, fire, reload, dive, take cover, die) that look good.

This is the plan to work from since 14 December 2026. It replaces the PvP plan in [ROADMAP_0.5.md](ROADMAP_0.5.md), which
is parked. The missions themselves are designed in [CAMPAIGN_MISSIONS.md](CAMPAIGN_MISSIONS.md).

- [1. What "done" means](#1-what-done-means)
- [2. Where we stand](#2-where-we-stand)
- [3. The order of work](#3-the-order-of-work)
- [4. Basic actions](#4-basic-actions)
- [5. Look and sound](#5-look-and-sound)
- [6. Mission systems and enemies](#6-mission-systems-and-enemies)
- [7. Multiplayer-first rules](#7-multiplayer-first-rules)
- [8. Tools and asset pipeline](#8-tools-and-asset-pipeline)
- [9. How we test](#9-how-we-test)
- [10. Branches, and working side by side](#10-branches-and-working-side-by-side)
- [11. Risks](#11-risks)
- [12. Open decisions](#12-open-decisions)
- [13. First tasks](#13-first-tasks)

Sizes are rough guesses: **S** is a day or two, **M** about a week, **L** more than a week.

---

## 1. What "done" means

The game counts as playable when all of this is true:

1. **One way in.** The menu has a Campaign entry with New game, Continue and Mission select. No launch flags needed.
2. **Eight missions from briefing to end screen**, in order, with the story told along the way.
3. **At least 60 minutes of play.** One person who has not played the missions before plays all eight. Their mission clocks
   add up to 60 minutes or more. Menus, loading and briefings do not count.
4. **Progress is saved** at every checkpoint and every finished mission, and survives closing the game.
5. **Every basic action in [section 4](#4-basic-actions) passes its picture test.**
6. **No dead ends.** In every mission the test bot reaches the end, without a `STUCK` line in the log.
7. **It runs outside the editor.** A packaged build plays the whole campaign on a PC without Unreal installed.
8. **The network check passes.** A second player can join a mission on a listen server and sees the same objective, doors and
   water ([section 7](#7-multiplayer-first-rules)). That is all the multiplayer work in this plan.

**How we reach the hour.** The mission designs add up to 81 minutes. If every mission turns out a quarter shorter than
planned, that still leaves just over 60.

---

## 2. Where we stand

Checked in the code, the logs and the pictures on 14 December 2026.

### What already works

| Area | State |
|---|---|
| Mission one, Maré Escura | Playable from start to end: 7 legs, 23 guards down, checkpoints, night vision, boat out |
| Mission two, Carga Negra | Built: `L_Mission_CargaNegra`, ten legs, 35 guards, 57 of 60 models. The bot finishes it; the owner has not played it yet |
| Mission three, Baía Brava | First version: `L_Mission_BaiaBrava`, seven legs, 24 guards, 13 new models. The bot finishes it; the owner has not played it yet |
| Mission four, Ferro Velho | First version: `L_Mission_FerroVelho`, five legs, 29 guard spawns, 11 of its 13 first models in, stand-ins for the scrap bale and the weigh booth. The bot finishes it; the owner has not played it yet |
| Mission five, Rocha Velha | First version: `L_Mission_RochaVelha`, seven legs, Tomé who comes along, a helicopter that hunts, the decoy, stand-ins for its 20 own models. The bot finishes it; the owner has not played it yet |
| Movement | Motion matching from Epic's Game Animation Sample |
| Weapon handling | 11 weapons with Lyra animations for holding, aiming, firing, reloading and throwing |
| Guards | Patrol, search and fight; see in a cone, hear shots and footsteps, warn each other, open doors |
| Graphics options | Four presets and separate switches. What a PC cannot do is greyed out and replaced by something it can |
| Assets | 152 Trellis models imported at real size, 17 wearables fitted, a scripted pipeline from prompt to Unreal |
| Testing | A bot that plays a mission, a camera tour, shot, grenade and wearable picture tests, a two-player network test |

### What is missing

| Area | State |
|---|---|
| Length | One mission. The bot finishes it in about 2½ minutes. The only complete run by a person in the logs took 12:51 with 8 deaths |
| Campaign | No mission list, no save game, no difficulty, no briefing, no voices or subtitles. `FPSMissionTravel` knows one map |
| Objectives | Three kinds: reach a place, hold E, hold out |
| Enemies | One kind. They do not use cover, throw nothing, and all have the same gun and damage |
| Basic actions | See [section 4](#4-basic-actions). Several have no animation at all on the current operator |
| Mission code and multiplayer | The rules, the keys and the HUD data all live in the game mode and assume one local player |
| Packaged build | From 7 November. The missions are not on its map list (`MapsToCook`) |
| Strong graphics cards | Lumen, ray tracing and virtual shadows are built in but have never been seen on a card that can run them |

---

## 3. The order of work

Every mission uses the same reload, the same camera, the same guards and the same menu. So those come first. Then mission two
sets the bar for how good a mission must be, and only then do we build the other six.

```
0 Land what we have ─► 1 Good hands ────┐
                    └► 2 Campaign frame ┴─► 3 Carga Negra: the quality bar ─► 4 Missions 3-5 ─► 5 Missions 6-8 ─► 6 Finish
```

Phases 1 and 2 can run side by side ([section 10](#10-branches-and-working-side-by-side) says who touches what).

### Phase 0: land what we have (S)

- [x] Agent one finishes the set pieces: the test ship and mission one both play through with the bot.
- [x] The owner plays mission one and the test ship once.
- [x] Commit, push and merge `visual-polish-pass` into `master`, then start `feat/campaign`
  ([section 10](#10-branches-and-working-side-by-side)).

**Done when** `master` holds both missions' code and `feat/campaign` exists. Done on 15 December 2026 (pull request 1).

### Phase 1: good hands (L)

The basic actions, the camera, the real guns and a clean HUD: items A1 to A9 of [section 4](#4-basic-actions).

**Done when** the before-and-after sheet of every one of those actions is approved by the owner, and mission one still plays
through.

### Phase 2: campaign frame (M)

- [ ] Mission list as data, mission picker, save game, difficulty, briefing, radio lines with subtitles
  ([section 6](#6-mission-systems-and-enemies)).
- [ ] Mission state moves to the server's game state ([section 7](#7-multiplayer-first-rules)). Do this now: the mission code is
  about 3,500 lines today and every new mission adds to it.

**Done when** New game plays mission one, closing the game halfway and pressing Continue puts you back at the checkpoint, and the
network check passes.

### Phase 3: Carga Negra, the quality bar (L)

- [x] The models (57 of 60) and the level, following [MISSION_2_ASSETS.md](MISSION_2_ASSETS.md): `L_Mission_CargaNegra`, ten legs, 35
  guards, the sweeping searchlight and the rusher. The bot finished it on 16 December 2026 (224 seconds, 33 guards down). The owner
  has not played it yet. Three things to find lie in the ship. Still missing: radio lines, the crew's own caps and hard hats.
- [ ] The steel building kit, decals and baked shading ([section 5](#5-look-and-sound)).
- [ ] Guards that use cover, plus the rusher ([section 6](#6-mission-systems-and-enemies)).
- [ ] Mission one gets the same treatment: takedowns in the jungle, the new HUD, a fairer last fight (5 of the 8 deaths in the
  one complete run happened on the pier).

**Done when** the owner has played missions one and two in a row and says this is the level the rest must reach. Release **0.5.0**.

### Phase 4: missions 3 to 5 (L, about a week or more per mission)

Baía Brava, Ferro Velho, Rocha Velha. Each brings its own new goals and enemy. Build them one after the other, so each one
learns from the last.

- [x] **Baía Brava, first version** (17 December 2026): the beach as terrain, searchers with lamps in the fog, a radio man who calls
  hunters if you let him, parts to collect, a pistol only until you take a rifle, a tide that rises and pushes, a hold-out on the
  coast road and the sunrise. The bot finished it (206 seconds, 24 guards down, 1 death). Still missing: radio lines, the core's pulse, gulls, the drive itself (the mission ends at the wheel).
- [x] **Ferro Velho, first version** (17 December 2026): a container maze under two working cranes, three targets in any order (charge on the
  tanks, a dropped container that becomes a bridge, a server you have to stay with), a blast, a sniper with a laser and an armoured heavy at
  the gate. The bot finished it (230 seconds, 27 guards down, 3 deaths). Eleven of its first 13 models are in (the scrap bale and the
  weigh booth are being made again). Still missing: radio lines, and a look at the sniper's laser by a person.
- [x] **Rocha Velha, first version** (17 December 2026): a hill town at midday, a house that turns out to be a trap, Tomé, who follows, ducks,
  waits when told ([H]) and can be helped up, the decoy ([Q]), a run over the roofs, a helicopter that sees, loses and shoots, tyre smoke on the
  football pitch, and a van at the bottom. The bot finished it twice (126 seconds without dying, 136 seconds with 2 deaths). Still missing: its 20 models (stand-ins now), and a person who plays it.

**Done when** missions 1 to 5 play in a row and the clocks of a first-time player add up to 35 minutes or more. Release **0.6.0**.

### Phase 5: missions 6 to 8 (L, about a week or more per mission)

Pista 9, Câmara Zero, Maré Cheia and the ending.

**Done when** the whole campaign can be finished from New game to the credits. Release **0.7.0**.

### Phase 6: finish (M)

- [ ] Someone who does not know the game plays everything. Measure the time, note every death and every moment they are lost.
- [ ] Balance, sound mix, missing lines, last pictures.
- [ ] Packaged build, tested on a PC without Unreal and on one with a strong graphics card.

**Done when** everything in [section 1](#1-what-done-means) is ticked. Release **0.8.0**.

---

## 4. Basic actions

This is why it still looks off. Most of it is not the effects. It is the hands, the gun and the camera.

Two things hurt every action at once, so they come first: the camera shows little more than the helmet and shoulders, and the gun
in the hands is an old scripted model while the good Trellis guns sit unused in the gallery.

| | Action | Today | What to do | Size |
|---|---|---|---|---|
| **A1** | **Camera. Done** | `UFPSOperatorCameraComponent`: its own framing for standing, sprinting, crouching and aiming, closer in narrow rooms, out of walls, and it stays above the body after death | Only on long stairs the operator can leave the picture, see A15 | S |
| **A2** | **Guns. Six of seven in, not tested in the game** | The Trellis guns are on the weapon data, all but the Apex-9. Their built-in magazine is cut out (`fit_guns.py`), and each gun has its own points and sockets for both hands, muzzle, magazine, optic and cases (`gun_specs.py`). Pictures of every gun in the hands: `.\Scripts\Trellis\capture_guns.ps1` | `test_actions.ps1 -Only fire+reload` with each gun. The owner keeps the Apex-9 a pistol (16 December 2026): it has its old model until there is a new pistol model, because the one we have is a submachine gun. The menu shows the same guns as the game (compiled, not looked at). The Spectre-45 has its own magazine now. The optics are not fitted, and the paint finishes do not work on the new guns in the game. More in B3 of the [old roadmap](ROADMAP_0.5.md) | L |
| **A3** | **Reload. Written and compiled, not tested** | `UFPSMagazineComponent`: the left hand takes the magazine out and drops it as a real object, fetches a new one and clicks it in when the hand is there. An empty gun drops it by itself and the bolt goes home at the end. Not for the revolver | `test_actions.ps1 -Only reload`, then tune the moments with `-NFMag=`. Look at all guns. Still to do: a pouch on the rig that empties | M |
| **A4** | **Firing. Written and compiled, not tested** | One recoil spring now moves the gun in the hand, the arms and shoulders, and the camera. Other players' and guards' guns kick too. Cases fly out, bounce with a clink and stay lying there (`UFPSShotEffects::EjectCase`, off with `nf.ShellCases 0`) | `test_actions.ps1 -Only fire`, and check per gun that the case leaves from the port (`EjectionPortOffset`) | M |
| **A5** | **Dive. Compiled, not tested** | `UFPSDiveComponent`: `Alt` dives the way you press. The whole body tips over head first, the gun stays on the target, then flat on the ground and up again. Uses Lyra's dashes, so nothing had to be posed in Blender | `test_actions.ps1 -Only dive`. First thing to look at: does the sample's animation blueprint let the body tip over, or pull it upright | M |
| **A6** | **Slide. Written and compiled, not tested** | `UFPSSlideComponent`: crouch while sprinting slides about five metres, further downhill, with the gun up. Ends crouched, or running when sprint is still held. Crouch again stands up. Guards nearby hear it | `test_actions.ps1 -Only slide`, then tune the speed (`OperatorSlide...` in `UFPSCharacterMovementComponent`) | S |
| **A7** | **Shoulder swap. Written and compiled, not tested** | `V` or the thumb button, in `UFPSOperatorCameraComponent`. Goes to the other shoulder by itself while a wall blocks yours, never while aiming | `test_actions.ps1 -Only shoulder+wall+room` | S |
| **A8** | **Death. Written and compiled, not tested** | `UFPSDeathComponent`: the Lyra death for the side of the shot, then a ragdoll with the speed of the run and the push of the bullet. A blast or a fall goes limp at once. The gun falls and stays for a minute, or until a guard's body is cleared | `test_actions.ps1 -Only death`, and look at guards in mission one | S |
| **A9** | **HUD in missions. Written and compiled, not tested** | `FFPSMissionHud` instead of the PvP HUD: health, ammo, crosshair, hit marker and where damage comes from. Health and ammo fade after five quiet seconds. Bigger text in `UFPSMissionWidget`, and an arrow when the objective is behind you | A look at the pictures of mission one | M |
| **A10** | **Melee and takedown. Compiled, not tested** | `X` swings the blade, or hits with the butt of the gun without one (`UFPSMeleeComponent`). Behind a guard who does not know you are there it is a takedown: the guard is held, the operator steps in behind, one silent hit | `test_actions.ps1 -Only butt`, and a takedown in mission one. The victim has no struggle animation of its own yet | M |
| **A11** | **Using things. Compiled, not tested** | The left hand reaches for the goal while you hold E, and for a door when you open it (`UFPSOperatorAnimInstance::ReachFor`). It points at what is further away than an arm | A look in mission one. Other players see it too (section 7), not tried yet | M |
| **A12** | **Climbing over cover. Written, maps not rebuilt** | `ledge()` and `climb_over()` in `level_kit.py` put the sample's block, invisible, around every standing prop between 55 and 150 cm high. `prop()` does it by itself, mission one too | Run `create_mission_map.py` again, play it with the bot (guards steer around the same props), and climb over a few | S |
| **A13** | **Getting hit. Compiled, not tested** | A hit in the head throws the aim up and knocks the helmet off, one in the arm throws it aside, one in the leg bows the body and halves the speed for a moment. A guard hit there cannot shoot for half a second to a second, then not again for a while | A fight in mission one: not too easy now? Tune in `UFPSGuardBrainComponent::HandleDamage` | S |
| **A14** | **Steps and cloth. Steps compiled, not tested** | `UFPSFootstepComponent`: a step sounds when the foot comes to a stop, at any pace and on stairs. By distance for who is out of view. Also a thud after a fall, and more variation in loudness and pitch | `test_actions.ps1` with sound. Still to do: the rattle of gear, for which there is no sound in the project | S |
| **A15** | **Body on stairs** | At a run on a long staircase the body hangs up to 75 cm above the steps going down, and sinks as far into them going up. The sample's Foot Placement lets the hips catch up too slowly | Tell it how fast the operator climbs (`BaseTranslationDelta`). `test_actions.ps1 -Only stairs+climb` measures it | S |

**The picture test.** `-NFActionTest` already takes pictures of firing and reloading on `L_Range`. Extend it to every row above:
five frames per action from the player's camera and five from the side, put on one sheet, with the old sheet next to it. An
action is done when the owner can see what it is from the player's camera alone, and nothing clips or pops.

Order inside phase 1: A1, A9, A8, A6, A7 (quick and visible), then A2, A3, A4, A5. A10 to A14 come with the mission that
needs them first: A10 and A14 with mission one's update, A11 and A12 with Carga Negra, A13 with the first new enemies.

**Keys.** The current keys stay. New ones: crouch (`C`) while sprinting for slide, `V` for shoulder swap, and `X` for melee and
takedown (proposal). New keys go through Enhanced Input, see rule 2 in [section 7](#7-multiplayer-first-rules). Two keymaps are active at once now,
the sample's and ours. The middle mouse button is in both (a grenade, or the optic while aiming, in ours), so check for doubles when adding keys.

---

## 5. Look and sound

### Look

The rule from before stays: build the best version, show it where the graphics card can, and give every other PC a good
replacement. Nothing below may replace the light version that runs on the laptop.

| | Item | Why | Phase |
|---|---|---|---|
| **L1** | **Steel and concrete materials** | The ship's walls wear the favela's peeling-paint material and look like camouflage. Needs painted steel, bare steel, rust, wet deck and stained concrete, with one parent material and cheap instances | 3 |
| **L2** | **Building kits made in Blender** | Rooms are stretched cubes now. A kit of wall, corner, door frame, floor, stair, rail, cable tray and pipe pieces, with bevels, snapped to a grid. One kit for steel (missions 2, 7, 8), one for concrete (4, 7) | 3 |
| **L3** | **Shading baked into the kit** | The missions run without shadows on the laptop, so things float. Mission one has contact shade painted into the ground, the ship has nothing. Blender can bake soft corner shading into the vertex colours. It costs nothing while playing, and works on every PC | 3 |
| **L4** | **Decals** | Rust streaks, oil, puddles, posters, arrows, room names. Text goes on in Unreal, because the image model writes nonsense | 3 |
| **L5** | **Plants** | The jungle's leaves are large flat polygons. New leaf cards with proper textures, built by script in Blender | 4 |
| **L6** | **Niagara on strong cards** | All effects come from one C++ pool (`UFPSShotEffects`). Keep it as the light version, and add Niagara smoke, sparks, rain and debris behind a switch in `UFPSGraphicsOptions` | 3 to 5 |
| **L7** | **Guards that differ** | One body and one militia outfit; only the gear on top differs. Three outfits per group, from new textures and the wearables | 3 to 5 |
| **L8** | **A colour per mission** | Each mission gets its own grade, so a picture of it is recognisable at once | each mission |
| **L9** | **A look at full quality** | Someone with an RTX or recent Radeon card runs `Play_Mission.bat` and sends the pictures and the log. Until then Lumen and virtual shadows are only assumed to work | 3 |

The target pictures are in [ConceptArt](ConceptArt/README.md). `target_coastal_combat_recoil.jpg` is the one for firing: gun in
frame, light on the hands, cases in the air.

### Sound

| | Item | Phase |
|---|---|---|
| **S1** | A mix with groups for weapons, voices, ambience and music. Voices and explosions push the rest down for a moment | 2 |
| **S2** | Shots built from layers: the crack, the mechanics, and a tail that depends on indoors or outdoors | 3 |
| **S3** | Radio voices with a radio filter. Text on screen always, voice where we have it ([decision 4](#12-open-decisions)) | 2 |
| **S4** | Guards that call out what they do: "reloading", "he is behind the container". It makes fights readable | 4 |
| **S5** | Own music for each mission, in the calm, tense and fight layers that already exist | each mission |

---

## 6. Mission systems and enemies

Each mission should need only a map script and a data asset. Anything a second mission will also need goes into the shared code
or into `level_kit.py`.

### Campaign frame (phase 2)

| | Item | Notes |
|---|---|---|
| **C1** | **Mission list as data. Done** | The table in `Mission/FPSMissionList.cpp` has the text of all eight missions. A mission can be started as soon as its level `L_Mission_<Id>` exists. Still to add when needed: start gear and what it unlocks |
| **C2** | **Save game. Partly done** | `UFPSCampaignSave` keeps the loadout, the last mission, and per finished mission the best time and fewest deaths. Each checkpoint is saved with the time, the deaths and everything that had happened; the menu then shows CONTINUE and START OVER (compiled, not tested). Still to add: difficulty |
| **C3** | **Menu. Done** | SINGLE PLAYER is the first row: eight missions with picture, story, best time and deaths (`SFPSCampaignPanel`). LOADOUT picks what you carry: two large guns, a pistol, a blade, one frag, one flashbang (`SFPSLoadoutPanel`) |
| **C4** | **Difficulty** | Three levels that change how fast guards notice you, how well they aim, how many shoot at once and how much ammo you find. Not how many bullets they take |
| **C5** | **Briefing** | Twenty to thirty seconds: the level's own tour cameras, a few lines of text, skip with a key. No Sequencer needed |
| **C6** | **Radio lines. Built in mission five** | A line of text with a speaker and an event that starts it (`AFPSMissionLines`), placed from the map script. Still to add: the lines of missions one to four, and sound |
| **C7** | **Text that can be translated** | New mission text goes in as `FText` from string tables, so Dutch and English can both exist later |
| **C8** | **Fermi abilities unlock with the story. Decoy and swap built** | None in missions 1 and 2, the dive from 3, the decoy from 5, the phase-swap from 7. Replays have everything ([decision 3](#12-open-decisions)) |

### New objectives

| Objective | First used in | Notes |
|---|---|---|
| Reach, hold E, hold out | 1 | Exist |
| Find a number of things | 3 | In any order, with a counter |
| Several goals in any order | 4 | Built: `target()` in `level_kit.py`. The next leg opens when all are done |
| Place a charge, get clear, blow it up | 4 | Built: `target()` and `blast()` |
| Bring someone along | 5 | Built (`AFPSMissionCompanion`). The companion follows, ducks, and waits when told. Cannot be left behind or die from one mistake |
| Stop it in time | 6 | Something moves along a path. Missing it ends in a checkpoint, not a fail screen |
| Switch between two versions of a room | 7 | Uses the `Show:` and `Remove:` tags and the room moods that exist |

### Enemies

Guards do not need to be cleverer in general. They need to be different from each other, and to stop standing in the open.

| Enemy | First seen in | What it makes you do |
|---|---|---|
| Guard | 1 | Exists |
| **Cover for all guards** | 2 | Move to get a shot. The map script places cover points, and guards pick one that hides them from you. Works with the current steering, without a navigation mesh |
| Rusher with a shotgun | 2 | Turn around: comes from the side while others keep you down |
| Searcher with a flashlight | 3 | Stay out of the beam. Already looking for you when the mission starts |
| Radio man | 3 | Choose: he calls for help unless you get him first |
| Sniper | 4 | Built. Leave the open: a visible beam and a glint before he fires |
| Heavy | 4 | Built. Aim: slow, armoured, his helmet has to come off first |
| Helicopter | 5 | Built. Hide under a roof or in smoke: it hunts by day here, with a light later. Cannot be shot down; in mission 8 it can |
| Grenadier | 6 | Leave your cover |
| Echo soldier | 7 | Work out which one is real: he sends out his own decoy |

---

## 7. Multiplayer-first rules

We are not building multiplayer now. We do build the campaign so that it can become co-op, and so that PvP can come back,
without starting over. In practice that means one thing: **the server decides, the clients show.** Single player is simply a
server with one player.

1. **The game mode holds the rules, the game state holds the facts.** A game mode exists only on the server. So everything a
   player must see goes into a replicated `AFPSMissionGameState` (a child of `AFPSMultiplayerGameState`): current leg,
   objective, goal progress, time left, which events have happened and when, alarm on or off. The HUD reads that and its own
   character, never the game mode.
2. **Keys belong to the player.** A key is read in the player's controller or character, through Enhanced Input, and asks the
   server with a server RPC, for example `ServerSetInteracting(true)`. Never read a key in a game mode.
3. **Never assume player 0.** No `GetPlayerPawn(this, 0)` in rules or guard code. Loop over the players: guards pick the one
   they notice most, a leg starts when the first player arrives, a checkpoint moves everybody.
4. **Send the cause, not the effect.** A door replicates "open" and since when. Water replicates its event and start time. Each
   PC works out the angle, the height or the roll from the server's clock. No per-frame traffic.
5. **Rules replicate, looks do not.** Damage, doors, pick-ups, ammo and guards come from the server. Sparks, cases, decals,
   camera shake, night vision and sound are made by each PC itself.
6. **New actions follow the existing pattern.** Melee, takedown, slide and interaction do what firing does now: predicted on
   the player's own PC, checked by the server (`ServerFireShot`), shown to others with a multicast.
7. **Slow time per character, never for the world.** The Fermi bubble uses `CustomTimeDilation`. Do not use
   `SetGlobalTimeDilation`, and do not build anything that only works while the game is paused.
8. **Stay on plain Unreal 5.8.** The engine is an installed build: no engine changes. No new dependency on experimental plugins
   at runtime. An editor-only helper is fine.

**What had to move** (phase 2). All of it is **compiled on 16 December 2026, but not played yet, and never tried with two players**:

| What | Where it is now |
|---|---|
| The facts of a mission | `AFPSMissionGameState`, replicated: the leg, the goal's clock, the alarm, kills, deaths, the win, and every event with its time. Each PC makes its own `FFPSMissionView` from that for the HUD |
| `E`, `F`, `N`, `Enter`, `Backspace`, and healing | `UFPSMissionPlayerComponent` on each player's operator. The server decides about goals and doors. The light replicates, night vision stays local |
| Player 0 in the rules and the guards | Every player counts: the first to arrive starts a leg, anyone can work on a goal, a guard goes for the nearest one in sight or whoever hits it. Only the automatic tests still use player 0 |
| Set pieces | Each PC runs its own, started by the event from the game state. Who joins later gets the age of the event, so the water stands at the right height. Doors do replicate: people open them at any moment |
| `AFPSMissionAtmosphere` | Local; hears the events and the alarm from the game state |

Still to do for multiplayer: the kill feed and the guards' own look on a second PC, a checkpoint that brings everybody along (now
only the dead start there), and the network check below.

**The network check.** Extend `UFPSNetTestSubsystem` with a mission mode: a host starts a mission, a second copy joins, the host's
bot plays two legs, and both logs print objective, door states and water height. They must match. It is slow on this laptop
(the current duel test takes 25 to 40 minutes), so run it at the end of each phase and not after every change.

**Not in this plan:** lag compensation, dedicated servers, online services, matchmaking, PvP maps, killstreaks, the gold economy.
They stay in [ROADMAP_0.5.md](ROADMAP_0.5.md). Nothing gets deleted.

---

## 8. Tools and asset pipeline

| Tool | Use it for | State |
|---|---|---|
| **Trellis Asset Studio** | Props, vehicles, guns, gear: solid things you can walk around | Works. See [Scripts/Trellis](../Scripts/Trellis/README.md). One model takes about 7 minutes on Ultra. The server depends on a friend's PC being on |
| **Blender, by script** | Anything repeatable: cleaning, scaling, cutting magazines, building kits, baking shading | Works. Portable 4.5.17 LTS, used without a window |
| **Blender MCP** | Work that needs eyes: posing the dive and takedown, placing sockets, shaping kit pieces | Installed and tested on 14 December. How to use it: [BLENDER_AND_UNREAL_MCP.md](BLENDER_AND_UNREAL_MCP.md) |
| **Map scripts** | Levels. `level_kit.py` has rooms, doors, lights, water, guards, zones | Works |
| **Unreal MCP** | Optional: looking around in an open editor | Switched on and tested on 14 December. Same document |

Two rules keep this repeatable:

1. **Nothing lives only in Blender.** What is made by hand through the MCP ends as a saved source file plus an export script, and
   goes into Unreal through the normal import.
2. **Do not ask Trellis for long, hollow, thin or repeating shapes.** Those come from Blender or from the map script.

**New models.** Mission two needs 60. Missions three to eight need about 57 more, because each reuses most of what came before;
the lists are in [CAMPAIGN_MISSIONS.md](CAMPAIGN_MISSIONS.md). At 7 minutes each that is about 7 hours of server time.

---

## 9. How we test

| Check | Command | When |
|---|---|---|
| Does it build | `.\Build_NobleFermi.bat` (editor, what the launchers run) and `.\build_temp.bat` (game) | Every code change |
| Can the mission be finished | `.\Scripts\Mission\test_mission.ps1 -Map <map> -Mode Play` | Every mission change. Must end in `MISSION COMPLETE` without `STUCK` |
| What does it look like | `.\Scripts\Mission\test_mission.ps1 -Map <map> -Mode Tour` | Every mission change. Look at the pictures, not only the log |
| Do the actions look right | `.\Scripts\test_actions.ps1 -Label <name> -Compare before` (`-NFActionTest` on `L_Range`), `.\Scripts\test_shot.ps1` | Every change to character or weapons |
| How long is it really | A person plays. The log has `MISSION COMPLETE in <seconds>s, <kills> kills, <deaths> deaths` | Every mission before it counts as done |
| Does it survive a second player | `.\Scripts\run_net_test.ps1`, plus the mission mode from section 7 | End of each phase |

**Time.** The bot is an early warning only. In mission one a person needed about five times as long as the bot, but that is one
run with many deaths. If the bot finishes a new mission in under two minutes, it is probably too short. The stopwatch of a real
player decides.

**A mission that is too short** gets another leg or a choice. Not more walking, and not guards that take more bullets.

**Frame rate.** Low fps is normal on the development laptop and no reason to stop or cut something. Do write the fps from the
tour in the notes, so a sudden drop is noticed.

---

## 10. Branches, and working side by side

### From here to the campaign branch

Agent one still has work in progress on `visual-polish-pass`, and all sessions share this one folder. Switching the branch switches
it for everybody. So, in this order:

1. Agent one is finished, and its tests pass.
2. The owner says it can be committed. These stay out, as agreed: `Config/DefaultEngine.ini`, `functions/`, `web/`,
   `wrangler.toml` and `SourceArt/Trellis/`. That last folder is several GB and is **not** in `.gitignore`, so add files by name and never with
   `git add -A` or `git add .`. Check the size of the large files before pushing.
3. Merge `visual-polish-pass` into `master` with a pull request on GitHub, as a normal merge and not a squash. On 14 December it was 26 commits
   ahead and none behind, so there are no conflicts. It is about 1,200 files, mostly assets.
4. Bring the local `master` up to date and start the new branch from it, without switching to `master` first:

   ```powershell
   git fetch origin master:master
   git switch -c feat/campaign master
   ```

   `git switch master` before the merge would be refused, because `Config/DefaultEngine.ini` has changes that are not committed. This way they simply
   stay where they are.

5. Work on `feat/campaign`. Merge to `master` at the end of every phase, when its "done when" is true.

The main branch is called `master` in this repository.

### Who touches what

One owner per set of files. Unreal's `.uasset` and `.umap` files cannot be merged, so two people editing the same one means
that one of them loses their work.

| Lane | Files |
|---|---|
| **Missions and systems** | `Source/NobleFermi/Mission/`, `Scripts/Mission/`, `Content/NobleFermi/Maps/` |
| **Hands and guns** | `Source/NobleFermi/Character/`, `Weapons/`, `Combat/`, `Scripts/ThirdPartyContent/`, and the weapon data (`DA_W*`) |
| **Menu and HUD** | `Source/NobleFermi/UI/` |
| **Assets** | `Scripts/Trellis/`, `SourceArt/`, `Content/NobleFermi/Generated/` |

- `FPSCharacter.cpp` is 3,700 lines and everyone needs it. Agree first, and keep changes there small. New behaviour goes into its
  own component.
- One build and one running game at a time: the laptop has 16 GB of memory.
- A separate git worktree does not help here. It would miss the sample animations, which are not in git, and the operator
  does not work without them.

---

## 11. Risks

| Risk | What we do |
|---|---|
| The Asset Studio server is off for days | Build with grey boxes of the right size first. Every mission must be playable before its own models exist |
| Nobody has seen full graphics yet | L9: one run on a strong PC in phase 3, before six more missions are lit |
| The dive and takedown animations turn out stiff | Make the dive first. If it is not good after two tries, look for a ready animation (Epic's free packs, retargeted like Lyra) before making more by hand |
| Cutting magazines out of the Trellis guns fails | Start with one gun, the NF-98. If it fails, generate the gun again without a magazine |
| Eight missions feel the same | Each mission must bring one thing no other mission has. The table at the top of [CAMPAIGN_MISSIONS.md](CAMPAIGN_MISSIONS.md) guards that |
| The multiplayer rules slow everything down | Only rules 1 to 8, only one check per phase. No PvP work until the campaign is finished |
| Repository grows too fast | Check the size of large files before every push. `SourceArt/Trellis` stays out |

---

## 12. Open decisions

None of these block phase 0. The recommendation is what happens if you say nothing.

1. **The story.** [CAMPAIGN_MISSIONS.md](CAMPAIGN_MISSIONS.md) has a full proposal that continues from missions one and two.
   *Recommended: use it, and change what you do not like.*
2. **`Config/DefaultEngine.ini`.** You keep it out of commits. But the line that allows full graphics on strong cards (shader model 6
   for DirectX 12) exists only in that uncommitted file. Anyone who clones the project does not get it. *Recommended: commit just
   the graphics lines, and leave out what is about your own PC.*
3. **Fermi abilities.** Unlock them step by step with the story, or have all of them from mission one as now?
   *Recommended: step by step. It gives every few missions something new, and missions one and two become real stealth.*
4. **Voices.** Text only, a voice made by a computer, or friends with a microphone? *Recommended: text with radio noise first. Record
   friends once the lines are final.*
5. **Version numbers.** 0.5.0 was going to be the PvP release. *Recommended: it becomes missions one and two at full quality, then 0.6,
   0.7 and 0.8 as in section 3.*
6. **A strong PC for testing.** Whose? *Recommended: the friend who runs the Asset Studio, when not gaming.*

---

## 13. First tasks

In this order, once `feat/campaign` exists. Each fits in one session.

1. **Camera (A1). Done**, except on long stairs (A15).
2. **Action test for everything. Done.** `Scripts\test_actions.ps1` takes pictures of twenty-one actions, from the player's camera
   and the side. The pictures from before phase 1 are in `Saved/Screenshots/ActionTest/before`. All later work in phase 1 needs it.
3. **HUD for missions (A9). Written and compiled**, not tested.
4. **Death (A8), slide (A6), shoulder swap (A7). Written and compiled**, not tested. Tasks 3 and 4 need a build of the game target,
   the action test and one mission by the bot before they count as done.
5. **Mission state to the server (section 7).** `AFPSMissionGameState`, the keys, and no more player 0.
   **Compiled, not tested.** It touches every part of a mission, so play mission one from start to end first.
6. **Mission list, save and menu (C1 to C3). Done.** Saving the checkpoint inside a mission is compiled, not tested.
7. **One real gun from start to end (A2, A3, A4)** with the NF-98, as the example for the other six. The NF-98 and five others are in
   the hands now (A2), and A3 and A4 are written. What is left is testing them in the game.
8. **The dive (A5). Compiled**, editor and game target, like the rest of phase 1 (A10 to A14). Next for phase 1: the action test,
   and mission one by the bot. Expect things to tune. Then the stairs (A15).
9. **Carga Negra. Built**, and playable from the menu. The owner still has to play it.
10. **Baía Brava. First version built**, the same.
11. **Ferro Velho. First version built**, the same, with stand-ins for its models.
12. **Rocha Velha. First version built**, the same. Next: the 20 models of mission five, then Pista 9.
