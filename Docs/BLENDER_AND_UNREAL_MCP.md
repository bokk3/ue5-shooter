# Blender MCP and Unreal MCP

With an MCP server, an agent can work directly in an open Blender or Unreal window: look at the model, change it, look again. This
document says what we use it for and how to set it up on the development laptop.

**State on 14 December 2026: both are set up on the development laptop.** Blender MCP is tested: an agent could describe the open scene and move an
object, and safe mode blocked files, programs and the network. Unreal MCP is tested too: it offered 52 toolsets and listed
the 135 actors of `L_Range`. Both were then used from a session in the Claude app, Blender with version 4.5.17, and both worked.

---

## When to use which

| Job | Tool |
|---|---|
| Cleaning, scaling, cutting magazines, building kits, baking shading | Blender **script**, no window. `blender -b --factory-startup -P <script>` |
| Posing the dive, slide and takedown, placing sockets on guns, shaping one kit piece | **Blender MCP** |
| Building levels, importing, changing many assets | Unreal **script**: `.\Scripts\run_ue_python.ps1 -Script <script> -Tag <tag>` |
| Looking around in an open level, trying a light or a material | **Unreal MCP** (optional) |

**Nothing lives only in Blender.** Whatever is made through the MCP is saved as a source file, exported by a script in `Scripts/`, and
imported the normal way. Otherwise nobody can make it again.

---

## Which Blender

**Blender 4.5.17 LTS is the default since 14 December 2026.** It gets fixes until July 2027. Support for 4.2 ended in July 2026.

| | Folder | Settings and add-ons |
|---|---|---|
| **4.5.17 LTS, the default** | `%USERPROFILE%\tools\blender-4.5` | Inside that folder, under `portable` |
| 4.2.23 LTS, the backup | `%USERPROFILE%\tools\blender` | `%APPDATA%\Blender Foundation\Blender\4.2` |

- `blender` in a terminal and the shortcut on the desktop start 4.5. A terminal or app that was already open keeps starting 4.2 until it is
  opened again.
- **Do not go to Blender 5 on this laptop.** Blender 5.0 asks for Intel graphics of the 7th generation or newer, and the HD Graphics 520 is the 6th.
- **Compared on 14 December**, the same scripts in both versions: the 11 animations, the 12 favela meshes and 4 models through `clean_assets.py`
  came out the same. Two favela meshes store their faces in another order, and the normals of the models differ by less than 0.001.
- **Not compared yet:** importing the results into Unreal, and the operator, soldier, player body, hangar, coastal, menu and weapon scripts. If one
  of those gives something odd, run it with the 4.2 above and compare.
- **Back to 4.2:** in the user variable `Path`, change `tools\blender-4.5` to `tools\blender`. The old value is in
  `%USERPROFILE%\tools\PATH-before-blender-4.5.txt`.

---

## Blender MCP

There are two servers:

