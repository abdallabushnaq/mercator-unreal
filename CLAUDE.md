# mercator in Unreal

The space trading game mercator, in Unreal 5.9 with C++. The economy is a separate Java project, `mercator-economy`, and is not connected yet.
The older libGDX version is `mercator`. README.md explains how to look around, how ships fly and which script does what.

`AXIOMS.md` has the rules of the world, `COMPONENTS.md` the parts of ships and stations, `DESIGN.md` how everything looks. Read them before you design something.
Every decision about look and feel goes into the table of `DESIGN.md` at once, with its reason and whether it is on trial or decided.

## Work

- `Tools/build.sh components|shapes|rocks|code|level|yard|studio|test|shots|yardshots|studioshots|closeups|best|film|speed|all` in Git Bash. `speed y3 t3` tells where the time of a frame goes in these pictures. `studio` is the level with a sheet of all components; the game builds the blocks at Play, the editor alone shows only names. `closeups` takes a picture of every single one (`closeups air_tank` only that one), `python Tools/component_pictures.py` cuts them for the document. `shapes` makes their base shapes (`Tools/make_shapes.py`), `components` the finished ones, `rocks` the asteroid and stones (downloads 395 MB to `Raw/` once). `yard` is the level with ships and stations from the factory, its pictures are in `Screenshots/Yard`, a folder for every topic; `yardshots y3 y8c Docking` takes only some names or topics, `v1` to `v8` are a voyage of a hauler, `v1b` and `v1c` its cargo tugs, `t1` to `t4` zoom out to the map, `r1` to `r6` show the asteroids, `s1` and `s2` the shadows of stones, `u1` to `u3` searchlights, `g1` to `g6` the outer rim of the rings (`g5` and `g6` break a tank), `p1` to `p5` solar panels and batteries, `p6` to `p8` the sun that flashes in them. `test Flight Traffic` runs only some tests; several runs side by side need their own logs, `LOG=test2`. Close the editor before `code`; `level` rebuilds the level and the materials, so
  changes made by hand in the editor are lost. `python Tools/camera_test.py` needs the open editor.
- After a change: compile, run `test`, run `shots`, and look at the pictures in `Screenshots/Station` critically (`Screenshots/Yard` after `yardshots`).
- Pictures: 2560 x 1440, no window opens, `SIZE=3840x2160` before the command makes them larger. `best` takes the ones listed in `Tools/best_pictures.py` in 4K without texts, for `Screenshots/Best` and small in `docs/`. Only `Screenshots/Best` is in git.
- `python Tools/make_letters.py` makes the letters of the texts in space (arrows, ways, map), then `yard`.
- `python Tools/make_star.py` makes the shape of the glow around very bright places, then `yard`. `mercator.Star 0` in the console is the round glow without it.
- `sounds` builds the MetaSound of the ships (`Tools/build_sounds.py`), `listen` records moments of a voyage (`listen 8 9 10` only the radio) to `Saved/Sounds` without a loudspeaker and tells how loud and how high they are, `noises` records every noise alone to `Saved/Sounds/Alone`. The columns `heard` (mean) and `loud` (loudest 0.4 s) count like ears do. The mix is the table `LOUD` in `Tools/build_sounds.py`. `Sounds/` has the CC0 recordings with their sources. Claude cannot hear: the user judges the sound. `python Tools/make_music.py FOLDER` makes the small mono files in `Music/` and `Data/music.json` from the albums of the user; `Music/README.md` has the copyright.
- `voices install` once. After a change of `Data/radio.json`: `test Talk` lists what is said, `voices people` invents who is new in `Data/people.json` (keep `Voices/People`, or they sound different next time), `voices record "Hauler Heron"` speaks what is missing to `Voices/`, `voices night` or a double click on `Night.bat` that of all ships (hours), `voices sheet` joins one sentence of everybody (`Tools/make_voices.py`, `Tools/say.py`, tests `python Tools/make_voices_test.py` and `say_test.py`). The model and trials are in `Raw/voices`, not in git. More in `RADIO.md`.
- `film` records the film of `Data/film.json` (scenes, ways of the camera, texts) with ffmpeg to `Videos/yard.mp4`, which is not in git, and a small copy; `film dock map` only some scenes, then it joins all again. For a try: `INTO=folder SIZE=1280x720 RATE=6`, and `python Tools/film.py sheet FOLDER OUT.jpg` shows three pictures of every scene. In 4K with 60 pictures in a second a scene needs about eight times its length.
- Rules of the game are plain C++ without the engine where possible (`ShipRoute.h`, `LandingGear.h`, `Thrusters.h`, `StrategyCamera.h`, `Cargo.h`, `Assembly.h` with `Pieces.cpp`, `Factory.h`, `Flight.h`, `Traffic.h`, `Tug.h`, `Searchlight.h`, `Debris.h`, `RingKeeper.h`, `ShipSound.h`, `Groan.h`, `Strike.h`, `ShipRoom.h`, `Radio.h`, `Talk.h`, `StatusBar.h`, `Film.h`), with a test beside them.
- A question that comes up twice gets a tool with a test, not a throwaway script.
- The hauler's shape comes from its design page, `Design/` holds the exported files. `Tools/hauler_design.py` and `Tools/make_hauler.py` turn them into models.

## Rules of the user

- What you see is true: a ship shows exactly the containers that it carries, and containers look the same on ship and dock. There is one container size, about three people high: a cube of 5.5 m.
- Every movement of a ship has a drive or thruster that explains it. The main drive, several equal engines on bigger ships, burns only between stations: the ship turns around to brake, as hard as it speeds up. Near stations only thrusters burn.
- The camera looks from above like in a strategy game, and the texts of the ships are readable at every distance up to 4 km. Farther away the game is a map: no labels, the names lie on the plane and get smaller.
- Frames per second are visible. It must not look like graphics of the nineties.
- Work on a branch, never on `main`. Push the branch and merge it into `main` with a pull request, when the user says that it is ready.
- Commit only when the user asks. The repository is public: no private data.
