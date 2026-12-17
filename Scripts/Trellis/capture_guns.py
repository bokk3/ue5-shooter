"""Pictures of every gun in the operator's hands, without playing the game. Run it with capture_guns.ps1 (needs a real window).

The mannequin stands in the Lyra hold pose and holds the gun the way AFPSCharacter::AttachWeaponToOperatorHand does it. Two things
are missing compared to the game: the aim offset, so the barrel can be some degrees off, and the IK that puts the left hand on the
gun. The small red ball shows where the left hand will go, the green one the muzzle and the yellow one the ejection port.

Pictures: Saved/Screenshots/Guns/<asset>_<view>.png. Nothing is saved to the project.
"""
import os
import sys
import time

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gun_specs import GUNS, HELD_AT  # noqa: E402

LYRA = "/Game/Characters/UEFN_Mannequin/Animations/Lyra/Locomotion"
BODY = "/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin"
GRIP = unreal.Vector(*[v * 100.0 for v in HELD_AT])
# OperatorRifleGripInHand and OperatorPistolGripInHand in FPSCharacter.h
RIFLE = unreal.Transform(unreal.Vector(-5.654, 0.039, 0.418), unreal.Rotator(pitch=10.4, yaw=-170.0, roll=-15.6))
PISTOL = unreal.Transform(unreal.Vector(-5.705, -0.04, 0.203), unreal.Rotator(pitch=-8.34, yaw=174.826, roll=-14.722))
VIEWS = {  # the mannequin looks along +Y
    "right": (unreal.Vector(-150, 25, 135), unreal.Rotator(pitch=0, yaw=0, roll=0), 50),
    "left": (unreal.Vector(150, 25, 135), unreal.Rotator(pitch=0, yaw=180, roll=0), 50),
    "hands": (unreal.Vector(-58, 85, 150), unreal.Rotator(pitch=-18, yaw=-48, roll=0), 45),
}
WAIT, FIRST_WARM, WARM = 20.0, 60, 12
WIDTH, HEIGHT = 1000, 800
OUT = os.path.join(os.path.abspath(unreal.Paths.project_saved_dir()), "Screenshots", "Guns")
ONLY = {n for n in os.environ.get("NF_GUNS_ONLY", "").split(",") if n}

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
state = {"start": time.time(), "busy": False, "shots": None, "warm": 0, "first": True, "gun": []}


def spawn(cls, at=unreal.Vector(), rot=unreal.Rotator()):
    return eas.spawn_actor_from_class(cls, at, rot, transient=True)


def mesh_actor(mesh, at=unreal.Vector(), scale=1.0):
    actor = spawn(unreal.StaticMeshActor, at)
    comp = actor.static_mesh_component
    comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    comp.set_static_mesh(mesh)
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    return actor


def light(yaw, pitch, power):
    sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 400), unreal.Rotator(pitch=pitch, yaw=yaw, roll=0))
    sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_intensity(power)
    sun.light_component.set_editor_property("cast_shadows", power > 2.0)


def set_up():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    light(40, -40, 9.0)
    light(160, -25, 6.0)
    light(-80, -20, 5.0)
    sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 400))
    cube = unreal.load_asset("/Engine/MapTemplates/Sky/DaylightAmbientCubemap")
    comp = sky.light_component
    comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    comp.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    comp.set_editor_property("cubemap", cube)
    comp.set_intensity(3.0)
    comp.recapture_sky()
    sphere = unreal.load_asset("/Engine/BasicShapes/Sphere")
    cube_mesh = unreal.load_asset("/Engine/BasicShapes/Cube")
    for at, size in (((400, 0, 0), (0.1, 9, 9)), ((-400, 0, 0), (0.1, 9, 9)), ((0, -400, 0), (9, 0.1, 9)), ((0, 0, -2), (9, 9, 0.02))):
        wall = mesh_actor(cube_mesh, unreal.Vector(*at))
        wall.set_actor_scale3d(unreal.Vector(*size))
        wall.static_mesh_component.set_cast_shadow(False)

    target = unreal.RenderingLibrary.create_render_target2d(world, WIDTH, HEIGHT, unreal.TextureRenderTargetFormat.RTF_RGBA8)
    capture = spawn(unreal.SceneCapture2D)
    cam = capture.capture_component2d
    cam.set_editor_property("texture_target", target)
    cam.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cam.set_editor_property("capture_every_frame", False)
    look = cam.get_editor_property("post_process_settings")
    for name, value in (("auto_exposure_min_brightness", 1.0), ("auto_exposure_max_brightness", 1.0), ("motion_blur_amount", 0.0)):
        look.set_editor_property("override_" + name, True)
        look.set_editor_property(name, value)
    cam.set_editor_property("post_process_settings", look)

    poses = {k: unreal.load_asset(f"{LYRA}/{k}/MM_{k}_Idle_Hipfire") for k in ("Rifle", "Pistol")}
    os.makedirs(OUT, exist_ok=True)
    shots = [(gun, view) for gun in GUNS if GUNS[gun]["asset"] and (not ONLY or gun in ONLY) for view in VIEWS]
    state.update(world=world, target=target, capture=capture, body=None, poses=poses, shots=shots, shown=None, sphere=sphere)
    unreal.log(f"[GunShot] {len(shots)} pictures -> {OUT}")


