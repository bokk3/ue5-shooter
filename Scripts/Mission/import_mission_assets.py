"""UE (headless): import the mission's generated art from Saved/MissionArt and build its materials.

  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\import_mission_assets.py -Tag MissionArt
  set NF_MISSION_STEPS=textures,materials,meshes,audio   (default: all; use "materials" to rebuild only the materials, "sky" only the sky and the sea, "hologram" only the decoy, "port" only the paint of mission four)

Everything lands in /Game/NobleFermi/Mission. Needs make_layout.py, make_textures.py, make_meshes.py, make_audio.py and make_storm_audio.py first,
and the favela kit (Scripts/Favela) for the street textures.
"""
import glob
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ART = os.path.join(ROOT, "Saved", "MissionArt")
BASE = "/Game/NobleFermi/Mission"
TEX, MAT, MESH, SND = (f"{BASE}/{n}" for n in ("Textures", "Materials", "Meshes", "Audio"))
FAV = "/Game/Environment/Favela/Textures"
STEPS = os.environ.get("NF_MISSION_STEPS", "textures,materials,meshes,audio").split(",")

tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
mesh_lib = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.StaticMeshEditorSubsystem()
MP = unreal.MaterialProperty


def log(msg):
    unreal.log(f"[MissionArt] {msg}")


