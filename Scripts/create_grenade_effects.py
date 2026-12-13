"""UE (headless): materials and sounds of the grenades, the throwing arc and night vision's heat.

  python Scripts/make_grenade_audio.py
  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\create_grenade_effects.py -Tag ShotFX

Used by Source/NobleFermi/Combat/FPSShotEffects.cpp and Mission/FPSMissionActors.cpp. Materials that exist are left alone;
delete the .uasset to rebuild one (see fx_graph.py).
"""
import glob
import os
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from fx_graph import ADDITIVE, DEST, F1, F3, MASKED, UNLIT, Graph, eal, missing, tools


NOISE = """
float2 p = UV * 2 - 1;
float s = Seed * 31;
float n = sin(p.x * 4.3 + s) * sin(p.y * 5.1 - s * 1.3) + 0.6 * sin(p.x * 9.1 - s * 2.1 + p.y * 3.7) * sin(p.y * 10.3 + s) + 0.3 * sin(p.x * 19 + s * 3) * sin(p.y * 17 - s);
"""

# Fireball: a torn blob that cools from white-yellow to red while it burns up. Data: left, seed.
if missing("M_FX_Fire"):
    g = Graph("M_FX_Fire", shading_model=UNLIT, blend_mode=ADDITIVE, two_sided=True)
    g.done(emissive_color=g.code(F3, NOISE + """
float d = saturate((1 - length(p)) * 1.9 + n * 0.30 - (1 - Left) * 0.9);
float heat = d * (0.35 + 0.65 * Left);
float3 c = lerp(float3(1.0, 0.13, 0.02), float3(1.0, 0.62, 0.25), saturate(heat * 1.6));
c = lerp(c, float3(1.0, 0.93, 0.75), saturate(heat * 2.2 - 1.1));
return c * d * d * 7.0 * saturate(Left * 2.5);
""", UV=g.node("TextureCoordinate"), Left=g.instance(0, 1.0), Seed=g.instance(1, 0.5)))

# Scorch: soot on the ground, thrown out in streaks. Dithered, so it needs no decal pass. Data: seed.
if missing("M_FX_Scorch"):
    g = Graph("M_FX_Scorch", blend_mode=MASKED)
    uv, seed = g.node("TextureCoordinate"), g.instance(0, 0.5)
    g.done(base_color=g.node("Constant3Vector", constant=unreal.LinearColor(0.012, 0.011, 0.010, 1)),
           opacity_mask=g.code(F1, """
float2 p = UV * 2 - 1;
float r = length(p), a = atan2(p.y, p.x), s = Seed * 50;
float streak = 0.5 + 0.5 * sin(a * 11 + s) * sin(a * 7 - s * 1.7);
float d = saturate(1.15 - r * (1.15 + 0.55 * (1 - streak)));
float dither = frac(52.9829189 * frac(dot(Parameters.SvPosition.xy, float2(0.06711056, 0.00583715))));
return d * d * 1.25 > dither * 0.95 + 0.04 ? 1 : 0;
""", UV=uv, Seed=seed), roughness=g.node("Constant", r=0.95), specular=g.node("Constant", r=0.1))

# The dots of the throwing arc. Data: strength.
if missing("M_FX_Arc"):
    g = Graph("M_FX_Arc", shading_model=UNLIT)
    g.done(emissive_color=g.code(F3, "return float3(0.10, 0.85, 0.80) * Strength;", Strength=g.instance(0, 1.0)))

# Heat: laid over warm things while night vision is on. Brightest where the surface faces you, and the fog does not hide it.
if missing("M_FX_Heat"):
    g = Graph("M_FX_Heat", shading_model=UNLIT, blend_mode=ADDITIVE, used_with_skeletal_mesh=True, used_with_mesh_deformer=True, use_translucency_vertex_fog=False)
    g.done(emissive_color=g.code(F3, "float f = saturate(dot(N, V)); return (0.45 + 0.75 * f * f) * Heat;",
                                 N=g.node("PixelNormalWS"), V=g.node("CameraVectorWS"), Heat=g.node("ScalarParameter", parameter_name="Heat", default_value=1.0)))

for path in sorted(glob.glob(os.path.join(HERE, "..", "Saved", "FXArt", "Audio", "*.wav"))):
    name = os.path.splitext(os.path.basename(path))[0]
    task = unreal.AssetImportTask()
    for k, v in dict(filename=os.path.abspath(path), destination_path=DEST, destination_name=name, automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(k, v)
    tools.import_asset_tasks([task])
    sound = unreal.load_asset(f"{DEST}/{name}")
    if not sound:
        raise RuntimeError(f"{name} did not import")
    eal.save_loaded_asset(sound, only_if_is_dirty=False)
    unreal.log(f"[ShotFX] sound {name}")

unreal.log("[ShotFX] done")
