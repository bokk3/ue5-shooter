"""UE (headless): build /Game/NobleFermi/Maps/L_Mission_MareEscura from Saved/MissionArt/layout.json.

  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\create_mission_map.py -Tag MissionMap

Run make_layout.py and import_mission_assets.py first. Re-running rebuilds the level from scratch.
"""
import json
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import level_kit  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
with open(os.path.join(ROOT, "Saved", "MissionArt", "layout.json"), encoding="utf-8") as f:
    L = json.load(f)
MAP = "/Game/NobleFermi/Maps/L_Mission_MareEscura"
BASE = "/Game/NobleFermi/Mission"
FAVELA = "/Game/Environment/Favela"
CUBE = "/Engine/BasicShapes/Cube"
V, R = unreal.Vector, unreal.Rotator

eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(msg):
    unreal.log(f"[MissionMap] {msg}")


if eal.does_asset_exist(MAP):  # deleting a map from a commandlet doesn't stick; empty it instead
    if not les.load_level(MAP):
        raise RuntimeError(f"could not open {MAP}")
    eas.destroy_actors(eas.get_all_level_actors())
elif not les.new_level(MAP):
    raise RuntimeError(f"could not create {MAP}")

registry = unreal.AssetRegistryHelpers.get_asset_registry()
meshes = {"Cube": CUBE}
for folder in ("/Game/NobleFermi/Generated", f"{FAVELA}/Meshes", f"{BASE}/Meshes"):
    for d in registry.get_assets_by_path(folder, recursive=True):
        if str(d.asset_class_path.asset_name) == "StaticMesh":
            meshes[str(d.asset_name)] = str(d.package_name)
MATERIALS = {"Bark": f"{BASE}/Materials/MI_Mis_Bark", "Pier": f"{FAVELA}/Materials/MI_Favela_Wood"}
missing = set()


def load_mesh(name):
    path = meshes.get(name)
    if not path:
        missing.add(name)
        return None
    return unreal.load_asset(path)


def spawn(cls, loc, rot=None, name=None, folder="", tags=()):
    a = eas.spawn_actor_from_class(cls, V(*loc), rot or R(roll=0, pitch=0, yaw=0))
    if name:
        a.set_actor_label(name)
    a.set_folder_path(folder)
    if tags:
        a.tags = list(tags)
    return a


def static(name, folder, mesh, loc, rot=None, scale=1.0, tags=(), collide=True, cull=0, surface=None):
    a = spawn(unreal.StaticMeshActor, loc, rot, name, folder, tags)
    c = a.static_mesh_component
    c.set_static_mesh(mesh)
    c.set_editor_property("cast_shadow", False)
    if not collide:
        c.set_collision_profile_name("NoCollision")
    if cull:
        c.set_editor_property("ld_max_draw_distance", cull)
    if surface:
        c.set_editor_property("component_tags", [surface])
    a.set_actor_scale3d(V(scale, scale, scale))
    return a


# ---------------------------------------------------------------------------------------------------------- light
key = spawn(unreal.DirectionalLight, (0, 0, 3000), R(roll=0, pitch=-43, yaw=-57), "KeyLight", "Atmosphere")
key.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
key.light_component.set_editor_property("cast_shadows", False)
key.light_component.set_editor_property("atmosphere_sun_light", False)
key.light_component.set_intensity(0.6)
sky = spawn(unreal.SkyLight, (0, 0, 2500), name="SkyLight", folder="Atmosphere")
sc = sky.light_component
sc.set_mobility(unreal.ComponentMobility.MOVABLE)
sc.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
sc.set_editor_property("cubemap", unreal.load_asset("/Engine/EngineResources/GrayLightTextureCube"))
sc.set_editor_property("lower_hemisphere_is_black", False)
sc.set_editor_property("cast_shadows", False)
sc.set_editor_property("light_color", unreal.Color(r=140, g=185, b=255, a=255))
fog = spawn(unreal.ExponentialHeightFog, (0, 0, 700), name="HeightFog", folder="Atmosphere")
fog.component.set_editor_property("fog_height_falloff", 0.04)
fog.component.set_editor_property("fog_cutoff_distance", 60000.0)

# -------------------------------------------------------------------------------------------------------- terrain
n = 0
for name in sorted(meshes):
    if name.startswith("SM_Mis_Terrain_"):
        _, _, _, cx, cy = name.split("_")
        surface = "Sand" if int(cx) >= 9 else "Concrete" if int(cx) in (6, 7, 8) and cy == "1" else None
        static(name[7:], "Terrain", load_mesh(name), (-3000 + int(cx) * 3000 + 1500, -9000 + int(cy) * 6000 + 3000, 0), surface=surface)
        n += 1
