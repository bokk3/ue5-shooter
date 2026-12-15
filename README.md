<p align="center">
  <img src="Docs/images/noble_fermi_logo.png" alt="NOBLE FERMI wordmark" width="760" />
</p>

# NOBLE FERMI

[![Release](https://img.shields.io/badge/Release-v0.4.2--alpha-FFEA00.svg?style=flat-square&logo=github)](https://github.com/bokk3/ue5-shooter/releases/tag/v0.4.2-alpha)
[![Engine](https://img.shields.io/badge/Unreal%20Engine-5.8-00E5FF.svg?style=flat-square&logo=unrealengine)](https://www.unrealengine.com/)
[![Language](https://img.shields.io/badge/Language-C%2B%2B20-FFB300.svg?style=flat-square&logo=cplusplus)](https://en.cppreference.com/w/cpp/20)
[![Status](https://img.shields.io/badge/Status-Pre--production%20prototype-FF2A54.svg?style=flat-square)]()

> **Noble Fermi** is a **third-person military shooter** in early development, built in Unreal Engine 5.8 C++. Its hook is the *Fermi* kit:
> - a **dive** with a **bubble of slow time**, in which bullets become slow enough to dodge
> - a **decoy** that draws fire, and that you can **swap places** with
>
> It is becoming a **single-player campaign of eight missions**. One mission can be played today. The [Status](#status) section says
> honestly how far along the rest is.

![Maré Escura](Docs/Screenshots/mission_mare_escura_play.jpg)

---

## Status

*Last checked: 14 December 2026, branch `visual-polish-pass`.*

| Area | Today | Plan |
|---|---|---|
| **Missions** | One: Maré Escura. Night jungle, a favela, out by boat at dawn. The second, Carga Negra (a freighter in a storm), is being built | Eight missions, more than an hour of play |
| **Around the missions** | The mission starts from the menu or from its own launcher | Mission select, saved progress, difficulty, briefings, radio voices |
| **Movement** | Motion matching, from Epic's Game Animation Sample | Slide, shoulder swap and a proper dive pose |
| **Weapons** | Eleven weapons with animated aiming, firing, reloading and throwing. The models in the hand are still the old ones | The new gun models, with real magazines and shell cases |
| **Enemies** | Guards who patrol, search, fight and warn each other | Use of cover, and eight more kinds of enemy, from a rusher to a helicopter |
| **Graphics** | Four presets and a switch per effect. Runs on integrated graphics; Lumen, ray tracing and virtual shadows on cards that can do it, not yet tested on one | Steel and concrete building kits, decals, Niagara effects |
| **Multiplayer** | Parked. Shooting, damage and gear work between two players on a listen server; the missions do not yet | The campaign is built so that co-op and PvP can come back without a rewrite |

---

## Roadmap

The plan is in **[Docs/ROADMAP_SINGLE_PLAYER.md](Docs/ROADMAP_SINGLE_PLAYER.md)**, the missions in
**[Docs/CAMPAIGN_MISSIONS.md](Docs/CAMPAIGN_MISSIONS.md)**. In short:

1. **Good hands:** camera, guns, reload, dive, death and a calm HUD
2. **Campaign frame:** mission list, saving, difficulty, briefings
3. **Carga Negra:** the mission that sets the quality bar
4. **Missions three to five,** then **six to eight**
5. **Finish:** balance, sound, a packaged build that runs on any PC

The older PvP plan is kept in [Docs/ROADMAP_0.5.md](Docs/ROADMAP_0.5.md).

---

## Building and running

The engine path is fixed to `D:\epuc\UE_5.8` in the `.bat` files. A fresh clone also needs Epic's free sample content, which is not in git:
see [Scripts/ThirdPartyContent](Scripts/ThirdPartyContent/README.md).

```powershell
.\Build_NobleFermi.bat     # compile (the launchers run this build)
.\Launch_Menu.bat          # main menu
.\Play_Mission.bat         # straight into Maré Escura
.\LaunchEditor.bat         # Unreal editor
```

The first start after an update takes a few minutes while Unreal prepares the shaders. More in [Docs/GETTING_STARTED.md](Docs/GETTING_STARTED.md).

## Controls

| Input | Action |
|---|---|
| `WASD`, mouse | Move, look |
| `Shift` | Sprint |
| `Ctrl` | Walk |
| `C` | Crouch |
| `Space` | Jump, climb |
| Left / right mouse button | Fire / aim |
| `R` | Reload |
| `1` `2` `3`, mouse wheel | Choose a weapon |
| `Tab` or `4` (hold) | Weapon wheel |
| `G` (hold and release) | Frag grenade |
| `T` (hold and release) | Flashbang |
| `Left Alt` | Dive with slow time |
| `Q`, then `Q` again | Send out a decoy, swap places with it |
| `E` (hold) | Use something, open a door (missions) |
| `N` / `F` | Night vision / flashlight (missions) |
| `Esc` or `P` | Pause menu |

## Repository layout

```
AGENTS.md            Rules for AI agents that work on the project
Config/              Engine, game and input settings
Content/             Our own maps, models, textures and sounds
Docs/                Plans and guides. Screenshots = real captures, ConceptArt = AI-made targets
Scripts/Mission/     Builds the mission levels, and tests them with a bot
Scripts/Trellis/     Generated models: from prompt to Unreal
Scripts/             Other Blender, Python and test scripts
Source/NobleFermi/   The game
Source/NobleFermiEditor/  Editor helper that builds the animation blueprint
web/, functions/     Website
```

## Screenshots

All images below are real captures from the game. AI-made **concept art** that shows the target lives in [`Docs/ConceptArt`](Docs/ConceptArt) and is never mixed in here.

**Maré Escura, tour of the level**
![Maré Escura tour](Docs/Screenshots/mission_mare_escura_tour.jpg)

**The operator in the default kit, on the range**
![Operator](Docs/Screenshots/operator_default_kit.png)

**Menu with the hangar**
![Command Center](Docs/Screenshots/menu_command_center.png)

---

## License

All rights reserved © 2026 Noble Fermi Studio.
