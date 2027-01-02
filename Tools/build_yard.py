"""Makes the material of the blocks and the level /Game/Maps/Yard. The ships and stations in it are built by the game, see Factory.h.

Runs inside Unreal, see Tools/build.sh. The sky comes from Tools/build_level.py, so run "level" once before.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools"))
import build_level as level

LEVEL = "/Game/Maps/Yard"
BRIGHTER = .5  # the sun is weak here, and an eye gets used to that; more than this and the lamps of the station do not count
FINISHED = ["beam_detail_water", "beam_detail_gas", "beam_detail_power"]


def shapes():
    """The shapes and pieces of Tools/make_shapes.py."""
    return sorted(f[:-4] for f in os.listdir(os.path.join(level.ROOT, "Models")) if f.startswith(("base_", "piece_")))


DISTANCE = 2.2  # from the sun in AU: the inner part of the asteroid belt
SUN = 7.5  # the sun at Earth, with the same camera as in the level Station
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary


PLATES = {"shell": .12, "rust": .06, "slate": .15}  # how deep the joints of the picture are


# What one sees behind the glass of a room. The room is not built, it is calculated for every pixel: where does the view meet a wall, or something that stands
# in the room? Every copy gets its own furniture, colours and light. Kind: 1 home, 3 passage, 4 nobody lives there yet.
# what glass mirrors: a dark sky, brighter to the side of the sun, with a soft edge like a horizon. R: where the mirrored ray goes
MIRROR = """
float3 r = normalize(reflect(-W, N));
float sky = smoothstep(-0.35, 0.9, dot(r, normalize(float3(0.3, -0.75, 0.6)))), band = smoothstep(0.05, 0.12, r.z) * smoothstep(0.75, 0.3, r.z);
float3 mirror = lerp(float3(0.006, 0.010, 0.016), float3(0.085, 0.13, 0.18), sky * sky) + float3(0.02, 0.028, 0.036) * band;
float side = pow(1 - saturate(abs(dot(N, W))), 3);
"""
ROOMS = MIRROR + """
struct R {
  static float h(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }
  static float n(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y); }
  static float box(float2 p, float2 a, float2 b) { return all(p > a) && all(p < b) ? 1 : 0; }
};
float2 f = frac(UV);
float h1 = R::h(float2(Copy * 91.7 + floor(UV.y) * 13.7, 3.1))  /* another room on every floor */, h2 = frac(h1 * 57.31 + 0.137), h3 = frac(h2 * 91.7 + 0.71);
float3 size = float3(5.5, 2.75, 4.6), d = -V / size;
d.z = max(V.z, 0.02) / size.z;
float3 t = float3((d.x > 0 ? 1 - f.x : -f.x) / (abs(d.x) < 1e-4 ? 1e-4 : d.x), (d.y > 0 ? 1 - f.y : -f.y) / (abs(d.y) < 1e-4 ? 1e-4 : d.y), 1 / d.z);
float reach = min(t.x, min(t.y, t.z));
float3 hit = saturate(float3(f, 0) + d * reach);  // y is 0 at the ceiling, z is 0 at the glass
float far = saturate(fwidth(UV.x) * 4 - 0.3);     // far away only the light counts
float3 c = 0.4, lamp = 1, mean = 0.4;
lamp = Kind == 3 ? float3(1, 0.90, 0.78) : h3 < 0.75 ? float3(1, 0.72, 0.44) : float3(0.88, 0.93, 1);
float3 paint = lerp(float3(0.62, 0.58, 0.52), h1 < 0.5 ? float3(0.30, 0.42, 0.46) : float3(0.55, 0.36, 0.26), Kind == 3 ? 0 : h2);
if (reach == t.y) c = d.y < 0 ? 0.55 + 5 * (Kind == 3 ? R::box(hit.xz, float2(0, 0.42), float2(1, 0.58)) : R::box(hit.xz, float2(0.1, 0.2), float2(0.9, 0.26)))
                              : Kind == 3 ? float3(0.20, 0.21, 0.23) : lerp(float3(0.36, 0.25, 0.16), float3(0.30, 0.31, 0.33), h3 > 0.5) * lerp(0.8, 1.15, R::h(floor(hit.zx * float2(14, 3))));  // wood
