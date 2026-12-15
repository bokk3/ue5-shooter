"""UE (headless): short ways to place things in a mission level. Import it from a map script, do not run it.

Used by create_set_piece_test.py. The set pieces are described in Source/NobleFermi/Mission/FPSMissionSetPieces.h.
"""
import unreal

BASE = "/Game/NobleFermi/Mission"
MOVABLE = unreal.ComponentMobility.MOVABLE
CANDELA = 16.0  # what the lights in the missions' layouts are multiplied with
V, R = unreal.Vector, unreal.Rotator

eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
CUBE, PLANE = (unreal.load_asset(f"/Engine/BasicShapes/{n}") for n in ("Cube", "Plane"))
_meshes = {}


def open_empty(path):
    if eal.does_asset_exist(path):  # deleting a map from a commandlet doesn't stick; empty it instead
        if not les.load_level(path):
            raise RuntimeError(f"could not open {path}")
        eas.destroy_actors(eas.get_all_level_actors())
    elif not les.new_level(path):
        raise RuntimeError(f"could not create {path}")


def mesh(name):
    if not _meshes:
        registry = unreal.AssetRegistryHelpers.get_asset_registry()
        for folder in ("/Game/NobleFermi/Generated", "/Game/Environment/Favela/Meshes", f"{BASE}/Meshes"):
            for d in registry.get_assets_by_path(folder, recursive=True):
                if str(d.asset_class_path.asset_name) == "StaticMesh":
                    _meshes[str(d.asset_name)] = str(d.package_name)
    if name not in _meshes:
        raise RuntimeError(f"mesh {name} does not exist")
    return unreal.load_asset(_meshes[name])


def sound(name):
    s = unreal.load_asset(f"{BASE}/Audio/S_Mis_{name}")
    if not s:
        raise RuntimeError(f"sound S_Mis_{name} does not exist")
    return s


def put(target, **props):
    """Sets properties; numbers that belong to a float are made one."""
    for k, v in props.items():
        if isinstance(v, int) and not isinstance(v, bool) and isinstance(target.get_editor_property(k), float):
            v = float(v)
        target.set_editor_property(k, v)
    return target


def spawn(cls, at, yaw=0.0, name=None, folder="", tags=(), pitch=0.0, roll=0.0, **props):
    a = eas.spawn_actor_from_class(cls, V(*at), R(roll=roll, pitch=pitch, yaw=yaw))
    if name:
        a.set_actor_label(name)
    a.set_folder_path(folder)
    a.tags = list(tags)
    return put(a, **props)


def static(what, at, yaw=0.0, name=None, folder="Props", tags=(), scale=1.0, material=None, collide=True, surface=None, moves=False, pitch=0.0, roll=0.0):
    a = spawn(unreal.StaticMeshActor, at, yaw, name, folder, tags, pitch, roll)
    c = a.static_mesh_component
    if moves or any(str(t).split(":")[0] in ("Sway", "Slides", "Floats", "Horizon", "Spin") for t in tags):
        c.set_mobility(MOVABLE)
    c.set_static_mesh(what)
    c.set_editor_property("cast_shadow", False)
    if material:
        c.set_material(0, unreal.load_asset(material))
    if not collide:
        c.set_collision_profile_name("NoCollision")
    if surface:
        c.set_editor_property("component_tags", [surface])
    a.set_actor_scale3d(V(*scale) if isinstance(scale, tuple) else V(scale, scale, scale))
    return a


def prop(name, x, y, floor, yaw=0.0, hang=False, **more):
    """A generated model standing on the floor, or hanging from it as a ceiling."""
    m = mesh("SM_" + name)
    b = m.get_bounding_box()
    return static(m, (x, y, floor - (b.max.z if hang else b.min.z) * more.get("scale", 1.0)), yaw, name, **more)


def box(x0, x1, y0, y1, z0, z1, material, name="Box", surface="Metal", **more):
    return static(CUBE, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), name=name, folder="Ship", material=material, surface=surface,
                  scale=((x1 - x0) / 100, (y1 - y0) / 100, (z1 - z0) / 100), **more)


def light(at, color, intensity, radius, tags=(), hidden=False, name="Light", cls=unreal.PointLight, pitch=0.0, yaw=0.0, parent=None):
    a = spawn(cls, at, yaw, name, "Lights", tags, pitch)
    c = a.light_component
    c.set_mobility(MOVABLE)
    c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    c.set_editor_property("intensity", intensity * CANDELA)
    c.set_editor_property("attenuation_radius", float(radius))
    c.set_light_color(unreal.LinearColor(*color, 1.0))
    c.set_editor_property("cast_shadows", False)
    c.set_editor_property("source_radius", 6.0)
    c.set_editor_property("max_draw_distance", 5500.0)
    c.set_editor_property("max_distance_fade_range", 900.0)
    if hidden:
        a.set_actor_hidden_in_game(True)
    if parent:
        a.attach_to_actor(parent, "", unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, False)
    return a


def mood(fog=0.02, start=100, fog_color=(0.01, 0.015, 0.02), key=0.0, key_color=(0.45, 0.62, 1.0), sky=0.3, exposure=0.7, jungle=0, town=0, sea=0, rain=0,
         lightning=0, dawn=0, x=0):
    return put(unreal.FPSMissionMood(), x=x, fog_density=fog, fog_start=start, fog_color=unreal.LinearColor(*fog_color, 1), key_light=key,
               key_color=unreal.LinearColor(*key_color, 1), sky_light=sky, dawn=dawn, exposure=exposure, jungle_sound=jungle, town_sound=town, sea_sound=sea,
               rain=rain, lightning=lightning)


