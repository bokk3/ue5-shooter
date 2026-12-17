# Noble Fermi: rules for agents

Third-person military shooter in Unreal Engine 5.8 and C++. One person owns it, agents build it.

**What we are doing now: a single-player campaign of eight missions, over an hour of play.** Multiplayer is parked, but everything is
built so that it can come back.

| Read this | When |
|---|---|
| [Docs/ROADMAP_SINGLE_PLAYER.md](Docs/ROADMAP_SINGLE_PLAYER.md) | Always first: the plan, the order, what "done" means |
| [Docs/CAMPAIGN_MISSIONS.md](Docs/CAMPAIGN_MISSIONS.md) | Working on a mission |
| [Docs/MISSION_2_ASSETS.md](Docs/MISSION_2_ASSETS.md) | Working on Carga Negra |
| [Docs/AGENT_STARTER_PROMPT_AND_PROJECT_STATE.md](Docs/AGENT_STARTER_PROMPT_AND_PROJECT_STATE.md) | How the code fits together, known traps, every test command |
| [Scripts/Trellis/README.md](Scripts/Trellis/README.md) | Making or importing models |
| [Scripts/ThirdPartyContent/README.md](Scripts/ThirdPartyContent/README.md) | Animations, or setting up a new PC |
| [Docs/BLENDER_AND_UNREAL_MCP.md](Docs/BLENDER_AND_UNREAL_MCP.md) | Working in an open Blender or Unreal |

Documents with "historic" or "parked" at the top are background only. When a document and the code disagree, the code is right: fix the
document.

## Agreements with the owner

- **Ask before every commit and every push.** Stay on the current branch unless asked to switch.
- **Leave out of commits:** `Config/DefaultEngine.ini`, `functions/`, `web/`, `wrangler.toml`, `SourceArt/Trellis/`. Never commit third-party content
  (Game Animation Sample, Lyra). Check the size of large files before pushing.
- **Never use `git add -A` or `git add .`** `SourceArt/Trellis/` is several GB and is not in `.gitignore`. Add files by name.
- **Other sessions work in this same folder.** Run `git status` first. Changes you did not make belong to someone else: do not edit, revert,
  stash or commit them. Who owns which files is in [section 10 of the roadmap](Docs/ROADMAP_SINGLE_PLAYER.md#10-branches-and-working-side-by-side).
- **Never close a game that the owner has open.** Stop only the processes you started.
- **Low fps on this laptop is normal.** Build, do not chase frame rate.
- **Build the best-looking version anyway**, with a switch per system and a replacement that runs on the laptop (`UFPSGraphicsOptions`).
- **The Asset Studio token** is in `%USERPROFILE%\.nf_studio_token`. Never print it or put it on a command line.
- **Ask before downloading or installing** anything.
- Answer in the language of the owner's last message, Dutch or English, in plain words.

## Build and test

Engine: `D:\epuc\UE_5.8`, an installed build. Project: `D:\epuc\Projects\noble-fermi`. Windows, PowerShell 5.1.

```powershell
.\Build_NobleFermi.bat                                                    # editor target: what the launchers run
.\build_temp.bat                                                          # game target
.\Scripts\run_ue_python.ps1 -Script Scripts\Mission\create_mission_map.py -Tag Mission     # run a script in Unreal, no window
.\Scripts\Mission\test_mission.ps1 -Map L_Mission_MareEscura -Mode Play   # the bot plays the mission
.\Scripts\Mission\test_mission.ps1 -Map L_Mission_MareEscura -Mode Tour   # pictures of every spot
.\Play_Mission.bat                                                        # play it yourself
```

- One build and one running game at a time. The laptop has 16 GB of memory.
- Put temporary files on `D:\epuc\Temp`. `C:` is nearly full.
- **"It compiles" is not done.** Run it, read the log, and look at the pictures.

## Rules for the code

1. **The server decides, clients show.** Rules in the game mode, facts everyone must see in a replicated game state, looks on each PC.
2. **No keys in a game mode, no `GetPlayerPawn(this, 0)` in rules or guards, no `SetGlobalTimeDilation`.** Facts of a mission
   go into `AFPSMissionGameState`, keys into `UFPSMissionPlayerComponent`. All eight rules are in [section 7 of the roadmap](Docs/ROADMAP_SINGLE_PLAYER.md#7-multiplayer-first-rules).
3. **No engine changes**, and no new experimental plugin that the game needs to run.
4. **Levels are scripts.** Do not edit a generated `.umap` by hand: change the script in `Scripts/Mission/` and run it again.
5. **Reuse first:** `level_kit.py`, `FPSMissionSetPieces.h`, `UFPSShotEffects`, `UFPSWearableComponent`.
6. **New behaviour goes into its own component**, not into `FPSCharacter.cpp` (3,700 lines).
7. **No PvP work** (matchmaking, lag compensation, killstreaks, gold) until the campaign is finished. Do not delete it either.

## Traps

- **`FPSCharacter.cpp` holds two characters.** The current operator has `bUseSampleLocomotion` set. Everything behind `if (!bUseSampleLocomotion)` is the old
  one and does not run. Check that before you believe that a feature exists.
- **The operator's animation blueprint is not in git.** It is the sample's `SandboxCharacter_CMC_ABP`, changed by a script. Without the sample's content the
  operator does not work, so a fresh clone or git worktree cannot run the game.
- **Unreal often hangs when it closes.** The scripts wait for a "done" line and then stop the process. Do the same.
- **Intel graphics hang when a mission loads after the menu**, so the mission starts as a new process (`FPSMissionTravel`).
- **Do not search through the engine's source recursively.** `D:` is a slow disk. Search one folder.
- **Do not trust older documents** about 128 tick, dedicated servers, the 21-bone body or `C:\...\Documents\antigravity`.
