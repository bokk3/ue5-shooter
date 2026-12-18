"""UE (headless): clothes for the operator body: M_Outfit with MI_Outfit_Combat (player), MI_Outfit_Militia (guards) and MI_Outfit_Civilian (Tomé).

  .\\Scripts\\run_ue_python.ps1 -Script Scripts\\Mission\\create_operator_outfit.py -Tag Outfit

The sample's mannequin is one mesh with one material slot. This material dresses it by body zone, read from the reference pose
(PreSkinnedPosition), so the clothes follow every animation without a new mesh: boots, trousers with knee pads, belt, jacket with
sleeves, gloves and a balaclava with an open eye strip. Cloth is pushed out from the skin and folds at the joints, so the body no longer reads as a
smooth mannequin. Zone heights come from the skeleton, not from guesses.
AFPSMissionAtmosphere drives Heat. AFPSCharacter::SetOperatorCamo drives CamoColorPrimary/Secondary/Tertiary, TorsoColor and RoughnessBase.
"""
import unreal

DEST = "/Game/NobleFermi/Characters/Outfit"
BODY = "/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin"
CLOTH = "/Game/NobleFermi/Mission/Textures/T_Mis_Cloth"

tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log(f"[Outfit] {msg}")


body = unreal.load_asset(BODY)
pose = body.get_editor_property("skeleton").get_reference_pose()
names = {str(n): n for n in pose.get_bone_names()}


def bone(name):
    t = pose.get_ref_bone_pose(names[name], unreal.AnimPoseSpaces.WORLD).translation
    return t.x, t.y, t.z


B = {n: bone(n) for n in ("foot_l", "calf_l", "thigh_l", "pelvis", "spine_03", "neck_01", "head", "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l")}
for k, v in B.items():
    log(f"bone {k}: ({v[0]:.1f}, {v[1]:.1f}, {v[2]:.1f})")

path = f"{DEST}/M_Outfit"
if eal.does_asset_exist(path):
    mat = unreal.load_asset(path)
    mel.delete_all_material_expressions(mat)
else:
    mat = tools.create_asset("M_Outfit", DEST, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("used_with_skeletal_mesh", True)
mat.set_editor_property("tangent_space_normal", True)
row = [0]


def node(cls, **props):
    row[0] += 110
    n = mel.create_material_expression(mat, getattr(unreal, "MaterialExpression" + cls), -900, row[0])
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def link(a, b, pin):
    a, out = a if isinstance(a, tuple) else (a, "")
    if not mel.connect_material_expressions(a, out, b, pin):
        raise RuntimeError(f"cannot connect {a.get_name()} to {pin}")


def scalar(name, v):
    return node("ScalarParameter", parameter_name=name, default_value=v)


def vector(name, *rgb):
    return node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(*rgb, 1))