def _box(x0, x1, y0, y1, z0, z1):
    return ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), V((x1 - x0) / 2, (y1 - y0) / 2, (z1 - z0) / 2)


def room(name, bounds, look, changes=(), **props):
    """changes: (event, mood, seconds)"""
    at, extent = _box(*bounds)
    return spawn(unreal.FPSMissionRoom, at, name=f"Room_{name}", folder="Mission", extent=extent, mood=look,
                 changes=[put(unreal.FPSMissionRoomChange(), event=e, mood=m, seconds=s) for e, m, s in changes], **props)


def door(name, x, y, floor, yaw=0.0, width=100.0, height=200.0, leaf=None, material=None, **props):
    """A door in an opening of width x height; (x, y) is the middle of the sill, and you go through it along yaw."""
    side = R(roll=0, pitch=0, yaw=yaw).get_right_vector()
    a = spawn(unreal.FPSMissionDoor, (x - side.x * width / 2, y - side.y * width / 2, floor), yaw, f"Door_{name}", "Mission", door_name=name,
              open_sound=sound("Door_Open"), close_sound=sound("Door_Close"), **props)
    where = unreal.Transform(location=V(0, width / 2, height / 2), rotation=R(roll=0, pitch=0, yaw=0), scale=V(0.07, width / 100, height / 100))
    a.set_leaf(leaf or CUBE, where, unreal.load_asset(material) if material else None)
    return a


def noise(name, at, wave, **props):
    return spawn(unreal.FPSMissionSound, at, name=f"Sound_{name}", folder="Mission", sound=sound(wave), **props)


def steam(name, bounds, **props):
    at, extent = _box(*bounds)
    if "leaks" in props:
        props["leaks"] = [V(*p) for p in props["leaks"]]
    return spawn(unreal.FPSMissionSteam, at, name=f"Steam_{name}", folder="Mission", extent=extent, **props)


def water(name, x0, x1, y0, y1, floor, levels, **props):
    """levels: (event, depth, seconds)"""
    return spawn(unreal.FPSMissionWater, ((x0 + x1) / 2, (y0 + y1) / 2, floor), name=f"Water_{name}", folder="Mission", extent=unreal.Vector2D((x1 - x0) / 2, (y1 - y0) / 2),
                 levels=[put(unreal.FPSMissionWaterLevel(), event=e, depth=d, seconds=s) for e, d, s in levels], **props)


GOALS = {"None": unreal.FPSMissionGoal.NONE, "Interact": unreal.FPSMissionGoal.INTERACT, "HoldOut": unreal.FPSMissionGoal.HOLD_OUT}


def zone(index, at, extent, area, objective, start, goal="None", point=(0, 0, 0), seconds=3, prompt="", after="", event="None", start_yaw=0.0, **props):
    spawn(unreal.FPSMissionZone, at, name=f"Zone_{index}_{area}", folder="Mission", index=index, extent=V(*extent), area_name=area, objective=objective, goal=GOALS[goal],
          goal_point=V(*point), goal_seconds=float(seconds), goal_prompt=prompt, objective_after_goal=after, done_event=event, **props)
    tag = f"Checkpoint{index}"
    spawn(unreal.PlayerStart, start, start_yaw, tag, "Mission", [tag], player_start_tag=tag)


def guard(event, x, y, floor, yaw=180.0, patrol=(), delay=0, sight=2000, leash=900, assault=False, name="DECK HAND", outfit=("TacticalCap", "ChestRig")):
    return spawn(unreal.FPSMissionGuardSpawn, (x, y, floor + 95), yaw, f"Guard_{event}", "Mission", spawn_event=event, spawn_delay=delay,
                 patrol_points=[V(*p) for p in patrol], sight_range=sight, leash_radius=leash, assault=assault, callsign=name, outfit=list(outfit))


def camera(name, at, yaw, pitch=0.0, raises=(), wait=0, late=None):
    a = spawn(unreal.CameraActor, at, yaw, name, "Tour", ["Tour", name] + [f"Raise:{e}" for e in raises] + ([f"Wait:{wait}"] if wait else []) + ([f"Late:{late}"] if late else []), pitch)
    put(a.camera_component, constrain_aspect_ratio=False, field_of_view=85)
    return a


def daylight():
    """Key light, sky light and fog, which the atmosphere drives."""
    key = spawn(unreal.DirectionalLight, (0, 0, 3000), -57, "KeyLight", "Atmosphere", pitch=-43)
    key.light_component.set_mobility(MOVABLE)
    put(key.light_component, cast_shadows=False, atmosphere_sun_light=False)
    sky = spawn(unreal.SkyLight, (0, 0, 2500), name="SkyLight", folder="Atmosphere").light_component
    sky.set_mobility(MOVABLE)
    put(sky, source_type=unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP, cubemap=unreal.load_asset("/Engine/EngineResources/GrayLightTextureCube"),
        lower_hemisphere_is_black=False, cast_shadows=False)
    fog = spawn(unreal.ExponentialHeightFog, (0, 0, 700), name="HeightFog", folder="Atmosphere").component
    put(fog, fog_height_falloff=0.04, fog_cutoff_distance=60000)


def finish(tag, path):
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    put(world.get_world_settings(), default_game_mode=unreal.load_class(None, "/Script/NobleFermi.FPSMissionGameMode"), kill_z=-5000)
    unreal.log(f"[{tag}] saved {les.save_current_level()}: {path}, {len(eas.get_all_level_actors())} actors")
    unreal.log(f"[{tag}] done")
