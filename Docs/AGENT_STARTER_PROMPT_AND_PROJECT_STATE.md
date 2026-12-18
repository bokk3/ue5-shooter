# Noble Fermi: project state and agent guide

Rewritten on 14 December 2026, from the code, the logs and the running game. The rules are in [AGENTS.md](../AGENTS.md), the plan is in
[ROADMAP_SINGLE_PLAYER.md](ROADMAP_SINGLE_PLAYER.md). This document explains how the project fits together.

- [1. The game](#1-the-game)
- [2. The project on disk](#2-the-project-on-disk)
- [3. How the code fits together](#3-how-the-code-fits-together)
- [4. What works, and what only looks like it](#4-what-works-and-what-only-looks-like-it)
- [5. Building, running and testing](#5-building-running-and-testing)
- [6. Making content](#6-making-content)
- [7. Known traps](#7-known-traps)
- [8. Starter prompt](#8-starter-prompt)

---

## 1. The game

A third-person military shooter, over the shoulder, with a light touch of science fiction: the **Fermi** abilities.

- **Dive** with a bubble of slow time around you, in which bullets become slow enough to dodge
- **Decoy** that runs ahead and draws fire
- **Phase-swap:** change places with your decoy

It started as a PvP game. Since December 2026 the goal is a **single-player campaign of eight missions**. PvP is parked in
[ROADMAP_0.5.md](ROADMAP_0.5.md). The code stays multiplayer-first, so neither co-op nor PvP needs a rewrite later.

---

## 2. The project on disk

| What | Where |
|---|---|
| Project | `D:\epuc\Projects\noble-fermi` |
| Engine | `D:\epuc\UE_5.8`, version 5.8.2, an **installed** build. No engine changes, and it cannot compile a dedicated server |
| Remote | `github.com/bokk3/ue5-shooter`, main branch `master` |
| Development PC | Laptop, i5-6300U, Intel HD 520, 16 GB memory. Low fps is expected |
| Temporary files | `D:\epuc\Temp`. `C:` is nearly full |

**In git:** code, scripts, our own maps and assets (large files through Git LFS).
**Not in git:** Epic's Game Animation Sample (about 2 GB) and Lyra content (about 500 MB), `SourceArt/Trellis` (several GB), `Saved`, `Packaged`.
Without the sample content the operator does not work. [Scripts/ThirdPartyContent](../Scripts/ThirdPartyContent/README.md) tells how to get it back.

### Maps

| Map | What for | Made by |
|---|---|---|
| `/Game/Maps/MenuMap` | Main menu with the hangar | `Scripts/create_menu_map.py` |
| `L_Mission_MareEscura` | Mission one | `Scripts/Mission/create_mission_map.py` and `make_layout.py` |
| `L_Mission_CargaNegra` | Mission two | `Scripts/Mission/create_carga_negra.py` |
| `L_Mission_BaiaBrava` | Mission three | `Scripts/Mission/create_baia_brava.py`. The ground: `bay.py` (shape), `make_coast.py` (plain Python), `import_coast.py` (in Unreal) |
| `L_Mission_FerroVelho` | Mission four | `Scripts/Mission/create_ferro_velho.py`. Models that are not there yet are replaced by `port()`; run it again after importing them |
| `L_Mission_RochaVelha` | Mission five | `Scripts/Mission/create_rocha_velha.py`, with the houses from `favela_kit.py`. Missing models are replaced by `fav()` |
| `L_Mission_SetPieces` | Small test ship with every set piece | `Scripts/Mission/create_set_piece_test.py` |
| `L_Range` | Shooting range and climbing course. The project's default map | `Scripts/create_range_map.py` |
| `L_AssetGallery` | Every imported model at real size | `Scripts/Trellis/` |

All but the menu are in `/Game/NobleFermi/Maps`. The old arenas (Rust, Favela, Coastal) are not maps: C++ builds them from cubes at start
(`Source/NobleFermi/Map/`). The campaign does not use them.

---

## 3. How the code fits together

One game module, `Source/NobleFermi`, and a small editor module, `NobleFermiEditor`, that edits the animation blueprint.

| Folder | What is in it |
|---|---|
| `Mission/` | **The campaign.** Game mode, zones, guards, atmosphere, set pieces, HUD, travel between menu and mission |
| `Character/` | `AFPSCharacter` (player and guards), movement, animation, wearables, outfits |
| `Weapons/` | `AFPSWeaponBase`, the weapon data assets `DA_W01` to `DA_W11`, attachments |
| `Combat/` | Health and plates, grenades, Fermi bubble and decoy, `UFPSShotEffects` (all shot and explosion effects), range targets |
| `Settings/` | `UFPSGraphicsOptions`: presets, switches, what this PC can do |
| `UI/` | Menu, HUD, pause and settings, written in Slate. `MainMenuWidget.cpp` alone is 11,000 lines |
| `Radar/`, `Audio/`, `Environment/`, `Inventory/` | Noise that guards hear, sounds, weather, carried weapons |
| `Multiplayer/` | Base game mode and game state, player state, the two-player test |
| `Server/`, `Auth/`, `Economy/`, `Map/`, `Lyra/` | Parked or hardly used. Do not build on these, do not delete them |

### The operator

`BP_FPSOperator` is the character for the player and for the guards: an `AFPSCharacter` on Epic's UEFN Mannequin.

- **Legs and body:** motion matching from the Game Animation Sample. Moving, looking, jumping, sprinting, crouching and climbing come from the
  sample's own Enhanced Input and camera.
- **Arms:** animations from Lyra for holding, aiming, firing, reloading, switching and throwing, laid over the body from the spine up
  (`UFPSOperatorAnimInstance`).
- **Clothes and gear:** an outfit material plus loose wearables on bones (`UFPSWearableComponent`, 17 definitions from `Scripts/create_wearables.py`).
- **The switch `bUseSampleLocomotion`** is on for this operator. Code behind `if (!bUseSampleLocomotion)` belongs to the older body and does not run.

### A mission

`AFPSMissionGameMode` makes the rules, on the server only, on top of `AFPSMultiplayerGameMode`. It writes the facts into
`AFPSMissionGameState`, which every PC has: the HUD, the atmosphere and the set pieces read them there. The player's keys, light
and healing are in `UFPSMissionPlayerComponent`. The last checkpoint is in `UFPSCampaignSave`; the menu continues from it.

| Piece | What it does |
|---|---|
| `AFPSMissionZone` | One leg: a box, a name, an objective, and a goal (reach, hold E, hold out, collect). Start points are tagged `Checkpoint<N>` |
| Events | Names like `Zone3` or `PowerOff`. Entering a zone, finishing a goal or opening a door raises one. Guards, doors, rooms, water and tagged level pieces (`Show:`, `Remove:`) react |
| `AFPSMissionGuardSpawn`, `UFPSGuardBrainComponent` | A guard and his brain: patrol, search, fight. No navigation mesh, he steers with short traces |
| `bLamp`, `CallEvent` on a guard spawn | A searcher with a lamp (`UFPSGuardLampComponent`), who sees best inside his own beam; a radio man, who raises the event when his call of 5.5 seconds gets through |
| `bSniper`, `bHeavy` on a guard spawn | A sniper who shows a red laser (`UFPSSniperLaserComponent`) about two seconds before he fires, and leaves his rifle to you (event `SniperRifle`); a slow, armoured man who only flinches when hit in the head |
| `IfEvent`, `UnlessEvent` on a guard spawn | He comes only if that event has happened, or only if it has not: for targets that can be done in any order |
| `AFPSMissionAtmosphere`, `AFPSMissionRoom` | Light, fog, rain, sound and music per place |
| `FPSMissionSetPieces.h` | Door, steam, sound, ship motion; water that rises, waves and pushes; `AFPSMissionFind`, something to take with E, for a Collect zone or just hidden. With `UseSeconds` it is a target to hold E on, with `StaySeconds` one you have to stay near; each finished target is a checkpoint |
| `AFPSMissionCrane`, `AFPSMissionBlast` (`FPSMissionMachines.h`) | A crane that carries a container to and fro, or drops it once (`DropEvent`, then `LandedEvent`); a row of explosions with smoke for the rest of the mission |
| `AFPSMissionCompanion`, `UFPSCompanionComponent` (`FPSCompanion.h`) | Someone who comes along: follows in your footsteps, ducks, waits on [H], bleeds for 30 seconds and can be helped up. A zone with `bNeedsCompanion` waits for him |
| `AFPSMissionHelicopter` | Flies from station to station on events; a station with `bHunts` searches, and shoots once it has seen you long enough. Roofs and smoke hide you |
| `AFPSMissionLines` | Spoken lines: event, delay, speaker, text |
| `AFPSMissionRoute` | The way the test bot walks |
| `FFPSMissionInfo` (`FPSMissionList`) | The eight missions as the menu shows them. A mission lights up when its level exists. `OnlyGun` and `FirstFind`: start with one pistol, and take this rifle from the first body (event `Armed`) |
| `UFPSCampaignSave` | `Saved/SaveGames/Campaign.sav`: the loadout, finished missions and best times. `-unattended` runs use `CampaignTest` |

**The loadout** (`Inventory/FPSLoadout`): at most two large guns, a pistol, a blade, one frag and one flashbang. The mission gives it to the player with
`UFPSInventoryComponent::UseLoadout`; guards, the range and multiplayer keep the three fixed guns. The weapon wheel shows only what you carry once a
loadout is used. `X` swings the blade (`UFPSMeleeComponent`). Not finished for network clients: holding the blade, because
`AFPSCharacter::ServerEquipWeaponSlot` only accepts the first three slots.

A level is a Python script that places these, best through `Scripts/Mission/level_kit.py`.

**Known debt:** the mission state is sent to every PC now, but no mission has been played with two players yet
([section 7](ROADMAP_SINGLE_PLAYER.md#7-multiplayer-first-rules)).

### What already works over the network

Firing (the player predicts, the server decides: `ServerFireShot`, `MulticastFireCosmetic`), damage and health, reloading and switching weapons, worn gear,
grenade counts, range targets and team scores. Tested with two copies on one PC. Not there: lag compensation, online services, a dedicated server,
anything in the mission code.

---

## 4. What works, and what only looks like it

Old documents and some names in the code promise more than there is.

| You may read | The truth |
|---|---|
| "128-tick authoritative server" | Was never built. Listen server only |
| "Slide, shoulder swap (V)" | The code exists, but is not connected on the current operator |
| "Ballistic dive with body tilt" | The pose is in `UFPSDiveComponent`: compiled on 16 December 2026, not seen in the game yet |
| "21-bone `SK_BaseMale`, procedural NF-98, AK-47" | The old body and guns. The decoy still uses that body |
| "Server browser" | The list is made up |
| "Key bindings" | `UFPSKeybindSubsystem` is not used by anything |
| "Gunsmith, killstreaks, gold, contracts" | PvP systems, parked |
| "Packaged build" | From 7 November. The launchers run the current code through the editor program instead |

The list of what is really missing, with how to fix it, is in [section 4 of the roadmap](ROADMAP_SINGLE_PLAYER.md#4-basic-actions).

---

## 5. Building, running and testing

All from the project folder, in PowerShell.

| Goal | Command |
|---|---|
| Build the editor target (what the launchers run) | `.\Build_NobleFermi.bat` |
| Build the game target | `.\build_temp.bat` |
| Open the editor | `.\LaunchEditor.bat` |
| Menu | `.\Launch_Menu.bat` |
| Mission one | `.\Play_Mission.bat` |
| Mission one from leg 4 | `.\Play_Mission.bat -NFMissionZone=4` |
| Run a Python script in Unreal, without a window | `.\Scripts\run_ue_python.ps1 -Script <script> -Tag <tag>` |
| Bot plays a mission | `.\Scripts\Mission\test_mission.ps1 -Map <map> -Mode Play` |
| Pictures of a mission | `.\Scripts\Mission\test_mission.ps1 -Map <map> -Mode Tour` |
| From menu to mission and back | `.\Scripts\Mission\test_menu_start.ps1` |
| Pictures of the single-player and loadout screens | `.\Scripts\Menu\test_loadout.ps1 -Mode Menu [-Mission 2]` |
| Loadout, weapon wheel and blade in the mission | `.\Scripts\Menu\test_loadout.ps1 -Mode Game [-Loadout <ids>]` |
| Every graphics switch, pictures and fps | `.\Scripts\Mission\test_graphics.ps1` |
| Every basic action, from the player's camera and the side, with sheets | `.\Scripts\test_actions.ps1 -Label <name> [-Compare before]` |
| Shots frame by frame (`-Grenades` for grenades) | `.\Scripts\test_shot.ps1` |
| Gear on the body, from ten sides | `.\Scripts\fit_wearables.ps1 -Set <names>` |
| Two players on one PC | `.\Scripts\run_net_test.ps1` |

The launchers pick DirectX 12 with full graphics on a strong card and DirectX 11 on anything else (`Scripts/gpu_args.ps1`).

Logs are in `Saved\Logs`, pictures in `Saved\Screenshots`. Lines to look for: `[Mission]`, `[MissionPlay]`, `STUCK`, `MISSION COMPLETE`, `[Graphics]`,
`Failed to compile`.

### Switches

Add these to a launcher or a test with `-Extra`.

| Switch | What it does |
|---|---|
| `-NFMissionPlay`, `-NFMissionTour` | Bot plays, camera tour |
| `-NFMissionZone=<n>` | Start at leg n |
| `-NFLoadout=<ids>` | Another loadout for this run, in slot order with empty slots allowed: `W02_VK74,,W07_Kestrel357,W10_Machete,,W09_Stun9` |
| `-NFMissionDie`, `-NFMissionNades`, `-NFMissionNight` | The bot dies twice, throws grenades, uses night vision |
| `-NFMissionToMenu` | The bot goes back to the menu after winning |
| `-NFActionTest` | Pictures of every basic action from the player's camera and from the side, on `L_Range`. Run it with `Scripts\test_actions.ps1` |
| `-NFShotTest`, `-NFGrenadeTest`, `-NFRangeTest` | Pictures of a shot, of grenades, test of the range targets |
| `-NFGfx=<names with +>` | Only these graphics switches on |
| `-NFGfxPretend` | Show the settings as a strong PC would see them |
| `-NFFullQuality` | Keep the heavy effects on integrated graphics |
| `-NFCam=Standing:175,56,178;Aiming:125,52,170;Narrow:125,38` | Other camera framings without a build: arm length, side and height above the feet (`UFPSOperatorCameraComponent`) |
| `-NFMag=0.12,0.22,0.32,0.36,0.62` | Other moments for the magazine during a reload, as parts of the reload: pull, let go, fetch, earliest in, latest in (`UFPSMagazineComponent`) |
| `-NFCamDebug=<yaw>,<pitch>,<distance>` | Camera turns around the operator |
| `-NFGripLog` | Logs how well gun, aim and left hand line up |
| `-NFWearSet=A,B`, `-NFWear=<name>:<values>`, `-NFWearShots` | Try gear and its position |
| `-NFMilitia` | The player wears the guards' clothes |
| `-NFSystemCheck` | Show the system check in the menu |

---

## 6. Making content

**Menu pictures:** `python Scripts/Menu/make_menu_art.py Saved/MenuArt` draws the mission posters and weapon icons, `python Scripts/Menu/make_blade_audio.py`
makes the blade's sounds, and `Scripts/Menu/import_menu_art.py` (tag `MenuArt`) imports both.

| You need | Do this |
|---|---|
| A prop, vehicle, gun or piece of gear | Trellis: [Scripts/Trellis](../Scripts/Trellis/README.md). 152 models are in `/Game/NobleFermi/Generated/<batch>/<category>/<name>`, at real size, facing +X |
| Walls, floors, rails, pipes, plants | A Blender script or boxes from the map script. Trellis gets long, hollow, thin and repeating shapes wrong |
| A sound | Python: `Scripts/Mission/audio_kit.py`, `make_audio.py`, `make_storm_audio.py` |
| An effect | `UFPSShotEffects` and a material from `Scripts/create_shot_effects.py` or `create_set_piece_effects.py` |
| An animation | Look in the sample and Lyra first (317 Lyra animations are already on our skeleton). Otherwise Blender, on the UEFN skeleton |
| A level | A script on top of `level_kit.py`. Steps in [CAMPAIGN_MISSIONS.md](CAMPAIGN_MISSIONS.md#how-to-build-a-mission) |

Blender is a portable 4.5.17 LTS in `%USERPROFILE%\tools\blender-4.5`, with 4.2.23 next to it as a backup. For both, and for working in an open Blender, see
[BLENDER_AND_UNREAL_MCP.md](BLENDER_AND_UNREAL_MCP.md).

---

## 7. Known traps

- **A feature in `FPSCharacter.cpp` may belong to the old body.** Check `bUseSampleLocomotion`.
- **The animation blueprint must keep its name.** The sample only accepts `SandboxCharacter_CMC_ABP`. A renamed copy no longer walks.
- **The operator's gun hides itself on death**, and weapon offsets in `AFPSWeaponBase` do not reach a gun that hangs in the hand.
- **`BP_FPSOperator` sets its own collision.** The body has to block the visibility channel, or bullets go through it (`SetupSampleLocomotionRig`).
- **Deleting a map from a script does not last.** `level_kit.open_empty` empties it instead.
- **Unreal hangs when it closes**, also without a window. Wait for the "done" line and stop the process.
- **Intel driver:** a mission that loads after the menu in the same process freezes the PC. `FPSMissionTravel` starts a new process. Do not "simplify" that.
- **Do not switch off eye adaptation** with `r.EyeAdaptationQuality 0`. The engine then ignores exposure too, and the moods and night vision with it.
- **First start after a change is slow:** shaders and meshes are prepared, sometimes for minutes. That is not a crash.
- **`Config/DefaultEngine.ini` has changes that are not committed**, on purpose. The line for shader model 6, which full graphics need, is one of them.
- **Two sessions in one folder:** switching the branch, or a build, affects the other one.

---

## 8. Starter prompt

Claude reads [AGENTS.md](../AGENTS.md) by itself through `CLAUDE.md`. For another tool, or to give a session a clear start, copy this and fill in the task:

```text
You are working on Noble Fermi, a third-person shooter in Unreal Engine 5.8 (C++), in D:\epuc\Projects\noble-fermi.

Read first, in this order:
1. AGENTS.md (the rules)
2. Docs/ROADMAP_SINGLE_PLAYER.md (the plan)
3. Docs/AGENT_STARTER_PROMPT_AND_PROJECT_STATE.md (how it fits together, known traps)
4. Docs/CAMPAIGN_MISSIONS.md, if you work on a mission

Your task: <item from the roadmap, for example "A1, the camera">
Your files: <lane from section 10 of the roadmap>
Done when: <the "done when" or picture test from the roadmap>

Before you start: run git status, see what others are working on, and leave it alone.
Check in the code that what you build on really runs on the current operator.
When you are done: build, run the test, look at the pictures yourself, and say what you did not test.
Do not commit or push without asking.
```
