# Noble Fermi 0.5.0-alpha roadmap

> **Parked since 14 December 2026.** The single-player campaign comes first: [ROADMAP_SINGLE_PLAYER.md](ROADMAP_SINGLE_PLAYER.md).
>
> - **Track A** (online PvP) waits until the campaign is finished. What A1 found and fixed still holds.
> - **B1** (wearables) is in use. **B2** (loadouts) waits.
> - **B3** (real guns, magazines, optics) moved to the new roadmap as A2 and A3. The details below are still the instructions for it.
> - "Where things stand" is from November. Since then the operator moved to the UEFN Mannequin and the missions were added.

**Release goal:** two players on different networks join the same match. Each spawns in the loadout they picked in
the menu, with the gear and gun they chose. The gun reloads with a real magazine and carries a working optic. Both
players see each other's gear and gun.

Current version: 0.4.2 (`ProjectVersion=0.4.2.0`). Branch: `feat/pvp-foundation`.

## How the work is ordered

There are two tracks:

- **Track A (online PvP)** is the focus. It runs alongside everything else, because netcode bugs show up as soon as
  two players are in a match, and the earlier we find them the cheaper they are.
- **Track B (operator and arsenal)** runs in order, because each step builds on the one before:
  1. B1: wearables that fit the body.
  2. B2: a loadout selector that chooses those wearables and the guns.
  3. B3: guns with separate magazines and fitted attachments.

```
Track A  A1 two-player test ──► A2 net hardening ──► A3 internet play ──► A4 match flow
Track B  B1 wearables fit ──► B2 loadout selector ──► B3 guns: mags + optics
                                                                     └──► R release 0.5.0-alpha
```

Sizes are S (a day or two), M (about a week) and L (more than a week). They're rough guesses.

---

## Where things stand (checked in the code, Nov 2026)

| Area | State today |
| :--- | :--- |
| **Hosting** | `UFPSServerSubsystem::HostClientRoom` opens a listen server (`?listen?port=7777`), and `ConnectToServerByIP` joins by IP. The default `MapPath` is `/Game/Maps/TDM_Crash`, which doesn't exist. The combat maps are the procedural theaters (`?Theater=Rust`/`Coastal`). |
| **Server browser** | `SetupDefaultServerDirectory()` fills the list with made-up servers and IPs. `RequestServerList()` sends that list back as is. |
| **Dedicated server** | `NobleFermiServer.Target.cs` and a Dockerfile exist, but the engine at `D:\epuc\UE_5.8` is an installed build (`InstalledBuild.txt`), and an installed build can't compile a Server target. A dedicated server needs a source build of UE 5.8. |
| **Online services** | None: no OnlineSubsystem, EOS or Steam in `DefaultEngine.ini` or `Build.cs`. |
| **Shooting over the network** | The owning client predicts its shots and the server re-traces them in `ServerHandleClientShot`. The server doesn't rewind targets (no lag compensation) and doesn't check a shot's origin, direction or fire rate. |
| **RCON** | `RconPassword = "admin123"` is hard-coded. |
| **Character** | The runtime mesh is `SK_BaseMale` with the custom 21-bone skeleton. Gear is built from procedural meshes by `UFPSOperatorGearComponent`. Only the helmet is a real model: a Trellis model on the head bone, tuned with `-NFHelmet=...`. |
| **Generated gear (03_OperatorGear)** | Helmet_HighCut_Black/Tan, TacticalCap, Goggles, ShootingGlasses, Headset, GasMask, NVG_Binocular, NVG_QuadTube, PlateCarrier, ChestRig, AssaultBackpack, Radio, KneePad, ElbowPad, Glove, ArmorPlate. None of these are used in code yet. |
| **Loadouts** | `FFPSCustomClassLoadout` (primary and secondary with attachments, equipment, perks) and `UFPSLoadoutSelectWidget` exist, with default classes. The game mode doesn't read the chosen class, so everyone spawns with the same kit. |
| **Weapons** | `DA_W01`…`DA_W11` exist. `AFPSWeaponBase` already has `MagazineRoot`/`MagazineMesh` and `UFPSGunsmithComponent` replicates attachments to sockets. The data assets still use the older procedural meshes. |
| **Generated guns (01_Weapons)** | NF98_Carbine, VK74_Rifle, Falcon50_Sniper, Breacher12_Shotgun, Apex9_SMG, Spectre45_Pistol, Kestrel357_Revolver. Every gun has its magazine built into the mesh. Separate magazine meshes exist (Mag_NF98_30, Mag_VK74_30, Mag_Apex9_30, Mag_Spectre45_8, Mag_Falcon50_5). |
| **Generated attachments (02_Attachments)** | Optics: RedDot, Holographic, Scope_4x, Scope_8x, Magnifier_3x. Muzzles: Suppressor_Rifle, Suppressor_Pistol, MuzzleBrake. Others: Flashlight, LaserModule, Bipod, Sling, iron sights, Mag_Drum_50, Mag_Pistol_Extended_33. Missing: FlashHider, Grip_Vertical, Grip_Angled (rejected at generation). |

