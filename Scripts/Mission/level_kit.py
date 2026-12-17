"""UE (headless): short ways to place things in a mission level. Import it from a map script, do not run it.

Used by create_set_piece_test.py. The set pieces are described in Source/NobleFermi/Mission/FPSMissionSetPieces.h.
"""
import math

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


def ledge(x, y, floor, size, yaw=0.0, cover=None, name="Ledge"):
    """Makes cover climbable: the sample's own traversable block around it, invisible. size is (along x, along y, height) in cm.

    While climbing, the sample lets the operator pass through the block and nothing else. So the cover itself (an actor) stops
    blocking bodies and the block does that instead. Bullets and eyes still meet the cover and not the block.
    """
    kind = unreal.load_asset("/Game/Levels/LevelPrototyping/LevelBlock_Traversable")
    if not kind:
        return None  # no sample content on this PC
    a = eas.spawn_actor_from_class(kind.generated_class(), V(0, 0, 0), R(0, 0, 0))
    _, half = a.get_actor_bounds(False)
    scale = a.get_actor_scale3d()
    a.set_actor_scale3d(V(*(s * want / max(2 * h, 1) for s, want, h in zip((scale.x, scale.y, scale.z), size, (half.x, half.y, half.z)))))
    middle, half = a.get_actor_bounds(False)  # where the block sits around its own origin
    turn = math.radians(yaw)
    a.set_actor_location_and_rotation(
        V(x - middle.x * math.cos(turn) + middle.y * math.sin(turn), y - middle.x * math.sin(turn) - middle.y * math.cos(turn), floor + half.z - middle.z),
        R(roll=0, pitch=0, yaw=yaw), False, True)
    a.set_actor_label(name)
    a.set_folder_path("Ledges")
    a.set_actor_hidden_in_game(True)
    for c in a.get_components_by_class(unreal.PrimitiveComponent):
        for channel in (unreal.CollisionChannel.ECC_VISIBILITY, unreal.CollisionChannel.ECC_CAMERA):
            c.set_collision_response_to_channel(channel, unreal.CollisionResponseType.ECR_IGNORE)
    if cover:
        cover.static_mesh_component.set_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN, unreal.CollisionResponseType.ECR_IGNORE)
    return a


def climb_over(a, always=False):
    """A ledge for this static mesh actor when it is chest-high cover, standing up and not too big. always: whatever its size."""
    m, at, turned, scale = a.static_mesh_component.static_mesh, a.get_actor_location(), a.get_actor_rotation(), a.get_actor_scale3d()
    if not m or abs(turned.pitch) > 4 or abs(turned.roll) > 4:
        return None
    b = m.get_bounding_box()
    size = ((b.max.x - b.min.x) * scale.x, (b.max.y - b.min.y) * scale.y, (b.max.z - b.min.z) * scale.z)
    if not always and not (55 <= size[2] <= 150 and min(size[:2]) >= 45 and 60 <= max(size[:2]) <= 400):
        return None
    turn, mx, my = math.radians(turned.yaw), (b.min.x + b.max.x) / 2 * scale.x, (b.min.y + b.max.y) / 2 * scale.y
    return ledge(at.x + mx * math.cos(turn) - my * math.sin(turn), at.y + mx * math.sin(turn) + my * math.cos(turn), at.z + b.min.z * scale.z,
                 size, turned.yaw, a, "Ledge_" + a.get_actor_label())


def prop(name, x, y, floor, yaw=0.0, hang=False, climb=None, **more):
    """A generated model standing on the floor, or hanging from it as a ceiling. Chest-high cover can be climbed over; climb=True
    or False overrules that."""
    m = mesh("SM_" + name)
    b = m.get_bounding_box()
    a = static(m, (x, y, floor - (b.max.z if hang else b.min.z) * more.get("scale", 1.0)), yaw, name, **more)
    still = a.static_mesh_component.get_editor_property("mobility") != MOVABLE
    if climb or (climb is None and still and not hang and more.get("collide", True)):
        climb_over(a, bool(climb))
    return a


def box(x0, x1, y0, y1, z0, z1, material, name="Box", surface="Metal", **more):
    return static(CUBE, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), name=name, folder="Ship", material=material, surface=surface,
                  scale=((x1 - x0) / 100, (y1 - y0) / 100, (z1 - z0) / 100), **more)


def stairs(x0, x1, y0, y1, z0, z1, material, rise=15.0):
    """Stairs along X from (x0, z0) to (x1, z1). You see steps; you walk on an invisible slope, which keeps the camera still."""
    count = max(1, round(abs(z1 - z0) / rise))
    run, step = (x1 - x0) / count, (z1 - z0) / count
    for i in range(count):
        top = z0 + step * (i + 1 if step > 0 else i)
        a, b = sorted((x0 + run * i, x0 + run * (i + 1)))
        box(a, b, y0, y1, top - 35, top, material, "Step", collide=False)
    length, angle = math.hypot(x1 - x0, z1 - z0), math.atan2(z1 - z0, abs(x1 - x0))
    slope = static(CUBE, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2 + 6 - 10 / math.cos(angle)), 0.0 if x1 > x0 else 180.0, "Slope", "Ship", surface="Metal",
                   scale=(length / 100, (y1 - y0) / 100, 0.2), pitch=math.degrees(angle))
    slope.set_actor_hidden_in_game(True)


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
    b = (leaf or CUBE).get_bounding_box()  # any model, flattened and stretched into the opening
    thick = 14 if leaf else 7
    s = V(thick / (b.max.x - b.min.x), width / (b.max.y - b.min.y), height / (b.max.z - b.min.z))
    where = unreal.Transform(location=V(-(b.min.x + b.max.x) / 2 * s.x, width / 2 - (b.min.y + b.max.y) / 2 * s.y, -b.min.z * s.z),
                             rotation=R(roll=0, pitch=0, yaw=0), scale=s)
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


