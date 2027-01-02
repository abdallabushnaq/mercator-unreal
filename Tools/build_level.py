"""Imports Models/, makes the materials and builds the level /Game/Maps/Station from Data/made-up-world.json.

Runs inside Unreal, see Tools/build.sh. It replaces everything that it made before, so changes by hand belong in this file.
"""
import json
import math
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
LEVEL = "/Game/Maps/Station"
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

# name: colour, metallic, roughness, glow, wear (how much paint is gone at the edges), dirt
SURFACES = {
    "hull": ((.50, .49, .46), .1, .50, 0, .5, .8), "paint_yellow": ((.56, .27, .035), .05, .42, 0, .9, .9), "paint_white": ((.62, .60, .53), .05, .42, 0, .5, .9),
    "steel_dark": ((.075, .082, .095), .75, .42, 0, .6, .7), "steel": ((.27, .29, .31), .9, .36, 0, .4, .9), "chrome": ((.75, .77, .80), 1, .14, 0, 0, .3),
    "vent": ((.012, .012, .015), .2, .8, 0, 0, .5), "glass": ((.006, .012, .022), .2, .06, 0, 0, .1), "deck": ((.10, .105, .11), .1, .72, 0, .3, 1),
    "solar": ((.010, .018, .070), .5, .16, 0, 0, .2), "copper": ((.75, .28, .09), .9, .35, 0, .3, .6), "lamp": ((1, .78, .48), 0, .5, 6, 0, 0),
    "flood": ((1, .93, .78), 0, .5, 14, 0, 0), "light_red": ((1, .03, .02), 0, .5, 40, 0, 0), "light_green": ((.04, 1, .16), 0, .5, 12, 0, 0),
    "cargo": ((.03, .27, .25), .05, .45, 0, .9, .9),
    # the components of the factory: clean light shells, rust red frames, blue-grey machinery, and warm light inside. See DESIGN.md
    "shell": ((.56, .54, .52), .05, .48, 0, .18, .35), "rust": ((.30, .075, .028), .05, .46, 0, .25, .4), "slate": ((.045, .052, .070), .4, .5, 0, .2, .4), "glow": ((1, .60, .22), 0, .5, 7, 0, 0),
    # what a tank holds, the same colours as the lines of the key L; and what is in the glass room of the bridge
    "water": ((.028, .085, .23), .05, .36, 0, .12, .25), "fuel": ((.34, .028, .014), .05, .38, 0, .12, .25), "gas": ((.105, .060, .19), .05, .36, 0, .12, .25),
    "air": ((.36, .52, .50), .05, .36, 0, .12, .25),
    # bells of engines: bare metal, blue-brown where it gets hot
    "nozzle": ((.30, .29, .28), .9, .34, 0, .2, .5), "nozzle_hot": ((.115, .085, .080), .9, .30, 0, .1, .8),
    # the bright frame of a solar panel: not quite bare metal, or it would be black where it mirrors only space
    "rail": ((.72, .73, .75), .8, .24, 0, 0, .1),
    "gold": ((.98, .62, .20), .45, .36, 0, .1, .25),
    "plant": ((.035, .125, .018), 0, .75, .45, 0, .3), "plant_light": ((.085, .175, .025), 0, .75, .4, 0, .3), "growlight": ((1, .84, .92), 0, .5, 2.2, 0, 0), "skylight": ((.11, .075, .045), 0, .12, 1.7, 0, 0),
    "suit": ((.42, .10, .03), 0, .8, 0, 0, .2), "skin": ((.36, .20, .13), 0, .6, 0, 0, 0),
}
# Food, Medicine, Media, Electronics: the model and the colour of their containers, the same everywhere
CARGO = [("container_cold", (.66, .60, .44)), ("container", (.46, .055, .03)), ("container", (.018, .24, .23)), ("container", (.055, .12, .26))]
GOODS = ["Food", "Medicine", "Media", "Electronics"]


def load_file(name, folder):
    """Imports a file, but only if it is newer than what was imported before."""
    source = os.path.join(ROOT, "Models", name)
    known = [str(p) for p in EAL.list_assets(folder)] if EAL.does_directory_exist(folder) else []
    known = [p for p in known if p.rsplit(".", 1)[-1] == name.split(".")[0]]
    if len(known) == 1:
        made = os.path.join(ROOT, "Content", known[0].split(".")[0][len("/Game/"):] + ".uasset")
        if os.path.exists(made) and os.path.getmtime(made) > os.path.getmtime(source):
            return [EAL.load_asset(known[0])]
    task = unreal.AssetImportTask()
    task.filename = source
    task.destination_path = folder
    task.automated = task.replace_existing = task.save = True
    task.async_ = False
    TOOLS.import_asset_tasks([task])
    return [EAL.load_asset(p) for p in task.imported_object_paths]