else if (reach == t.z) {
  c = paint;
  if (Kind == 3) { if (abs(hit.y - 0.62) < 0.02) c = float3(0.8, 0.45, 0.05); if (abs(hit.x - 0.5) < 0.13 && hit.y > 0.25) c = 0.12; }
  else {
    float2 p = float2(h3 < 0.5 ? hit.x : 1 - hit.x, hit.y);
    if (R::box(p, float2(0.74, 0.42), float2(0.90, 1))) c = float3(0.10, 0.08, 0.07);                       // a door
    if (R::box(p, float2(0.10, 0.28), float2(0.56, 0.52))) c = h2 < 0.5 ? float3(0.25, 0.75, 1.1) * R::n(p * 9 + h1 * 9) : paint.bgr * 0.8;  // a screen or a picture
  }
} else c = paint * 0.85;
c *= lerp(1.15, 0.45, hit.y);
if (Kind != 3) {
  // what stands in the middle of the room: a sofa, a table, a plant, a lamp, sometimes somebody
  for (int k = 1; k >= 0; --k) {
    float at = (0.25 + k * 0.35) / d.z;
    if (at > reach) continue;
    float2 p = f + d.xy * at;
    if (h1 < 0.5) p.x = 1 - p.x;
    if (k == 1) {
      float3 cloth = h2 < 0.35 ? float3(0.42, 0.10, 0.05) : h2 < 0.7 ? float3(0.10, 0.20, 0.27) : float3(0.45, 0.41, 0.34);
      if (R::box(p, float2(0.12, 0.80), float2(0.60, 0.97)) || R::box(p, float2(0.15, 0.68), float2(0.57, 0.81))) c = cloth * lerp(1.3, 0.6, p.y);
      if (R::box(p, float2(0.82, 0.55), float2(0.835, 0.98))) c = 0.1;
      if (length((p - float2(0.828, 0.52)) * float2(1.2, 1)) < 0.055) c = float3(2.6, 2.2, 1.7);
    } else {
      if (R::box(p, float2(0.30, 0.84), float2(0.56, 0.865)) || R::box(p, float2(0.42, 0.86), float2(0.44, 0.98))) c = float3(0.22, 0.13, 0.07);
      float2 q = (p - float2(0.90, 0.72)) * float2(1.2, 1);
      if (h3 > 0.4 && length(q) < 0.07 + 0.05 * R::n(p * 40)) c = float3(0.05, 0.20, 0.04) * (0.6 + R::n(p * 60));
      if (h3 > 0.4 && R::box(p, float2(0.87, 0.82), float2(0.93, 0.97))) c = 0.5;
      float2 b = p - float2(0.68, 0);
      if (h2 > 0.55 && (R::box(b, float2(-0.035, 0.66), float2(0.035, 0.98)) || length((b - float2(0, 0.625)) * float2(1.2, 1)) < 0.026)) c = float3(0.06, 0.05, 0.06);
    }
  }
}
if (Kind == 1) lamp *= h1 < 0.72 || Copy == 0 ? lerp(0.55, 1, h2) : 0.02;   // not everybody is at home
if (Kind == 4) lamp = 0.006;
mean = 0.42;
return lerp(c, mean, far) * lamp * Bright * (0.5 - 0.4 * side) + mirror * (0.45 + 1.4 * side);
"""
# screens of the bridge: lines of text, curves and a few warnings
SCREEN = """
float2 p = float2(P.x * 0.7 + P.y, P.z), i = floor(p / float2(1.6, 4)), f = frac(p / float2(1.6, 4)), b = floor(p / float2(38, 34));
float h = frac(sin(dot(b, float2(12.9898, 78.233))) * 43758.5453), g = frac(sin(dot(i, float2(39.34, 11.135))) * 43758.5453);
float text = g > 0.45 && f.y > 0.35 && f.y < 0.75 && frac(i.y * 0.37 + b.x * 0.3) > 0.25 ? 1 : 0;
float curve = smoothstep(1.4, 0.4, abs(frac(p.y / 34) * 34 - 17 - 7 * sin(p.x * 0.23 + h * 9) - 4 * sin(p.x * 0.61)));
float3 paint = h > 0.8 ? float3(1, 0.42, 0.06) : h > 0.4 ? float3(0.12, 0.62, 0.95) : float3(0.18, 0.85, 0.55);
return (float3(0.008, 0.035, 0.06) + paint * (h > 0.55 ? curve : text)) * 0.75;
"""
# cells of a solar panel: dark blue, thin silver lines between them
CELLS = """
float2 p = P.xy / 32, f = abs(frac(p) - 0.5), w = fwidth(p) * 0.5;
float edge = max(smoothstep(0.475 - w.x, 0.475 + w.x, f.x), smoothstep(0.475 - w.y, 0.475 + w.y, f.y));
float thin = smoothstep(0.35, 0.5, abs(frac(p.y * 5) - 0.5)) * 0.10 * saturate(1 - w.y * 6);
return lerp(float3(0.008, 0.018, 0.085) * lerp(0.75, 1.3, frac(sin(dot(floor(p), float2(12.9, 78.2))) * 43758.5)), float3(0.42, 0.45, 0.50), max(edge * 0.8, thin));
"""
# No leaf of a wing is exactly flat: every one leans a little to another side, so they flash one after the other when the camera moves. Lean: degrees
LEAN = """
float2 leaf = step(0, P.xy) + floor(Copy * 997) * float2(1.7, 3.1);
float turn = 6.2831853 * frac(sin(dot(leaf, float2(12.9898, 78.233))) * 43758.5453), far = sqrt(frac(sin(dot(leaf, float2(39.346, 11.135))) * 24634.6345));
return normalize(WN + TransformLocalVectorToWorld(Parameters, float3(cos(turn), sin(turn), 0)) * tan(radians(Lean)) * far);
"""


def beacon():
    """The lamp that blinks: the game switches On, see AMercatorBlocks::Tick."""
    m = fresh("M_Beacon")
    level.end(level.custom(m, "return Colour.rgb * (0.04 + 60 * On);", {"Colour": (level.node(m, "VectorParameter", parameter_name="Colour"), ""), "On": (level.node(m, "ScalarParameter", parameter_name="On", default_value=1), "")}), "EMISSIVE_COLOR")
    constant(m, .02, "BASE_COLOR")
    level.finish(m)


def existing(name):
    found = EAL.load_asset(name)
    if not found:
        raise RuntimeError("%s is missing, run Tools/build.sh level" % name)
    return found


def fresh(name, **properties):
    return level.new_material(name, used_with_nanite=True, used_with_instanced_static_meshes=True, **properties)


def constant(m, value, prop):
    level.end(level.node(m, "Constant", r=value), prop)


def clear_glass(name, see, shine, **more):
    """Glass that one can look through. see: how much it covers, shine: how much it mirrors. Seen from the side it does both more, that shows how it is bent."""
    m = level.new_material(name, used_with_instanced_static_meshes=True, two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
                           translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING, **more)
    level.end(level.node(m, "Constant3Vector", constant=unreal.LinearColor(.02, .03, .035)), "BASE_COLOR")
    look = {"N": (level.node(m, "PixelNormalWS"), ""), "W": (level.node(m, "CameraVectorWS"), "")}
    level.end(level.custom(m, MIRROR + "return %s;" % see, look, "FLOAT1"), "OPACITY")
    level.end(level.custom(m, MIRROR + "return mirror * (%s);" % shine, look), "EMISSIVE_COLOR")
    constant(m, .04, "ROUGHNESS"), constant(m, .8, "SPECULAR")
    return level.finish(m)


def cockpit_glass():
    """More a mirror than a window: it really mirrors the station, see AMercatorHUD::UseVideo. Nothing is painted on it.
    Do not bend its normals to show more: it then mirrors its own cabin, and the picture moves wrong."""
    m = level.new_material("M_Clear", used_with_instanced_static_meshes=True, two_sided=True, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
                           translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    level.end(level.node(m, "Constant3Vector", constant=unreal.LinearColor(.80, .87, .92)), "BASE_COLOR")
    look = {"N": (level.node(m, "PixelNormalWS"), ""), "W": (level.node(m, "CameraVectorWS"), "")}
    level.end(level.custom(m, MIRROR + "return lerp(0.72, 0.97, side);", look, "FLOAT1"), "OPACITY")
    constant(m, 0, "ROUGHNESS"), constant(m, 1, "METALLIC")
    return level.finish(m)


def room_looks():
    """The glass of the rooms, one look for every kind; clear glass for the bridge; the cells of a solar panel."""
    m = fresh("M_Room")
    view = level.node(m, "Transform", transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
    level.wire(level.node(m, "CameraVectorWS"), view)
    level.end(level.custom(m, ROOMS, {"UV": (level.node(m, "TextureCoordinate"), ""), "V": (view, ""), "N": (level.node(m, "PixelNormalWS"), ""), "W": (level.node(m, "CameraVectorWS"), ""), "Copy": (level.node(m, "PerInstanceRandom"), ""),
                                      "Kind": (level.node(m, "ScalarParameter", parameter_name="Kind", default_value=1), ""),
                                      "Bright": (level.node(m, "ScalarParameter", parameter_name="Bright", default_value=1), "")}), "EMISSIVE_COLOR")
    constant(m, .01, "BASE_COLOR"), constant(m, .06, "ROUGHNESS")
    level.finish(m)
    looks = {}
    for name, kind, bright in (("home", 1, .8), ("dark", 4, 1), ("way", 3, .8)):
        path = "/Game/Materials/MI_pane_" + name
        if EAL.does_asset_exist(path):
            EAL.delete_asset(path)
        i = level.TOOLS.create_asset("MI_pane_" + name, "/Game/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(i, m)
        MEL.set_material_instance_scalar_parameter_value(i, "Kind", kind)
        MEL.set_material_instance_scalar_parameter_value(i, "Bright", bright)
        EAL.save_loaded_asset(i)
        looks["pane_" + name] = i

    looks["clear"] = cockpit_glass()
    # a greenhouse has thin panes that let one see the plants; there are a thousand of them
    looks["farm_glass"] = clear_glass("M_FarmGlass", "saturate(lerp(0.06, 0.6, side) + 0.08 * band)", "0.12 + 0.6 * side", shading_model=unreal.MaterialShadingModel.MSM_UNLIT)

    m = fresh("M_Screen")
    level.end(level.custom(m, SCREEN, {"P": (level.node(m, "LocalPosition"), "")}), "EMISSIVE_COLOR")
    constant(m, .01, "BASE_COLOR"), constant(m, .2, "ROUGHNESS")
    looks["screen"] = level.finish(m)

    m = fresh("M_Cells", tangent_space_normal=False)
    level.end(level.custom(m, CELLS, {"P": (level.node(m, "LocalPosition"), "")}), "BASE_COLOR")
    level.end(level.custom(m, LEAN, {"P": (level.node(m, "LocalPosition"), ""), "WN": (level.node(m, "VertexNormalWS"), ""), "Copy": (level.node(m, "PerInstanceRandom"), ""),
                                     "Lean": (level.node(m, "ScalarParameter", parameter_name="Lean", default_value=3), "")}), "NORMAL")
    constant(m, .12, "ROUGHNESS"), constant(m, .35, "METALLIC")
    looks["cells"] = level.finish(m)
    return looks


def plain_picture(file):
    """A picture whose numbers are used as they are, not as colours for the eye."""
    t = level.load_file(file, "/Game/Textures")[0]
    if t.get_editor_property("srgb"):
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        t.set_editor_property("srgb", False)
        t.set_editor_property("virtual_texture_streaming", False)
        EAL.save_loaded_asset(t)
    return t


def letter_picture():
    """The distances of Tools/make_letters.py, not compressed and always in its full size."""
    t = level.load_file("letters.png", "/Game/Textures")[0]
    if t.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_DISTANCE_FIELD_FONT:
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DISTANCE_FIELD_FONT)
        t.set_editor_property("srgb", False)
        t.set_editor_property("virtual_texture_streaming", False)
        t.set_editor_property("never_stream", True)
        EAL.save_loaded_asset(t)


def star_picture():
    """The shape of the glow around very bright places, from Tools/make_star.py."""
    t = level.load_file("star.exr", "/Game/Textures")[0]
    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_HDR)
    t.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    t.set_editor_property("srgb", False)
    t.set_editor_property("virtual_texture_streaming", False)
    t.set_editor_property("never_stream", True)
    EAL.save_loaded_asset(t)


def components(names):
    """Imports finished components and gives them their paint. The game finds them by their name, see AMercatorBlocks."""
    textures = {k: existing("/Game/Textures/" + n) for k, n in (("Grunge", "grunge"), ("Mask", "panels_mask"), ("Normal", "panels"))}
    textures["Sign"] = plain_picture("signs.png")
    material = level.surface_material("M_Component", level.COMPONENT, textures, False)
    looks = {"window": existing("/Game/Materials/M_Window"), **room_looks()}
    meshes = {n: level.load_mesh(n) for n in names}
    for mesh in meshes.values():
        for index, name in enumerate(level.slots(mesh)):
            if name not in looks:
                looks[name] = level.instance("MI_component_" + name, material, name, plates=PLATES.get(name, 0.0))
            mesh.set_material(index, looks[name])
            if name in ("clear", "farm_glass", "suit"):  # Nanite cannot draw what one sees through, and it made holes into the round roof of the bridge
                nanite = mesh.get_editor_property("nanite_settings")
                nanite.set_editor_property("enabled", False)
                mesh.set_editor_property("nanite_settings", nanite)
        EAL.save_loaded_asset(mesh)
    return meshes, looks


def block_material():
    """Colour and own light of every block come from its instance; a thing without instances is grey like stone."""
    path = "/Game/Materials/M_Block"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_Block", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("used_with_nanite", True)
    colour = MEL.create_material_expression(m, unreal.MaterialExpressionPerInstanceCustomData3Vector, -400, 0)
    colour.set_editor_property("const_default_value", unreal.LinearColor(.10, .09, .08))
    shine = MEL.create_material_expression(m, unreal.MaterialExpressionPerInstanceCustomData, -600, 300)
    shine.set_editor_property("data_index", 3)
    glow = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 300)
    MEL.connect_material_expressions(colour, "", glow, "A")
    MEL.connect_material_expressions(shine, "", glow, "B")
    if not MEL.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("the blocks cannot shine")
    rough = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 200)
    rough.set_editor_property("r", .65)
    if not MEL.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR) or not MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS):
        raise RuntimeError("cannot connect the material of the blocks")
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)


# the clouds of dust. A place P in metres, Gone is how far they have drifted; the small ones drift more slowly, so the pattern changes all the time
DUST = """
struct D {
  static float h(float3 p) { p = frac(p * 0.1031); p += dot(p, p.zyx + 31.32); return frac((p.x + p.y) * p.z); }
  static float n(float3 p) { float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(lerp(h(i), h(i + float3(1, 0, 0)), f.x), lerp(h(i + float3(0, 1, 0)), h(i + float3(1, 1, 0)), f.x), f.y),
                lerp(lerp(h(i + float3(0, 0, 1)), h(i + float3(1, 0, 1)), f.x), lerp(h(i + float3(0, 1, 1)), h(i + float3(1, 1, 1)), f.x), f.y), f.z); }
  static float dust(float3 p, float3 gone, float size) { return 0.68 * n((p - gone) / size + 500) + 0.32 * n((p - gone * 0.6) / size * 2.3 + 900); }
};
"""


def dust_looks():
    """Clouds in the dust, and what they leave of the sunlight. AMercatorDust moves them."""
    def place(m):
        return {"P": (level.node(m, "WorldPosition"), ""), "Gone": (level.node(m, "VectorParameter", parameter_name="Gone"), ""),
                "Cloud": (level.node(m, "ScalarParameter", parameter_name="Cloud", default_value=260), "")}

    def number(m, name, value):
        return level.node(m, "ScalarParameter", parameter_name=name, default_value=value), ""
    m = level.new_material("M_DustCloud", blend_mode=unreal.BlendMode.BLEND_ADDITIVE, material_domain=unreal.MaterialDomain.MD_VOLUME)
    level.end(level.node(m, "VectorParameter", parameter_name="Colour", default_value=unreal.LinearColor(.9, .95, .9)), "BASE_COLOR")
    # the engine makes such dust thinner from 60 % of its reach on, that is undone here
    level.end(level.custom(m, DUST + """