def code(size, src, **inputs):
    n = node("Custom", code=src, output_type=getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{size}"), description="Outfit")
    pins = []
    for k in inputs:
        p = unreal.CustomInput()
        p.set_editor_property("input_name", k)
        pins.append(p)
    n.set_editor_property("inputs", pins)
    for k, v in inputs.items():
        link(v, n, k)
    return n


def tex(name, asset, kind, uv):
    n = node("TextureSampleParameter2D", parameter_name=name, texture=unreal.load_asset(asset), sampler_type=kind)
    link(uv, n, "UVs")
    return n


# The pose arithmetic both the vertex and the pixel side use. P: reference-pose position in cm, feet at z = 0.
hand, wrist_dir = B["hand_l"], [B["hand_l"][i] - B["lowerarm_l"][i] for i in range(3)]
ln = sum(c * c for c in wrist_dir) ** 0.5
wrist_dir = [c / ln for c in wrist_dir]
ankle, knee, crotch, neck, head = B["foot_l"][2], B["calf_l"][2], B["thigh_l"][2], B["neck_01"][2], B["head"][2]
sx = 1.0 if hand[0] > 0 else -1.0
shoulder = abs(B["upperarm_l"][0])
ZONES = f"""
float3 q = float3(abs(P.x), P.y, P.z);
float along = dot(q - float3({abs(hand[0]):.2f}, {hand[1]:.2f}, {hand[2]:.2f}), float3({sx * wrist_dir[0]:.4f}, {wrist_dir[1]:.4f}, {wrist_dir[2]:.4f}));
bool arm = q.x > {shoulder + 4:.1f};
float glove = arm ? smoothstep(-5.0, -4.4, along) : 0;
float bootTop = {ankle + 15:.1f};
float boot = arm ? 0 : 1 - smoothstep(bootTop, bootTop + 0.7, P.z);
float sole = arm ? 0 : 1 - smoothstep(2.6, 3.2, P.z);
float jacket = (arm || P.z > {crotch + 4:.1f}) ? 1 : 0;
float hood = arm ? 0 : smoothstep({neck + 1:.1f}, {neck + 1.8:.1f}, P.z + 0.25 * abs(P.y));
float waist = arm ? 0 : smoothstep(2.4, 2.0, abs(P.z - {crotch + 5:.1f}));
float kneePad = arm ? 0 : smoothstep(8.5, 7.4, length(float2((P.z - {knee + 1:.1f}) * 0.85, q.x - {abs(B['calf_l'][0]):.1f}))) * step(0, Front);
"""
# The reference pose only exists in the vertex shader; the pixel side reads it through interpolators.
vpos, vn = node("PreSkinnedPosition"), node("PreSkinnedNormal")


def to_pixel(source):
    n = node("VertexInterpolator")
    link(source, n, "")
    return n


LENS = f"(Front > 0 ? smoothstep(1.55, 1.35, abs(P.z - {head + 8.4:.1f} + 0.04 * q.x * q.x)) * smoothstep(7.4, 7.0, q.x) * smoothstep(0.35, 0.6, q.x + max(0, P.z - {head + 8.4:.1f}) * 0.6) : 0)"
pos, pn = to_pixel(vpos), to_pixel(vn)
front = code(1, "return N.y;", N=pn)
vfront = code(1, "return N.y;", N=vn)

# Fabric coordinates: around the limb and along it, so weave and folds run the right way on sleeves and legs.
uv = code(2, f"""
bool arm = abs(P.x) > {shoulder + 4:.1f};
float3 a = abs(N);
float2 p = arm ? float2(P.x, a.y > a.z ? P.z : P.y) : (a.y > a.x ? float2(P.x, P.z) : float2(P.y + 40, P.z));
return p / 34.0;
""", P=pos, N=pn)
fine = code(2, "return UV * 5.5;", UV=uv)
m = tex("ClothMask", CLOTH + "_M", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, uv)
weave = tex("WeaveMask", CLOTH + "_M", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, fine)
folds = tex("ClothNormal", CLOTH + "_N", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, uv)

col = code(3, ZONES + ("""
// Three-colour camo from stretched noise; the jacket can be a plain colour instead (guards' football shirts).
float n1 = M.b, n2 = W.b;
float3 camo = lerp(C1, C2, smoothstep(0.48, 0.52, n1));
camo = lerp(camo, C3, smoothstep(0.60, 0.63, n2 * 0.5 + M.r * 0.25 + (1 - n1) * 0.35));
float3 top = lerp(camo, Torso, PlainTop);
top = lerp(top, StripeColor, Stripe * step(0.5, frac(P.z / 13.0)) * (arm ? 0 : 1));
float3 legs = lerp(camo, Trousers, PlainLegs);
float3 c = jacket > 0.5 ? top : legs;
// Seams, pocket flaps and a zip.
float seam = 0;
if (arm) { seam = smoothstep(0.5, 0.2, abs(along + 6.0)); }
else if (P.z > KneeZ)
{
	float2 pk = float2(q.x - 15.5, P.z - (KneeZ + 20));
	float flap = max(abs(P.y) - 6.0, abs(pk.y) - 8.0);
	seam = (q.x > 14 && jacket < 0.5) ? smoothstep(0.55, 0.15, abs(flap)) : 0;
	if (jacket > 0.5 && Front > 0) seam = max(seam, smoothstep(0.7, 0.3, q.x));
}
c *= 1 - 0.55 * seam;
c = lerp(c, Gear, waist);
c = lerp(c, Gear * 1.25, kneePad);
float eyes = (Front > 0.1 ? 1 : 0) * smoothstep(2.0, 1.5, abs(P.z - EyeZ)) * smoothstep(6.6, 5.6, q.x);
c = lerp(c, lerp(Hood, Skin, max(eyes, OpenFace)), hood);
c = lerp(c, float3(0.008, 0.009, 0.010), LENS * hood);  // shooting glasses: the mannequin has no eyes
c = lerp(c, Glove, glove);
c = lerp(c, Boot, boot);
c = lerp(c, Boot * 0.45, sole);
c *= lerp(0.72, 1.12, M.g) * lerp(0.9, 1.08, W.r);
// Mud on boots and shins.
c = lerp(c, float3(0.060, 0.040, 0.024), saturate((34 - P.z) / 34 + (M.g - 0.6)) * 0.55 * (arm ? 0 : 1));
return c;
""").replace("LENS", LENS), P=pos, Front=front, M=(m, "RGB"), W=(weave, "RGB"), C1=vector("CamoColorPrimary", .25, .28, .32), C2=vector("CamoColorSecondary", .12, .14, .17), C3=vector("CamoColorTertiary", .42, .44, .46),
           Torso=vector("TorsoColor", .18, .20, .23), PlainTop=scalar("PlainTop", 0.0), Stripe=scalar("Stripe", 0.0), StripeColor=vector("StripeColor", .5, .4, .05),
           Trousers=vector("TrouserColor", .09, .10, .12), PlainLegs=scalar("PlainLegs", 0.0), Gear=vector("GearColor", .022, .022, .022), Hood=vector("HoodColor", .020, .021, .023),
           Skin=vector("SkinColor", .34, .19, .12), OpenFace=scalar("OpenFace", 0.0), Glove=vector("GloveColor", .026, .027, .026), Boot=vector("BootColor", .040, .031, .023),
           EyeZ=scalar("EyeHeight", head + 8.5), KneeZ=node("Constant", r=knee))
rough = code(1, ZONES + f"if (hood > 0.5 && {LENS} > 0.5) return 0.12;" + "return lerp(lerp(Base, 0.62, max(glove, max(boot, waist))), 0.5, kneePad) * lerp(1.0, 0.92, M.g);", P=pos, Front=front, M=(m, "RGB"), Base=scalar("RoughnessBase", 0.82))
nrm = code(3, ZONES + "float s = lerp(Folds, 0.35, max(hood, max(glove, boot))); return normalize(float3(N.xy * s, N.z));", P=pos, Front=front, N=(folds, "RGB"), Folds=scalar("FoldStrength", 1.3))
# Cloth stands off the skin, most where it hangs (trouser legs, sleeves, hem), with folds gathered at knees, elbows and boot tops.
push = code(1, ZONES + f"""
float elbow = exp(-pow((along + {ln:.1f}) / 7.0, 2)), kneeFold = exp(-pow((P.z - {knee:.1f}) / 9.0, 2)), cuff = exp(-pow((P.z - bootTop - 5) / 5.0, 2));
float gather = arm ? elbow : (jacket > 0.5 ? exp(-pow((P.z - {crotch + 12:.1f}) / 6.0, 2)) : max(kneeFold, cuff));
float ring = sin((arm ? along : P.z) * 1.25 + sin(P.y * 0.5) * 1.2);
float loose = arm ? 0.75 : (jacket > 0.5 ? 0.9 : 1.35);
float body = loose + gather * (0.45 + 0.45 * ring);
body = lerp(body, 0.25, glove);
body = lerp(body, 0.9, boot);
body = lerp(body, 0.15, hood);
body += waist * 0.8 + kneePad * 0.9;
return body * Amount;
""", P=vpos, Front=vfront, Amount=scalar("Volume", 1.0))
wpo = code(3, "return N * Push;", N=node("VertexNormalWS"), Push=push)

# Body heat for night vision, 0 without it (AFPSMissionAtmosphere::SetHeat). It cannot be an overlay: that sits on the skin, under this cloth.
heat = code(3, "float f = saturate(dot(N, V)); return (0.45 + 0.75 * f * f) * Heat;", N=node("PixelNormalWS"), V=node("CameraVectorWS"), Heat=scalar("Heat", 0.0))

for value, prop in ((col, "BASE_COLOR"), (rough, "ROUGHNESS"), (nrm, "NORMAL"), (wpo, "WORLD_POSITION_OFFSET"), (heat, "EMISSIVE_COLOR"), (scalar("Specular", 0.25), "SPECULAR")):
    if not mel.connect_material_property(value, "", getattr(unreal.MaterialProperty, "MP_" + prop)):
        raise RuntimeError(f"cannot connect {prop}")
mel.recompile_material(mat)
eal.save_loaded_asset(mat, only_if_is_dirty=False)


def instance(name, scalars, vectors):
    p = f"{DEST}/{name}"
    mi = unreal.load_asset(p) if eal.does_asset_exist(p) else tools.create_asset(name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, mat)
    mel.clear_all_material_instance_parameters(mi)
    for k, v in scalars.items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in vectors.items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v, 1))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi, only_if_is_dirty=False)
    log(f"{p}")


