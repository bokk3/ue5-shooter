"""Create or update the wearable definitions (/Game/NobleFermi/Wearables/DA_Wear_<Name>) for the generated gear.

This file is where each item's fit lives. Each entry gives the bone, and where the item's centre sits relative to
that bone in the character frame (forward, right, up in cm, upright and facing the character's forward in the
reference pose), plus a rotation (yaw, pitch, roll). The generated gear meshes have their pivot at the centre of
their bounds and face +X (Scripts/Trellis/clean_assets.py), so the centre is the placement's location.

Fitting loop:
  1. Try values live without rebuilding anything:
       UnrealEditor.exe NobleFermi.uproject /Game/NobleFermi/Maps/L_Range?Theater=Range?Bots=0 -game
         -NFWearSet=Helmet_HighCut_Tan,Headset -NFWear=Headset:2,0,11,0,0,0 -NFWearShots
     (Scripts/fit_wearables.ps1 wraps this.) Shots land in Saved/Screenshots/WearFit.
  2. Copy the values that fit into ITEMS below and re-run this script:
       UnrealEditor-Cmd.exe NobleFermi.uproject -run=pythonscript -script=Scripts/create_wearables.py -unattended -nullrhi
"""
import unreal

FOLDER = "/Game/NobleFermi/Wearables"
GEAR = "/Game/NobleFermi/Generated/03_OperatorGear"  # a category that starts with a slash is a folder of its own
COAST = "/Game/NobleFermi/Generated/10_WildCoast/Gear"
PORT = "/Game/NobleFermi/Generated/11_ContainerPort/Gear"
S = unreal.FPSWearableSlot

# name: (mesh category, mesh name, slot, bone, (forward, right, up), (yaw, pitch, roll), excludes, required slot)
ITEMS = {
    # Head. The NVG models were generated mounted on a helmet, so they are helmets themselves.
    "Helmet_HighCut_Tan":   ("Head", "Helmet_HighCut_Tan",   S.HEAD,  "head", (1, 0, 10), (0, 0, 0), [], None),
    "Helmet_HighCut_Black": ("Head", "Helmet_HighCut_Black", S.HEAD,  "head", (1, 0, 10), (0, 0, 0), [], None),
    "NVG_QuadTube":         ("Head", "NVG_QuadTube",         S.HEAD,  "head", (6, 0, 15), (0, 0, 0), [S.HEAD_TOP], None),
    "NVG_Binocular":        ("Head", "NVG_Binocular",        S.HEAD,  "head", (6, 0, 15), (0, 0, 0), [S.HEAD_TOP], None),
    "TacticalCap":          ("Head", "TacticalCap",          S.HEAD,  "head", (6, 0, 16), (0, 0, 0), [S.HEAD_TOP], None),
    "Headset":              ("Head", "Headset",              S.EARS,  "head", (2, 0, 11), (0, 0, 0), [], None),
    "Goggles":              ("Head", "Goggles",              S.EYES,  "head", (8, 0, 9), (0, 0, 0), [], None),
    "ShootingGlasses":      ("Head", "ShootingGlasses",      S.EYES,  "head", (5, 0, 9), (0, 0, 0), [], None),
    "GasMask":              ("Head", "GasMask",              S.FACE,  "head", (9, 0, 5), (0, 0, 0), [S.EYES], None),
    "HeavyHelmet":          (PORT, "Gear_HeavyHelmet",       S.HEAD,  "head", (4, 0, 3), (0, 0, 0), [S.HEAD_TOP, S.EYES, S.FACE], None),
    # Torso
    "PlateCarrier":         ("Torso", "PlateCarrier",        S.TORSO, "spine_03", (2, 0, 13), (0, 0, 0), [], None),
    "ChestRig":             ("Torso", "ChestRig",            S.TORSO, "spine_03", (8, 0, 10), (0, 0, 0), [], None),
    "AssaultBackpack":      ("Torso", "AssaultBackpack",     S.BACK,  "spine_03", (-17, 0, 6), (0, 0, 0), [], None),
    "ManpackRadio":         (COAST, "Gear_ManpackRadio",     S.BACK,  "spine_03", (-21, 0, 6), (180, 0, 0), [], None),
    "Radio":                ("Torso", "Radio",               S.BACK_RADIO, "spine_03", (-16, -10, 14), (0, 0, 0), [], None),
    "HeavyVest":            (PORT, "Gear_HeavyVest",         S.TORSO, "spine_03", (-3, 0, -15), (0, 0, 0), [], None),
    # Limbs: one definition per side, same mesh.
    "KneePad_L":            ("Limbs", "KneePad",  S.KNEE_L,  "calf_l", (8, 0, -2), (0, 0, 0), [], None),
    "KneePad_R":            ("Limbs", "KneePad",  S.KNEE_R,  "calf_r", (8, 0, -2), (0, 0, 0), [], None),
    "ElbowPad_L":           ("Limbs", "ElbowPad", S.ELBOW_L, "lowerarm_l", (-6, 0, -2), (180, 0, 0), [], None),
    "ElbowPad_R":           ("Limbs", "ElbowPad", S.ELBOW_R, "lowerarm_r", (-6, 0, -2), (180, 0, 0), [], None),
}

tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
made, updated = 0, 0
for name, (category, mesh_name, slot, bone, loc, rot, excludes, required) in ITEMS.items():
    folder = category if category.startswith("/") else f"{GEAR}/{category}"
    mesh_path = f"{folder}/{mesh_name}/StaticMeshes/SM_{mesh_name}"
    mesh = unreal.load_asset(mesh_path)
    if not mesh:
        unreal.log_warning(f"[Wearables] {name}: no mesh at {mesh_path}, skipped")
        continue
    asset_name = f"DA_Wear_{name}"
    path = f"{FOLDER}/{asset_name}"
    if eal.does_asset_exist(path):
        da = unreal.load_asset(path)
        updated += 1
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.FPSWearableDefinition)
        da = tools.create_asset(asset_name, FOLDER, unreal.FPSWearableDefinition, factory)
        made += 1
    da.set_editor_property("wearable_name", name)
    da.set_editor_property("display_name", name.replace("_", " "))
    da.set_editor_property("slot", slot)
    da.set_editor_property("mesh", mesh)
    da.set_editor_property("bone", bone)
    da.set_editor_property("placement", unreal.Transform(
        location=unreal.Vector(*loc), rotation=unreal.Rotator(roll=rot[2], pitch=rot[1], yaw=rot[0]), scale=unreal.Vector(1, 1, 1)))
    da.set_editor_property("excludes", excludes)
    da.set_editor_property("requires_slot", required is not None)
    if required is not None:
        da.set_editor_property("required_slot", required)
    eal.save_loaded_asset(da, only_if_is_dirty=False)

unreal.log(f"[Wearables] WEARABLES_DONE: {made} created, {updated} updated in {FOLDER}")
unreal.log("[Wearables] done")