float left = 1 - saturate((Depth / Far - 0.6) / 0.4);
float d = smoothstep(0.38, 0.72, D::dust(P / 100, Gone.xyz, Cloud));
return Thick * 2.0 * d * min(1 / max(left * left * left, 0.001), 12);
""", dict(place(m), Depth=(level.node(m, "PixelDepth"), ""), Far=number(m, "Far", 150000), Thick=number(m, "Thick", .0004)), "FLOAT1"), "SUBSURFACE_COLOR")
    level.finish(m)
    m = level.new_material("M_DustShade", material_domain=unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    # every place on one ray of the sun gets the same: what the clouds along this ray leave of it
    level.end(level.custom(m, DUST + """
float3 s = normalize(Sun.xyz), p = P / 100;
p -= s * dot(p, s);
float all = 0;
for (int i = 0; i < 4; i++) all += D::dust(p + s * (i - 1.5) * Cloud * 1.37, Gone.xyz, Cloud);
return lerp(1, lerp(1, 0.32, smoothstep(0.42, 0.60, all / 4)), Strong).xxx;
""", dict(place(m), Sun=(level.node(m, "VectorParameter", parameter_name="Sun", default_value=unreal.LinearColor(-.3, .73, -.62)), ""), Strong=number(m, "Strong", 1))), "EMISSIVE_COLOR")
    level.finish(m)


BEAM = """
// q: metres, the tip of the mesh is at 0 and the beam goes along z. The lens is at Lens.x, its radius is Lens.y, the beam gets wider by Lens.z in every metre
float3 o = float3(C.xy * Size.x, (50 - C.z) * Size.z), e = float3(P.xy * Size.x, (50 - P.z) * Size.z), d = e - o;
float all = length(d);
d /= all;
float k = Lens.w * Lens.w, a = dot(d.xy, d.xy) - k * d.z * d.z, b = dot(o.xy, d.xy) - k * o.z * d.z, c = dot(o.xy, o.xy) - k * o.z * o.z;
float root = b * b - a * c;
if (Side > 0 || root <= 0) return 0;  // the far side of the mesh draws it, so the camera may be inside
root = sqrt(root);
a = abs(a) < 1e-6 ? 1e-6 : a;
float s0 = min((-b - root) / a, (-b + root) / a), s1 = max((-b - root) / a, (-b + root) / a);
if (a < 0) { if (d.z > 0) { s0 = s1; s1 = 1e6; } else { s1 = s0; s0 = 0; } }
// between the lens and the end of the beam, and in front of what stands there
float dz = abs(d.z) < 1e-5 ? 1e-5 : d.z, end = Reach * 1.3 + 4;
float z0 = (Lens.x - o.z) / dz, z1 = (Lens.x + end - o.z) / dz;
s0 = max(max(s0, 0), min(z0, z1));
s1 = min(min(s1, all * Scene / Depth), max(z0, z1));
if (s1 <= s0) return 0;
float sum = 0;
const int N = 24;
for (int i = 0; i < N; i++)
{
  float3 q = o + d * lerp(s0, s1, (i + 0.5) / N);
  float far = q.z - Lens.x, wide = Lens.y + far * Lens.z;
  float x = length(q.xy) / wide;
  sum += smoothstep(1, 0.3, x) / (wide * wide) * smoothstep(end, Reach * 0.9, far);
}
return sum / N * (s1 - s0) * Lens.z * Lens.z;  // what a lamp of one candela gives there, times metres
"""


def beam_look():
    """The dust in the light of a searchlight. The grid of the volumetric fog is too coarse for it from near, so every pixel adds it up along its ray. See FBeam."""
    m = level.new_material("M_Beam", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=unreal.BlendMode.BLEND_ADDITIVE, two_sided=True, disable_depth_test=True,
                           use_translucency_vertex_fog=False, translucency_pass=unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)
    def local(kind):
        t = level.node(m, "TransformPosition", transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD, transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
        level.wire(level.node(m, kind), t)
        return t, ""
    light = level.custom(m, BEAM, {"P": local("WorldPosition"), "C": local("CameraPositionWS"), "Side": (level.node(m, "TwoSidedSign"), ""),
                                   "Scene": (level.node(m, "SceneDepth"), ""), "Depth": (level.node(m, "PixelDepth"), ""),
                                   "Size": (level.node(m, "VectorParameter", parameter_name="Size"), ""), "Lens": (level.node(m, "VectorParameter", parameter_name="Lens"), "RGBA"),
                                   "Reach": (level.node(m, "ScalarParameter", parameter_name="Reach", default_value=100), "")}, "FLOAT1")
    level.end(level.custom(m, "return L * Colour.rgb;", {"L": (light, ""), "Colour": (level.node(m, "VectorParameter", parameter_name="Colour"), "")}), "EMISSIVE_COLOR")
    level.finish(m)


def distance_look():
    """What is far away is first grey, then black, see AMercatorDust. The sky is behind everything and stays."""
    m = level.new_material("M_Distance", material_domain=unreal.MaterialDomain.MD_POST_PROCESS, blendable_location=unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)
    scene = level.node(m, "SceneTexture", scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    depth = level.node(m, "SceneTexture", scene_texture_id=unreal.SceneTextureId.PPI_SCENE_DEPTH)
    fade = level.node(m, "VectorParameter", parameter_name="Fade", default_value=unreal.LinearColor(120000, 400000, 800000))
    level.end(level.custom(m, """