def run_import(path, dest, name):
    task = unreal.AssetImportTask()
    for k, v in dict(filename=path, destination_path=dest, destination_name=name, automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(k, v)
    tools.import_asset_tasks([task])
    return [unreal.load_asset(p) for p in task.get_editor_property("imported_object_paths") or []]


# --------------------------------------------------------------------------------------------------------- textures
def import_textures():
    C = unreal.TextureCompressionSettings
    for path in sorted(glob.glob(os.path.join(ART, "Textures", "*.png"))):
        name = os.path.splitext(os.path.basename(path))[0]
        run_import(path, TEX, name)
        tex = unreal.load_asset(f"{TEX}/{name}")
        colour = name.endswith("_BC")
        tex.set_editor_property("srgb", colour)
        tex.set_editor_property("compression_settings", C.TC_DEFAULT if colour else C.TC_NORMALMAP if name.endswith("_N") else C.TC_MASKS)
        if name.endswith("GroundMask"):
            tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
            tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
        eal.save_loaded_asset(tex, only_if_is_dirty=False)
        log(f"texture {name}")


# -------------------------------------------------------------------------------------------------- material helpers
F1, F2, F3 = (getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{i}") for i in (1, 2, 3))
S = unreal.MaterialSamplerType


class Graph:
    """A material made of a few parameters feeding HLSL blocks."""

    def __init__(self, name, **props):
        path = f"{MAT}/{name}"
        self.mat = unreal.load_asset(path) if eal.does_asset_exist(path) else None
        if self.mat:
            mel.delete_all_material_expressions(self.mat)
        else:
            self.mat = tools.create_asset(name, MAT, unreal.Material, unreal.MaterialFactoryNew())
        for k, v in dict(used_with_instanced_static_meshes=True, **props).items():
            self.mat.set_editor_property(k, v)
        self.y = 0

    def node(self, cls, **props):
        self.y += 120
        n = mel.create_material_expression(self.mat, getattr(unreal, "MaterialExpression" + cls), -900, self.y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def scalar(self, name, value):
        return self.node("ScalarParameter", parameter_name=name, default_value=value)

    def vector(self, name, *rgb):
        return self.node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(*rgb, 1.0))

    def tex(self, name, path, uv=None):
        kind = S.SAMPLERTYPE_COLOR if path.endswith("_BC") else S.SAMPLERTYPE_NORMAL if path.endswith("_N") else S.SAMPLERTYPE_MASKS
        t = unreal.load_asset(path)
        if not t:
            raise RuntimeError(f"texture {path} missing")
        n = self.node("TextureSampleParameter2D", parameter_name=name, texture=t, sampler_type=kind,
                      sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS if "GroundMask" not in path else unreal.SamplerSourceMode.SSM_FROM_TEXTURE_ASSET)
        if uv is not None:
            self.link(uv, n, "UVs")
        return n

    def instance(self, index, default):
        d = self.node("Constant", r=default)
        n = self.node("PerInstanceCustomData", data_index=index)
        self.link(d, n, "DefaultValue")
        return n

    def link(self, a, b, pin):
        out = ""
        if isinstance(a, tuple):
            a, out = a
        if not mel.connect_material_expressions(a, out, b, pin):
            raise RuntimeError(f"{self.mat.get_name()}: cannot connect {a.get_name()}.{out} to {pin}")

    def code(self, out, src, **inputs):
        n = self.node("Custom", code=src, output_type=out, description="Mission")
        pins = []
        for k in inputs:
            p = unreal.CustomInput()
            p.set_editor_property("input_name", k)
            pins.append(p)
        n.set_editor_property("inputs", pins)
        for k, v in inputs.items():
            self.link(v, n, k)
        return n

    def out(self, **pins):
        for k, v in pins.items():
            a, o = v if isinstance(v, tuple) else (v, "")
            if not mel.connect_material_property(a, o, getattr(MP, "MP_" + k.upper())):
                raise RuntimeError(f"{self.mat.get_name()}: cannot connect output {k}")

    def done(self):
        mel.recompile_material(self.mat)
        eal.save_loaded_asset(self.mat, only_if_is_dirty=False)
        log(f"material {self.mat.get_name()}")
        return self.mat


def mi(name, parent, scalars=None, vectors=None, textures=None, switches=None):
    path = f"{MAT}/{name}"
    m = unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(name, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(m, parent)
    mel.clear_all_material_instance_parameters(m)
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(m, k, v)
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(m, k, unreal.LinearColor(*v, 1.0))
    for k, v in (textures or {}).items():
        mel.set_material_instance_texture_parameter_value(m, k, unreal.load_asset(v))
    mel.update_material_instance(m)
    eal.save_loaded_asset(m, only_if_is_dirty=False)


# --------------------------------------------------------------------------------------------------------- materials
def ground():
    """Two texture sets blended by the painted mask, plus a third set ("C") that takes over past a line along X."""
    g = Graph("M_Mis_Ground", tangent_space_normal=False)
    wp = g.node("WorldPosition")
    vn = g.node("VertexNormalWS")
    uv = {k: g.code(F2, "return WP.xy / Tile;", WP=wp, Tile=g.scalar(f"Tile{k}", 300.0)) for k in "ABC"}
    mask = g.tex("Mask", f"{TEX}/T_Mis_GroundMask", g.code(F2, "return (WP.xy - float2(-3000, -9000)) / float2(36000, 18000);", WP=wp))
    t = {}
    for k, default in (("A", f"{TEX}/T_Mis_Litter"), ("B", f"{FAV}/T_Dirt"), ("C", f"{FAV}/T_Cobble")):
        t[k] = g.tex(f"Color{k}", default + "_BC", uv[k]), g.tex(f"Normal{k}", default + "_N", uv[k])
    mode, line = g.scalar("ThirdMode", 0.0), g.scalar("ThirdLine", 13500.0)
    w = g.code(F3, """
// x: weight of B over A, y: weight of C over both, z: how open the ground is
float r = saturate((M.r - 0.5) * 1.6 + 0.5 + (H - 0.35) * 0.6 * (1 - abs(M.r * 2 - 1)));
if (Mode < 0.5) return float3(r, 0, 1);
if (Mode < 1.5) { float t = step(Line, WP.x); return float3(lerp(r, 1, t), r * t, 1); }
return float3(r, (1 - smoothstep(0, 900, WP.x - Line + (M.b - 0.5) * 900)) * (1 - r), 1);
""", M=(mask, "RGB"), H=(t["A"][0], "R"), WP=wp, Mode=mode, Line=line)
    col = g.code(F3, """
float3 c = lerp(lerp(A * TA, B * TB, W.x), C * TC, W.y);
float green = GreenAmount * smoothstep(0.30, 0.65, M.b) * (1 - M.r) * smoothstep(170, 330, WP.z);  // not on the beach
c = lerp(c, float3(0.030, 0.055, 0.016) * (0.5 + 2.2 * A.g), green);
c *= 0.72 + 0.56 * M.b;
c *= lerp(0.16, 1.0, M.g);
float wet = 1 - smoothstep(20, 75, WP.z + (M.b - 0.5) * 60);
return c * lerp(1.0, 0.42, wet);
""", A=(t["A"][0], "RGB"), B=(t["B"][0], "RGB"), C=(t["C"][0], "RGB"), W=w, M=(mask, "RGB"), WP=wp,
                 TA=g.vector("TintA", 1, 1, 1), TB=g.vector("TintB", 1, 1, 1), TC=g.vector("TintC", 1, 1, 1), GreenAmount=g.scalar("Green", 0.0))
    nrm = g.code(F3, "float2 n = lerp(lerp(A.xy, B.xy, W.x), C.xy, W.y); return normalize(N + float3(n * Strength, 0));",
                 A=(t["A"][1], "RGB"), B=(t["B"][1], "RGB"), C=(t["C"][1], "RGB"), W=w, N=vn, Strength=g.scalar("NormalStrength", 0.9))
    rough = g.code(F1, """
float wet = 1 - smoothstep(20, 75, WP.z + (M.b - 0.5) * 60);
float puddle = Puddles * smoothstep(0.60, 0.68, M.b) * M.r;
return lerp(lerp(0.9, 0.62, M.r * 0.5), 0.16, max(wet, puddle));
""", WP=wp, M=(mask, "RGB"), Puddles=g.scalar("Puddles", 0.0))
    g.out(base_color=col, normal=nrm, roughness=rough, ambient_occlusion=(mask, "G"), specular=g.scalar("Specular", 0.35))
    m = g.done()
    litter, dirt, cobble, sand = f"{TEX}/T_Mis_Litter", f"{FAV}/T_Dirt", f"{FAV}/T_Cobble", f"{FAV}/T_Sand"

    def sets(a, b, c):
        return {f"{kind}{k}": s + suffix for k, s in (("A", a), ("B", b), ("C", c)) for kind, suffix in (("Color", "_BC"), ("Normal", "_N"))}

    mud, clay, stone, beach = (0.36, 1.10, 2.0), (0.75, 1.9, 3.0), (0.95, 0.95, 0.92), (0.85, 0.88, 0.95)  # the dirt texture is bright red clay
    mi("MI_Mis_Ground_Jungle", m, {"TileA": 260, "TileB": 300, "Green": 0.75}, {"TintB": mud}, sets(litter, dirt, cobble))
    mi("MI_Mis_Ground_Edge", m, {"TileA": 260, "TileB": 300, "TileC": 170, "Green": 0.6, "ThirdMode": 1, "ThirdLine": 13500}, {"TintB": mud, "TintC": stone}, sets(litter, dirt, cobble))
    mi("MI_Mis_Ground_Town", m, {"TileA": 300, "TileB": 170, "Green": 0.7, "Puddles": 1.0}, {"TintA": clay, "TintB": stone}, sets(dirt, cobble, cobble))
    mi("MI_Mis_Ground_Beach", m, {"TileA": 260, "TileB": 170, "TileC": 300, "ThirdMode": 2, "ThirdLine": 24100, "Green": 1.0}, {"TintA": beach, "TintB": stone, "TintC": clay}, sets(sand, cobble, dirt))


def leaf():
    g = Graph("M_Mis_Leaf", two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    uv, wp = g.node("TextureCoordinate"), g.node("WorldPosition")
    tint, wind = g.instance(0, 0.85), g.instance(1, 0.5)
    col = g.code(F3, """
float3 c = lerp(Root, Tip, smoothstep(0.05, 1.0, UV.y));
c = lerp(c, c.grr * float3(1.35, 1.0, 0.35), saturate((I - 0.85) * 2.0));   // a few yellowing plants
c *= 0.72 + 0.5 * abs(UV.x - 0.5) * 2;                                      // darker along the vein
return c * I;
""", UV=uv, I=tint, Root=g.vector("Root", 0.012, 0.026, 0.008), Tip=g.vector("Tip", 0.060, 0.135, 0.030))
    sub = g.code(F3, "return C * float3(0.9, 1.0, 0.35) * Amount;", C=col, Amount=g.scalar("Translucency", 1.1))
    wpo = g.code(F3, """
float a = pow(saturate(UV.y), 1.5) * Wind * Strength;
float p = dot(WP.xy, float2(0.0061, 0.0083));
float s = sin(T * 1.1 + p) + 0.5 * sin(T * 2.7 + p * 2.1) + 0.2 * sin(T * 7.0 + p * 6.0);
return float3(s, 0.6 * s, -0.4 * abs(s)) * a;
""", UV=uv, WP=wp, T=g.node("Time"), Wind=wind, Strength=g.scalar("WindStrength", 4.0))
    g.out(base_color=col, subsurface_color=sub, roughness=g.scalar("Roughness", 0.55), specular=g.scalar("Specular", 0.3), world_position_offset=wpo)
    m = g.done()
    mi("MI_Mis_Leaf", m)


def kit():
    """Painted, rusty and woven parts. Instances bring their own paint colour (custom data 0-2)."""
    g = Graph("M_Mis_Kit", two_sided=True)
    uv, wp = g.node("TextureCoordinate"), g.node("WorldPosition")
    grime = g.tex("Grime", f"{FAV}/T_Grime_M", g.code(F2, "return float2(WP.x + WP.y, -WP.z) / 260;", WP=wp))
    cloth = g.tex("Cloth", f"{TEX}/T_Mis_Cloth_M", g.code(F2, "return UV * Tile;", UV=uv, Tile=g.scalar("ClothTile", 1.0)))
    paint = g.code(F3, "return float3(R, G, B);", R=g.instance(0, 0.35), G=g.instance(1, 0.38), B=g.instance(2, 0.36))
    col = g.code(F3, """
float3 c = Color * lerp(float3(1,1,1), Paint, UsePaint);
float chips = smoothstep(0.62, 0.70, M.r) * Chips;
c = lerp(c, float3(0.10, 0.055, 0.032), chips);
c *= lerp(1.0, 0.55 + 0.75 * M.r, 0.8) * (1 - 0.35 * M.g);
return c * lerp(1.0, 0.45 + 0.8 * F.g, ClothAmount);
""", Color=g.vector("Color", 0.5, 0.5, 0.5), Paint=paint, UsePaint=g.scalar("UsePaint", 0.0), M=(grime, "RGB"), Chips=g.scalar("Chips", 0.6),
                 F=(cloth, "RGB"), ClothAmount=g.scalar("ClothAmount", 0.0))
    g.out(base_color=col, roughness=g.scalar("Roughness", 0.75), metallic=g.scalar("Metallic", 0.0), specular=g.scalar("Specular", 0.35))
    m = g.done()
    mi("MI_Mis_Frame", m, {"Chips": 0.2}, {"Color": (0.42, 0.40, 0.36)})
    mi("MI_Mis_Paint", m, {"UsePaint": 1, "Chips": 0.8, "Roughness": 0.55}, {"Color": (0.8, 0.8, 0.8)})
    mi("MI_Mis_Metal", m, {"Chips": 1.0, "Roughness": 0.5, "Metallic": 0.4}, {"Color": (0.16, 0.15, 0.145)})
    mi("MI_Mis_Cloth", m, {"Chips": 0, "ClothAmount": 0.8, "Roughness": 0.95}, {"Color": (0.62, 0.58, 0.50)})
    mi("MI_Mis_ClothRed", m, {"Chips": 0, "ClothAmount": 0.8, "Roughness": 0.95}, {"Color": (0.42, 0.09, 0.08)})
    mi("MI_Mis_Canvas", m, {"Chips": 0, "ClothAmount": 1.0, "Roughness": 0.95, "ClothTile": 0.6}, {"Color": (0.105, 0.115, 0.062)})


def glass():
    """House windows. Custom data 3 = light on (0..1), 4 = random."""
    g = Graph("M_Mis_Glass")
    uv = g.node("TextureCoordinate")
    glow = g.code(F3, """
float2 p = UV; p.y = 1 - p.y;
float side = smoothstep(0.50, 0.10, abs(p.x - 0.5));
float curtain = 0.55 + 0.45 * sin(p.x * 46 + R * 20) * (1 - side * 0.7);
float lamp = exp(-dot((p - float2(0.3 + 0.4 * R, 0.8)) * float2(1.5, 1.2), (p - float2(0.3 + 0.4 * R, 0.8)) * float2(1.5, 1.2)) * 3.0);
float3 c = R > 0.86 ? float3(0.35, 0.62, 1.0) * (0.8 + 0.2 * sin(T * 9 + sin(T * 23) * 2)) : lerp(float3(1.0, 0.50, 0.16), float3(1.0, 0.72, 0.36), R);
return c * Lit * (0.25 + 0.5 * curtain * side + 1.1 * lamp) * Strength;
""", UV=uv, Lit=g.instance(3, 0.0), R=g.instance(4, 0.5), T=g.node("Time"), Strength=g.scalar("Strength", 0.9))
    g.out(base_color=g.vector("Color", 0.012, 0.016, 0.020), emissive_color=glow, roughness=g.scalar("Roughness", 0.14), specular=g.scalar("Specular", 0.6))
    mi("MI_Mis_Glass", g.done())


def bark_rock():
    g = Graph("M_Mis_Bark")
    uv = g.node("TextureCoordinate")
    col = g.code(F3, "return C * Tint;", C=(g.tex("Color", f"{TEX}/T_Mis_Bark_BC", uv), "RGB"), Tint=g.vector("Tint", 0.85, 0.82, 0.75))
    g.out(base_color=col, normal=(g.tex("Normal", f"{TEX}/T_Mis_Bark_N", uv), "RGB"), roughness=g.scalar("Roughness", 0.9), specular=g.scalar("Specular", 0.25))
    mi("MI_Mis_Bark", g.done())

    g = Graph("M_Mis_Rock", tangent_space_normal=False)
    wp, vn = g.node("WorldPosition"), g.node("VertexNormalWS")
    uv = g.code(F2, """
float3 a = abs(N);
float2 p = (a.z >= a.x && a.z >= a.y) ? WP.xy : (a.x >= a.y ? WP.yz : WP.xz);
return p / Tile;
""", WP=wp, N=vn, Tile=g.scalar("Tile", 220.0))
    bc, n = g.tex("Color", f"{FAV}/T_Concrete_BC", uv), g.tex("Normal", f"{FAV}/T_Concrete_N", uv)
    moss = g.code(F1, "return smoothstep(0.25, 0.75, N.z + (C.g - 0.35) * 1.4) * Amount;", N=vn, C=(bc, "RGB"), Amount=g.scalar("Moss", 0.85))
    col = g.code(F3, "return lerp(C * Tint, float3(0.026, 0.050, 0.014) * (0.6 + 2 * C.g), M);", C=(bc, "RGB"), Tint=g.vector("Tint", 0.34, 0.35, 0.34), M=moss)
    nn = g.code(F3, "return normalize(N + (T.x * float3(N.y, N.z, N.x) + T.y * float3(N.z, N.x, N.y)) * 1.2);", N=vn, T=(n, "RGB"))
    g.out(base_color=col, normal=nn, roughness=g.scalar("Roughness", 0.75), specular=g.scalar("Specular", 0.3))
    m = g.done()
    mi("MI_Mis_Rock", m)
    mi("MI_Mis_Island", m, {"Tile": 2600, "Moss": 1.0}, {"Tint": (0.10, 0.11, 0.13)})


def flame():
    g = Graph("M_Mis_Flame", two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=unreal.BlendMode.BLEND_ADDITIVE)
    uv, wp, t = g.node("TextureCoordinate"), g.node("WorldPosition"), g.node("Time")
    pos = g.code(F2, "return float2(UV.x * 0.5 + dot(WP.xy, 0.0007), UV.y * 0.45 - T * 0.55);", UV=uv, WP=wp, T=t)
    noise = g.tex("Noise", f"{FAV}/T_Grime_M", pos)
    col = g.code(F3, """
float y = UV.y;
float n = M.r + 0.6 * (M.g - 0.4);
float w = (1 - y) * 0.46 + 0.04;
float body = saturate(1 - abs(UV.x - 0.5 + (n - 0.5) * 0.35 * y) / w);
float f = saturate(body * 1.7 - y * 0.75 + (n - 0.5) * 1.5) * smoothstep(0.0, 0.06, y) * smoothstep(1.0, 0.75, y);
return (f * f * float3(5.0, 1.5, 0.22) + pow(f, 5) * float3(3.0, 2.2, 0.8)) * Strength;
""", UV=uv, M=(noise, "RGB"), Strength=g.scalar("Strength", 1.0))
    g.out(emissive_color=col)
    mi("MI_Mis_Flame", g.done())


SKY_HLSL = """
// Shared night-to-dawn gradient. d: view direction, Dawn 0..1. The sun comes up over the sea, towards +X.
float up = saturate(d.z);
float3 night = lerp(float3(0.018, 0.030, 0.044), float3(0.0028, 0.0055, 0.0125), pow(up, 0.45));
float az = saturate(dot(normalize(d.xy + 1e-4), normalize(float2(1.0, 0.28))) * 0.5 + 0.5);
float3 glow = lerp(float3(0.20, 0.12, 0.17), float3(1.25, 0.46, 0.15), az * az);
float3 dawn = lerp(glow, float3(0.26, 0.24, 0.34), smoothstep(0.0, 0.28, up));
dawn = lerp(dawn, float3(0.060, 0.095, 0.21), smoothstep(0.18, 0.85, up));
float3 sky = lerp(night, dawn, Dawn * Dawn);
// A low grey lid instead: day, and no sun to be seen.
sky = lerp(sky, float3(0.40, 0.43, 0.46) * lerp(1.15, 0.62, sqrt(up)), Grey);
// Midday: white with heat above the roofs, deep blue overhead. The sun stands where AFPSMissionAtmosphere puts it at Dawn 0.6.
sky = lerp(sky, lerp(float3(0.66, 0.74, 0.80), float3(0.075, 0.20, 0.50), pow(up, 0.50)), Noon);
float3 noonSun = normalize(float3(-0.10, 0.66, 0.74));
float Day = max(Grey, Noon);
"""


def sky():
    g = Graph("M_Mis_Sky", two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, is_sky=False)
    wp, cam, t, dawn = g.node("WorldPosition"), g.node("CameraPositionWS"), g.node("Time"), g.scalar("Dawn", 0.0)
    cuv = g.code(F2, "float3 d = normalize(WP - Cam); return d.xy / (max(d.z, 0.0) + 0.16) * 0.16 + T * float2(0.0012, 0.0005);", WP=wp, Cam=cam, T=t)
    col = g.code(F3, "float3 d = normalize(WP - Cam);" + SKY_HLSL + """
// Clouds: five layers of smooth noise. A texture shows its pixels when it is stretched over a whole sky.
float2 p = UV * 4.0 + 17.3;
float n = 0, a = 0.52;
for (int k = 0; k < 5; ++k)
{
    float2 i = floor(p), u = frac(p);
    u = u * u * (3 - 2 * u);
    // In whole numbers: with sin() two neighbours disagree about the corner they share, and you see the seam.
    uint4 cx = (uint)((int)i.x + 100000) + uint4(0, 1, 0, 1), cy = (uint)((int)i.y + 100000) + uint4(0, 0, 1, 1);
    uint4 q4 = (cx * 1597334677u) ^ (cy * 3812015801u);
    q4 ^= q4 >> 15; q4 *= 2246822519u; q4 ^= q4 >> 13; q4 *= 3266489917u; q4 ^= q4 >> 16;
    float4 h = float4(q4 >> 8) / 16777215.0;
    n += a * lerp(lerp(h.x, h.y, u.x), lerp(h.z, h.w, u.x), u.y);
    p = float2(0.80 * p.x - 0.60 * p.y, 0.60 * p.x + 0.80 * p.y) * 2.03 + 5.1;
    a *= 0.5;
}
float c = smoothstep(0.48, 0.78, n) * smoothstep(0.015, 0.22, d.z);
float3 cell = floor(d * 190);
float3 q = frac(sin(float3(dot(cell, float3(127.1, 311.7, 74.7)), dot(cell, float3(269.5, 183.3, 246.1)), dot(cell, float3(113.5, 271.9, 124.6)))) * 43758.5453);
float star = smoothstep(0.30, 0.0, length(frac(d * 190) - 0.2 - 0.6 * q)) * step(0.975, q.x) * (0.4 + q.y) * (0.75 + 0.25 * sin(T * 3 + q.z * 40));
sky += star * float3(0.55, 0.62, 0.75) * smoothstep(0.05, 0.3, d.z) * (1 - c) * saturate(1 - Dawn * 1.6) * (1 - Day);
float3 moon = normalize(float3(-0.35, 0.55, 0.62));
float md = dot(d, moon);
sky += (smoothstep(0.99935, 0.99955, md) * 1.6 + pow(saturate(md), 900) * 0.18 + pow(saturate(md), 40) * 0.02) * float3(0.75, 0.86, 1.0) * saturate(1 - Dawn * 1.2) * (1 - Day);
float3 lit = lerp(float3(0.020, 0.030, 0.042), lerp(float3(0.16, 0.13, 0.20), float3(1.5, 0.62, 0.30), az * az), Dawn * Dawn);
lit = lerp(lit, float3(0.25, 0.27, 0.30), Grey);
lit = lerp(lit, float3(0.98, 0.97, 0.94), Noon);
c = lerp(c, smoothstep(0.30, 0.75, n) * smoothstep(0.02, 0.25, d.z), Grey);
sky = lerp(sky, lit, c * 0.75);
float3 sun = normalize(float3(1.0, 0.28, 0.035));
float sd = saturate(dot(d, sun));
sky += (smoothstep(0.9993, 0.9997, sd) * 9 + pow(sd, 700) * 1.6 + pow(sd, 30) * 0.25) * float3(1.0, 0.55, 0.22) * smoothstep(0.72, 1.0, Dawn) * (1 - Day);
float nd = saturate(dot(d, noonSun));
sky += (smoothstep(0.9992, 0.9996, nd) * 9 + pow(nd, 500) * 1.2 + pow(nd, 24) * 0.22) * float3(1.0, 0.93, 0.78) * Noon;
return sky * Strength;
""", WP=wp, Cam=cam, T=t, Dawn=dawn, UV=cuv, Grey=g.scalar("Grey", 0.0), Noon=g.scalar("Noon", 0.0), Strength=g.scalar("Strength", 1.0))
    g.out(emissive_color=col)
    m = g.done()
    mi("MI_Mis_Sky", m)
    mi("MI_Mis_SkyGrey", m, {"Grey": 1.0})
    mi("MI_Mis_SkyNoon", m, {"Noon": 1.0})

    # Opaque water: cheap, and nobody looks through it at dawn.
    g = Graph("M_Mis_Water", shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    wp, cam, t, dawn = g.node("WorldPosition"), g.node("CameraPositionWS"), g.node("Time"), g.scalar("Dawn", 0.0)
    foam = g.tex("Foam", f"{FAV}/T_Grime_M", g.code(F2, "return WP.xy / 700 + float2(-T * 0.02, T * 0.008);", WP=wp, T=t))
    col = g.code(F3, """
float3 v = WP - Cam; float dist = length(v); v /= dist;
float2 p = WP.xy * 0.01;
float fade = saturate(1 - dist / 9000), far = 1.0 / (1 + dist / 5000);
float2 s = 0;
s += float2(0.9, 0.3) * cos(dot(p, float2(0.9, 0.3)) * 0.8 + T * 1.1) * 0.06;
s += float2(0.4, -0.9) * cos(dot(p, float2(0.4, -0.9)) * 1.7 + T * 1.6) * 0.045;
s += float2(-0.7, 0.7) * cos(dot(p, float2(-0.7, 0.7)) * 3.3 + T * 2.3) * 0.035 * fade;
s += float2(0.2, 1.0) * cos(dot(p, float2(0.2, 1.0)) * 7.1 - T * 3.1 + M.r * 5) * 0.030 * fade;
s += (M.rg - 0.45) * 0.10 * fade;
float3 n = normalize(float3(-s * lerp(0.35, 1.0, far), 1));
float3 d = reflect(v, n); d.z = abs(d.z) + 0.01; d = normalize(d);
""" + SKY_HLSL + """
float f = 0.03 + 0.97 * pow(1 - saturate(dot(-v, n)), 5);
float3 deep = lerp(float3(0.0035, 0.008, 0.011), float3(0.020, 0.055, 0.070), Dawn * Dawn);
deep = lerp(deep, float3(0.012, 0.105, 0.130), Noon);
float3 c = lerp(deep, sky, f);
float sd = saturate(dot(d, normalize(float3(1.0, 0.28, 0.06))));
c += (pow(sd, 220) * 3.0 + pow(sd, 24) * 0.22) * float3(1.0, 0.50, 0.20) * smoothstep(0.6, 1.0, Dawn) * (1 - Day);
float md = saturate(dot(d, normalize(float3(-0.35, 0.55, 0.62))));
c += pow(md, 160) * 0.5 * float3(0.7, 0.85, 1.0) * saturate(1 - Dawn * 1.2) * (1 - Day);
c += (pow(saturate(dot(d, noonSun)), 90) * 1.6) * float3(1.0, 0.95, 0.82) * Noon;
// Surf running up the beach.
float shore = WP.x - Shore - (M.b - 0.5) * 420 + sin(WP.y * 0.0021) * 130;
float wave = frac(shore / 620 + T * 0.09);
float surf = smoothstep(0.80, 0.97, wave) * smoothstep(1.0, 0.97, wave) * saturate(1 - abs(shore - 250) / 900) * smoothstep(0.25, 0.6, M.r + 0.25 * M.g);
c = lerp(c, lerp(float3(0.05, 0.065, 0.075), float3(0.75, 0.60, 0.55), Dawn * Dawn), surf * 0.8);
return c * Strength;
""", WP=wp, Cam=cam, T=t, Dawn=dawn, M=(foam, "RGB"), Shore=g.scalar("Shore", 26400.0), Grey=g.scalar("Grey", 0.0), Noon=g.scalar("Noon", 0.0), Strength=g.scalar("Strength", 1.0))
    g.out(emissive_color=col)
    m = g.done()
    mi("MI_Mis_Water", m)
    mi("MI_Mis_River", m, {"Shore": -900000.0})
    mi("MI_Mis_RiverGrey", m, {"Shore": -900000.0, "Grey": 1.0})
    mi("MI_Mis_WaterNoon", m, {"Noon": 1.0})


def hologram():
    """The decoy's body: the operator made of light, in thin lines from close by. Only for the skinned body: on static meshes the game
    drew it in the engine's grey stand-in (also as a separate copy for static meshes), so the decoy's gear uses BasicShapeMaterial."""
    for name, usage in (("Hologram", dict(used_with_skeletal_mesh=True, used_with_nanite=True)),):
        if eal.does_asset_exist(f"{MAT}/M_Mis_{name}") and os.environ.get("NF_HOLOGRAM_REBUILD") != "1":
            unreal.log(f"[MissionArt] M_Mis_{name} is there (NF_HOLOGRAM_REBUILD=1 makes it again; rebuilding it crashed in 5.8)")
            continue
        hologram_material(name, usage)


def hologram_material(name, usage):
    g = Graph(f"M_Mis_{name}", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=unreal.BlendMode.BLEND_MASKED, **usage)
    wp, t, cam = g.node("WorldPosition"), g.node("Time"), g.node("CameraPositionWS")
    col = g.code(F3, """
float edge = pow(1 - saturate(dot(normalize(N), normalize(V))), 2);
float wave = pow(0.5 + 0.5 * sin(WP.z * 0.09 - T * 7), 8);
return Color * (0.16 + 1.5 * edge + 0.45 * wave) * Strength;
""", N=g.node("VertexNormalWS"), V=g.node("CameraVectorWS"), WP=wp, T=t, Color=g.vector("Color", 0.04, 1.0, 0.78), Strength=g.scalar("Strength", 1.0))
    mask = g.code(F1, "return max(step(0.3, frac(WP.z * 0.33 - T * 0.6)), step(700, distance(WP, Cam)));", WP=wp, T=t, Cam=cam)
    g.out(emissive_color=col, opacity_mask=mask)
    mi(f"MI_Mis_{name}", g.done())


def port():
    """Painted steel and concrete for the container port (mission four): the same surfaces as the rest, in other colours."""
    steel, surface = unreal.load_asset(f"{MAT}/M_Mis_Kit"), unreal.load_asset("/Game/Environment/Favela/Materials/M_Favela_Surface")
    mi("MI_Port_Yellow", steel, {"Chips": 0.35, "Roughness": 0.5, "Metallic": 0.1}, {"Color": (0.62, 0.30, 0.03)})
    mi("MI_Port_White", steel, {"Chips": 0.18, "Roughness": 0.6}, {"Color": (0.46, 0.47, 0.45)})
    mi("MI_Port_Blue", steel, {"Chips": 0.35, "Roughness": 0.5, "Metallic": 0.1}, {"Color": (0.045, 0.13, 0.22)})
    concrete = {f"{k}Tex": f"{FAV}/T_Concrete_{s}" for k, s in (("BaseColor", "BC"), ("Normal", "N"), ("Roughness", "R"))}
    mi("MI_Port_Ground", surface, {"TileSize": 420, "MacroStrength": 0.6, "GrimeStrength": 0.0, "StreakStrength": 0.0, "RoughnessMul": 0.65}, {"Tint": (0.62, 0.62, 0.60)}, concrete)
    mi("MI_Port_Plate", surface, {"TileSize": 300, "MacroStrength": 0.4, "GrimeStrength": 0.0, "StreakStrength": 0.0, "RoughnessMul": 0.6, "Metallic": 0.3}, {"Tint": (0.30, 0.31, 0.33)}, concrete)


def build_materials():
    for f in (ground, leaf, kit, glass, bark_rock, flame, sky, hologram, port):
        f()


# ----------------------------------------------------------------------------------------------------------- meshes
SLOTS = {"Leaf": "Leaf", "Bark": "Bark", "Rock": "Rock", "Frame": "Frame", "Glass": "Glass", "Glass2": "ClothRed", "Metal": "Metal", "Paint": "Paint",
         "Cloth": "Cloth", "Canvas": "Canvas", "Flame": "Flame", "Water": "Water", "Sky": "Sky"}
SOLID = ("Terrain", "Trunk", "Rock_", "Log", "Tent")


def slot_material(mesh_name, slot):
    if slot == "Ground":
        col = int(mesh_name.split("_")[3])  # SM_Mis_Terrain_<col>_<row>, columns of 3000 from X = -3000
        return f"{MAT}/MI_Mis_Ground_" + ("Jungle" if col < 5 else "Edge" if col == 5 else "Town" if col < 9 else "Beach")
    if slot == "Wood":
        return "/Game/Environment/Favela/Materials/MI_Favela_Wood"
    if "Island" in mesh_name:
        return f"{MAT}/MI_Mis_Island"
    return f"{MAT}/MI_Mis_{SLOTS[slot]}"


def import_meshes():
    only = os.environ.get("NF_MISSION_MESHES", "")
    done = 0
    for path in sorted(glob.glob(os.path.join(ART, "Meshes", "*.glb"))):
        name = os.path.splitext(os.path.basename(path))[0]
        if only and only not in name:
            continue
        meshes = [a for a in run_import(path, MESH, name) if isinstance(a, unreal.StaticMesh)]
        if not meshes:
            unreal.log_error(f"[MissionArt] {name}: no mesh imported")
            continue
        mesh = meshes[0]
        slots = []
        for i, sm in enumerate(mesh.get_editor_property("static_materials")):
            slot = str(sm.get_editor_property("imported_material_slot_name"))
            if slot not in SLOTS and slot not in ("Ground", "Wood"):  # Interchange may name the slot after its material asset
                made = sm.get_editor_property("material_interface")
                slot = made.get_name() if made else slot
            slot = slot.split(".")[0].removeprefix("M_").removeprefix("MI_")
            mesh.set_material(i, unreal.load_asset(slot_material(name, slot)))
            slots.append(slot)
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        mesh_lib.set_nanite_settings(mesh, nanite, apply_changes=False)
        mesh_lib.remove_collisions(mesh)
        if any(s in name for s in SOLID):
            mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)
        folder = mesh.get_path_name().rsplit("/", 2)[0]
        if folder.endswith(name) and eal.does_directory_exist(f"{folder}/Materials"):
            eal.delete_directory(f"{folder}/Materials")  # the glTF's placeholder materials
        b = mesh.get_bounding_box()
        log(f"mesh {mesh.get_path_name()} slots {slots} size {b.max.x - b.min.x:.0f} x {b.max.y - b.min.y:.0f} x {b.max.z - b.min.z:.0f} min z {b.min.z:.0f}")
        done += 1
    log(f"{done} meshes")


def import_audio():
    for path in sorted(glob.glob(os.path.join(ART, "Audio", "*.wav"))):
        name = os.path.splitext(os.path.basename(path))[0]
        run_import(path, SND, name)
        wave = unreal.load_asset(f"{SND}/{name}")
        loop = name.endswith("_Loop")
        wave.set_editor_property("looping", loop)
        if loop:  # a machine out of earshot has to keep running, or it stays silent when you come back
            wave.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
        eal.save_loaded_asset(wave, only_if_is_dirty=False)
        log(f"sound {name}")


for step, run in (("textures", import_textures), ("materials", build_materials), ("sky", sky), ("hologram", hologram), ("port", port), ("meshes", import_meshes), ("audio", import_audio)):
    if step in STEPS:
        run()
log("done")