def ball(parent, at, colour):
    dot = mesh_actor(state["sphere"], scale=0.018)
    material = unreal.MaterialLibrary.create_dynamic_material_instance(state["world"], unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial"))
    material.set_vector_parameter_value("Color", colour)
    dot.static_mesh_component.set_material(0, material)
    snap = unreal.AttachmentRule.SNAP_TO_TARGET
    dot.attach_to_component(parent, "", snap, snap, unreal.AttachmentRule.KEEP_WORLD, False)
    dot.set_actor_relative_location(at, False, True)
    return dot


def show(name):
    for actor in state["gun"]:
        eas.destroy_actor(actor)
    data = unreal.load_asset(f"/Game/Weapons/Data/{GUNS[name]['asset']}")
    pistol = data.get_editor_property("archetype") == unreal.FPSWeaponArchetype.PISTOL
    if state["body"]:  # a new one each time: a changed pose does not show on a body that already stands there
        eas.destroy_actor(state["body"])
    state["body"] = spawn(unreal.SkeletalMeshActor)
    skel = state["skel"] = state["body"].skeletal_mesh_component
    skel.set_skeletal_mesh_asset(unreal.load_asset(BODY))
    skel.set_update_animation_in_editor(True)
    skel.override_animation_data(state["poses"]["Pistol" if pistol else "Rifle"], False, False, 0.0, 1.0)

    gun = mesh_actor(data.get_editor_property("receiver_mesh"))
    snap = unreal.AttachmentRule.SNAP_TO_TARGET
    gun.attach_to_component(skel, "hand_r", snap, snap, unreal.AttachmentRule.KEEP_WORLD, False)
    held = unreal.Transform(GRIP * -1.0).multiply(PISTOL if pistol else RIFLE)
    gun.set_actor_relative_transform(held, False, True)
    root = gun.static_mesh_component
    state["gun"] = [gun]
    magazine = data.get_editor_property("magazine_mesh")
    if magazine:
        mag = mesh_actor(magazine)
        mag.attach_to_component(root, "", snap, snap, unreal.AttachmentRule.KEEP_WORLD, False)
        mag.set_actor_relative_location(data.get_editor_property("mag_well_socket_offset"), False, True)
        state["gun"].append(mag)
    state["gun"] += [
        ball(root, data.get_editor_property("left_hand_grip_transform").translation, unreal.LinearColor(1, 0, 0)),
        ball(root, data.get_editor_property("muzzle_socket_offset"), unreal.LinearColor(0, 1, 0)),
        ball(root, data.get_editor_property("ejection_port_offset"), unreal.LinearColor(1, 1, 0)),
    ]
    state["shown"] = name


def step():
    if time.time() - state["start"] < WAIT:
        return
    if state["shots"] is None:
        set_up()
        return
    if not state["shots"]:
        unreal.log("[GunShot] done")
        unreal.unregister_slate_post_tick_callback(state["handle"])
        unreal.EditorPythonScripting.set_keep_python_script_alive(False)
        return
    name, view = state["shots"][0]
    if state["shown"] != name:
        show(name)
        return
    at, rot, fov = VIEWS[view]
    cam = state["capture"].capture_component2d
    if state["warm"] == 0:
        state["capture"].set_actor_location_and_rotation(at, rot, False, True)
        cam.set_editor_property("fov_angle", fov)
    cam.capture_scene()
    state["warm"] += 1
    if state["warm"] < (FIRST_WARM if state["first"] else WARM):
        return
    asset = GUNS[name]["asset"]
    unreal.RenderingLibrary.export_render_target(state["world"], state["target"], OUT, f"{asset}_{view}.png")
    if view == "right":
        gun = state["gun"][0]
        barrel = gun.get_actor_forward_vector()
        hand = state["skel"].get_socket_location("hand_l").distance(state["gun"][-3].get_actor_location())
        unreal.log(f"[GunShot] {asset}: barrel ({barrel.x:.2f}, {barrel.y:.2f}, {barrel.z:.2f}), left hand {hand:.1f} cm from its point")
    state["shots"].pop(0)
    state["warm"], state["first"] = 0, False


def tick(_dt):
    if state["busy"]:
        return
    state["busy"] = True
    try:
        step()
    except Exception as e:  # noqa: BLE001  never leave the editor open on an error
        unreal.log_error(f"[GunShot] failed: {e}")
        unreal.log("[GunShot] done")
        unreal.unregister_slate_post_tick_callback(state["handle"])
        unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    finally:
        state["busy"] = False


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = unreal.register_slate_post_tick_callback(tick)