float away = Depth.r;
if (away > 2.2e7) return Scene.rgb;  // the sky
float grey = smoothstep(Fade.r, Fade.g, away), dark = smoothstep(Fade.r, Fade.b, away);
float light = dot(Scene.rgb, float3(0.3, 0.59, 0.11));
return lerp(Scene.rgb, light * float3(0.86, 0.95, 1.05), grey) * (1 - dark) * (1 - 0.4 * dark);
""", {"Scene": (scene, "Color"), "Depth": (depth, "Color"), "Fade": (fade, "")}), "EMISSIVE_COLOR")
    return level.finish(m)


PATH = """
// every piece is a flat square: T.x to T.y are its seconds, T.z what it is; S.x and S.y its length and width in metres
float along = UV.x * S.x, across = (UV.y - 0.5) * S.y;
float px = max(length(float2(ddx(across), ddy(across))), 1e-4), pa = max(length(float2(ddx(along), ddy(along))), 1e-4);
#define LINE(d, w, p) saturate((max(w, 0.8 * (p)) - abs(d)) / (p) + 0.5)
float3 teal = float3(0.16, 0.85, 0.72), orange = float3(1.0, 0.36, 0.12), white = float3(0.65, 0.85, 1.0);
float3 colour = T.z > 29.5 ? float3(0.75, 0.27, 0.3) : T.z % 5 < 0.5 ? teal : T.z % 5 < 1.5 ? orange : white;
float a = 0;
if (T.z > 39.5)  // an arrow beside a ship: 40 its speed, 41 what pushes it, 42 the most that can
{
    float head = min(S.x * 0.6, S.y), side = along < S.x - head ? S.y * 0.15 : (S.x - along) / head * S.y * 0.5;
    colour = T.z < 40.5 ? float3(0.75, 0.92, 1.0) : float3(1.0, 0.72, 0.08);
    a = (T.z > 41.5 ? 0.06 : 0.9) * saturate((side - abs(across)) / px + 0.5);
}
else if (T.z < 4.5)
{
    float speed = S.x / max(T.y - T.x, 0.01), t = lerp(T.x, T.y, UV.x);
    float unit = 10 * speed / pa > 9 ? 10 : 60;                                            // one dash is 10 seconds, on the map a minute
    float dash = saturate((0.3 - abs(frac(t / unit) - 0.5)) * unit * speed / pa + 0.5);
    dash = lerp(dash, 0.6, saturate(1.5 - unit * speed / pa / 6));                        // too short to see
    float minute = (frac(t / 60 + 0.5) - 0.5) * 60 * speed;
    // one thin line, brighter where a dash is, and small marks for the minutes
    // on the map it is one thin pale line, as far as the colours mean something they are for the near view
    colour = lerp(float3(0.36, 0.72, 0.95), colour, Near);
    dash = lerp(0.8, dash, Near);
    a = (0.08 + 0.86 * dash) * LINE(across, 0.22, px) + 0.5 * LINE(minute, 0.25, pa) * step(abs(across), max(1.6, 4 * px)) * Near;
    a *= t < Now ? lerp(0.35, 0.16, Near) : 1;
}
else
{
    float2 p = (UV - 0.5) * S.x;
    float r = length(p), pr = max(px, pa);
    if (T.z < 14.5)  // around a ship, with an arrow to where it flies
        a = 0.5 * LINE(r - S.x * 0.38, 0.2, pr) * step(0.4, frac(atan2(p.y, p.x) / 6.2831853 * 48)) * Near + 0.9 * T.x * LINE((p.x + abs(p.y) * 0.8 - S.x * 0.47) * 0.75, 0.5, pr) * step(abs(p.y), S.x * 0.04) * Near;
    else if (T.z > 29.5)  // the grid of the map on dark blue, T.x is its width in metres
    {
        float2 small = abs(frac(p / T.x + 0.5) - 0.5) * T.x, big = abs(frac(p / T.x / 5 + 0.5) - 0.5) * T.x * 5;
        float2 w = max(fwidth(p), 1e-3);
        a = max(0.012 * max(LINE(small.x, 0.1, w.x), LINE(small.y, 0.1, w.y)), 0.032 * max(LINE(big.x, 0.1, w.x), LINE(big.y, 0.1, w.y)));
        a *= saturate(2 - r / S.x * 4.4);
        colour = lerp(float3(0.0004, 0.002, 0.009), float3(0.25, 0.5, 0.7), a / (a + 0.7));
        a = a + 0.7;
    }
    else if (T.z > 28.5)  // from a station down to its asteroid
        a = 0.3 * LINE(across, 0.1, px) * step(0.45, frac(along / pa / 10));
    else if (T.z > 27.5)  // an asteroid: a thin dashed line around it, the rock itself hides the back of it
    {
        a = 0.36 * LINE(r - T.x, 0.1, pr) * step(0.4, frac(atan2(p.y, p.x) / 6.2831853 * 60));  // T.x is its radius, the square is some pixels wider
        colour = float3(0.42, 0.47, 0.5);
    }
    else if (T.z > 24.5)  // a station: a soft light in a dashed ring, and from far away a white disc with a cyan edge
    {
        float ring = S.x / 2 - 3 * pr, angle = atan2(p.y, p.x) / 6.2831853, disc = ring * 0.42, far = saturate((130 - S.x / pr) / 60);
        bool chosen = T.z > 26.5;
        float light = pow(saturate(1 - r / ring), 1.6) * (chosen ? 0.6 : 0.2) + (chosen ? 0.12 : 0.05) * step(r, ring);
        float edge = 0.6 * LINE(r - ring, 0.1, pr) * step(0.4, frac(angle * 36));
        float core = saturate((disc - r) / pr + 0.5) * far;
        float white = saturate((disc * 0.8 - length(p - float2(disc * 0.12, disc * 0.12))) / pr + 0.5);
        float3 glow = chosen ? float3(0.12, 0.62, 0.6) : float3(0.2, 0.36, 0.5);
        a = max(light, edge);
        colour = lerp(glow, float3(0.6, 0.75, 0.8), saturate(edge / max(a, 0.01)));
        colour = lerp(colour, lerp(float3(0.3, 0.95, 0.95), float3(1, 1, 1), white), core);
        a = max(a, core);
    }
    else if (T.z > 19.5)  // a ship on the map: an arrow head
    {
        colour = T.z > 21.5 ? float3(1, 1, 1) : float3(0.55, 0.8, 0.9);
        float side = abs(p.y) - (S.x * 0.42 - p.x) * 0.42, back = -p.x - S.x * 0.38 + (S.x * 0.33 - abs(p.y)) * 0.55;
        a = T.x > 0.5 ? saturate(-side / pr + 0.5) * saturate(-back / pr + 0.5) : saturate((S.x * 0.2 - r) / pr + 0.5);  // a dot if it stands still
    }
    else                  // the height of a ship above the plane
        a = 0.6 * LINE(across, 0.2, px) * step(0.45, frac(along / 12));
}
return float4(colour * 1.3, saturate(a) * Strong);
"""


ROCK = """
// the picture is laid on from three sides, in three sizes, so that it does not repeat. P in metres, N and the result in the space of the stone
struct K {
  // the setting "textures" of the picture, see AMercatorHUD::UseVideo; 0 is the best
  static float Coarse() { return max(0, View.MaterialTextureMipBias); }
  static float3 T(Texture2D t, SamplerState s, float3 p, float3 w) { return Texture2DSampleBias(t, s, p.yz, Coarse()).rgb * w.x + Texture2DSampleBias(t, s, p.xz, Coarse()).rgb * w.y + Texture2DSampleBias(t, s, p.xy, Coarse()).rgb * w.z; }
  static float3 B(Texture2D t, SamplerState s, float3 p, float3 w) {
    float2 a = Texture2DSampleBias(t, s, p.yz, Coarse()).xy * 2 - 1, b = Texture2DSampleBias(t, s, p.xz, Coarse()).xy * 2 - 1, c = Texture2DSampleBias(t, s, p.xy, Coarse()).xy * 2 - 1;
    return float3(0, a) * w.x + float3(b.x, 0, b.y) * w.y + float3(c, 0) * w.z; }
};
float3 p = P * 0.01 * Scale, n = normalize(N), w = pow(abs(n), 4);
w /= w.x + w.y + w.z;
// turned against each other, so that their repetitions never meet
float3 q = float3(0.8 * p.x + 0.6 * p.y, 0.8 * p.y - 0.6 * p.x, p.z), r = float3(p.x, 0.77 * p.y + 0.64 * p.z, 0.77 * p.z - 0.64 * p.y);
float3 p1 = p / 13, p2 = q / 83 + 0.37, p3 = r / 610 + 0.11;
// a picture that is only a few pixels large shows its repetition, so it fades there
float s1 = smoothstep(0.035, 0.008, length(fwidth(p1))), s2 = smoothstep(0.035, 0.008, length(fwidth(p2)));
"""


def rock_look():
    """One material for the asteroids and all stones, and the same for stones towards the sun: they fade out in front of the camera, but their shadow stays, see FDebris::Seen."""
    rock("M_RockFading", fading=True)
    look = rock("M_Rock")  # the last one, the engine forgets materials that nobody holds
    for name in ["asteroid"] + ["rock_%d" % i for i in range(1, 8)]:
        mesh = level.load_mesh(name)
        mesh.set_material(0, look)
        nanite = mesh.get_editor_property("nanite_settings")
        if not nanite.get_editor_property("enabled"):
            nanite.set_editor_property("enabled", True)
            mesh.set_editor_property("nanite_settings", nanite)
        if name == "asteroid":
            mesh.set_editor_property("allow_cpu_access", True)  # the game measures it for the circle on the map; without this a release has thrown the points away
        EAL.save_loaded_asset(mesh)


def rock(name, fading=False):
    """One material for the asteroids and all stones. Every copy brings its scale and its colour. See AMercatorYard::PutStones."""
    pictures = {}
    for key, picture in (("Colour", "rock_colour"), ("Bump", "rock_normal"), ("Rough", "rock_rough")):
        pictures[key] = plain_picture(picture + ".png")
    m = fresh(name, tangent_space_normal=False, **({"blend_mode": unreal.BlendMode.BLEND_MASKED} if fading else {}))
    if fading:
        shadow = level.node(m, "ShadowReplace")
        level.wire(level.custom(m, """
