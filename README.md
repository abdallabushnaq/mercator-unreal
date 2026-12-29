# Mercator Unreal

A prototype that answers one question: does [mercator](https://github.com/abdallabushnaq/mercator) look better in Unreal, and is it pleasant to work with?
One station, six cargo haulers, a planet, made-up data. The economy stays in Java ([mercator-economy](https://github.com/abdallabushnaq/mercator-economy)) and is not connected yet.

![The station](docs/station.jpg)

| A hauler brakes its climb | Loading at a dock |
|---|---|
| ![Hauler](docs/ship.jpg) | ![Dock](docs/dock.jpg) |

## Fly around

Open `MercatorUnreal.uproject` with Unreal 5.9, press Play and click into the picture. Mouse to look, W A S D to fly, E and Q for up and down,
Esc to stop. You fly at up to 150 m/s and through walls. H hides and shows the text: frames per second, and the cargo of every ship near you.

Every container you see is one container of cargo. A ship has 20 places. At a dock it unloads one container after the other onto the stacks and
loads what it buys; the same model and colour is used on ships and docks: Food is sand (cooled), Medicine red, Media teal, Electronics blue.

Ships fly like in space: they speed up with the big engines, drift, and brake with the small thrusters. Every flame has a reason: `ShipRoute`
calculates the acceleration of every movement and turn, `Thrusters` decides which of the 20 thrusters and 2 engines have to burn for it.

## Get it

You need [Git LFS](https://git-lfs.com) before you clone, Unreal 5.9 and Visual Studio Build Tools 2022 (C++), because Unreal compiles the project at the first start.
Before you build the level yourself, run `Tools/build.sh models` once with Blender 4.5: the models of the station are too big for this repository.

## How it is made

Everything is made by scripts, so nothing has to be repeated by hand:

| Script | Makes |
|---|---|
| `Tools/make_hauler.py` (Blender 4.5) | the hauler and the containers from the 3D design in `Design/hauler.json`, and where their paint is worn or dirty |
| `Tools/make_station.py` (Blender 4.5) | the seven parts of the station; copies of them are turned around its axis |
| `Tools/find_nozzles.py` (Python with numpy) | where the 20 small thrusters of the hauler are, from its 3D design |
| `Tools/make_surfaces.py` (Blender 4.5) | pictures of hull plates, scratches and dirt |
| `Tools/make_models.py` (Blender 4.5) | the flames and the ball for sky and planet |
| `Tools/make_sky.py` (Blender 4.5) | the pictures of the stars and of the planet |
| `Tools/build_level.py` (inside Unreal) | imports `Models/`, materials, light and the level from `Data/made-up-world.json` |

`Tools/build.sh models|code|level|test|shots|all` (Git Bash) makes the station, compiles, builds the level, runs the test, or saves pictures from every camera to `Saved/Shots`
together with the frames per second. Close the editor first.
`python Tools/fly_test.py` checks in the open editor that Play starts at the right place and that flying works. **`level` replaces the level and the materials**, so changes made by hand in the editor are lost.

A model made by hand can replace any of these: export it as `Models/tower.glb`, for example, with the names of the materials in `SURFACES` of `Tools/build_level.py`.
1 unit is 1 m, X is forward, Z is up.

## Licence

Apache 2.0, see [LICENSE](LICENSE).