def load_mesh(name):
    found = load_parts(name)
    if len(found) != 1:
        raise RuntimeError("%s: expected one mesh, got %s" % (name, sorted(found)))
    return list(found.values())[0]


def load_parts(name):
    """All meshes of a file, by their names."""
    folder, source = "/Game/Models/" + name, os.path.join(ROOT, "Models", name + ".glb")
    known = [str(p) for p in EAL.list_assets(folder)] if EAL.does_directory_exist(folder) else []
    files = [os.path.join(ROOT, "Content", p.split(".")[0][len("/Game/"):] + ".uasset") for p in known]
    if not known or (os.path.exists(source) and any(not os.path.exists(f) or os.path.getmtime(f) < os.path.getmtime(source) for f in files)):
        if known:
            EAL.delete_directory(folder)
        load_file(name + ".glb", folder)
        EAL.save_directory(folder, only_if_is_dirty=False)
    found = [EAL.load_asset(p) for p in EAL.list_assets(folder)]
    found = {m.get_name(): m for m in found if isinstance(m, unreal.StaticMesh)}
    for n, m in found.items():
        size = m.get_bounding_box()
        print("MESH %s from %s to %s" % (n, [round(x) for x in size.min.to_tuple()], [round(x) for x in size.max.to_tuple()]))
    return found


def new_material(name, **properties):
    path = "/Game/Materials/" + name
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    m = TOOLS.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    for k, v in properties.items():
        m.set_editor_property(k, v)
    return m


def node(m, kind, **properties):
    n = MEL.create_material_expression(m, getattr(unreal, "MaterialExpression" + kind), -600, 0)
    for k, v in properties.items():
        n.set_editor_property(k, v)
    return n


def wire(a, b, pin="", out=""):
    if not MEL.connect_material_expressions(a, out, b, pin):
        raise RuntimeError("cannot connect %s to %s.%s, it has %s" % (a.get_name(), b.get_name(), pin, [str(n) for n in MEL.get_material_expression_input_names(b)]))


def end(a, prop, out=""):
    if not MEL.connect_material_property(a, out, getattr(unreal.MaterialProperty, "MP_" + prop)):
        raise RuntimeError("cannot connect %s to %s" % (a.get_name(), prop))


def finish(m):
    MEL.layout_material_expressions(m)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    return m


