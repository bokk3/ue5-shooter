"""Builds the small HLSL materials of Scripts/create_shot_effects.py and create_grenade_effects.py. Import it, do not run it.

A material has to be new: the game code keeps these loaded from the moment the editor starts, and the engine crashes when
a loaded one is emptied. So to change one, delete its .uasset in Content/NobleFermi/FX first.
"""
import unreal

DEST = "/Game/NobleFermi/FX"
eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty
F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3


def missing(name):
    return not eal.does_asset_exist(f"{DEST}/{name}")


class Graph:
    def __init__(self, name, **props):
        path = f"{DEST}/{name}"
        if eal.does_asset_exist(path):
            raise RuntimeError(f"{path} exists: delete that .uasset first")
        self.mat = tools.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
        for k, v in dict(used_with_instanced_static_meshes=True, **props).items():
            self.mat.set_editor_property(k, v)
        self.y = 0

    def node(self, cls, **props):
        self.y += 120
        n = mel.create_material_expression(self.mat, getattr(unreal, "MaterialExpression" + cls), -700, self.y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def instance(self, index, default):
        d, n = self.node("Constant", r=default), self.node("PerInstanceCustomData", data_index=index)
        self.link(d, n, "DefaultValue")
        return n

    def link(self, a, b, pin):
        if not mel.connect_material_expressions(a, "", b, pin):
            raise RuntimeError(f"{self.mat.get_name()}: cannot connect {a.get_name()} to {pin}")

    def code(self, out, src, **inputs):
        n = self.node("Custom", code=src, output_type=out, description="ShotFX")
        pins = []
        for k in inputs:
            p = unreal.CustomInput()
            p.set_editor_property("input_name", k)
            pins.append(p)
        n.set_editor_property("inputs", pins)
        for k, v in inputs.items():
            self.link(v, n, k)
        return n

    def done(self, **pins):
        for k, v in pins.items():
            if not mel.connect_material_property(v, "", getattr(MP, "MP_" + k.upper())):
                raise RuntimeError(f"{self.mat.get_name()}: cannot connect output {k}")
        mel.recompile_material(self.mat)
        eal.save_loaded_asset(self.mat, only_if_is_dirty=False)
        unreal.log(f"[ShotFX] material {self.mat.get_name()}")


UNLIT = unreal.MaterialShadingModel.MSM_UNLIT
MASKED = unreal.BlendMode.BLEND_MASKED
ADDITIVE = unreal.BlendMode.BLEND_ADDITIVE