float2 p = Parameters.SvPosition.xy + 5.588238 * (View.StateFrameIndexMod8);
return Seen - 0.001 > frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))) ? 1 : 0;
""", {"Seen": (level.node(m, "PerInstanceCustomData", data_index=4, const_default_value=1), "")}, "FLOAT1"), shadow, "Default")
        level.wire(level.node(m, "Constant", r=1.0), shadow, "Shadow")
        level.end(shadow, "OPACITY_MASK")
    source, target = unreal.MaterialVectorCoordTransformSource, unreal.MaterialVectorCoordTransform
    normal = level.node(m, "Transform", transform_source_type=source.TRANSFORMSOURCE_WORLD, transform_type=target.TRANSFORM_INSTANCE)
    level.wire(level.node(m, "VertexNormalWS"), normal)
    base = {"P": (level.node(m, "LocalPosition"), ""), "N": (normal, ""), "Scale": (level.node(m, "PerInstanceCustomData", data_index=0, const_default_value=1), "")}
    def feed(key):
        return {key: (level.node(m, "TextureObjectParameter", parameter_name=key, texture=pictures[key], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), "")}
    tint = level.node(m, "PerInstanceCustomData3Vector", data_index=1, const_default_value=unreal.LinearColor(.05, .045, .04))
    level.end(level.custom(m, ROCK + """
