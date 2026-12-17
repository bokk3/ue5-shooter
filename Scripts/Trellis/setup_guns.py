"""UE (headless): put the fitted Trellis guns on the weapon data assets.

First fit_guns.py (Blender) and import_assets.py with NF_TRELLIS_CLEAN=<...>\\SourceArt\\Trellis\\_Fitted, then:
  Scripts\\run_ue_python.ps1 -Script Scripts\\Trellis\\setup_guns.py -Tag Guns

Sets the meshes, the points on the gun and the sockets from gun_specs.py. Ammo, damage and recoil stay as they are.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gun_specs import GUNS, HELD_AT  # noqa: E402

ROOT = "/Game/NobleFermi/Generated/01_Weapons"


def find_mesh(category, name):
    path = f"{ROOT}/{category}/{name}/StaticMeshes/SM_{name}"
    mesh = unreal.load_asset(path)
    if not mesh:
        raise RuntimeError(f"missing {path}")
    return mesh


def in_unreal(point, spec):
    """Metres in Blender (right side on -Y) to centimetres in Unreal (right side on +Y), with the grip where the hand is."""
    p = [held + (a - grip) * spec.get("scale", 1.0) for a, grip, held in zip(point, spec["grip"], HELD_AT)]
    return unreal.Vector(p[0] * 100.0, -p[1] * 100.0, p[2] * 100.0)


def set_socket(mesh, name, at):
    socket = mesh.find_socket(name)
    if not socket:
        socket = unreal.new_object(unreal.StaticMeshSocket, outer=mesh)
        socket.set_editor_property("socket_name", name)
        mesh.add_socket(socket)
    socket.set_editor_property("relative_location", at)


def main():
    failed = []
    for name, spec in GUNS.items():
        if not spec["asset"]:
            continue
        try:
            data = unreal.load_asset(f"/Game/Weapons/Data/{spec['asset']}")
            if not data:
                raise RuntimeError(f"missing {spec['asset']}")
            gun = find_mesh("Weapons", name)
            points = {
                "Muzzle": ("muzzle_socket_offset", in_unreal(spec["muzzle"], spec)),
                "Optic": ("optic_socket_offset", in_unreal(spec["optic"], spec)),
                "Eject": ("ejection_port_offset", in_unreal(spec["eject"], spec)),
            }
            data.set_editor_property("receiver_mesh", gun)
            if "magazine" in spec:
                well = spec["magazine"].get("well") or spec["cut"]["point"]
                well = (well[0], spec["magazine"]["at"][1], well[2])
                points["Mag"] = ("mag_well_socket_offset", in_unreal(well, spec))
                data.set_editor_property("magazine_mesh", find_mesh("Magazines", spec["magazine"]["name"]))
            elif "own_magazine" in spec:
                points["Mag"] = ("mag_well_socket_offset", in_unreal(spec["cut"]["point"], spec))
                data.set_editor_property("magazine_mesh", find_mesh("Magazines", spec["own_magazine"]))
            else:
                data.set_editor_property("magazine_mesh", None)
            for socket, (prop, at) in points.items():
                data.set_editor_property(prop, at)
                set_socket(gun, socket, at)
            for side, at in (("right_hand", spec["grip"]), ("left_hand", spec["left_hand"])):
                prop = f"{side}_grip_transform"
                grip = data.get_editor_property(prop)
                grip.set_editor_property("translation", in_unreal(at, spec))
                data.set_editor_property(prop, grip)
                set_socket(gun, "Grip" if side == "right_hand" else "Support", in_unreal(at, spec))
            unreal.EditorAssetLibrary.save_loaded_asset(gun, only_if_is_dirty=False)
            unreal.EditorAssetLibrary.save_loaded_asset(data, only_if_is_dirty=False)
            box = gun.get_bounding_box()
            unreal.log(f"[Guns] {spec['asset']}: {name}, x {box.min.x:.1f} to {box.max.x:.1f}, z {box.min.z:.1f} to {box.max.z:.1f} cm, "
                       + ", ".join(f"{k} ({v.x:.1f}, {v.y:.1f}, {v.z:.1f})" for k, (_, v) in points.items()))
        except Exception as e:  # noqa: BLE001  keep going; report it
            failed.append(name)
            unreal.log_error(f"[Guns] {name} failed: {e}")
    unreal.log(f"[Guns] done, failed {len(failed)}: {failed}")


main()