instance("MI_Outfit_Combat", {}, {})
# Guards: plain shirt, jeans, trainers and an open face, so they read as a local gang and never as the player.
instance("MI_Outfit_Militia", {"PlainTop": 1, "PlainLegs": 1, "Stripe": 1, "OpenFace": 0.0},
         {"TorsoColor": (0.30, 0.035, 0.030), "StripeColor": (0.045, 0.040, 0.040), "TrouserColor": (0.055, 0.075, 0.120), "GloveColor": (0.30, 0.17, 0.11),
          "BootColor": (0.16, 0.15, 0.14), "HoodColor": (0.030, 0.030, 0.034), "GearColor": (0.05, 0.035, 0.022)})
# Tomé: a light shirt, bare face and hands, so you never shoot at him by mistake.
instance("MI_Outfit_Civilian", {"PlainTop": 1, "PlainLegs": 1, "OpenFace": 1.0},
         {"TorsoColor": (0.62, 0.55, 0.40), "TrouserColor": (0.10, 0.095, 0.085), "GloveColor": (0.30, 0.17, 0.11), "SkinColor": (0.30, 0.17, 0.11),
          "BootColor": (0.14, 0.09, 0.05), "HoodColor": (0.30, 0.17, 0.11), "GearColor": (0.085, 0.08, 0.07)})
log("done")