# Texture2DSample and not t.Sample: with ray tracing the material is also compiled for rays, where Sample does not exist
COMMON = """
struct F {
  // a picture seen from three sides, w says how much each side counts
  static float3 T(Texture2D t, SamplerState s, float3 p, float3 w) {
    return Texture2DSampleBias(t, s, p.yz, max(0, View.MaterialTextureMipBias)).rgb * w.x + Texture2DSampleBias(t, s, p.xz, max(0, View.MaterialTextureMipBias)).rgb * w.y + Texture2DSampleBias(t, s, p.xy, max(0, View.MaterialTextureMipBias)).rgb * w.z;
  }
};
float3 w = pow(abs(LN), 6); w /= w.x + w.y + w.z;
float3 g = F::T(Grunge, GrungeSampler, P / 1900, w);
float3 fine = F::T(Grunge, GrungeSampler, P.yzx / 470, w.yzx);
"""
# paint that is gone at the edges, scratches, dirt in the corners; B is the result, the others are extra outputs
FINISH = """
float gone = saturate(edge * Wear * 1.5 * smoothstep(0.30, 0.62, g.r * 0.6 + fine.b * 0.5));
gone = max(gone, fine.g * Wear * 0.55 * smoothstep(0.45, 0.65, g.r));
float dirt = saturate(Dirt * ((1 - ao) * 1.1 + smoothstep(0.50, 0.85, g.r) * 0.35));
float3 c = Colour * lerp(0.80, 1.12, fine.b) * tone;
c = lerp(c, float3(0.42, 0.42, 0.42), gone);
c = lerp(c, float3(0.030, 0.026, 0.022), dirt * 0.75);
Metal = lerp(lerp(Metallic, 0.55, gone), 0, dirt * 0.7);
Rough = saturate(lerp(Roughness * lerp(0.70, 1.45, g.b * 0.5 + fine.r * 0.5), 0.33, gone) + dirt * 0.30 - fine.g * 0.08);
Ao = lerp(1, ao, 0.8);
Light = Colour * Glow;
"""
BAKED = COMMON + """
float3 m = Texture2DSampleBias(Mask, MaskSampler, UV, max(0, View.MaterialTextureMipBias)).rgb;
float ao = m.r, edge = m.g, tone = 1;
float3 n = Texture2DSampleBias(Normal, NormalSampler, UV, max(0, View.MaterialTextureMipBias)).rgb * 2 - 1;
Bump = normalize(float3(n.x, -n.y, n.z));
""" + FINISH + "return c;"
# Hull plates. Around the ring and the tower they follow the curve, on the docks they are straight. 24 m is one repetition.
PLATES = COMMON + """
float r = length(P.xy); float3 out_ = float3(P.xy / max(r, 1), 0), along = float3(-out_.y, out_.x, 0);
float3 a = abs(LN), tu, tv; float2 uv;
bool round_ = P.z > -7000 || r < 4500;
if (round_) {
  float turn = atan2(P.y, P.x) / 6.2831853;
  float times = r < 4500 ? 8 : 55;
  tu = along;
  if (a.z > 0.72) { uv = float2(turn * times, r / 2400); tv = out_; }
  else { uv = float2(turn * times, -P.z / 2400); tv = float3(0, 0, -1); }
} else if (a.z > 0.6) { uv = P.xy / 2400; tu = float3(1, 0, 0); tv = float3(0, 1, 0); }
else if (a.x > a.y) { uv = float2(P.y, -P.z) / 2400; tu = float3(0, 1, 0); tv = float3(0, 0, -1); }
else { uv = float2(P.x, -P.z) / 2400; tu = float3(1, 0, 0); tv = float3(0, 0, -1); }
float2 dx = ddx(uv), dy = ddy(uv); dx -= round(dx); dy -= round(dy); dx *= exp2(max(0, View.MaterialTextureMipBias)); dy *= exp2(max(0, View.MaterialTextureMipBias));  // no seam where the circle closes
float3 n = Normal.SampleGrad(NormalSampler, uv, dx, dy).rgb * 2 - 1;
float3 m = Mask.SampleGrad(MaskSampler, uv, dx, dy).rgb;
Bump = normalize(WN + TransformLocalVectorToWorld(Parameters, tu * n.x + tv * n.y) * Plates);
float3 corner = pow(VC, 2.2);  // see Tools/make_station.py
float ao = saturate(corner.r * 1.15) * (1 - m.r * Plates * 0.8), edge = saturate(corner.g), tone = lerp(0.84, 1.08, corner.b);
""" + FINISH + "return c;"

# Components are boxes that stand everywhere and turn with their ring, so the plates are straight and lie on the component. Every copy gets another piece of the picture.
COMPONENT = COMMON + """
float3 a = abs(LN), tu, tv; float2 uv;
if (a.z > 0.6) { uv = P.xy; tu = float3(1, 0, 0); tv = float3(0, 1, 0); }
else if (a.x > a.y) { uv = float2(P.y, -P.z); tu = float3(0, 1, 0); tv = float3(0, 0, -1); }
else { uv = float2(P.x, -P.z); tu = float3(1, 0, 0); tv = float3(0, 0, -1); }
uv = uv / 2400 + frac(Copy * float2(7.13, 3.77));
float3 n = Texture2DSampleBias(Normal, NormalSampler, uv, max(0, View.MaterialTextureMipBias)).rgb * 2 - 1;
float3 m = Texture2DSampleBias(Mask, MaskSampler, uv, max(0, View.MaterialTextureMipBias)).rgb;
Bump = normalize(WN + TransformLocalVectorToWorld(Parameters, tu * n.x + tv * n.y) * Plates);
float3 corner = pow(VC, 2.2);  // see Tools/make_station.py
float ao = saturate(corner.r * 1.15) * (1 - m.r * Plates * 0.8), edge = saturate(corner.g), tone = lerp(0.84, 1.08, corner.b) * lerp(0.93, 1.05, Copy);
""" + FINISH + """
// a painted sign, dark on a light tank. Only what has one goes beyond 1.5, see SIGNS in Tools/make_shapes.py
float sign = UV.x > 1.5 ? Texture2DSample(Sign, SignSampler, UV).r * (1 - gone) : 0;
c = lerp(c, (dot(Colour, float3(0.3, 0.6, 0.1)) > 0.3 ? 0.03 : 0.62) * lerp(0.85, 1.05, fine.b), sign * 0.94);
return c;"""