float3 a = pow(K::T(Colour, ColourSampler, p1, w), 2.2), b = pow(K::T(Colour, ColourSampler, p2, w), 2.2), c = pow(K::T(Colour, ColourSampler, p3, w), 2.2);
float3 mean = float3(0.40, 0.335, 0.27);
return saturate(Tint * lerp(1, a / mean, s1) * lerp(1, b / mean, 0.8 * s2) * lerp(1, c / mean, 0.8));""", {**base, **feed("Colour"), "Tint": (tint, "")}), "BASE_COLOR")
    level.end(level.custom(m, ROCK + "return lerp(0.75, 1, K::T(Rough, RoughSampler, p1, w).r);", {**base, **feed("Rough")}, "FLOAT1"), "ROUGHNESS")
    back = level.node(m, "Transform", transform_source_type=source.TRANSFORMSOURCE_INSTANCE, transform_type=target.TRANSFORM_WORLD)
    level.wire(level.custom(m, ROCK + """
float3 b2 = K::B(Bump, BumpSampler, p2, w), b3 = K::B(Bump, BumpSampler, p3, w);
return normalize(n + K::B(Bump, BumpSampler, p1, w) * 0.9 * s1 + float3(0.8 * b2.x - 0.6 * b2.y, 0.6 * b2.x + 0.8 * b2.y, b2.z) * s2 + float3(b3.x, 0.77 * b3.y - 0.64 * b3.z, 0.64 * b3.y + 0.77 * b3.z) * 0.9);""", {**base, **feed("Bump")}), back)
    level.end(back, "NORMAL")
    constant(m, .25, "SPECULAR")
    return level.finish(m)


def path_looks():
    """The ways of the ships on a plane below them, and the text that lies on it. See AMercatorPath."""
    flat = {"shading_model": unreal.MaterialShadingModel.MSM_UNLIT, "blend_mode": unreal.BlendMode.BLEND_TRANSLUCENT, "two_sided": True, "use_translucency_vertex_fog": False,
            "translucency_pass": unreal.MaterialTranslucencyPass.MTP_AFTER_DOF}  # drawn after the fade of M_Distance, or an asteroid behind a line makes it black
    m = level.new_material("M_Path", used_with_instanced_static_meshes=True, **flat)
    def data(*indices):
        parts = [level.node(m, "PerInstanceCustomData", data_index=i) for i in indices]
        whole = parts[0]
        for p in parts[1:]:
            both = level.node(m, "AppendVector")
            level.wire(whole, both, "A"), level.wire(p, both, "B")
            whole = both
        return whole
    c = level.custom(m, PATH, {"UV": (level.node(m, "TextureCoordinate"), ""), "T": (data(0, 1, 2), ""), "S": (data(3, 4), ""),
                               "Now": (level.node(m, "ScalarParameter", parameter_name="Now", default_value=0), ""), "Strong": (level.node(m, "ScalarParameter", parameter_name="Strong", default_value=1), ""), "Near": (level.node(m, "ScalarParameter", parameter_name="Near", default_value=1), "")}, "FLOAT4")
    for prop, channels in (("EMISSIVE_COLOR", "rgb"), ("OPACITY", "a")):
        mask = level.node(m, "ComponentMask", **{k: k in channels for k in "rgba"})
        level.wire(c, mask)
        level.end(mask, prop)
    level.finish(m)

    letter_picture()
    painted_look()
    for name, over in (("M_PathText", False), ("M_MapText", True)):  # nothing hides the names on the map
        # The smoothing over several pictures does not know how a text moves and would smear it, so it comes after that; its edges are smooth by themselves.
        # Nothing can hide what is drawn so late, so the texts of the ways stay before it
        late = {"translucency_pass": unreal.MaterialTranslucencyPass.MTP_AFTER_MOTION_BLUR} if over else {}
        text_look(name, disable_depth_test=over, **{**flat, **late})


def painted_look():
    """Letters on a plate: lit like paint, and weakly from inside, with a sharp edge."""
    m = level.new_material("M_Painted", blend_mode=unreal.BlendMode.BLEND_MASKED)
    font = level.node(m, "FontSampleParameter", font=existing("/Engine/EngineFonts/RobotoDistanceField"), font_texture_page=0, parameter_name="Font")
    colour = level.node(m, "VertexColor")
    level.end(colour, "BASE_COLOR")
    level.end(level.custom(m, "return C * 0.6;", {"C": (colour, "")}, "FLOAT3"), "EMISSIVE_COLOR")  # a weak lamp inside: readable on the dark side too
    level.end(level.node(m, "Constant", r=0.55), "ROUGHNESS")
    level.end(font, "OPACITY_MASK", "A")
    level.finish(m)


def text_look(name, **flat):
    m = level.new_material(name, **flat)
    font = level.node(m, "FontSampleParameter", font=existing("/Engine/EngineFonts/RobotoDistanceField"), font_texture_page=0, parameter_name="Font")
    colour = level.node(m, "VertexColor")
    level.end(colour, "EMISSIVE_COLOR")
    level.end(level.custom(m, "float w = max(0.7 * fwidth(D), 0.002); return smoothstep(0.5 - w, 0.5 + w, D) * A;", {"D": (font, "A"), "A": (colour, "A")}, "FLOAT1"), "OPACITY")
    level.finish(m)


def empty_level(path):
    """Opens the level without anything in it. Returns a function that puts something there."""
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if EAL.does_asset_exist(path):
        levels.load_level(path)
        actors.destroy_actors([a for a in actors.get_all_level_actors() if a.get_class().get_name() not in ("WorldSettings", "Brush")])
    elif not levels.new_level(path):
        raise RuntimeError("cannot make " + path)

    def put(kind, label, turn=None, at=(0, 0, 0)):
        a = actors.spawn_actor_from_class(kind, unreal.Vector(*(v * 100 for v in at)), turn or unreal.Rotator())
        a.set_actor_label(label)
        return a
    return put


def space(put, brighter=0.0):
    """Sky, sun and camera as in the asteroid belt. brighter: how far the camera is opened, 1 is twice the light, as the eye does where the sun is weak."""
    sky = put(unreal.StaticMeshActor, "Sky")
    c = sky.static_mesh_component
    ball = [a for a in (EAL.load_asset(p) for p in EAL.list_assets("/Game/Models/ball")) if isinstance(a, unreal.StaticMesh)][0]
    c.set_static_mesh(ball)
    c.set_material(0, EAL.load_asset("/Game/Materials/M_Sky"))
    c.set_cast_shadow(False)
    c.set_collision_profile_name("NoCollision")
    sky.set_actor_scale3d(unreal.Vector(400000, 400000, 400000))

    sun = put(unreal.DirectionalLight, "Sun", unreal.Rotator(roll=0, pitch=-38, yaw=112)).light_component
    sun.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.set_intensity(SUN / DISTANCE ** 2)
    sun.set_light_color(unreal.LinearColor(1, .97, .93))
    sun.set_editor_property("light_source_angle", .533 / DISTANCE)
    # no other light: there is no air that scatters it, and all stars together are a hundred million times weaker than the sun

    camera = put(unreal.PostProcessVolume, "Camera settings")
    camera.set_editor_property("unbound", True)
    s = camera.get_editor_property("settings")
    for k, v in {"auto_exposure_method": unreal.AutoExposureMethod.AEM_MANUAL, "auto_exposure_apply_physical_camera_exposure": False,
                 "auto_exposure_bias": brighter, "bloom_intensity": .3, "vignette_intensity": .2, "motion_blur_amount": 0.0}.items():
        s.set_editor_property("override_" + k, True)
        s.set_editor_property(k, v)
    # MegaLights: many lamps with shadows for the price of a few
    s.set_editor_property("bOverride_bMegaLights", True)
    s.set_editor_property("bMegaLights", True)
    camera.set_editor_property("settings", s)


def save(mode):
    settings = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings()
    settings.set_editor_property("default_game_mode", mode)
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level():
        raise RuntimeError("cannot save the level")


def main():
    block_material()
    beacon()
    distance_look()
    dust_looks()
    star_picture()
    path_looks()
    beam_look()
    rock_look()
    components(FINISHED + shapes())
    level.load_mesh("container")
    put = empty_level(LEVEL)
    space(put, BRIGHTER)
    put(unreal.PlayerStart, "Start")
    put(unreal.MercatorYard, "Yard")
    put(unreal.MercatorDust, "Dust")
    save(unreal.MercatorYardMode)
    print("YARD built")


if __name__ != "build_yard":  # other scripts use the functions
    main()
