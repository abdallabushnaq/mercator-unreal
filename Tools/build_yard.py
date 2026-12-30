"""Makes the material of the blocks and the level /Game/Maps/Yard. The ships and stations in it are built by the game, see Factory.h.

Runs inside Unreal, see Tools/build.sh. The sky comes from Tools/build_level.py, so run "level" once before.
"""
import unreal

LEVEL = "/Game/Maps/Yard"
DISTANCE = 2.2  # from the sun in AU: the inner part of the asteroid belt
SUN = 7.5  # the sun at Earth, with the same camera as in the level Station
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary


def block_material():
    """Colour and own light of every block come from its instance; a thing without instances is grey like stone."""
    path = "/Game/Materials/M_Block"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_Block", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_instanced_static_meshes", True)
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


def main():
    block_material()
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if EAL.does_asset_exist(LEVEL):
        levels.load_level(LEVEL)
        actors.destroy_actors([a for a in actors.get_all_level_actors() if a.get_class().get_name() not in ("WorldSettings", "Brush")])
    elif not levels.new_level(LEVEL):
        raise RuntimeError("cannot make " + LEVEL)

    def put(kind, label, turn=None):
        a = actors.spawn_actor_from_class(kind, unreal.Vector(), turn or unreal.Rotator())
        a.set_actor_label(label)
        return a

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
                 "auto_exposure_bias": 0.0, "bloom_intensity": .3, "vignette_intensity": .2, "motion_blur_amount": 0.0}.items():
        s.set_editor_property("override_" + k, True)
        s.set_editor_property(k, v)
    # MegaLights: many lamps with shadows for the price of a few
    s.set_editor_property("bOverride_bMegaLights", True)
    s.set_editor_property("bMegaLights", True)
    camera.set_editor_property("settings", s)

    put(unreal.PlayerStart, "Start")
    put(unreal.MercatorYard, "Yard")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", unreal.MercatorYardMode)
    if not levels.save_current_level():
        raise RuntimeError("cannot save the level")
    print("YARD built")


main()
