"""Imports the mission posters and weapon icons into /Game/NobleFermi/Menu and the blade's sounds into /Game/NobleFermi/FX.

  python Scripts/Menu/make_menu_art.py Saved/MenuArt
  python Scripts/Menu/make_blade_audio.py
  Scripts/run_ue_python.ps1 -Script Scripts/Menu/import_menu_art.py -Tag MenuArt
"""
import glob
import os

import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Saved", "MenuArt")
PICTURES = "/Game/NobleFermi/Menu"
SOUNDS = "/Game/NobleFermi/FX"


def run(path, folder):
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = folder
    task.destination_name = os.path.splitext(os.path.basename(path))[0]
    task.replace_existing = True
    task.automated = True
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset = unreal.load_asset(f"{folder}/{task.destination_name}")
    if not asset:
        raise RuntimeError(f"could not import {path}")
    return asset


count = 0
for path in sorted(glob.glob(os.path.join(SOURCE, "T_*.png"))):
    texture = run(path, PICTURES)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    texture.set_editor_property("never_stream", True)
    texture.set_editor_property("srgb", True)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
    count += 1
for path in sorted(glob.glob(os.path.join(SOURCE, "S_*.wav"))):
    unreal.EditorAssetLibrary.save_loaded_asset(run(path, SOUNDS), False)
    count += 1
unreal.log(f"[MenuArt] done: {count} files")
