"""UE (headless): the materials of a shot, used by Source/NobleFermi/Combat/FPSShotEffects.cpp and the tracers.

  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\create_shot_effects.py -Tag ShotFX

Materials that exist are left alone: to change one, delete its .uasset in Content/NobleFermi/FX and run this again (why: fx_graph.py).

No textures and no Niagara: a few lines of HLSL each, cheap enough for integrated graphics. Everything is instanced.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fx_graph import ADDITIVE, F1, F3, MASKED, UNLIT, Graph, missing

# Muzzle flash: a white-hot core with uneven orange spikes. Instance data: seed, strength.
if missing("M_FX_Flash"):
    g = Graph("M_FX_Flash", shading_model=UNLIT, blend_mode=ADDITIVE, two_sided=True)
    g.done(emissive_color=g.code(F3, """
float2 p = UV * 2 - 1;
float r = length(p), a = atan2(p.y, p.x);
float s = Seed * 40;
float spikes = pow(abs(cos(a * 2.5 + s)), 7) * (0.65 + 0.35 * sin(a * 3 + s * 1.7)) + 0.55 * pow(abs(cos(a * 3.5 - s * 2.3)), 11);
float core = exp(-r * r * 26);
float glow = exp(-r * 5.5) * 0.30;
float star = spikes * exp(-r * 4.6) * 1.25;
float edge = 1 - smoothstep(0.72, 1.0, r);
float3 c = float3(1.0, 0.86, 0.60) * core * 5 + float3(1.0, 0.50, 0.14) * (star + glow) * 4;
return c * edge * Strength;
""", UV=g.node("TextureCoordinate"), Seed=g.instance(0, 0.3), Strength=g.instance(1, 1.0)))

# Sparks: cool from yellow-white to dull red. Instance data: heat.
if missing("M_FX_Spark"):
    g = Graph("M_FX_Spark", shading_model=UNLIT)
    g.done(emissive_color=g.code(F3, "return lerp(float3(0.9, 0.10, 0.01), float3(7.0, 3.6, 1.1), saturate(Heat * Heat * 1.2));", Heat=g.instance(0, 1.0)))

# Empty case: brass that has been through a gun, or the red plastic of a shotgun shell. Data: shotgun (1) or not (0).
if missing("M_FX_Case"):
    g = Graph("M_FX_Case")
    shell = g.instance(0, 0.0)
    g.done(base_color=g.code(F3, "return lerp(float3(0.72, 0.47, 0.17), float3(0.30, 0.018, 0.014), Shell);", Shell=shell),
           metallic=g.code(F1, "return 1 - Shell;", Shell=shell),
           roughness=g.code(F1, "return lerp(0.30, 0.48, Shell);", Shell=shell))

# Tracer: the same colours as before, but glowing. Lit brass is invisible at night.
if missing("M_FX_Tracer"):
    g = Graph("M_FX_Tracer", shading_model=UNLIT)
    g.done(emissive_color=g.code(F3, "return C.rgb * 0.85;", C=g.node("VectorParameter", parameter_name="Color", default_value=unreal.LinearColor(2.4, 1.2, 0.3, 1))))

# Dust: a lit puff that dissolves in a dither instead of blending, so it needs no translucent lighting. Data: left, seed, colour.
if missing("M_FX_Dust"):
    g = Graph("M_FX_Dust", blend_mode=MASKED, two_sided=True, tangent_space_normal=False)
    left, seed = g.instance(0, 1.0), g.instance(1, 0.5)
    mask = g.code(F1, """
float2 p = UV * 2 - 1;
float s = Seed * 31;
float n = sin(p.x * 5.1 + s) * sin(p.y * 4.3 - s * 1.3) + 0.6 * sin(p.x * 9.7 - s * 2.1 + p.y * 3.1) * sin(p.y * 11.3 + s);
float d = saturate((1 - length(p)) * 1.5 + n * 0.22) * Left * 0.85;
// The seed shifts the pattern, so that puffs behind each other fill each other's holes.
float dither = frac(52.9829189 * frac(dot(Parameters.SvPosition.xy, float2(0.06711056, 0.00583715))) + Seed * 7);
return d > dither * 0.9 + 0.06 ? 1 : 0;
""", UV=g.node("TextureCoordinate"), Left=left, Seed=seed)
    color = g.code(F3, "return float3(R, G, B);", R=g.instance(2, 0.36), G=g.instance(3, 0.33), B=g.instance(4, 0.30))
    g.done(base_color=color, opacity_mask=mask, normal=g.node("Constant3Vector", constant=unreal.LinearColor(0, 0, 1, 1)), roughness=g.node("Constant", r=1.0), specular=g.node("Constant", r=0.1))

# Bullet hole: a dark pit in a ragged ring of chipped surface. Data: seed, hard (1) or soft (0).
if missing("M_FX_BulletHole"):
    g = Graph("M_FX_BulletHole", blend_mode=MASKED)
    uv, seed, hard = g.node("TextureCoordinate"), g.instance(0, 0.5), g.instance(1, 1.0)
    SHAPE = """
float2 p = UV * 2 - 1;
float r = length(p), a = atan2(p.y, p.x), s = Seed * 50;
float rag = 0.12 * sin(a * 3 + s) + 0.09 * sin(a * 5 - s * 1.7) + 0.06 * sin(a * 9 + s * 2.9);
float pit = 1 - smoothstep(0.28, 0.40, r + rag * 0.3);
float outer = lerp(0.46, 0.66, Hard) + rag;
"""
    g.done(base_color=g.code(F3, SHAPE + """
float chip = 0.5 + 0.5 * sin(a * 7 + r * 13 + s);
float3 ring = lerp(float3(0.035, 0.028, 0.020), float3(0.15, 0.14, 0.125) * (0.5 + 0.6 * chip), Hard);
return lerp(ring, 0.004, pit);
""", UV=uv, Seed=seed, Hard=hard),
           opacity_mask=g.code(F1, SHAPE + "return r < outer ? 1 : 0;", UV=uv, Seed=seed, Hard=hard),
           roughness=g.node("Constant", r=0.95), specular=g.node("Constant", r=0.15))

unreal.log("[ShotFX] done")
