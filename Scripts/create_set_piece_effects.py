"""UE (headless): the materials of the mission set pieces (Source/NobleFermi/Mission/FPSMissionSetPieces.cpp).

  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\create_set_piece_effects.py -Tag SetPieceFX

Materials that exist are left alone: to change one, delete its .uasset in Content/NobleFermi/FX and run this again (why: fx_graph.py).
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fx_graph import ADDITIVE, F1, F3, UNLIT, Graph, missing

# Flood water: black, shiny and opaque. It shows the lamps above it, which is what makes it read as water, and you don't see
# your feet any more. No translucency, so it costs no more than a floor.
if missing("M_FX_Flood"):
    g = Graph("M_FX_Flood", two_sided=True, tangent_space_normal=False)
    wp, t = g.node("WorldPosition"), g.node("Time")
    normal = g.code(F3, """
float2 p = WP.xy * 0.01, s = 0;
s += float2(0.8, 0.6) * cos(dot(p, float2(0.8, 0.6)) * 2.1 + T * 1.3) * 0.030;
s += float2(-0.5, 0.86) * cos(dot(p, float2(-0.5, 0.86)) * 4.7 + T * 2.1) * 0.026;
s += float2(0.95, -0.3) * cos(dot(p, float2(0.95, -0.3)) * 9.3 - T * 3.2 + sin(p.y * 3)) * 0.020;
s += float2(-0.2, -0.98) * cos(dot(p, float2(-0.2, -0.98)) * 17.0 + T * 4.3 + sin(p.x * 5) * 1.5) * 0.014;
return normalize(float3(-s, 1));
""", WP=wp, T=t)
    color = g.code(F3, """
float2 p = WP.xy * 0.01;
// Flat light on the far side, as any water shows it; many laptops have no reflections to do this with.
float3 n = normalize(float3(cos(p.x * 2.1 + T * 1.3) * 0.05 + cos(p.x * 9 + p.y * 4 - T * 3) * 0.04, cos(p.y * 3.7 + T * 2.1) * 0.05 + cos(p.y * 11 - p.x * 5 + T * 4) * 0.03, 1));
float far = pow(1 - saturate(dot(normalize(Cam - WP), n)), 4);
float a = sin(p.x * 1.7 + T * 0.10 + 2 * sin(p.y * 0.9)) * sin(p.y * 2.3 - T * 0.07 + 2 * sin(p.x * 1.1));
float b = sin(p.x * 19 + 3 * sin(p.y * 7)) * sin(p.y * 17 + 3 * sin(p.x * 9));
float scum = smoothstep(0.55, 0.95, a) * smoothstep(0.1, 0.7, b);
return lerp(float3(0.008, 0.016, 0.016), float3(0.075, 0.080, 0.070), scum * 0.6) + far * float3(0.20, 0.23, 0.24);
""", WP=wp, T=t, Cam=g.node("CameraPositionWS"))
    g.done(base_color=color, normal=normal, roughness=g.node("Constant", r=0.13), specular=g.node("Constant", r=0.75))

# Rain at night: thin streaks that glow a little, brighter during lightning. No light reaches a drop otherwise.
if missing("M_FX_Rain"):
    g = Graph("M_FX_Rain", shading_model=UNLIT, blend_mode=ADDITIVE)
    g.done(emissive_color=g.code(F3, "return float3(0.050, 0.062, 0.078) * Glow;", Glow=g.node("ScalarParameter", parameter_name="Glow", default_value=1.0)))

# Steam: soft see-through puffs that fade where they touch something. Instance data: strength, seed, colour (already lit).
if missing("M_FX_Steam"):
    g = Graph("M_FX_Steam", shading_model=UNLIT, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True)
    shape = g.code(F1, """
float2 p = UV * 2 - 1;
float s = Seed * 31;
float n = sin(p.x * 3.1 + s + T * 0.35) * sin(p.y * 2.7 - s * 1.3) + 0.5 * sin(p.x * 6.3 - s * 2.1 + p.y * 2.1) * sin(p.y * 7.1 + s - T * 0.5);
float r = length(p);
return saturate(smoothstep(1.0, 0.15, r) * (0.75 + 0.35 * n) * smoothstep(1.0, 0.85, r)) * Strength;
""", UV=g.node("TextureCoordinate"), Seed=g.instance(1, 0.5), Strength=g.instance(0, 1.0), T=g.node("Time"))
    soft = g.node("DepthFade", fade_distance_default=70.0)
    g.link(shape, soft, "Opacity")
    g.done(emissive_color=g.code(F3, "return float3(R, G, B);", R=g.instance(2, 0.3), G=g.instance(3, 0.3), B=g.instance(4, 0.3)), opacity=soft)

# The light of a guard's lamp, hanging in fog: a cone (point at the lamp) and, with Ball at 1, the glare around the lamp.
# Not dimmed by the fog the way a solid thing is, because you have to see it before you see the man.
if missing("M_FX_Beam"):
    g = Graph("M_FX_Beam", shading_model=UNLIT, blend_mode=ADDITIVE, two_sided=True, use_translucency_vertex_fog=False)
    g.done(emissive_color=g.code(F3, """
float3 toCam = Cam - WP;
float away = length(toCam);
float facing = abs(dot(normalize(N), toCam / max(away, 1)));
float along = saturate((P.z + 50) * 0.01);                        // 1 at the lamp, 0 at the far end
float cone = pow(along, 1.6) * facing * facing * 0.11 * smoothstep(60, 350, away);
float ball = pow(facing, 5) * 1.5 * smoothstep(120, 500, away);
return float3(1.0, 0.93, 0.80) * lerp(cone, ball, Ball) * exp(-away / 5200);
""", WP=g.node("WorldPosition"), Cam=g.node("CameraPositionWS"), N=g.node("VertexNormalWS"), P=g.node("LocalPosition"),
        Ball=g.node("ScalarParameter", parameter_name="Ball", default_value=0.0)))

# A sniper's red line, its dot, and the glint of his scope. Thin as it is, it must not fade in the distance.
if missing("M_FX_Laser"):
    g = Graph("M_FX_Laser", shading_model=UNLIT, blend_mode=ADDITIVE, use_translucency_vertex_fog=False)
    g.done(emissive_color=g.code(F3, "return float3(1.0, 0.035, 0.02) * Strength;", Strength=g.node("ScalarParameter", parameter_name="Strength", default_value=3.0)))

unreal.log("[SetPieceFX] done")
