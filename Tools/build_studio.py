"""Builds the level /Game/Maps/Studio: a sheet with the shape of every component, each on a beam, and how the same blocks change with their neighbours.
Here are only the names and the people. The blocks are built by the game with the rules of the factory, see AMercatorStudioMode, so press Play to see them.

Runs inside Unreal, see Tools/build.sh. The models come from Tools/make_shapes.py; "level" has to be built once before.
"""
import json
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools"))
import build_level as level
import build_yard as yard

LEVEL = "/Game/Maps/Studio"
HEIGHT = -88  # where the camera looks
CELL = 5.5
MOST, BETWEEN, ASIDE = 5, 85, 150  # components on one line, and metres between lines and columns
# what a shape says, and who has it
ROWS = [
    ("Carries", "beam passage spoke_lift docking_port grapple_fixture container_clamp ring_floor radiation_shield shield_rods ring_bearing thruster_mast"),
    ("Liquid and gas", "water_tank balance_tank air_tank gas_bottles fuel_tank"),
    ("Drive and energy", "drive_engine thruster_block reactor radiator solar_panel battery power_distributor pump"),
    ("People", "quarters bridge common_room workshop greenhouse galley sickbay shelter airlock rescue_capsule"),
    ("Small machines", "water_splitter air_cleaner water_recycler climate fire_protection computer repair_robot sensors antenna flood_light searchlight position_lamp"),
    ("Neighbours: beams", "n_line n_corner n_tee n_cross n_four"),
    ("Energy together", "n_wing n_power"),
    ("Neighbours: passages", "n_way n_way_corner n_way_tee n_way_spine"),
    ("Neighbours: homes", "n_home_1 n_home_3 n_home_6 n_home_corner n_grow n_hull"),
    ("Makes goods, moves goods", "mine ice_melter refinery factory container container_tank crane transfer_cabin cargo_rail berthing_arm tug_dock cargo_tug")]

# name, and width, depth and height in blocks; what is in them: AMercatorStudioMode
SAMPLES = {"n_line": ("Beams in a line", 5, 1, 1), "n_corner": ("Corner", 4, 1, 4), "n_tee": ("T", 5, 1, 3), "n_cross": ("Crossing", 5, 5, 5), "n_four": ("Four lines", 4, 2, 2),
           "n_wing": ("Wing of solar panels", 2, 4, 1), "n_power": ("Twelve batteries", 3, 1, 2), "n_way": ("Passages in a line", 3, 1, 1), "n_way_corner": ("Corner", 2, 1, 2), "n_way_tee": ("T", 3, 1, 2), "n_way_spine": ("Passage between two beams", 6, 3, 1),
           "n_home_1": ("One home", 1, 1, 1), "n_home_3": ("Three homes", 3, 1, 1), "n_home_6": ("Six homes", 3, 1, 2), "n_home_corner": ("Homes in a corner", 3, 1, 3), "n_grow": ("Greenhouses", 3, 1, 1), "n_hull": ("Hull of a hauler", 5, 1, 2)}


def main():
    meshes, looks = yard.components(yard.FINISHED + yard.shapes())
    with open(os.path.join(level.ROOT, "Data", "components.json"), encoding="utf-8") as f:
        known = json.load(f)["components"]
    names = {c["id"]: "%d  %s  (%s%s)" % (c["number"], c["name"], c["category"], ", 1/8" if c.get("joins") else "") for c in known}
    pieces = {c["id"] for c in known if c.get("look", "bridge") != "bridge"}
    shown = [i for _, ids in ROWS for i in ids.split()]
    missing = set(names) - set(shown) - {"ring_connector", "free_room"}  # one is made by the game, one looks like quarters
    if missing:
        raise RuntimeError("not on the sheet: %s" % sorted(missing))

    put = yard.empty_level(LEVEL)
    yard.space(put, yard.BRIGHTER)
    put(unreal.PlayerStart, "Start")

    # the camera looks along Y, there X runs from right to left
    def add(mesh, x, y, z, scale=(1, 1, 1)):
        a = put(unreal.StaticMeshActor, mesh.get_name(), None, (-x, y, HEIGHT + z))
        c = a.static_mesh_component
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_static_mesh(mesh)
        c.set_collision_profile_name("NoCollision")
        a.set_actor_scale3d(unreal.Vector(*scale))
        return a

    def sign(text, x, y, z, *tags):
        put(unreal.TargetPoint, text, None, (-x, y, HEIGHT + z)).set_editor_property("tags", [*tags, text])

    # few on one line and much space between the lines, so that a picture of one line shows no names of another
    lines = []
    for title, ids in ROWS:
        ids = ids.split()
        parts = -(-len(ids) // MOST)
        for k in range(parts):
            lines.append((title if parts == 1 else "%s %d" % (title, k + 1), ids[k * len(ids) // parts:(k + 1) * len(ids) // parts]))
    deep = -(-len(lines) // 3)
    for r, (title, ids) in enumerate(lines):
        y, step = (deep / 2 - .5 - r % deep) * BETWEEN, 3 * CELL
        column = (r // deep - 1) * ASIDE
        # from left to right as seen by the camera, which looks along Y
        sign(title, column, y, 0, "Row")
        widths = [(SAMPLES[i][1] + 2) * CELL if i in SAMPLES else 5 * CELL if i in ("ring_bearing", "berthing_arm") else 3 * CELL if i == "cargo_tug" else step for i in ids]
        start = x = column - sum(widths) / 2
        for i, w in zip(ids, widths):
            x += w / 2
            # for the close picture: how far the camera is away, and how high the middle is, in cm
            if i in SAMPLES:
                name, wide, thick, high = SAMPLES[i][0], *(v * CELL for v in SAMPLES[i][1:])
            else:
                name, mesh = names[i], None if i in pieces else meshes["base_" + i]
                size = mesh.get_bounding_box() if mesh else None
                wide, thick, high = ((getattr(size.max, k) - getattr(size.min, k)) / 100 for k in "xyz") if mesh else (CELL,) * 3
                wide, high = max(wide, 2.2), max(high, 1.3)  # not nearer than this, the smallest ones do not stand in the middle
            away = max((wide + thick / 2) / .71, (high * .9 + thick * .6) / .4) / .62
            middle = 0 if i == "beam" else CELL / 2 + high / 2
            sign(name, x, y - CELL / 2, -CELL / 2 - 4, "Variant", i, str(round(away * 100)), str(round(middle * 100)))
            x += w / 2
        # 1.8 m tall
        if ids[0] not in SAMPLES:  # stands on the row of beams
            add(meshes["piece_person"], start + 2.2, y, CELL / 2).set_actor_rotation(unreal.Rotator(yaw=-70), False)
    yard.save(unreal.MercatorStudioMode)
    print("STUDIO built")


main()