def surface_material(name, code, textures, baked):
    m = new_material(name, used_with_nanite=True, used_with_instanced_static_meshes=True, tangent_space_normal=baked)
    F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
    c = node(m, "Custom", output_type=F3, code=code)
    feeds = []
    for key, value in (("Metallic", 0), ("Roughness", .5), ("Glow", 0), ("Wear", .5), ("Dirt", .5), ("Plates", 1)):
        feeds.append((key, node(m, "ScalarParameter", parameter_name=key, default_value=value), ""))
    feeds.append(("Colour", node(m, "VectorParameter", parameter_name="Colour"), "RGB"))
    for key, picture in textures.items():
        feeds.append((key, node(m, "TextureObjectParameter", parameter_name=key, texture=picture, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), ""))
    if "Copy" in code:
        feeds.append(("Copy", node(m, "PerInstanceRandom"), ""))
    feeds.append(("P", node(m, "LocalPosition"), ""))
    turned = node(m, "Transform", transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    wire(node(m, "VertexNormalWS"), turned)
    feeds.append(("LN", turned, ""))
    feeds.append(("WN", node(m, "VertexNormalWS"), ""))
    feeds.append(("VC", node(m, "VertexColor"), ""))
    feeds.append(("UV", node(m, "TextureCoordinate"), ""))
    inputs, outputs = [], []
    for key, _, _ in feeds:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", key)
        inputs.append(i)
    for key, kind in (("Metal", F1), ("Rough", F1), ("Ao", F1), ("Light", F3), ("Bump", F3)):
        o = unreal.CustomOutput()
        o.set_editor_property("output_name", key)
        o.set_editor_property("output_type", kind)
        outputs.append(o)
    c.set_editor_property("inputs", inputs)
    c.set_editor_property("additional_outputs", outputs)
    for key, source, out in feeds:
        wire(source, c, key, out)
    end(c, "BASE_COLOR", "return")
    for key, prop in (("Metal", "METALLIC"), ("Rough", "ROUGHNESS"), ("Ao", "AMBIENT_OCCLUSION"), ("Light", "EMISSIVE_COLOR"), ("Bump", "NORMAL")):
        end(c, prop, key)
    return finish(m)


ROOM = """
// a room behind every window: where does the view meet its walls, its floor or its ceiling?
float2 cell = floor(UV), f = frac(UV);
float h1 = frac(sin(dot(cell, float2(12.9898, 78.233))) * 43758.5453), h2 = frac(h1 * 57.31 + 0.137), h3 = frac(h2 * 91.7 + 0.71);
float3 size = float3(2.3, 2.9, 3.6), d = -V / size;
d.z = max(V.z, 0.02) / size.z;
float3 t = float3((d.x > 0 ? 1 - f.x : -f.x) / (abs(d.x) < 1e-4 ? 1e-4 : d.x), (d.y > 0 ? 1 - f.y : -f.y) / (abs(d.y) < 1e-4 ? 1e-4 : d.y), 1 / max(d.z, 1e-3));
float reach = min(t.x, min(t.y, t.z));
float3 hit = saturate(float3(f, 0) + d * reach);  // y is 0 at the ceiling
float lit = h1 < 0.62 ? lerp(0.35, 1, h2) : 0.012;
float3 lamp = h3 < 0.62 ? float3(1, 0.66, 0.34) : h3 < 0.9 ? float3(0.75, 0.88, 1) : float3(0.5, 1, 0.62);
float3 wall = 0.5;
if (reach == t.y) wall = d.y < 0 ? 0.75 + 5 * (abs(hit.x - 0.5) < 0.12 && abs(hit.z - 0.5) < 0.3) : float3(0.22, 0.18, 0.15);
else if (reach == t.z) {
  wall = lerp(float3(0.62, 0.60, 0.56), float3(0.40, 0.50, 0.58), h2);
  if (abs(hit.x - lerp(0.25, 0.75, h3)) < 0.17 && hit.y > 0.32) wall *= 0.25;              // a door
  else if (hit.y > 0.62 && hit.y < 0.95) wall *= lerp(0.3, 0.8, h1);                        // furniture
  else if (h2 > 0.5 && hit.y > 0.2 && hit.y < 0.45) wall = float3(0.3, 0.9, 1.4);           // a screen
}
wall *= lerp(1.1, 0.35, hit.y);
float3 room = lerp(wall, 0.42, saturate(fwidth(UV.x) * 2.5 - 0.3));  // far away only the light counts
float curtain = h2 < 0.3 && f.y < h3 * 0.8 ? 0.35 : 1;
return room * lamp * lit * curtain * 2.6;
"""


def custom(m, code, inputs, kind="FLOAT3"):
    c = node(m, "Custom", code=code, output_type=getattr(unreal.CustomMaterialOutputType, "CMOT_" + kind))
    names = []
    for key in inputs:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", key)
        names.append(i)
    c.set_editor_property("inputs", names)
    for key, (source, out) in inputs.items():
        wire(source, c, key, out)
    return c


def window_material():
    m = new_material("M_Window", used_with_nanite=True, used_with_instanced_static_meshes=True)
    view = node(m, "Transform", transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
    wire(node(m, "CameraVectorWS"), view)
    end(custom(m, ROOM, {"UV": (node(m, "TextureCoordinate"), ""), "V": (view, "")}), "EMISSIVE_COLOR")
    end(node(m, "Constant", r=.01), "BASE_COLOR")
    end(node(m, "Constant", r=.10), "ROUGHNESS")
    return finish(m)


def instance(name, parent, surface, textures=None, colour=None, plates=0.0):
    rgb, metal, rough, glow, wear, dirt = SURFACES[surface]
    path = "/Game/Materials/" + name
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    i = TOOLS.create_asset(name, "/Game/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(i, parent)
    MEL.set_material_instance_vector_parameter_value(i, "Colour", unreal.LinearColor(*(colour or rgb), 1))
    for key, value in (("Metallic", metal), ("Roughness", rough), ("Glow", glow), ("Wear", wear), ("Dirt", dirt), ("Plates", plates)):
        MEL.set_material_instance_scalar_parameter_value(i, key, value)
    for key, value in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(i, key, value)
    EAL.save_loaded_asset(i)
    return i


def slots(mesh):
    return [str(s.get_editor_property("material_slot_name")) for s in mesh.get_editor_property("static_materials")]


def sky_material(texture, sun):
    """The stars and the sun, with the light that its brightness spreads in the eye."""
    m = new_material("M_Sky", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    t = node(m, "TextureSample", texture=texture, mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL, const_mip_value=0)
    wire(node(m, "TextureCoordinate"), t, "UVs")
    code = """
float away = acos(clamp(dot(-V, S), -1, 1)) * 57.29578;  // degrees from the middle of the sun
float disc = smoothstep(0.62, 0.52, away);
float corona = 1.6 / (1 + pow(away / 0.55, 2.2)) + 0.05 * exp(-away / 7);
return Stars * 1.1 + float3(1, 0.93, 0.82) * disc * 900 + float3(1, 0.80, 0.58) * corona * 3;"""
    end(custom(m, code, {"Stars": (t, "RGB"), "V": (node(m, "CameraVectorWS"), ""), "S": (node(m, "Constant3Vector", constant=unreal.LinearColor(sun.x, sun.y, sun.z, 0)), "")}), "EMISSIVE_COLOR")
    return finish(m)


def planet_material(texture):
    m = new_material("M_Planet")
    t = node(m, "TextureSample", texture=texture)
    end(t, "BASE_COLOR", "RGB")
    end(node(m, "Constant", r=.95), "ROUGHNESS")
    end(node(m, "Constant", r=.1), "SPECULAR")
    return finish(m)


def air_material(sun):
    """A thin shell around the planet that shines at the edge, but only on the side of the sun."""
    m = new_material("M_Air", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=unreal.BlendMode.BLEND_ADDITIVE)
    code = node(m, "Custom", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, code=(
        "float rim = pow(saturate(1 - abs(dot(N, V))), 2.5) * smoothstep(0.0, 0.35, abs(dot(N, V)));\n"
        "float day = saturate(dot(N, S) * 1.4 + 0.25);\n"
        "return float3(0.22, 0.48, 1.0) * rim * day * 4;"))
    inputs = []
    for name in ("N", "V", "S"):
        i = unreal.CustomInput()
        i.set_editor_property("input_name", name)
        inputs.append(i)
    code.set_editor_property("inputs", inputs)
    wire(node(m, "VertexNormalWS"), code, "N")
    wire(node(m, "CameraVectorWS"), code, "V")
    wire(node(m, "Constant3Vector", constant=unreal.LinearColor(sun.x, sun.y, sun.z, 0)), code, "S")
    end(code, "EMISSIVE_COLOR")
    return finish(m)


def flame_material():
    m = new_material("M_Flame", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=unreal.BlendMode.BLEND_ADDITIVE, two_sided=False, used_with_instanced_static_meshes=True)
    code = """
float along = saturate(-P.x / 100);              // 0 at the opening, 1 at the end
float dense = pow(saturate(abs(dot(normalize(N), V))), 1.6);
float flicker = 0.90 + 0.10 * sin(Time * 83 + P.x * 0.3) * sin(Time * 47);
float fade = pow(1 - along, 2.4);
float core = pow(dense, 5) * exp(-along * 5) * (1 - along) * (1 - along);
float rings = 1 + 0.5 * core * sin(along * 60);
return (float3(0.16, 0.42, 1.0) * dense * fade * 5 + float3(0.85, 0.93, 1.0) * core * rings * 26) * Power * flicker;"""
    end(custom(m, code, {"P": (node(m, "LocalPosition"), ""), "N": (node(m, "VertexNormalWS"), ""), "V": (node(m, "CameraVectorWS"), ""),
                         "Time": (node(m, "Time"), ""), "Power": (node(m, "PerInstanceCustomData", data_index=0, const_default_value=1.0), "")}), "EMISSIVE_COLOR")
    return finish(m)


def paint(component, mesh, materials):
    """On the thing in the level, not on the mesh: a mesh with millions of triangles would be calculated again."""
    for index, name in enumerate(slots(mesh)):
        if name not in materials:
            raise RuntimeError("%s has a material without a surface: %s" % (mesh.get_name(), name))
        component.set_material(index, materials[name])


def metres(p):
    return unreal.Vector(p[0] * 100, p[1] * 100, p[2] * 100)


# part: the angles at which a copy stands
STATION = {"ring_c": range(0, 360, 60), "ring_b": range(15, 360, 60), "ring_a": [a for k in range(0, 360, 60) for a in (k + 30, k + 45)],
           "spoke": range(30, 360, 60), "tower": range(0, 360, 60), "dock": range(0, 360, 90), "top": [0]}


def main():
    parts = load_parts("hauler")
    meshes = {n: load_mesh(n) for n in (*STATION, "container", "container_cold", "flame", "ball")}
    textures = {}
    plain = ["grunge", "panels", "panels_mask"] + [n + k for n in ("hauler", "container", "container_cold") for k in ("_mask", "_normal")]
    for n in ["sky", "planet"] + plain:
        t = load_file(n + ".png", "/Game/Textures")[0]
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        t.set_editor_property("virtual_texture_streaming", False)
        t.set_editor_property("never_stream", True)
        t.set_editor_property("srgb", n not in plain)  # these are numbers, not colours
        EAL.save_loaded_asset(t)
        textures[n] = t
    # Nanite replaces see-through and very large meshes by a rough copy, a planet would get corners
    for n in ("ball", "flame"):
        nanite = meshes[n].get_editor_property("nanite_settings")
        if nanite.get_editor_property("enabled"):
            nanite.set_editor_property("enabled", False)
            meshes[n].set_editor_property("nanite_settings", nanite)
            EAL.save_loaded_asset(meshes[n])
    baked = {n: {"Grunge": textures["grunge"], "Mask": textures[n + "_mask"], "Normal": textures[n + "_normal"]} for n in ("hauler", "container", "container_cold")}
    plates = {"Grunge": textures["grunge"], "Mask": textures["panels_mask"], "Normal": textures["panels"]}
    on_ship = surface_material("M_Baked", BAKED, baked["hauler"], True)
    on_station = surface_material("M_Plates", PLATES, plates, False)
    painted = {}
    for n, pictures in baked.items():
        painted[n] = {s: instance("MI_%s_%s" % (n, s), on_ship, s, pictures) for s in sorted({s for m in (parts.values() if n == "hauler" else [meshes[n]]) for s in slots(m)})}
    window = window_material()
    has_plates = {"hull": .3, "deck": .35, "paint_yellow": .15, "steel_dark": .2, "paint_white": .1}
    looks = {"window": window}
    for part in STATION:
        for name in slots(meshes[part]):
            if name not in looks:
                looks[name] = instance("MI_station_" + name, on_station, name, plates=has_plates.get(name, 0.0))

    def containers(a):
        for good, (n, _) in enumerate(CARGO):
            a.set_look(good, meshes[n], cargo[good][1])
            paint(a.boxes[good], meshes[n], {**painted[n], "cargo": cargo[good][1]})

    cargo = [(meshes[n], instance("MI_cargo_" + GOODS[k], on_ship, "cargo", baked[n], colour)) for k, (n, colour) in enumerate(CARGO)]
    sun_turn = unreal.Rotator(roll=0, pitch=-27, yaw=112)  # where the light goes; the sun stands on the other side
    to_sun = unreal.MathLibrary.get_forward_vector(sun_turn) * -1
    sky, planet, air, flame = sky_material(textures["sky"], to_sun), planet_material(textures["planet"]), air_material(to_sun), flame_material()

    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if EAL.does_asset_exist(LEVEL):
        levels.load_level(LEVEL)
        actors.destroy_actors([a for a in actors.get_all_level_actors() if a.get_class().get_name() not in ("WorldSettings", "Brush")])
    elif not levels.new_level(LEVEL):
        raise RuntimeError("cannot make " + LEVEL)

    def put(kind, label, at=(0, 0, 0), turn=None):
        a = actors.spawn_actor_from_class(kind, metres(at), turn or unreal.Rotator())
        a.set_actor_label(label)
        return a

    def thing(label, mesh, at=(0, 0, 0), scale=1.0, material=None, shadow=True):
        a = put(unreal.StaticMeshActor, label, at)
        c = a.static_mesh_component
        c.set_static_mesh(mesh)
        c.set_cast_shadow(shadow)
        c.set_collision_profile_name("NoCollision")  # the player is inside the sky, a solid sky blocks the start
        if material:
            c.set_material(0, material)
        a.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        return a

    for part, angles in STATION.items():
        for a in angles:
            piece = thing("Station %s %d" % (part, a), meshes[part])
            paint(piece.static_mesh_component, meshes[part], looks)
            piece.set_actor_rotation(unreal.Rotator(roll=0, pitch=0, yaw=a), False)
    thing("Sky", meshes["ball"], scale=400000, material=sky, shadow=False)
    planet_at = (26000, 21000, -13000)
    thing("Planet", meshes["ball"], planet_at, 17000, planet, False).set_actor_rotation(unreal.Rotator(roll=14, pitch=8, yaw=0), False)
    thing("Air", meshes["ball"], planet_at, 17450, air, False)

    sun = put(unreal.DirectionalLight, "Sun", (0, 0, 500), sun_turn).light_component
    sun.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.set_intensity(7.5)
    sun.set_light_color(unreal.LinearColor(1, .93, .84))
    sun.set_editor_property("light_source_angle", .5)
    # the planet reflects some light of the sun
    away = unreal.MathLibrary.find_look_at_rotation(metres(planet_at), unreal.Vector())
    shine = put(unreal.DirectionalLight, "Light from the planet", (0, 0, 600), away).light_component
    shine.set_mobility(unreal.ComponentMobility.MOVABLE)
    shine.set_intensity(.8)
    shine.set_light_color(unreal.LinearColor(.55, .72, 1))
    shine.set_cast_shadows(False)
    shine.set_editor_property("forward_shading_priority", -1)
    fill = put(unreal.SkyLight, "Light from the sky").light_component
    fill.set_mobility(unreal.ComponentMobility.MOVABLE)
    fill.set_editor_property("real_time_capture", False)
    fill.set_intensity(6)

    camera = put(unreal.PostProcessVolume, "Camera settings")
    camera.set_editor_property("unbound", True)
    s = camera.get_editor_property("settings")
    for k, v in {"auto_exposure_method": unreal.AutoExposureMethod.AEM_MANUAL, "auto_exposure_apply_physical_camera_exposure": False,
                 "auto_exposure_bias": 0.0, "bloom_intensity": .7, "vignette_intensity": .35, "motion_blur_amount": 0.0, "lens_flare_intensity": .35}.items():
        s.set_editor_property("override_" + k, True)
        s.set_editor_property(k, v)
    camera.set_editor_property("settings", s)

    with open(os.path.join(ROOT, "Data", "made-up-world.json"), encoding="utf-8") as f:
        world = json.load(f)
    with open(os.path.join(ROOT, "Data", "hauler.json"), encoding="utf-8") as f:
        design = json.load(f)

    def ship(name, stops, waits, data, dock=None):
        a = put(unreal.MercatorShip, name, stops[0])
        a.hull.set_static_mesh(parts["hull"])
        paint(a.hull, parts["hull"], painted["hauler"])
        a.flames.set_static_mesh(meshes["flame"])
        a.flames.set_material(0, flame)
        burners = []
        for t in design["thrusters"]:
            burner = unreal.Thruster()
            for key, value in (("at", unreal.Vector(*t["at"])), ("jet", unreal.Vector(*t["jet"])), ("radius", t["radius"])):
                burner.set_editor_property(key, value)
            burners.append(burner)
        a.set_editor_property("thrusters", burners)
        for number, leg in enumerate(design["legs"]):
            for kind in ("piston", "foot", "brace_front_upper", "brace_front_lower", "brace_back_upper", "brace_back_lower"):
                mesh = parts["leg_%s_%s" % (leg["name"], kind)]
                paint(a.set_leg_part(number, getattr(unreal.LegPart, kind.upper()), mesh, unreal.Vector(*leg[kind])), mesh, painted["hauler"])
        a.landing_light.set_relative_location(unreal.Vector(3300, 0, 300), False, False)
        a.landing_light.set_relative_rotation(unreal.Rotator(roll=0, pitch=-60, yaw=0), False, False)
        a.landing_light.set_attenuation_radius(8000)
        a.landing_light.set_outer_cone_angle(38)
        containers(a)
        a.set_editor_property("trader_name", name)
        a.set_editor_property("stops", [metres(p) for p in stops])
        a.set_editor_property("waits", [float(x) for x in waits])
        a.set_editor_property("speed", data["speed"] * 100.0)
        a.set_editor_property("start_seconds", float(data["start"]))
        a.set_editor_property("cargo", [good for good, count in enumerate(data["cargo"]) for _ in range(count)])
        if dock:
            a.set_editor_property("dock", dock)
            for key in ("brings", "buys"):
                a.set_editor_property(key + "_good", GOODS.index(data[key][0]))
                a.set_editor_property(key + "_count", data[key][1])
        a.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(metres(stops[-2]), metres((*stops[0][:2], stops[-2][2]))), False)
        return a

    docks = world["docks"]
    ships = {}
    for t in world["traders"]:
        angle = math.radians(t["dock"])
        x, y, z = docks["radius"] * math.cos(angle), docks["radius"] * math.sin(angle), docks["height"]
        d = put(unreal.MercatorDock, "Dock %d" % t["dock"], (x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=t["dock"]))
        containers(d)
        d.set_editor_property("stock", docks["stock"][str(t["dock"])])
        for sx, sy in ((-1, -1), (1, 1)):  # two of the four masts have a real light
            lx, ly = sx * 54, sy * 33
            at = (x + lx * math.cos(angle) - ly * math.sin(angle), y + lx * math.sin(angle) + ly * math.cos(angle), z + 24)
            s = put(unreal.SpotLight, "Light of dock %d" % t["dock"], at, unreal.MathLibrary.find_look_at_rotation(metres(at), metres((x, y, z)))).light_component
            s.set_mobility(unreal.ComponentMobility.MOVABLE)
            s.set_intensity_units(unreal.LightUnits.CANDELAS)
            s.set_intensity(9000)
            s.set_light_color(unreal.LinearColor(1, .84, .62))
            s.set_attenuation_radius(12000)
            s.set_outer_cone_angle(58)
        up = (x, y, z + 34)
        ships[t["name"]] = ship(t["name"], [(x, y, z), up, t["from"], up], [t["dockSeconds"], 2, 4, 1], t, d)
    for t in world["passing"]:
        ships[t["name"]] = ship(t["name"], t["stops"], [t["dockSeconds"]] * 2, t)

    def look(kind, label, at, target):
        return put(kind, label, at, unreal.MathLibrary.find_look_at_rotation(metres(at), metres(target)))

    look(unreal.PlayerStart, "Start", (455, -150, -30), (270, 10, -70))
    for name, at, target, fov in (("1-station", (-720, -500, 170), (60, 30, -20), 70), ("2-dock", (392, -98, -52), (284, 2, -78), 65),
                                  ("3-ring", (-265, -150, 40), (-120, 130, 0), 75), ("4-ring-outside", (30, -262, 22), (75, -190, 2), 75), ("7-sun", (-420, 500, -120), (-90, -100, 80), 80)):
        c = look(unreal.CameraActor, "Shot " + name, at, target)
        c.set_editor_property("tags", ["Shot", name])
        c.camera_component.set_field_of_view(fov)
        c.camera_component.set_editor_property("constrain_aspect_ratio", False)
    for name, moment in (("91-landing-touch", "-0.01"), ("92-landing-deepest", "0.35"), ("93-landing-stands", "8")):
        c = look(unreal.CameraActor, "Shot " + name, (19, -334, -83.5), (7.2, -321, -84.8))
        c.set_editor_property("tags", ["Shot", "Trader 4@" + moment, name])
        c.camera_component.set_field_of_view(60)
        c.camera_component.set_editor_property("constrain_aspect_ratio", False)
    # cameras that fly along with a ship
    for name, who, at, target in (("5-ship", "Trader 2", (62, -46, 26), (4, 0, 9)), ("6-ship-behind", "Trader 5", (-92, -52, 34), (-4, 0, 9)),
                                  ("8-leg-in-flight", "Trader 5", (42, -26, 7), (29, -7.5, 3.5))):
        c = put(unreal.CameraActor, "Shot " + name)
        c.set_editor_property("tags", ["Shot", name])
        c.camera_component.set_field_of_view(65)
        c.camera_component.set_editor_property("constrain_aspect_ratio", False)
        snap = unreal.AttachmentRule.SNAP_TO_TARGET
        c.attach_to_actor(ships[who], "", snap, snap, unreal.AttachmentRule.KEEP_WORLD, False)
        c.set_actor_relative_location(metres(at), False, False)
        c.set_actor_relative_rotation(unreal.MathLibrary.find_look_at_rotation(metres(at), metres(target)), False, False)
    if not levels.save_current_level():
        raise RuntimeError("cannot save the level")
    print("LEVEL built with %d actors" % len(actors.get_all_level_actors()))


if __name__ != "build_level":  # other scripts use the functions
    main()