| | Community: MCP for Blender | Official: Blender Lab |
|---|---|---|
| Needs | Blender 3.0 or newer, Python 3.10 or newer, `uv` | Blender 5.1 or newer |
| Works with our Blender 4.5.17 | **Yes** | No |
| Source | [github.com/ahujasid/mcp-for-blender](https://github.com/ahujasid/mcp-for-blender) | [blender.org/lab/mcp-server](https://www.blender.org/lab/mcp-server/) |

**We use the community one**, version 2.5.2, because it works with 4.5 LTS. The official add-on
[says itself](https://projects.blender.org/lab/blender_mcp) that it needs at least Blender 5.1.0.

The official one is also in the Claude app, as the extension **Blender**. It does nothing with Blender 4.5, and it uses the same port. Switch it off in the
app's settings under Extensions, so that nobody picks the wrong one. It could take over later, on a PC that can run Blender 5.1.

### What to know

- It lets an agent **run any Python code inside Blender**, with your rights on this PC. Save your work first.
- It listens on port 9876 on this PC only, **without a password**. Do not open that port in the firewall or forward it.
- It has a **safe mode** that checks each script first and blocks reading and writing files directly, starting programs and using the network.
  Modelling, rendering, importing and exporting still work. The settings below switch it on.
- It sends anonymous usage statistics unless you switch that off. The settings below do.
- It also has tools that generate models and images through outside services. We do not use those: we have our own Asset Studio.
- Blender has to be **open with a window**, and only one server can run at a time. Our own scripts run Blender without a window, and then the add-on
  stays quiet.

**The Antigravity bridge is switched off since 14 December.** It was an older door into Blender 4.2, on port 9877; Blender 4.5 never had it.
It ran any code it got, had no safe mode, and accepted requests from web pages. Its file is still in the `scripts\startup` folder of Blender 4.2, as `antigravity_bridge.py.off`. Take `.off` away to get it
back, for example when Antigravity needs Blender. If port 9877 is open again without that, Antigravity has put the file back itself.

### Install (one time)

Already done on the development laptop. For another PC; it downloads software from the internet, so ask the owner first.

1. Install `uv`, the tool that runs the server:

   ```powershell
   winget install --id=astral-sh.uv -e
   ```

2. Open a **new** terminal. Give `uv` a folder of its own, and put the add-on into Blender:

   ```powershell
   $env:UV_PYTHON_INSTALL_DIR = "$env:USERPROFILE\tools\uv\python"; $env:UV_CACHE_DIR = "$env:USERPROFILE\tools\uv\cache"; $env:UV_PYTHON_PREFERENCE = "only-managed"; uvx --python 3.11 mcp-for-blender@2.5.2 install-addon
   ```

   Not on `D:`: that disk is exFAT, and `uv` needs a kind of link that exFAT does not have. And not in `%APPDATA%`, where the Claude app keeps new folders to
   itself.

   For our 4.5, which keeps its add-ons in its own folder, the file `blender_mcp.py` was copied from the add-ons of 4.2 to
   `%USERPROFILE%\tools\blender-4.5\portable\scripts\addons`. Do that again after an update of the add-on.

3. In Blender: Edit > Preferences > Add-ons, and tick **Interface: MCP for Blender**. Leave "Allow Telemetry" off.

4. Tell Claude about it, in `.mcp.json` in the project folder. Keep what is already in there, such as `unreal-mcp`:

   ```json
   {
     "mcpServers": {
       "blender": {
         "command": "${LOCALAPPDATA}\\Microsoft\\WinGet\\Packages\\astral-sh.uv_Microsoft.Winget.Source_8wekyb3d8bbwe\\uvx.exe",
         "args": ["--python", "3.11", "mcp-for-blender@2.5.2"],
         "env": {
           "UV_PYTHON_INSTALL_DIR": "${USERPROFILE}\\tools\\uv\\python",
           "UV_CACHE_DIR": "${USERPROFILE}\\tools\\uv\\cache",
           "UV_PYTHON_PREFERENCE": "only-managed",
           "BLENDER_MCP_SAFE_MODE": "1",
           "BLENDERMCP_NO_UPDATE_CHECK": "1",
           "DISABLE_TELEMETRY": "true"
         }
       }
     }
   }
   ```

   Python 3.11 is on purpose: the laptop has 3.14, and the project warns that its parts may not install on the very newest one. The version is fixed too, so
   that it does not change by itself; on 14 December alone there were six new ones. Do not commit the file without asking.

5. Start a **new** Claude session and allow the server when asked.

**To undo it:** take `blender` out of `.mcp.json`, untick the add-on, run `winget uninstall astral-sh.uv` and delete `%USERPROFILE%\tools\uv`. The
preferences of Blender 4.2 from before are in `userpref.before-mcp.blend`, next to `userpref.blend`.

### Use

1. Open Blender. The add-on starts its server by itself. To check: press `N` in the 3D view and open the **MCP for Blender** tab. If it is not
   running, click **Start MCP Server**.
2. Ask for something small first: "what is in the scene?". The answer must name the objects that you see.
3. For work on the operator, import the skeleton that the animation is for: the UEFN Mannequin. Animations made on another skeleton do not fit.

**It works when** the agent can describe the open scene, move an object while you watch, and the result goes through the normal export and import into
Unreal.

### If it does not connect

| Problem | Try |
|---|---|
| `uvx` is not found | Open a new terminal. In `.mcp.json`, use the full path as above |
| The server is there, but Blender does not answer | Is the add-on ticked, and does its tab say that the server runs? |
| Claude shows no Blender tools at all | The server may wait for approval: `& "$env:USERPROFILE\.local\bin\claude.exe" mcp get blender` then says "Pending approval". Put it in the user settings, as was done for Unreal below |
| Claude has Blender tools, but they cannot connect | It may be the official extension. Ours has the tools `get_scene_info` and `execute_blender_code` |
| "Connection to Blender lost" on the first question after Blender was closed and opened | Ask again. The server still held the old connection |
| It worked yesterday | Is a second Claude session also using it? Only one at a time |
| The install fails on a missing part | Clear what is left of it with `uv cache clean mcp-for-blender`, then try again |
| A script is blocked | That is safe mode. Do that step with a normal script in `Scripts/`, do not switch safe mode off |
| Antivirus warning or firewall question | Say no to access from the network. It only needs this PC |

---

## Unreal MCP (optional)

Unreal 5.8 comes with its own server, the plugin **Unreal MCP** (`ModelContextProtocol`), which is experimental. Our scripts already do nearly everything
without an open editor, and the editor is heavy on this laptop. So this is something to try, not something to wait for.

- The plugin and a set of toolsets are **switched on in `NobleFermi.uproject`** since 14 December. That change is not committed yet.
- **Open Unreal first, then start a new Claude session.** The server starts together with the editor (the setting `bAutoStartServer` is on). If not, type
  `ModelContextProtocol.StartServer` in the editor's console.
- It also starts with Unreal scripts that run without a window. Let those finish before you use it in the editor: they share one port.
- Address: `http://127.0.0.1:8000/mcp`. No password, this PC only.
- Claude knows the address from the user settings, so in every project. This command put it there:

  ```powershell
  & "$env:USERPROFILE\.local\bin\claude.exe" mcp add --transport http --scope user unreal-mcp http://127.0.0.1:8000/mcp
  ```

  It is in `.mcp.json` as well, but servers in that file can wait for approval ("Pending approval"). One in the user settings does not.
- Claude sees only three tools: `list_toolsets`, `describe_toolset` and `call_tool`. All the others are reached through those three, so that is not a fault.

| Problem | Try |
|---|---|
| Is the server running? | `& "$env:USERPROFILE\.local\bin\claude.exe" mcp get unreal-mcp` must say **Connected**. "ECONNREFUSED" means that Unreal is closed or still starting |
| Connected, but this session has no Unreal tools | Start a new session while Unreal is open. If that does not help, quit the Claude app from the icon next to the clock and open it again |
| `call_tool` complains about a missing parameter | Ask `describe_toolset` first and fill in every required one, also when it is empty. `find_actors` wants `name`, `tag` and `collision_channels` |

- **It must never be needed to play or build the game.** Part of the plugin also loads in the game itself, so before a build for others, limit these plugins to
  the editor in `NobleFermi.uproject` with `"TargetAllowList": ["Editor"]`.

More: [Epic's documentation](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor). That page describes 5.9, so names can differ
from 5.8. The commands above were checked in the plugin's source in `D:\epuc\UE_5.8`.