---

## Track A: online PvP

### A1. Two-player test and replication fixes (M), start now

The first job is to find out what breaks with two players in a match.

- [x] **Automated two-client test.** `Scripts/run_net_test.ps1` starts a listen server and a client on this machine
  (`UFPSNetTestSubsystem`, `-NFNetTest=Host|Client`). They duel on L_Range: the host fires, the client fires, then the
  host fires until the client is down. Both sides log health, shields, kills, deaths and worn gear, and each shot logs
  what its trace hit. A run takes 25 to 40 minutes here, mostly loading and shader compiles.
- [ ] **Check each system on the client side:**
  - [x] shot hit registration and damage, both ways. The server-side host shot and the client-predicted shot both
    land, and the damage replicates.
  - [x] death and respawn. The client dies, respawns with full health and its gear, and both sides agree on kills
    and deaths.
  - [x] gear replication, including the client's own choice sent to the server.
  - [ ] movement and aiming (the test teleports and sets aim; it doesn't walk)
  - [ ] killfeed and scoreboard on screen (the test screenshots leave out the UI)
  - [ ] reload, weapon switch, ADS
  - [ ] helmet pop (doesn't happen yet with a worn helmet, see B1)
  - [ ] range targets
  - [ ] Fermi abilities

  **Fixed:**
  - Nobody could shoot an operator. The `BP_FPSOperator` Blueprint (Game Animation Sample) set its capsule and body to
    ignore the visibility channel that weapon hitscan uses, so shots passed through players. The body now blocks it
    (`SetupSampleLocomotionRig`).

  **Found:**
  - Team assignment in `PostLogin` uses a `static` counter, so it carries over between matches in the same process.
  - With two game instances on this machine, a frame can stall for minutes while assets compile. The test uses
    600 s net timeouts. A real player on a cold cache could hit the default 60 s timeout on their first join.
- [ ] **Fix the host room's map.** Replace `TDM_Crash` with the real theaters, and stop showing a map that doesn't
  exist.
- [ ] **Test on two machines** over LAN, using `ConnectToServerByIP`.

**Done when** a two-machine LAN match plays a full TDM round with no errors in either log, and both players see the
same kills and scores.

### A2. Netcode hardening (M)

- [ ] **Lag compensation.** Keep about 1 s of hitbox history for each character on the server. When a client's shot
  arrives, rewind the targets to the client's view time (half the RTT plus interpolation delay), then re-trace.
- [ ] **Shot validation on the server.** Check that:
  - the shot starts near the shooter's camera,
  - the direction is close to the replicated aim,
  - the fire rate isn't above the weapon's RPM,
  - there's ammo left in the magazine.

  Log any shot that's rejected.
- [ ] **Network emulation runs.** Play the A1 test with `PktLag=60`, `120` and `200`, and with `PktLoss=2%`. Tune
  movement correction and hit registration until it feels fair at 120 ms.
- [ ] **RCON.** Remove the hard-coded password: read it from server config, and turn RCON off when no password is
  set.
- [ ] **Bandwidth check.** Run `stat net` with 12 players (bots fill the slots). Lower the replication rate and add
  relevancy for gear and cosmetic properties.

**Done when** headshots land reliably at 120 ms latency in emulation, and shots that fail validation are rejected
and logged.

### A3. Playing over the internet (M to L). **Decision needed**

Players behind home routers can't reach a listen server without help. The options:

| Option | What it takes | Pros | Cons |
| :--- | :--- | :--- | :--- |
| **1. Tailscale or port forwarding** | Nothing new: join with the host's Tailscale IP | Works today. Good for testing with friends. | Every player has to install Tailscale or set up their router. No matchmaking. |
| **2. EOS lobbies and P2P (recommended for 0.5)** | EOS plugin, Epic dev portal app, `NetDriverEOS` | NAT traversal and relay for free, lobbies and session search, works with the installed engine | An Epic dev account and product setup, plus a few days of integration. |
| **3. Dedicated servers** | Source build of UE 5.8, Linux cross-compile, a VPS | The real competitive setup: 128 tick and authoritative servers | A large engine build and hosting costs. Better as the main goal of 0.6. |

Recommendation: use option 1 right away so A1 and A2 can be tested over the internet, and build option 2 for the
release. Leave dedicated servers (option 3) for 0.6.

- [ ] **Host a session** (EOS lobby) from the host room: name, theater, max players, password.
- [ ] **Real server browser.** Replace the made-up list in `UFPSServerSubsystem` with an EOS session search, showing
  ping and player counts.
- [ ] **Join by invite or code.** A short room code shown in the host room.
- [ ] **Account link.** Link the EOS identity to the existing Cloudflare D1 account (`UFPSAuthSubsystem`) so stats
  and loadouts follow the player.

**Done when** a player on another network finds the match in the browser and joins without touching router
settings.

### A4. Match flow (M)

- [ ] **Lobby (pre-match room).** Players, ready state, theater and mode, and loadout changes before the match.
- [ ] **Warmup, then the match:** TDM to a score limit or time limit. Team balance when players join.
- [ ] **End of match.** Results screen with the scoreboard and MVP, then a rematch vote or a return to the lobby.
  Use seamless travel, so the lobby and players stay together.
- [ ] **Late joins and disconnects.** Joining mid-match, leaving without breaking the score, and losing the host
  (with a P2P listen server, the match ends cleanly).

**Done when** the same players can play three matches in a row without restarting the game.

---

## Track B: operator and arsenal

### B1. Wearables fit the body (M). First priority in Track B

The generated gear is rigid static meshes. Each piece attaches to one bone, with a fitting transform stored in data.

- [x] **`UFPSWearableDefinition` data asset and `UFPSWearableComponent`.** Each definition holds:
  - the mesh
  - the slot (head, head top, eyes, ears, face, torso, back, back radio, each knee, each elbow)
  - the bone and the placement
  - the slot rules (excludes, requires)

  The server owns what is worn and replicates it. An owning client sends its choice with `ServerSetWorn`, and the
  server enforces one item per slot. A worn head item replaces the built-in helmet. 17 definitions are in
  `/Game/NobleFermi/Wearables`. They are created from `Scripts/create_wearables.py`, which is where each fit lives.
  The operator wears a default kit until loadouts exist: tan helmet, headset, plate carrier, knee pads.
- [x] **Fitting tool.** `-NFWearSet=A,B,...` puts items on, and `-NFWear=Name:F,R,U,Yaw,Pitch,Roll,Scale` tries a
  placement live. `-NFWearShots` (wrapped by `Scripts/fit_wearables.ps1`) captures 10 views (body and head, front,
  sides, back) with a key light to `Saved/Screenshots/WearFit`. Still to add: run, crouch and ADS poses.
- [ ] **Fit the gear set:**
  - [x] Helmet black/tan, Headset, Goggles, PlateCarrier, KneePads, TacticalCap, ShootingGlasses, ChestRig,
    AssaultBackpack, ElbowPads, NVG_QuadTube, GasMask. They fit in the idle and rifle poses (10-angle captures).
  - [ ] NVG_Binocular uses the quad-tube placement and hasn't been looked at. The radio sits behind the backpack
    when both are worn, so only its antenna shows.
  - [ ] Helmet pop on a headshot, with a worn helmet. The pop still uses the built-in helmet component.
- [ ] **Clipping check.** Rigid torso gear on a bending spine will poke through in some poses. Attach to `spine_03`,
  allow some space between mesh and body, and check the extreme poses: full crouch, look up and down, sprint.
- [ ] **Remove what the real models replace.** Delete the procedural gear in `UFPSOperatorGearComponent` that the
  real models make redundant. Keep the BDU and camo material work.
- [ ] **Same gear everywhere.** The in-game character, the menu diorama (`AFPSCharacterPreviewActor`) and the
  gallery all use the same definitions.
- [ ] **Out of scope:** gloves (they need skinning, not rigid attachment), BattleBelt and DropLegHolster (not
  generated).

**Done when** a fully kitted operator has nothing visibly clipping in idle, run, crouch and ADS, in screenshots from
four angles.

### B2. Loadout selector (M). Priority once B1 is done

- [ ] **Extend the loadout data.** Add wearables to `FFPSCustomClassLoadout`: a definition per slot, plus camo.
  Keep 5 custom classes plus the default classes.
- [ ] **Menu loadout screen.** Choose the class, then:
  - primary, secondary, lethal, tactical
  - attachments for each gun
  - wearables for each slot

  Show a live 3D preview on the hangar diorama, and grey out invalid combinations using the slot rules.
- [ ] **Save loadouts locally** (SaveGame), then sync to the D1 account through `UFPSAuthSubsystem` when the player
  is signed in.
- [ ] **In-match class picker.** At spawn and respawn, open `UFPSLoadoutSelectWidget`. The change applies at the next
  spawn.
- [ ] **Apply on the server.** The client sends its class ID and loadout. The server validates it (the items exist,
  it is allowed in the mode) and spawns with it. The resulting gear and weapon choices replicate through PlayerState,
  so other players see them.

**Done when** a player builds a class in the menu, joins a match, spawns with it, and the other player sees the same
gear and gun.

### B3. Guns: magazines out, attachments fitted (L)

- [ ] **Remove the built-in magazines.** Add a Blender step to `clean_assets.py`: a magazine cut box per gun in
  `asset_specs.py` deletes the built-in magazine faces, and the hole is capped. Re-import as `SM_<Gun>`, and pair it
  with the existing `Mag_<Gun>` mesh. Guns that have no separate magazine model (Breacher12, Kestrel357) keep their
  shells or cylinder as they are.
- [ ] **Socket layout for each gun:** `Mag`, `Optic`, `Muzzle`, `Underbarrel`, `RailSide`, `Grip` (right hand),
  `Support` (left-hand IK). Add the sockets to the static meshes with a Python script, from values in
  `asset_specs.py`. A fitting tool (`-NFGunFit`) with the same turntable capture checks each gun with every
  attachment.
- [ ] **Switch the weapon data assets to the generated guns** (`DA_W01`…`DA_W07`). Check grip and aim alignment
  with `-NFActionTest`, using the same check that put the pistol barrel within 1° of the aim.
- [ ] **Magazine on reload.** Use the existing `MagazineRoot` with these reload steps:
  1. detach the magazine to the hand socket
  2. drop the old magazine (a physics actor that lives for a few seconds)
  3. insert the new magazine
  4. reattach

  This applies to 3P on all clients, timed to the Lyra reload montage notifies.
- [ ] **Optics that work:**
  - Each optic has an `EyePoint` socket. ADS lines the camera up with that point, not with the gun.
  - Red dot and holographic: a reticle material with depth that stays on target as the gun moves.
  - Scope_4x, Scope_8x, Magnifier_3x: for 0.5, an ADS zoom with a scope overlay and blacked-out edges. A
    picture-in-picture scope is a later upgrade.
- [ ] **Muzzle and rail attachments:**
  - suppressors (sound, muzzle flash, radar ping, using the existing stealth modifiers)
  - muzzle brake (recoil)
  - flashlight and laser (light and beam, replicated on and off)
  - bipod (deployed recoil)
- [ ] **Regenerate the missing attachments:** FlashHider, Grip_Vertical, Grip_Angled, using the Trellis pipeline's
  "describe the shape" prompt lessons. Only if B2 needs grips in 0.5; otherwise they wait.

**Done when** every primary gun reloads with a magazine visibly coming out and going in, and ADS through RedDot,
Holographic and Scope_4x puts the reticle on the point of impact at 25 m on `L_Range`.

---

## R. Release 0.5.0-alpha (S)

- [ ] **Version bump** in every place listed in `Docs/VERSIONING_AND_RELEASE_GUIDE.md`:
  - `README.md`
  - `DefaultGame.ini` (`ProjectVersion=0.5.0.0`)
  - `MainMenuWidget.cpp` header strip
  - `web/index.html`
- [ ] **Repackage.** `L_Range` and `L_AssetGallery` are already on the cook list. Add the generated content the
  loadouts use, and check that the package starts, hosts and joins.
- [ ] **Update `Launch_Menu.bat`** if the packaged build should become the default again.
- [ ] **Release.** Tag `v0.5.0-alpha`, write release notes, and update the download link.
- [ ] **Update `Docs/AGENT_STARTER_PROMPT_AND_PROJECT_STATE.md`**, and replace its old section 5 roadmap with a link
  to this file.

---

## Not in 0.5

These are pushed to 0.6 or later:

- Dedicated server builds and hosting (A3 option 3)
- Killstreaks
- New weapon archetypes (MP5SD, L86, Intervention, Vector)
- Bot AI work
- Fermi ability expansions
- Picture-in-picture scopes
- Skinned gloves and clothing
- Container40_Blue and Container_Open

## Open decisions

1. **Internet play.** Use EOS lobbies and P2P for 0.5 (recommended), with Tailscale for testing now? Or go straight
   to dedicated servers on a source-built engine?
2. **Grips.** Are vertical and angled grips needed in 0.5 loadouts? If so, they have to be regenerated first.
3. **Number of classes.** How many custom classes, and are any locked behind progression in the economy
   (`UFPSEconomySubsystem`)?