GOALS = {"None": unreal.FPSMissionGoal.NONE, "Interact": unreal.FPSMissionGoal.INTERACT, "HoldOut": unreal.FPSMissionGoal.HOLD_OUT,
         "Collect": unreal.FPSMissionGoal.COLLECT}


def find(name, label, model, x, y, floor, yaw=0.0, zone=-1, scale=1.0, vanishes=True, glow=0.12):
    """Something to take with [E]: a part that a zone with the goal Collect needs, or (zone -1) one of the mission's hidden things.
    A weak light on it goes out once it is taken."""
    a = spawn(unreal.FPSMissionFind, (x, y, floor), yaw, f"Find_{name}", "Mission", label=label, zone=zone, found_event=f"Found_{name}", vanishes=vanishes)
    m = mesh("SM_" + model)
    a.set_model(m, scale)
    if glow:
        light((x, y, floor + m.get_bounding_box().max.z * scale + 45), (1.0, 0.82, 0.45), glow, 260, tags=[f"Remove:Found_{name}"], name="FindGlow")
    return a


def target(name, at, label, prompt, zone, seconds=4, marker="", stay=0, radius=700, stay_prompt="", stay_text="", start="None"):
    """Something to work on by holding [E], for a zone with the goal Collect; its targets can be done in any order. at: where the
    hands go. stay: after that somebody has to stay near for so long. Raises Found_<name> when it is done."""
    return spawn(unreal.FPSMissionFind, at, name=f"Target_{name}", folder="Mission", label=label, prompt=prompt, marker_text=marker or name.upper(), zone=zone,
                 found_event=f"Found_{name}", use_seconds=float(seconds), stay_seconds=float(stay), stay_radius=float(radius), stay_prompt=stay_prompt, stay_text=stay_text,
                 start_event=start)


def crane(name, a, b, load, travel, beam, yaw=0.0, hook="CraneHook", steel=None, **props):
    """Carries load (a model) from a to b and back, over people's heads. With drop_event: hangs above a, and is dropped on b once."""
    c = spawn(unreal.FPSMissionCrane, a, yaw, f"Crane_{name}", "Mission", place_a=V(*a), place_b=V(*b), travel_z=float(travel), beam_z=float(beam), **props)
    c.set_look(mesh("SM_" + load), mesh("SM_" + hook) if hook else None, unreal.load_asset(steel) if steel else None)
    return c


def blast(name, event, points, smoke_at=None, **props):
    """Explosions at these points, one after the other, and black smoke for the rest of the mission."""
    return spawn(unreal.FPSMissionBlast, smoke_at or points[0], name=f"Blast_{name}", folder="Mission", start_event=event, points=[V(*p) for p in points], **props)


def keep_out(x0, x1, y0, y1, z0, z1):
    """A wall nobody sees: for people, not for bullets or eyes."""
    a = static(CUBE, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), name="KeepOut", folder="Blockers", scale=((x1 - x0) / 100, (y1 - y0) / 100, (z1 - z0) / 100))
    a.static_mesh_component.set_collision_profile_name("InvisibleWall")
    a.set_actor_hidden_in_game(True)
    return a


def zone(index, at, extent, area, objective, start, goal="None", point=(0, 0, 0), seconds=3, prompt="", after="", event="None", start_yaw=0.0, **props):
    spawn(unreal.FPSMissionZone, at, name=f"Zone_{index}_{area}", folder="Mission", index=index, extent=V(*extent), area_name=area, objective=objective, goal=GOALS[goal],
          goal_point=V(*point), goal_seconds=float(seconds), goal_prompt=prompt, objective_after_goal=after, done_event=event, **props)
    tag = f"Checkpoint{index}"
    spawn(unreal.PlayerStart, start, start_yaw, tag, "Mission", [tag], player_start_tag=tag)


def guard(event, x, y, floor, yaw=180.0, patrol=(), delay=0, sight=2000, leash=900, assault=False, rusher=False, name="DECK HAND", outfit=("TacticalCap", "ChestRig"), lamp=False,
          calls="None", sniper=False, heavy=False, only_if="None", unless="None"):
    """calls: he carries a radio, and raises this event when he is left alone with it. only_if, unless: comes only if that event has, or has
    not, happened before his own."""
    return spawn(unreal.FPSMissionGuardSpawn, (x, y, floor + 95), yaw, f"Guard_{event}", "Mission", spawn_event=event, spawn_delay=delay,
                 patrol_points=[V(*p) for p in patrol], sight_range=sight, leash_radius=leash, assault=assault, rusher=rusher, lamp=lamp, sniper=sniper, heavy=heavy, if_event=only_if, unless_event=unless, call_event=calls, callsign=name, outfit=list(outfit))


def searchlight(name, at, yaw, down, housing="Deck_Searchlight", scale=1.0, **props):
    """A sweeping light that calls the guards. at is where the beam starts, down how far it looks down (degrees)."""
    a = spawn(unreal.FPSMissionSearchlight, at, yaw, f"Searchlight_{name}", "Mission", pitch=-down, **props)
    a.set_housing(mesh("SM_" + housing), scale)
    return a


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
