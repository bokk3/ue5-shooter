# Getting started

How to play the game, change it and build it. The plan is in [ROADMAP_SINGLE_PLAYER.md](ROADMAP_SINGLE_PLAYER.md), the rules for agents in
[AGENTS.md](../AGENTS.md).

---

## Play

All of these are in the project folder. Double-click them, or run them in PowerShell.

| You want | Run |
|---|---|
| The main menu | `.\Launch_Menu.bat` |
| Straight into mission one, Maré Escura | `.\Play_Mission.bat` |
| Mission one from the square with the radio | `.\Play_Mission.bat -NFMissionZone=4` |

- **The first start after an update takes a few minutes.** Unreal prepares the shaders. After that it is much faster.
- **The launcher looks at your graphics card.** A strong card gets DirectX 12 with all effects, anything else the light DirectX 11 version. You can change
  everything in the settings; what your PC cannot do is grey, with the reason.
- **On Intel graphics the mission opens in a new window** when you start it from the menu. That is on purpose: otherwise the driver freezes the PC.
- `.\Launch_Menu.bat -packaged` starts the packaged build. That one is from November and has no missions.

### Controls

| Key | Action |
|---|---|
| `WASD`, mouse | Move, look |
| `Shift` / `Ctrl` / `C` | Sprint / walk / crouch |
| `Space` | Jump, climb |
| Left / right mouse button | Fire / aim |
| `R` | Reload |
| `1` `2` `3`, mouse wheel | Choose a weapon |
| `Tab` or `4` (hold) | Weapon wheel |
| `G` (hold and release) | Frag grenade: hold longer, and it goes off sooner |
| `T` (hold and release) | Flashbang |
| `Left Alt` | Dive with slow time |
| `Q`, then `Q` again | Send out a decoy, swap places with it |
| `E` (hold) | Use something, open a door |
| `N` / `F` | Night vision / flashlight |
| `Esc` or `P` | Pause menu |
| `Enter` / `Backspace` | On the end screen: play again / back to the menu |

`E`, `N` and `F` only work in missions.

### Tips for Maré Escura

- Crouch in the jungle. Guards hear running and shooting, and see your flashlight from far away.
- Night vision shows warm bodies.
- If you die, you go back to the last place whose name appeared on screen.

---

## Set up a new PC

The engine and the project together take tens of gigabytes, so use a disk with room.

1. **Unreal Engine 5.8** from the Epic launcher. The `.bat` files and scripts expect it in `D:\epuc\UE_5.8`. Somewhere else means changing that path in
   them.
2. **Visual Studio 2022** with "Desktop development with C++" and a Windows 10 or 11 SDK.
3. **Git with Git LFS**, then clone the project. The maps, models and sounds come through LFS.
4. **Epic's sample content.** The Game Animation Sample and Lyra are free, but may not be in our repository. Follow
   [Scripts/ThirdPartyContent](../Scripts/ThirdPartyContent/README.md), including the last step for the animation blueprint. Without it the character does
   not work.
5. **Build** with `.\Build_NobleFermi.bat`, then start `.\Launch_Menu.bat`.

`Config/DefaultEngine.ini` on the development PC has changes that are not in git. One of them, shader model 6 for DirectX 12, is needed for full graphics.
Ask for that file if you test on a strong graphics card.

---

## Build

| What | Command |
|---|---|
| The editor version. The launchers run this one | `.\Build_NobleFermi.bat` |
| The game version, needed for packaging | `.\build_temp.bat` |
| Open the Unreal editor | `.\LaunchEditor.bat` |

### Package

This makes a version that runs without Unreal, in `Packaged\Windows`:

```powershell
$env:DOTNET_ROOT = "D:\epuc\UE_5.8\Engine\Binaries\ThirdParty\DotNet\10.0\win-x64"
& "D:\epuc\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$PWD\NobleFermi.uproject" -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=$PWD\Packaged" -unversionedcookedcontent
```

This was last done in November, before the missions existed.

**The missions are not in the package yet.** Their maps have to be added to `MapsToCook` in `Config/DefaultGame.ini` first. That is planned for the last
phase of the roadmap. Version numbers and release steps are in [VERSIONING_AND_RELEASE_GUIDE.md](VERSIONING_AND_RELEASE_GUIDE.md).

---

## Test

| What | Command |
|---|---|
| A bot plays the mission | `.\Scripts\Mission\test_mission.ps1 -Map L_Mission_MareEscura -Mode Play` |
| Pictures of every spot | `.\Scripts\Mission\test_mission.ps1 -Map L_Mission_MareEscura -Mode Tour` |

All other tests and switches are in
[AGENT_STARTER_PROMPT_AND_PROJECT_STATE.md](AGENT_STARTER_PROMPT_AND_PROJECT_STATE.md#5-building-running-and-testing).

---

## Multiplayer

Parked. You can still host a listen server from the menu and join it by IP address, but it is a test version: no lag compensation, and the server list in
the menu is made up. A dedicated server cannot be built with this engine installation. See [ROADMAP_0.5.md](ROADMAP_0.5.md).
