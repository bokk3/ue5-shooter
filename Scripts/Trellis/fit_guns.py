"""Blender (headless): take the built-in magazine out of a Trellis gun, leave a real hole, and put the grip where the hand is.

  blender -b --factory-startup -P Scripts/Trellis/fit_guns.py -- <clean_root> <out_root> [names...]

Reads the output of clean_assets.py and gun_specs.py. Writes <out_root>/01_Weapons/Weapons/<Gun>.glb and
<out_root>/01_Weapons/Magazines/<Mag>.glb, which import_assets.py imports over the old ones (NF_TRELLIS_CLEAN=<out_root>).
The magazine gets its pivot at the edge of the magazine well. Logs FIT lines, and a picture per gun in <out_root>/_check.
"""
import os
import sys
from math import radians

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gun_specs import FINISH, GUNS, HELD_AT  # noqa: E402

args = sys.argv[sys.argv.index("--") + 1:]
SRC, OUT = os.path.abspath(args[0]), os.path.abspath(args[1])
ONLY = set(args[2:])


def load(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    meshes = [o for o in new if o.type == "MESH"]
    if len(meshes) != 1:
        raise RuntimeError(f"{path}: expected one mesh, found {len(meshes)}")
    obj = meshes[0]
    obj.data.transform(obj.matrix_world)
    obj.parent = None
    obj.matrix_world = Matrix.Identity(4)
    for o in new:
        if o is not obj:
            bpy.data.objects.remove(o)
    return obj


def matt(obj, finish):
    """Trellis makes a black gun out of polished metal, which looks wet. Ours is coated: less metal, more rough.

    finish: (share of the metal that stays, lowest roughness). glTF keeps roughness in green and metal in blue."""
    metal, rough = finish
    for slot in obj.material_slots:
        nodes = slot.material.node_tree.nodes
        shader = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
        node = shader.inputs["Roughness"].links[0].from_node
        while node.type != "TEX_IMAGE":
            node = next(i for i in node.inputs if i.is_linked).links[0].from_node
        image = node.image
        pixels = np.empty(len(image.pixels), dtype=np.float32)
        image.pixels.foreach_get(pixels)
        pixels[1::4] = rough + (1.0 - rough) * pixels[1::4]
        pixels[2::4] *= metal
        image.pixels.foreach_set(pixels)
        image.update()
        image.pack()


def save(obj, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    # Blender calls the second "Material_0" in a scene "Material_0.001", and Unreal would then import a second material.
    for slot in obj.material_slots:
        name = slot.material.name.split(".")[0]
        other = bpy.data.materials.get(name)
        if other and other is not slot.material:
            other.name = name + "_of_another_model"
        slot.material.name = name
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_yup=True, export_apply=True)


def close(bm, rim, uv, colour):
    """Fills the rim of a cut with one flat colour from the texture."""
    lid = bmesh.ops.holes_fill(bm, edges=rim, sides=0)["faces"]
    paint(lid, uv, colour)
    return lid


def paint(faces, uv, colour):
    for f in faces:
        f.smooth = False
        for loop in f.loops:
            loop[uv].uv = colour


def cut_magazine(obj, cut, keep_as=None):
    """Removes the built-in magazine and closes the gun with a hole instead of a flat plug.

    Returns the magazine as an object of its own when keep_as has a name."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    # glTF splits vertices along every seam; without welding the cut would leave hundreds of loose edges.
    # The seams of the texture are stored per face corner and survive this.
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.00002)
    point = Vector(cut["point"])
    up = Vector((-cut["tilt"], 0.0, 1.0)).normalized()

    everything = list(bm.verts) + list(bm.edges) + list(bm.faces)
    bmesh.ops.bisect_plane(bm, geom=everything, plane_co=point, plane_no=up, dist=1e-6)
    wall = cut.get("wall")
    if wall is not None:
        everything = list(bm.verts) + list(bm.edges) + list(bm.faces)
        bmesh.ops.bisect_plane(bm, geom=everything, plane_co=(wall, 0.0, 0.0), plane_no=(1.0, 0.0, 0.0), dist=1e-6)

    # The magazine is what hangs together below the plane, starting from its lowest point. The trigger guard and the handguard
    # can also reach below the plane, but they are not connected to it there.
    def height(v):
        return (v.co - point).dot(up)

    def hangs_from(seed):
        found, todo = set(), list(seed.link_faces)
        while todo:
            f = todo.pop()
            if f in found or any(height(v) > 1e-5 or (wall is not None and v.co.x < wall - 1e-5) for v in f.verts):
                continue
            found.add(f)
            todo.extend(g for e in f.edges for g in e.link_faces if g not in found)
        return found

    magazine = set()
    for _ in range(20):
        low = [v for v in bm.verts if cut["x0"] < v.co.x < cut["x1"] and height(v) < -1e-5]
        if not low:
            break
        magazine = hangs_from(min(low, key=lambda v: v.co.z))
        if any(g not in magazine for f in magazine for e in f.edges for g in e.link_faces):
            break
        crumb = list({v for f in magazine for v in f.verts}) or [min(low, key=lambda v: v.co.z)]
        print(f"FIT {obj.name}: removed a loose crumb of {len(magazine)} faces")
        bmesh.ops.delete(bm, geom=crumb, context="VERTS")
        magazine = set()
    # What hung on the magazine by nothing but air.
    in_magazine = {v for f in magazine for v in f.verts}
    for v in [v for v in bm.verts if cut["x0"] < v.co.x < cut["x1"] and height(v) < -1e-5 and v not in in_magazine]:
        if not v.is_valid:
            continue
        found = hangs_from(v)
        if found and not any(g not in found for f in found for e in f.edges for g in e.link_faces):
            print(f"FIT {obj.name}: removed a loose crumb of {len(found)} faces")
            bmesh.ops.delete(bm, geom=list({w for f in found for w in f.verts}), context="VERTS")
    below = list(magazine)
    uv = bm.loops.layers.uv.active
    kept = None
    if keep_as:
        kept = obj.copy()
        kept.data = obj.data.copy()
        kept.name = kept.data.name = keep_as
        bpy.context.scene.collection.objects.link(kept)
        part = bm.copy()
        part.faces.ensure_lookup_table()
        bm.faces.index_update()
        inside = {f.index for f in below}
        bmesh.ops.delete(part, geom=[f for f in part.faces if f.index not in inside], context="FACES")
        edge = [e for e in part.edges if e.is_boundary]
        part_uv = part.loops.layers.uv.active
        lid = close(part, edge, part_uv, edge[0].link_loops[0][part_uv].uv.copy())
        bmesh.ops.recalc_face_normals(part, faces=lid)
        for f in lid:
            if f.normal.dot(up) < 0.0:
                f.normal_flip()
        print(f"FIT {keep_as}: {len(part.faces)} faces, {sum(1 for e in part.edges if e.is_boundary)} open edges left")
        part.to_mesh(kept.data)
        part.free()
    bmesh.ops.delete(bm, geom=below, context="FACES")
    rim = [e for e in bm.edges if e.is_boundary and all(abs((v.co - point).dot(up)) < 1e-4 for v in e.verts)]
    if not below or not rim:
        raise RuntimeError("the cut hit nothing")
    uv_layer = bm.loops.layers.uv.active
    rim_set = set(rim)
    side = [e for e in bm.edges if e.is_boundary and e not in rim_set]
    if side:  # where the wall cut something off, such as the end of the trigger guard
        colour = side[0].link_loops[0][uv_layer].uv.copy()
        ends = [v for v in {v for e in side for v in e.verts} if sum(1 for e in v.link_edges if e in side) == 1]
        if len(ends) == 2:  # the side cut runs into the rim: an edge across makes two closed holes out of one bent one
            across = bm.edges.get(ends) or bm.edges.new(ends)
            side.append(across)
            rim.append(across)
        close(bm, side, uv_layer, colour)
        rim = [e for e in rim if e.is_boundary]

    if not cut["depth"]:  # nothing goes in here: just close it
        close(bm, rim, uv, rim[0].link_loops[0][uv].uv.copy())
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        left = sum(1 for e in bm.edges if e.is_boundary)
        bm.to_mesh(obj.data)
        bm.free()
        print(f"FIT {obj.name}: removed {len(below)} faces, closed flat, {left} open edges left")
        return None

    # Walls up into the gun, then a lid. Their texture is the one colour of the place where they start: dark, like a real well.
    walls = bmesh.ops.extrude_edge_only(bm, edges=rim)["geom"]
    top = [g for g in walls if isinstance(g, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, verts=top, vec=up * cut["depth"])
    lid_edges = [g for g in walls if isinstance(g, bmesh.types.BMEdge)]
    colour = rim[0].link_loops[0][uv].uv.copy()
    lid = close(bm, lid_edges, uv, colour)
    new_faces = [g for g in walls if isinstance(g, bmesh.types.BMFace)] + lid
    paint(new_faces, uv, colour)
    bmesh.ops.recalc_face_normals(bm, faces=new_faces)
    middle = sum((v.co for v in top), Vector()) / len(top)
    for f in new_faces:  # seen from inside the hole
        if f.normal.dot(middle - up * cut["depth"] * 0.5 - f.calc_center_median()) < 0.0:
            f.normal_flip()
    left = [e for e in bm.edges if e.is_boundary]
    for e in left[:6]:
        print("FIT open", [tuple(round(c, 4) for c in v.co) for v in e.verts])
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()
    print(f"FIT {obj.name}: removed {len(below)} faces, rim {len(rim)} edges, {len(left)} open edges left")
    return kept


def picture(objs, path):
    """The gun from the right, a bit from below, with the magazine in."""
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "SINGLE"
    scene.display.shading.show_cavity = True
    scene.render.resolution_x, scene.render.resolution_y = 1400, 800
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = max(1.05, max(o.dimensions.x for o in objs) * 1.15)
    look = Vector((0.25, 1.0, 0.45)).normalized()
    cam.location = Vector((0.03, 0.0, -0.02)) - look * 2.0
    cam.rotation_euler = look.to_track_quat("-Z", "Y").to_euler()
    os.makedirs(os.path.dirname(path), exist_ok=True)
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam)


def main():
    done, failed = 0, []
    for name, spec in GUNS.items():
        if ONLY and name not in ONLY:
            continue
        bpy.ops.wm.read_factory_settings(use_empty=True)
        try:
            # Everything in gun_specs.py is measured on the cleaned model; this puts it at its place in the hand.
            place = (Matrix.Translation(HELD_AT) @ Matrix.Scale(spec.get("scale", 1.0), 4) @ Matrix.Translation(-Vector(spec["grip"])))
            size = Matrix.Scale(spec.get("scale", 1.0), 4)
            gun = load(os.path.join(SRC, "01_Weapons", "Weapons", name + ".glb"))
            matt(gun, spec.get("finish", FINISH))
            own = spec.get("own_magazine")
            mag = cut_magazine(gun, spec["cut"], own) if "cut" in spec else None
            if "trim" in spec:
                cut_magazine(gun, spec["trim"])
            gun.data.transform(place)
            save(gun, os.path.join(OUT, "01_Weapons", "Weapons", name + ".glb"))

            if "magazine" in spec:
                mag_spec = spec["magazine"]
                mag = load(os.path.join(SRC, "01_Weapons", "Magazines", mag_spec["name"] + ".glb"))
                matt(mag, spec.get("finish", FINISH))
                at = Vector(mag_spec["at"])
                well = Vector(mag_spec.get("well") or spec["cut"]["point"])
                well.y = at.y
                shape = Matrix.Rotation(radians(mag_spec.get("tilt", 0.0)), 4, "Y") @ Matrix.Diagonal((*mag_spec.get("size", (1.0, 1.0, 1.0)), 1.0))
                mag.data.transform(size @ Matrix.Translation(at - well) @ shape)  # the pivot goes to the edge of the well
                save(mag, os.path.join(OUT, "01_Weapons", "Magazines", mag_spec["name"] + ".glb"))
                mag.location = place @ well
            elif own:
                well = Vector(spec["cut"]["point"])
                mag.data.transform(size @ Matrix.Translation(-well))
                save(mag, os.path.join(OUT, "01_Weapons", "Magazines", own + ".glb"))
                mag.location = place @ well
            picture([gun], os.path.join(OUT, "_check", name + ".png"))
            if mag:
                mag.hide_render = True
                picture([gun], os.path.join(OUT, "_check", name + "_empty.png"))
            done += 1
        except Exception as e:  # noqa: BLE001  keep going; report it
            failed.append(name)
            print(f"FIT {name} failed: {e}")
    print(f"FIT_DONE fitted {done}, failed {len(failed)}: {failed}")


main()