log(f"{n} terrain chunks")
static("Sea", "Sky", load_mesh("SM_Mis_Sea"), (25000, 0, 0), tags=["MissionSky"], collide=False)
static("SkyDome", "Sky", load_mesh("SM_Mis_SkyDome"), (12000, 0, 0), scale=1.6, tags=["MissionSky"], collide=False)
static("Sugarloaf", "Sky", load_mesh("SM_Mis_Island_0"), (43000, -9500, -100), collide=False)
static("IslandFar", "Sky", load_mesh("SM_Mis_Island_1"), (52000, 12000, -100), R(roll=0, pitch=0, yaw=60), collide=False)
river = static("River", "Sky", unreal.load_asset("/Engine/BasicShapes/Plane"), (11700, 0, 775), R(roll=0, pitch=0, yaw=-9.1), tags=["MissionSky"], collide=False)
river.static_mesh_component.set_material(0, unreal.load_asset(f"{BASE}/Materials/MI_Mis_River"))
river.set_actor_scale3d(V(20, 180, 1))

# ------------------------------------------------------------------------------------------------------ instances
total = 0
for k, items in L["instances"].items():
    mesh_name, material, collide, cull = k.split("|")
    mesh = load_mesh(mesh_name)
    if not mesh:
        continue
    a = spawn(unreal.FPSMissionInstances, (0, 0, 0), name=f"{mesh_name}_{material}_{collide}", folder="Instances")
    comp = a.get_editor_property("instances")
    comp.set_static_mesh(mesh)
    if mesh_name == "Cube":
        mat = unreal.load_asset(f"{FAVELA}/Materials/MI_Favela_{material}")
        if not mat:
            raise RuntimeError(f"MI_Favela_{material} missing")
        comp.set_material(0, mat)
    comp.set_editor_property("cast_shadow", False)
    # The pier and bridge carry the player on flat boxes (decks); the Tent mesh is thin enough to collide as it is.
    if collide == "0" or mesh_name == "SM_Mis_Pier":
        comp.set_collision_profile_name("NoCollision")
    else:
        comp.set_collision_profile_name("BlockAll")
    if int(cull):
        comp.set_cull_distances(int(int(cull) * 0.8), int(cull))
    if mesh_name == "Cube" or mesh_name == "SM_Mis_Pier":
        comp.set_editor_property("component_tags", ["Wood" if mesh_name == "SM_Mis_Pier" else "Concrete"])
    custom_count = len(items[0]) - 9
    transforms, custom = [], []
    for i in items:
        transforms.append(unreal.Transform(location=V(*i[0:3]), rotation=R(pitch=i[3], yaw=i[4], roll=i[5]), scale=V(*i[6:9])))
        custom += i[9:]
    a.add_copies(transforms, custom_count, custom)
    total += len(items)
log(f"{total} instances in {len(L['instances'])} actors")

# ---------------------------------------------------------------------------------------------------------- props
for i, p in enumerate(L["props"]):
    mesh = load_mesh("SM_" + p["name"])
    if not mesh:
        continue
    a = static(f"{p['name']}_{i}", "Props", mesh, (p["x"], p["y"], p["z"]), R(pitch=p["pitch"], yaw=p["yaw"], roll=p["roll"]), p["scale"], p["tags"], cull=p["cull"])
    b = mesh.get_bounding_box()
    if abs(b.min.z) > 3:  # not every prop has its pivot on the floor
        a.add_actor_world_offset(V(0, 0, -b.min.z * p["scale"]), False, True)
    if p["hidden"]:
        a.set_actor_hidden_in_game(True)
    elif not p["tags"]:  # a tag means that the game mode moves it, hides it or blows it up
        level_kit.climb_over(a)

# ---------------------------------------------------------------------------------------------------- point lights
CANDELA = 16.0
for i, l in enumerate(L["lights"]):
    a = spawn(unreal.PointLight, (l["x"], l["y"], l["z"]), name=f"Light_{i}", folder="Lights", tags=l["tags"])
    c = a.point_light_component
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    c.set_editor_property("intensity", l["intensity"] * CANDELA)
    c.set_editor_property("attenuation_radius", l["radius"])
    c.set_light_color(unreal.LinearColor(*l["color"], 1.0))
    c.set_editor_property("cast_shadows", False)
    c.set_editor_property("source_radius", 8.0)
    c.set_editor_property("max_draw_distance", 5500.0)
    c.set_editor_property("max_distance_fade_range", 900.0)
    if l["hidden"]:
        a.set_actor_hidden_in_game(True)

