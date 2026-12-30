# mercator in Unreal

The space trading game mercator, in Unreal 5.9 with C++. The economy is a separate Java project, `mercator-economy`, and is not connected yet.
The older libGDX version is `mercator`. README.md explains how to look around, how ships fly and which script does what.

`AXIOMS.md` has the rules of the world, `COMPONENTS.md` the parts of ships and stations. Read them before you design something.

## Work

- `Tools/build.sh code|level|yard|test|shots|yardshots|all` in Git Bash. `yard` is the level with ships and stations from the factory, its pictures are in `Saved/YardShots`. Close the editor before `code`; `level` rebuilds the level and the materials, so
  changes made by hand in the editor are lost. `python Tools/camera_test.py` needs the open editor.
- After a change: compile, run `test`, run `shots`, and look at the pictures in `Saved/Shots` critically.
- Rules of the game are plain C++ without the engine where possible (`ShipRoute.h`, `LandingGear.h`, `Thrusters.h`, `StrategyCamera.h`, `Cargo.h`, `Assembly.h`, `Factory.h`), with a test beside them.
- A question that comes up twice gets a tool with a test, not a throwaway script.
- The hauler's shape comes from its design page, `Design/` holds the exported files. `Tools/hauler_design.py` and `Tools/make_hauler.py` turn them into models.

## Rules of the user

- What you see is true: a ship shows exactly the containers that it carries, and containers look the same on ship and dock. There is one container size, about three people high: a cube of 5.5 m.
- Every movement of a ship has a drive or thruster that explains it. The main drive, several equal engines on bigger ships, burns only between stations: the ship turns around to brake, as hard as it speeds up. Near stations only thrusters burn.
- The camera looks from above like in a strategy game, and the texts of the ships are readable at every distance.
- Frames per second are visible. It must not look like graphics of the nineties.
- Commit and push only when the user asks. The repository is public: no private data.
