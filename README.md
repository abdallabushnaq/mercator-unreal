# Mercator Unreal

A prototype that answers one question: does [mercator](https://github.com/abdallabushnaq/mercator) look better in Unreal, and is it pleasant to work with?
One station, six cargo haulers, a planet, made-up data. The economy stays in Java ([mercator-economy](https://github.com/abdallabushnaq/mercator-economy)) and is not connected yet.

![The station](docs/station.jpg)

| A hauler brakes its climb | Loading at a dock |
|---|---|
| ![Hauler](docs/ship.jpg) | ![Dock](docs/dock.jpg) |

## Look around

Open `MercatorUnreal.uproject` with Unreal 5.9 and press Play. You look down at the station like in a strategy game: W A S D or the arrow keys move
(Shift: faster), the wheel zooms to the mouse, the right button or Q and E turn, the middle button drags. Click on a ship or its text to follow it,
Home goes back to the start, Esc stops. H hides and shows the texts, with the cargo of every ship.
The bar at the top shows time and date, how fast time runs, the nearest station, the music of the chosen ship, every switch of the game with its key, and the frames per second. Speeds and switches can be clicked.
O shows all keys on a keyboard, and with Tab the settings of the picture: from fast to best, or each one alone. Esc does the same when the game runs without the editor.
V switches VSync: off is as many frames as possible, on is one for every picture of the screen.

`Play.bat` starts the game without the editor, `Play.bat Studio` another level. That needs less memory and is faster.
It starts on the full screen; Esc and Tab show the page where you can choose a window instead, and the next start is the same. Esc also has the button that exits the game (or Alt+F4). F11 changes between both for now.

`Tools/build.sh release` packs the game for computers without Unreal (Windows, DirectX 12) to `Saved/Release/Shipping/Windows`.

Every container you see is one container of cargo. A ship has 20 places. At a dock it unloads one container after the other onto the stacks and
loads what it buys; the same model and colour is used on ships and docks: Food is sand (cooled), Medicine red, Media teal, Electronics blue.

Ships fly like in space: they speed up, drift and brake, always with the same 20 thrusters. Every flame has a reason: `ShipRoute`
calculates the acceleration of every movement and turn, `Thrusters` decides which of them have to burn for it.
When a ship lands, its hydraulic legs catch it: `LandingGear` has the numbers of the design. A full ship stands lower than an empty one.

## The yard

![A town](docs/yard-town.jpg)

| ![Docks](docs/yard-docks.jpg) | ![City](docs/yard-city.jpg) | ![Outpost](docs/yard-outpost.jpg) |
|---|---|---|
| ![Stores below the spine](docs/yard-stores.jpg) | ![The power lines](docs/yard-power.jpg) | ![A ring brakes](docs/yard-rim.jpg) |

The level `Content/Maps/Yard` opens with the project, the older one is `Content/Maps/Station`. It shows the next step: ships and stations that a factory builds from common components, whose shape depends on their neighbours: homes side by side become one long home.
Point at a block to see what it is, click a ship or station to list its components, press L to see how power, water and air run through the beams, F for the station's own dust, twice as much, or none, G for weak, strong or no stars of light around what is very bright. Select a ship to hear what its crew hears, M switches the sound off, R changes its echo and hall: normal, strong or none. Every crew plays its own album, [composed by the author](Music/README.md). It is quieter from far away and silent while time runs faster.
Press B to break a water tank of the chosen station: its ring gets out of balance, thrusters at the ends of the spokes brake it, pumps repair the balance, and it starts again.
The Pause key stops time, here and at the first station; the camera still moves. `Data/designs.json` says what each one must be able to do; change
a number and press Play again. [COMPONENTS.md](COMPONENTS.md) explains the components, [AXIOMS.md](AXIOMS.md) the rules of the world, [DESIGN.md](DESIGN.md) how everything looks.

Ships come and go there: they unload, load, get a push from the arm, fly a curve into their lane on their thrusters, start their reactors and then the main drive. Only burning jets move them (`Flight`),
and `Traffic` decides who flies where. Click a ship to follow it; T makes time 5 or 20 times faster. The thin lines on the plane below show the way it will fly, calculated in advance (the autopilot itself steers live; X hits the chosen ship from a random side, then one sees how it finds its way and the line is drawn anew): a dash is 10 seconds, teal are thrusters, orange is the main drive. Near the ships only the chosen one has its line, and arrows for its speed (white) and for what pushes it (yellow, pale is all that it could do); the map shows the lines of all ships. P hides them. Zoom out farther than 4 km and the game becomes a map with a grid, names and arrows, up to 120 km. What is far away turns grey and then black.

| ![The map](docs/yard-map.jpg) | ![A cargo tug](docs/yard-tug.jpg) |
|---|---|
| ![Unloading](docs/yard-unloading.jpg) | ![The arm of a pier](docs/yard-arm.jpg) |
| ![Searchlights at the dock](docs/yard-searchlights.jpg) | ![Main drive](docs/yard-drive.jpg) |
| ![The sun flashes in solar panels](docs/yard-sun-glints.jpg) | ![Solar wings from far away](docs/yard-solar-wings.jpg) |

## Get it

You need [Git LFS](https://git-lfs.com) before you clone, Unreal 5.9 and Visual Studio Build Tools 2022 (C++), because Unreal compiles the project at the first start.
Before you build the level yourself, run `Tools/build.sh models` once with Blender 4.5: the models of the station are too big for this repository.

## How it is made

Everything is made by scripts, so nothing has to be repeated by hand:

| Script | Makes |
|---|---|
| `Tools/make_hauler.py` (Blender 4.5) | the hauler and the containers from the 3D design in `Design/`, and where their paint is worn or dirty |
| `Tools/make_station.py` (Blender 4.5) | the seven parts of the station; copies of them are turned around its axis |
| `Tools/hauler_design.py` (Python with numpy) | where the thrusters and the joints of the legs are, from the same design |
| `Tools/make_surfaces.py` (Blender 4.5) | pictures of hull plates, scratches and dirt |
| `Tools/make_models.py` (Blender 4.5) | the flames and the ball for sky and planet |
| `Tools/make_sky.py` (Blender 4.5) | the pictures of the stars and of the planet |
| `Tools/get_rocks.py`, `Tools/make_rocks.py` (Python with numpy, scipy, Pillow) | the asteroid and the stones; `Tools/build.sh rocks` downloads the originals (395 MB) to `Raw/`. The results are in the repository |
| `Tools/build_level.py` (inside Unreal) | imports `Models/`, materials, light and the level from `Data/made-up-world.json` |

`Tools/build.sh models|components|shapes|rocks|code|level|yard|studio|test|shots|yardshots|studioshots|closeups|best|film|speed|all` (Git Bash) makes the station, compiles, builds the level, runs the test, or saves pictures from every camera
to `Screenshots/LEVEL/TOPIC` and the frames per second to the log. `best` takes the ones that `Tools/best_pictures.py` lists in 4K, for `Screenshots/Best` and this page. Close the editor first.
`film` records the film of `Data/film.json` with ffmpeg to `Videos/`: every picture is calculated in its own time, so it is smooth in 4K on every computer. [docs/film.md](docs/film.md) explains it scene by scene, for the music.
`python Tools/camera_test.py` checks in the open editor that the keys move, zoom and reset the camera. **`level` replaces the level and the materials**, so changes made by hand in the editor are lost.

A model made by hand can replace any of these: export it as `Models/tower.glb`, for example, with the names of the materials in `SURFACES` of `Tools/build_level.py`.
1 unit is 1 m, X is forward, Z is up.

## Licence

Apache 2.0, see [LICENSE](LICENSE).

The asteroid is made from the shape model of Bennu, NASA's Scientific Visualization Studio, https://svs.gsfc.nasa.gov/5069. NASA does not endorse this game.
The stones (`moon_rock_01` to `07`) and the surface (`rock_boulder_dry`) are from [Poly Haven](https://polyhaven.com), CC0.

The voices on the radio are computed with [VoxCPM2](https://github.com/OpenBMB/VoxCPM) (Apache 2.0). The people do not exist, they are invented from descriptions.