for i, t in enumerate(L["texts"]):
    a = spawn(unreal.TextRenderActor, (t["x"], t["y"], t["z"]), R(roll=0, pitch=0, yaw=t["yaw"]), f"Sign_{i}", "Props")
    r = a.text_render
    r.set_text(t["text"])
    r.set_world_size(t["size"])
    r.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    r.set_editor_property("vertical_alignment", unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
    r.set_text_render_color(unreal.Color(r=t["color"][0], g=t["color"][1], b=t["color"][2], a=255))

# ------------------------------------------------------------------------------------------------- invisible boxes
cube = unreal.load_asset(CUBE)
for kind, boxes, profile in (("Wall", L["blockers"], "InvisibleWall"), ("Deck", L["decks"], "BlockAll")):
    for i, (x, y, z, yaw, sx, sy, sz) in enumerate(boxes):
        a = spawn(unreal.StaticMeshActor, (x, y, z), R(roll=0, pitch=0, yaw=yaw), f"{kind}_{i}", "Blockers")
        c = a.static_mesh_component
        c.set_static_mesh(cube)
        c.set_collision_profile_name(profile)
        c.set_editor_property("cast_shadow", False)
        c.set_editor_property("component_tags", ["Wood"])
        a.set_actor_scale3d(V(sx / 100, sy / 100, sz / 100))
        a.set_actor_hidden_in_game(True)

# ------------------------------------------------------------------------------------------------------- gameplay
GOAL = {"None": unreal.FPSMissionGoal.NONE, "Interact": unreal.FPSMissionGoal.INTERACT, "HoldOut": unreal.FPSMissionGoal.HOLD_OUT}
for z in L["zones"]:
    a = spawn(unreal.FPSMissionZone, z["pos"], name=f"Zone_{z['index']}_{z['area']}", folder="Mission")
    for k, v in dict(index=z["index"], extent=V(*z["extent"]), area_name=z["area"], objective=z["objective"], goal=GOAL[z["goal"]], goal_point=V(*z["point"]),
                     goal_seconds=float(z["seconds"]), goal_prompt=z["prompt"], objective_after_goal=z["after"], done_event=z["event"] or "None").items():
        a.set_editor_property(k, v)
for s in L["starts"]:
    tag = f"Checkpoint{s['index']}"
    a = spawn(unreal.PlayerStart, s["pos"], R(roll=0, pitch=0, yaw=s["yaw"]), tag, "Mission", [tag])
    a.set_editor_property("player_start_tag", tag)
for i, g in enumerate(L["guards"]):
    x, y, z = g["pos"]
    a = spawn(unreal.FPSMissionGuardSpawn, (x, y, z + 95), R(roll=0, pitch=0, yaw=g["yaw"]), f"Guard_{i}_{g['event']}", "Mission")
    for k, v in dict(spawn_event=g["event"], spawn_delay=float(g["delay"]), patrol_points=[V(*q) for q in g["patrol"]], sight_range=float(g["sight"]),
                     leash_radius=float(g["leash"]), assault=g["assault"], callsign=g["name"], outfit=g["outfit"]).items():
        a.set_editor_property(k, v)
route = spawn(unreal.FPSMissionRoute, (0, 0, 0), name="Route", folder="Mission")
route.set_editor_property("points", [V(*q) for q in L["route"]])
for c in L["cameras"]:
    a = spawn(unreal.CameraActor, c["pos"], R(roll=0, pitch=c["pitch"], yaw=c["yaw"]), c["name"], "Tour", ["Tour", c["name"]])
    a.camera_component.set_editor_property("constrain_aspect_ratio", False)
    a.camera_component.set_editor_property("field_of_view", 85.0)

mood_actor = spawn(unreal.FPSMissionAtmosphere, (0, 0, 0), name="Atmosphere", folder="Atmosphere")
moods = []
for m in L["moods"]:
    s = unreal.FPSMissionMood()
    for k, v in dict(x=m["x"], fog_density=m["fog"], fog_start=m["start"], fog_color=unreal.LinearColor(*m["fogcolor"], 1), key_light=m["key"],
                     key_color=unreal.LinearColor(*m["keycolor"], 1), sky_light=m["sky"], dawn=m["dawn"], exposure=m["exposure"], jungle_sound=m["jungle"],
                     town_sound=m["town"], sea_sound=m["sea"]).items():
        s.set_editor_property(k, float(v) if isinstance(v, int) else v)
    moods.append(s)
mood_actor.set_editor_property("moods", moods)
for prop_name, sound in (("jungle_loop", "Jungle"), ("town_loop", "Town"), ("sea_loop", "Sea"), ("tension_loop", "Tension"), ("combat_loop", "Combat")):
    mood_actor.set_editor_property(prop_name, unreal.load_asset(f"{BASE}/Audio/S_Mis_{sound}_Loop"))

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
settings = world.get_world_settings()
settings.set_editor_property("default_game_mode", unreal.load_class(None, "/Script/NobleFermi.FPSMissionGameMode"))
settings.set_editor_property("kill_z", -5000.0)
if missing:
    unreal.log_error(f"[MissionMap] meshes not found, skipped: {sorted(missing)}")
saved = les.save_current_level()
log(f"saved {saved}: {len(eas.get_all_level_actors())} actors")
log("done")
