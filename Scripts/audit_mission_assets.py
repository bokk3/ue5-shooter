"""Log triangle counts, LODs, sizes, materials and collision of the meshes the mission map can use. Run headless."""
import unreal
reg = unreal.AssetRegistryHelpers.get_asset_registry()
sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.StaticMeshEditorSubsystem()
sks = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem) or unreal.SkeletalMeshEditorSubsystem()
for root in ["/Game/Environment", "/Game/NobleFermi/Generated/05_Favela", "/Game/NobleFermi/Generated/06_FavelaCoastal",
             "/Game/NobleFermi/Generated/07_Industrial", "/Game/NobleFermi/Generated/04_GameplayItems", "/Game/NobleFermi/Generated/08_RangeHangar",
             "/Game/NobleFermi/Generated/03_OperatorGear", "/Game/NobleFermi/Generated/01_Weapons"]:
    for d in reg.get_assets_by_path(root, recursive=True):
        if str(d.asset_class_path.asset_name) != "StaticMesh":
            continue
        m = d.get_asset()
        b = m.get_bounding_box()
        s = b.max - b.min
        lods = [m.get_num_triangles(i) for i in range(m.get_num_lods())]
        mats = [x.material_interface.get_name() if x.material_interface else "-" for x in m.static_materials]
        body = m.get_editor_property("body_setup")
        col = str(body.get_editor_property("collision_trace_flag")).split(".")[-1].split(":")[0] if body else "-"
        unreal.log(f"[Audit] {d.asset_name}|{s.x:.0f}x{s.y:.0f}x{s.z:.0f}|minz {b.min.z:.0f}|ctr {(b.min.x+b.max.x)/2:.0f},{(b.min.y+b.max.y)/2:.0f}|tris {lods}|nanite {m.get_editor_property('nanite_settings').enabled}|hulls {sms.get_simple_collision_count(m)+sms.get_convex_collision_count(m)} {col}|{','.join(mats)}")
def skel():
    for p in ["/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin", "/Game/Characters/BaseMale/SK_BaseMale"]:
        k = unreal.load_asset(p)
        unreal.log(f"[Audit] SK {p} mats {[ (str(x.material_slot_name), x.material_interface.get_path_name() if x.material_interface else '-') for x in k.materials]} bounds {k.get_bounds().box_extent} lods {sks.get_lod_count(k)} skel {k.skeleton.get_path_name()}")
        for i in range(sks.get_lod_count(k)):
            unreal.log(f"[Audit]   LOD{i} verts {sks.get_num_verts(k, i)}")

try:
    skel()
except Exception as e:
    unreal.log(f"[Audit] skeletal failed {e}")
mel = unreal.MaterialEditingLibrary
for p in ["/Game/Environment/Favela/Materials/M_Favela_Surface", "/Game/Environment/Favela/Materials/M_Favela_Foliage", "/Game/Characters/UEFN_Mannequin/Materials/M_UEFN_Mannequin", "/Game/Characters/BaseMale/Materials/M_Operator_BaseBody", "/Game/Environment/Coastal/Materials/M_Coastal_OceanWater", "/Game/Environment/Favela/Materials/M_Favela_Cable"]:
    m = unreal.load_asset(p)
    unreal.log(f"[Audit] MAT {p} blend {m.get_editor_property('blend_mode')} shading {m.get_editor_property('shading_model')} scalars {[str(x) for x in mel.get_scalar_parameter_names(m)]} vectors {[str(x) for x in mel.get_vector_parameter_names(m)]} tex {[str(x) for x in mel.get_texture_parameter_names(m)]} inst {m.get_editor_property('used_with_instanced_static_meshes')} skel {m.get_editor_property('used_with_skeletal_mesh')}")
for d in reg.get_assets_by_path("/Game/Environment/Favela/Materials", recursive=True):
    a = d.get_asset()
    if isinstance(a, unreal.MaterialInstanceConstant):
        unreal.log(f"[Audit] MI {d.asset_name} " + " ".join(f"{n}={mel.get_material_instance_scalar_parameter_value(a, n):.3g}" for n in mel.get_scalar_parameter_names(a.parent if isinstance(a.parent, unreal.Material) else a.get_base_material())))
unreal.log("[Audit] done")
