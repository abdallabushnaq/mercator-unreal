# How things look, and how we get there

**Every decision about how the game looks is written down here**, in the table at the end, with its reason. Whoever builds something new reads this first,
so that everything fits together. [AXIOMS.md](AXIOMS.md) has the rules of the world (look: points 14, 16, 21 to 23), [COMPONENTS.md](COMPONENTS.md) says what every part does.

A rule is *on trial* until the user has seen it in the game and says yes, then it is *decided*. A rule that is given up stays in the table with the reason.

## The goal

**Large calm surfaces, and rust red marks whole zones.** (*decided*)

The model is Falling Frontier: its stations are a few big, closed, light bodies. One sees the shape first, and the details only when one comes closer.

1. **Large and calm.** Big plates with narrow joints that run on from component to component, so a spine or a ring looks like one body and not like a chain of boxes.
2. **For now everything is white** (`shell`, `slate` in the depth), until all components have their shape. Otherwise it gets busy very soon. Only the goods and what is in a tank have colours.
   Later **rust red marks a whole zone,** never single small parts: industry, docks and stores are rust red, homes and everything else light grey. So one sees from far away what
   a part of the station is for.
3. **Blue-grey for what lies deeper:** trenches, joints and machinery between the plates.
4. **Details in few places,** close together, with calm surfaces around them. In a row of beams only every fourth one has machinery outside.
5. **Rooms are closed with hard edges, beams are a fine lattice** (*on trial*). The contrast between the two makes both interesting. Pipes run inside the lattice; only the key L shows what is in them.
6. **Warm light comes from inside,** through windows and openings. Small red lamps at the ends.
7. **Clean, with light wear.** Little dirt, few scratches, cut edges that catch the sun.
8. **Clearly lit.** The sun side is bright, the shadow is dark but not black.

**Calm must not become boring.** That is the difficult part, and only trying helps: change one thing, look at the pictures, keep it or not. To try, in this order:

- **Large steps in the shape:** bodies of different width and height, so that the outline is interesting before any detail is there.
- **Contrast of sizes:** one very large plate beside a small dense group, never everything of middle size.
- **Long lines:** trenches and edges that run through many components and lead the eye.
- **Large signs:** the name of the station, numbers and stripes, painted over several plates.
- **Light and shadow:** parts that stand out far enough to throw a shadow on the calm surface.

| Paint | Colour (sRGB) | For |
|---|---|---|
| `shell` | 197 194 191 | homes, ships, everything that is not industry |
| `rust` | 149 77 47 | zones of industry, docks, stores |
| `slate` | 60 64 75 | what lies deeper |
| `glow` | warm white | light from inside |
| `water` | blue | what holds water |
| `fuel` | red | what holds fuel |
| `gas` | violet | what holds gas |

The exact values are in `SURFACES` in `Tools/build_level.py`. Pictures of other games to look at belong in `reference/`, which is not published.

## What makes a thing look large

The user said twice that something looked like a toy. In the pictures from the user the large ships have this in common:

- **Hard edges with a small bevel** (0.2 m on a block of 5.5 m). A large radius makes everything small.
- **Small windows at the height of the eyes**, in storeys of 2.75 m. One counts the storeys and knows how large it is.
- **Things in the size of people**: doors 2 m high, ladders, handles, letters.
- **Many flat plates with narrow joints**, and small dark caps on them. The surface stays calm, the details are tiny.
- **Glass is dark and mirrors the sky**. One sees into a room only when one looks straight at it.

## What makes the first station look good

Measured from `Tools/make_station.py` and `Tools/build_level.py`, to be used again:

1. **Details in three sizes.** Large: the shape of the part. Middle: plates of different sizes, grilles, hatches, pipes. Small: bolts, seams, scratches.
2. **Depth, not painting.** Windows are set back 0.7 m, with a real room behind them. Plates have different heights, so the sun draws the seams.
3. **Few materials.** Everything is made from a few paints, metals, glass, and lamps.
4. **Strong frames.** Thick pillars every 15 degrees hide where two parts of the ring meet, and give it a rhythm.
5. **Wear where it belongs:** paint is gone at edges, dirt sits in corners. The new components have less of it.

## Round rings from straight blocks

A block is as wide on the lowest floor as on the highest, but the ring is not. So between two blocks there is a gap in the shape of a wedge.

*On trial, built:* **a thin connector between every two blocks.** It takes the whole angle, so no gap stays open. No block is curved (*decided for now*).

- **A ring is five blocks wide and two high**, 27.5 m and 11 m with the lattice below. Every arc has a **village** around its spoke and **farms** at both ends:
  - The village has two floors: home, street, garden, street, home. All homes lie at the side walls and keep their window. Where the spoke arrives is a lobby.
  - The farms have only the lower floor: three rows of greenhouses with two streets between them. So the roof has a step, and the ring is low and long.

| Ring | Radius at the lowest floor | Blocks in a full circle | Joint, at ceiling and lowest floor |
|---|---|---|---|
| Small | 164 m | 172 | 0.1 m, 0.5 m |
| Large | 208 m | 220 | 0.1 m, 0.4 m |

- **The connector is only a joint:** white, almost flush, with pressure doors that close when a part leaks, and all lines. An arc or a floor ends with a wall of plates.
- **A spoke stands on the middle of a block,** where the ceiling is at right angles to it.
- **Below the lowest floor lies a lattice with different things in it**, in patches of a few blocks: open with pipes, closed white plates, machines, and blue water tanks,
  most of them below the farms. A strong rib across the ring at every tenth block gives it a rhythm.
- **Streets have long lamps behind glass in their roof**, warm and not bright.
- *If the joints still disturb:* bend every block of a ring a little (idea of the user, waits).
- **A part is always built whole.** Places that nobody needs yet are free rooms with dark windows.

## Telling components apart

There are 50 kinds. Nobody learns 50 colours, so every distance gets its own sign:

| Distance | Sign | Example |
|---|---|---|
| Far, a ship is as long as a finger | **shape**, one for every group | tanks are round, radiators are thin, engines are bells |
| Middle | **surface and accent**, one for every component | quarters have windows, a reactor has cooling ribs |
| Near | **name and number** painted on it | `WATER 04` |

**The shape says what a component does.** One shape for one job, made by `Tools/make_shapes.py`, all of them on one sheet in the level `Studio`:

| Shape | Says | Components |
|---|---|---|
| **Ball in a holder**: foot plate, four legs, a ring around the ball (*decided*) | holds liquid | water (blue), fuel (red), balance tank (blue, white ring) |
| **Four upright bottles**, as high as a block | hold gas | gas bottles (violet) |
| **Lattice with pipes inside** | carries, all lines run through it | beam |
| **Tube with small round windows** | people walk through it | passage, spoke |
| **Body of plates with rows of small windows** | people are inside | quarters, galley, free room; bridge (angled, a window in every plate, a real room). Waiting, not changed yet: common room, workshop, sickbay, shelter |
| **Glass house with a ridge** | plants grow in it | greenhouse |
| **Round and low** | the way outside | docking port, airlock, rescue capsule (a cone) |
| **Thin plate** | gives heat away or takes light | radiator (pipes that lead outwards), solar panel (flat, four fields) |
| **Bell** | pushes | drive engine, thruster block (five small ones) |
| **Container with a ball in it** | carries liquid or gas | tank container |
| **Upright drum with ribs** | makes power | reactor |
| **Small box, an eighth of a block** | machine that can be grouped freely, with a link only to the neighbours it has | battery, distributor, computer, splitter, cleaner, recycler, climate, fire protection |
| **Rough outline** | makes goods | mine (tower), ice melter (funnel), refinery (columns), factory (hall with a lit opening, three drums) |
| **Open frame, arms, rails** | moves something | crane, rail, berthing arm, clamp, robot, transfer cabin |

Only what holds liquid or gas is a ball, nothing else may look like one.

- **Everything stands on what holds it** and looks away from it. `FAssembly::Stands` finds that out, and the factory test checks it.
- **A component stays inside of its box but does not have to fill it.** A tank may be a sphere in a frame. What touches the beam stays at its place.
- **Colour means something.** The full colours of the blocks disappear. What stays: rust red for zones, the goods on their containers, and lamps.
- **The same component looks the same** on ship and station.
- **A broken component must be visible too:** leave a place for a lamp that says how it is.

## The beam

The most common component, so it decides how everything looks.

- Given up: **A Lattice, B Armoured, C Heavy**, open beams with coloured lines inside. The user does not need to see the lines, and it did not look like Falling Frontier.
- Given up: **D Hull**, a light body with a red frame at every beam. Too restless, and red has to mark zones.
- Given up: **E Ribs** and **F Bay**. They break rule 1.
- Given up: **G Long hull**. It fits only in its own direction; an L or a T looks wrong, because the cut corners and the trenches end there.
  It had Three plates on every side, trenches between them, machinery outside on every fourth beam.
- Given up: **I Cube**, closed and the same from all sides. The user likes the fine lattice of the first station's spokes more.
- *On trial*: **J Lattice that knows its neighbours**, see the next section.
- **Labels and small things are pieces of their own** (`beam_detail_water`, `_gas`, `_power`). `FAssembly::Runs` gives the direction, `FAssembly::IsFree` the sides where nothing is
  attached. A label is true: all these lines run through every beam.

## Shapes that depend on the neighbours

*On trial.* A block does not look the same everywhere. The factory decides **where** a block is, `FAssembly::Pieces` (`Pieces.cpp`) then looks at its six sides and puts it together from a few
pieces (`piece_*`, `PIECES` in `Tools/make_shapes.py`). Games call this autotiling. Wave Function Collapse also decides where things are; we do not need that part, because our factory has reasons for every place.

| Block | Rule |
|---|---|
| Beam | Alone or in a line: lattice, its diagonals zigzag. Where another line meets it (L, T, crossing): a stronger knot with corner plates. Lines side by side: open to each other, so that four become one thick beam |
| Passage, spoke | A tube that opens to every neighbour one can walk into, and nowhere else. Small round windows on free sides |
| Rooms | Rooms that touch are one body with small bevels (0.2 m). Two storeys with three small windows each. Some walls get a door or a ladder, some roofs a hatch, vents or a machine. This is for stations; in ships they are a hull |
| Rooms of a ship | One hull of halves, left and right: the middle, a tail that slopes down, a nose, flat ends. Rows side by side share their roof |
| Greenhouse | A glass house: white bars, thin clear glass, a roof with a ridge, three rows of shelves with plants and lamps. Walls are closed only where another room stands |
| Radiation shield | One black plate with cut corners, "RADIATION" along its free borders |
| Small machines | A short link to each neighbour, nothing on a free side |

A new rule needs a sample in the three rows "Neighbours" of the studio and a check in the factory test.

## The ring

**Waits.** The first try (`ring_part`, `ring_connector`, 22 m as one body) was given up. What was wrong, for the next try:

- It is **bulky, like a toy**. The ring in the picture is slim, and its details are tiny compared to its size. That makes it look large.
- **The seams between the straight parts are far too thick.** In the first station of the game they are narrow.
- **The windows are too small.**
- It wants to be calm, but it is not: bands, pillars and steps all want attention.

## How we experiment

1. **The studio** (`Tools/build.sh components`, `studio`, `studioshots`, level `/Game/Maps/Studio`): variants of one component side by side, with a person and containers, in the
   light of the belt. Pictures from 30 m, 95 m, 300 m and 2 km, and from the dark side.
2. **The user picks one**, and what was good about it becomes a rule in this file.
3. **The yard:** the finished component replaces its block everywhere, the others stay blocks. So we see at once whether they fit together.
4. **The test:** pictures without names, in a mixed order. Whoever cannot name a component has found one that needs more work.
5. **The rows "Neighbours"** in the studio show how blocks change side by side. The game builds them, so press Play to see them.
6. **Limits:** at least 60 frames per second with all stations, and no decoration that looks like a machine but is none.

Order: **beam, water tank, quarters, radiator, ring connector**, because they differ the most and are seen the most.

## Decisions

| Date | Decision | Why | State |
|---|---|---|---|
| 2026-12-29 | Used, solid, functional: matt light hulls over dark machinery, one accent colour in few places | The user likes the look of Falling Frontier | decided |
| 2026-12-30 | No ambient light in space, only the sun with 21 % of its strength at Earth, and lamps | True for the belt, and pretty at night | decided |
| 2026-12-30 | Windows in the side walls of a ring | Down is outwards, and people want to look out | decided |
| 2026-12-30 | Ships and stations use the same components, stations are only a few times bigger | One set of parts for everything | decided |
| 2026-12-30 | Stores hang below the spine, every container is real | Looks rich, and is true | decided |
| 2026-12-30 | Rings of 48 straight parts with one connector of 7.5° | No gaps between square blocks, and the rhythm of the first station | replaced: 56 or 72 parts with a thin joint |
| 2026-12-30 | Shape says the group, surface says the component, name and number for near | Nobody learns 50 colours | on trial |
| 2026-12-30 | **Large calm surfaces, rust red marks whole zones** | The user's picture of a station in Falling Frontier | decided |
| 2026-12-30 | The lines are not visible, only with the key L | The user does not need to see them | decided |
| 2026-12-30 | Colour only with a meaning: zones, goods, lamps | Otherwise it is a toy | on trial |
| 2026-12-30 | The camera is opened 1.3 steps more in the studio | The sun is weak in the belt, an eye gets used to that. The light itself stays true | replaced: half a step |
| 2026-12-30 | **Only white until all components are designed**, rust red later and only for specific parts of the station | It gets very busy soon | decided |
| 2026-12-30 | The beam is G Long hull, symmetric at its ends | Follows the goal, and fits in every direction | given up: L and T joints look wrong |
| 2026-12-30 | Ring: long bands of plates and windows, one body that stands out, strong pillars | Calm, but with steps, shadows and contrast | given up: bulky, like a toy |
| 2026-12-30 | **A beam is square and looks the same from all six sides** | It has to fit in every direction, also in an L or a T | replaced: it changes with its neighbours, so it fits everywhere without looking the same everywhere |
| 2026-12-30 | Direction only for small things outside and labels (water, gas, warning) | They may have a direction, the body may not | decided |
| 2026-12-30 | The look of the station waits | It was too far from the picture | decided |
| 2026-12-30 | **First the base shape of every component, then details, then colours** | So one sees how busy a station gets before anything is added | decided |
| 2026-12-30 | **What holds liquid or gas is a ball, with a structure that holds it to the beam** | A ball is right for pressure, and one sees at once what it is | decided |
| 2026-12-30 | Later lines in blue, yellow and red mark water, power and others | Not before the shapes are decided | decided |
| 2026-12-30 | One shape for one job, see the table above | Nobody has to learn 50 shapes | on trial |
| 2026-12-30 | The labels on the beams are switched off (`bLabels`) | Details come after the shapes | on trial |
| 2026-12-30 | The camera is opened 1.3 steps more in the yard too | White looked dark grey | replaced: half a step |
| 2026-12-30 | **First only components of category A**, see `COMPONENTS.md`. So ships and stations have no windows, position lamps, antennas and solar panels for now | Fewer things to design at once | decided |
| 2026-12-30 | Every component has a fixed number | Easy to talk about | decided |
| 2026-12-30 | **Windows are no component but part of every room**, on each side where nothing is attached (`FAssembly::Panes`), without a visible frame | Glass is very strong in 2357. The factory knows which sides are free, so a window never looks at a wall | decided, the way it is done is on trial |
| 2026-12-30 | **Rooms for people are plain cubes with very large windows**, like a flat in a tower | The user wants a luxury penthouse | given up: the user finds the big glass walls awful |
| 2026-12-30 | What is behind the glass is calculated in the material (`ROOMS` in `Tools/build_yard.py`): every copy has its own furniture and light. A quarter of the homes is dark | Looks deep from every side and costs almost nothing | on trial |
| 2026-12-30 | The bridge is a glass room with a real interior: four seats with crew, desks, screens | One wants to see the crew work, as in an airliner | replaced: one band of glass, the interior stays |
| 2026-12-30 | **Rooms stand upright**: up is forwards in a ship, towards the hub in a ring | The drive always pushes the same way, because the ship turns around to brake. So the floor stays the floor | on trial |
| 2026-12-30 | The greenhouse is a cube with shelves of plants behind glass | Half barrels looked strange side by side | given up: looks strange, nobody looks at greenhouses |
| 2026-12-30 | **The colour of a tank says what is in it**: blue water, orange fuel, violet gas, as the lines of the key L. Darker than the containers | The user wants colours for tanks, and one code for everything is easy to learn | decided for blue and violet; fuel is red now |
| 2026-12-30 | Gas is in four upright bottles as high as a block; the balls lay on top of each other without a connection | Bottles have a direction and need their foot plate | on trial |
| 2026-12-30 | The fuel tank is as large as the water tank | Very cold fuel needs thick insulation, and small ones looked wrong | on trial |
| 2026-12-30 | **The radiation shield stands alone in the middle of a bare piece of beam**, held by rods, and is smooth | Idea of the user; distance protects as well as mass, and one sees what it does | on trial |
| 2026-12-30 | Containers lie directly on the beam, the clamps wait (B) | With clamps they seemed to hover | on trial |
| 2026-12-30 | Thruster blocks are as large as a beam and sit in its middle, all five bells are equal | They were beside the middle, and one bell was larger | on trial |
| 2026-12-30 | Lamps stand on a mast and their head is turned to a ship, a store or the spine. They are real lights | They pointed into space | on trial |
| 2026-12-30 | Docking ports lead into passages, through the spine to the rings. The passage has windows too | A port that ends at a beam leads nowhere | on trial |
| 2026-12-30 | **Small components are an eighth of a block and connect on all six sides**, their sockets are the mark for that | So any of them can be grouped | replaced: a link only where a neighbour is |
| 2026-12-30 | **Blocks change their shape with their neighbours**, made from a few pieces (`FAssembly::Pieces`) | Idea of the user: several quarters become one bigger quarter, and everything looks more alive | decided, the pieces are on trial |
| 2026-12-30 | Beams are a fine lattice with pipes inside, stronger where lines meet | The user likes the spokes of the first station; the closed cube was plain | on trial |
| 2026-12-30 | **Outer edges of rooms are round**, 1.1 m | Idea of the user: more organic | replaced: 0.2 m, it looked like a toy |
| 2026-12-30 | Windows are bands of 1.35 m, two for each block, that run on through several rooms | Big glass walls looked awful | replaced: 0.9 m |
| 2026-12-30 | The greenhouse is closed, with ribs | Nobody looks at greenhouses, lamps give the light | replaced: a glass house |
| 2026-12-30 | The bridge has the same round edges and one band of glass around three sides | Fits to the homes, and one still sees the crew | replaced: a dome of glass |
| 2026-12-30 | Passages open only where one can walk on | One sees the way of the people, and a mistake of the factory | on trial |
| 2026-12-30 | Fuel is red | Idea of the user. Medicine containers are red too, but a ball is no container | on trial |
| 2026-12-30 | Engine bells are bare dark metal with copper pipes, docking ports have latches and orange guides | The user asked for the first textures | on trial |
| 2026-12-30 | The camera is opened only half a step more, lamps are stronger | The level was too light to judge lamps | on trial |
| 2026-12-30 | Rings that turn do not take part in indirect light | It cost 8 ms in every frame: 66 instead of 100 frames per second. No difference seen in the pictures | on trial |
| 2026-12-30 | Containers lie exactly on their beam | They hung half a block too high | decided |
| 2026-12-30 | **Dust around the asteroid makes the sunlight visible**, shadows of ships and stations are dark beams in it. Key F: normal, thick, none | Idea of the user, god rays: shows the shape of dark parts and gives depth. Real dust would be far thinner, this is for the look. (`MercatorDust`) | on trial, thickness replaced below |
| 2026-12-30 | Thrusters sit at the ends of a ship: two left and right behind the nose, two above and below the engines, on arms longer than the ship is wide | Note of the user: far from the middle they turn it faster. A test checks the place and that no jet hits the ship | decided, but those at the engines are left and right now |
| 2026-12-30 | Radiators have a direction: a thick pipe at the beam, thin pipes that run outwards through the whole wing, a yellow mark at the end | Note of the user: they lay in all directions | on trial |
| 2026-12-30 | The radiation shield is half as thick, 1.3 m: a dark core with white tiles to the crew and large plates of bare metal to the engines | Note of the user: too thick, an interesting texture | replaced: plain black, the user finds it too complex for such a simple part |
| 2026-12-30 | Shield rods have a sleeve, a damper with a yellow ring, and bolted feet | Note of the user: add texture | on trial |
| 2026-12-30 | The reactor has cooling fins, copper pipes, a yellow band and the drives of its control rods on top | Note of the user: add texture | on trial |
| 2026-12-30 | **The bridge is a dome of glass without a frame**, open to the front, the sides and above; above is where the ship flies to. The glass reflects at its edges and is less clear | Note of the user: 180 degrees like in an F-16 | replaced: an angled hull, the user did not like the dome |
| 2026-12-30 | On stations the bridge is a control tower on the spine at the docks, not in the ring | From there one sees the ships, and they do not turn | on trial |
| 2026-12-30 | Passages are round tubes with flanges, bolts, cables and yellow handles, crossings are hubs with round covers | The cubes looked like toys | on trial |
| 2026-12-30 | Bands of windows are 0.9 m, between two storeys lie two raised plates with a dark channel. Some roofs have a hatch, vents or a plate | Quarters still needed work: wide brown windows and nothing else | replaced: rows of small windows |
| 2026-12-30 | **Every station has its own dust**: blue at the Outpost, thicker and greenish at the Town, amber at the City. It colours the sunlight a little too. In `Data/designs.json`, `dust` and `thick` | Idea of the user: every asteroid has other dust, and one knows at once where one is | on trial |
| 2026-12-30 | **In a ship the rooms for people lie side by side**, one house above and one below the passage, with the bridge in front. Machines and gas bottles come behind them. A test checks it | Note of the user: gas bottles lay between the homes for no reason | replaced in small ships: one hull above the passage |
| 2026-12-30 | **Rooms have hard edges with a bevel of 0.2 m, two storeys, three small windows in each**, raised plates, grilles, pipes, caps; here and there a door or a ladder | Note of the user: too round, strange windows, no feeling of the size, a toy | on trial |
| 2026-12-30 | **Glass mirrors the sky** and is darker, most of all when seen from the side | Note of the user: too transparent | on trial |
| 2026-12-30 | The bridge is an angled hull with a window in every plate, lamps and handles outside | Pictures of the user in `reference/` | replaced: a flat head with a band of windows |
| 2026-12-30 | The shield is plain black with cut corners and yellow letters "RADIATION" along its border | Note of the user: less complexity | on trial |
| 2026-12-30 | All four thruster blocks of a ship are left and right, at the nose and just before the engines | Note of the user: easier to understand for a player | decided |
| 2026-12-30 | **Radiators are a golden honeycomb, the reactor has golden fins** (`gold`) | Idea of the user | on trial |
| 2026-12-30 | The antenna is a lattice mast with whips and a dish, category A now | Picture of the user | replaced: does not look like the picture |
| 2026-12-30 | **Position lamps blink**: red left, green right, white in the middle. All of a ship together, every ship at another moment. Category A now | Wish of the user, to see how it looks. The colours are those of real ships and aircraft | on trial |
| 2026-12-30 | Containers have pressed walls on all six sides, dark corners and letters (`container` and `container_light` in `Tools/make_shapes.py`). The old level Station still has the containers of the design page | Note of the user: some sides were smooth and could not be told apart | on trial |
| 2026-12-30 | **In a ship the rooms for people are one hull**: bridge, quarters, galley with a tail that slopes down to the spine. Flat faces, long plates with dark joints, a groove with pipes along both sides, machines on the roof. In a wide ship the rows grow together (`hull_*` in `Tools/make_shapes.py`, rule in `Pieces.cpp`) | New strategy, the user's idea: cubes one behind the other never looked like a ship | on trial |
| 2026-12-30 | **Order in a ship: bridge, quarters, galley, then machines**; gas bottles below the bridge | Note of the user: the galley lay two decks below the quarters | decided |
| 2026-12-30 | **Everybody in a crew has a deck of 30 m²**, passengers share a block with four. One galley for 20 people on ships | Note of the user: people need more space for a trip of ten days | on trial |
| 2026-12-30 | **The bridge is a flat head with a band of windows under a brow with lamps**, a white front with the name, dark machines in the chin. Dark rims, clear glass with soft reflections, two pilots right behind it in dark seats | Pictures of the user: `hauler-2s`, `hauler-cockpit`, `yohann-schepacz-ship17b` | on trial |
| 2026-12-30 | The antenna is large, 8 m: a white house, a lattice mast in a bent shell, a dark box with two thick rods, whips | Note of the user: it did not look like `hauler-1` | replaced: 12 m |
| 2026-12-30 | **Water and gas travel in tank containers** (55): the frame and corners of a container, a ball for high pressure inside. `tank` in `Data/goods.json` | Note of the user: water was in normal containers | decided, the look is on trial |
| 2026-12-30 | A room is closed where a machine stands beside it (`wall_plain`) | Note of the user: one could see inside above round gas bottles | decided |
| 2026-12-30 | **A ring is five blocks wide and at most three high**, before it was three wide and four high | The user: the height is a part of why stations look strange | five wide is decided, the height is replaced: two |
| 2026-12-30 | **The ring is one body:** white joints of 0.7 m instead of pillars of 3.8 m that stood out | Note of the user on 9, and the ring of the station in `falling-frontier-2` | replaced: a joint of 0.1 m after every block |
| 2026-12-30 | The outside of a ring is a flat lattice with pipes, the rims are white girders | Note of the user on 6: similar to the beam | on trial, with more variety |
| 2026-12-30 | **Dust is equally thick everywhere, like water:** after 2.6 km a third of the light is left, at the Town, where it is thicker, after 1.9 km. Ships that leave and distant stations disappear. It also hides most of the stars | The user: a station became clearer when one moved away | replaced below |
| 2026-12-31 | **The dust is a thin cloud around what one looks at, only to show the beams of the sun.** It hides nothing; it is brighter towards the sun | The user: with dust everywhere the beams were hard to see | on trial |
| 2026-12-31 | **Distant things lose their colour, then their light:** from 1.2 km they turn grey, at 4 km all colour is gone, at 8 km they are black. The stars stay. (`M_Distance`, `Fade` in `MercatorDust`) | Idea of the user, a trick from the libGDX version. It works without dust, so the beams stay clear | the idea is decided, the distances on trial |
| 2026-12-30 | Tank container: plain ball as large as the frame allows, in the colour of the good (water light blue), white frame, corners of all containers | Note of the user on 55 | replaced: the frame has the colour too |
| 2026-12-30 | Antenna 12 m high, with long thin ends on mast and rods | Note of the user on 40 | decided |
| 2026-12-30 | **A connector after every block of a ring**, 0.1 m at the ceiling | Idea of the user: then it is even thinner | on trial |
| 2026-12-30 | No curved components for now | The user | decided |
| 2026-12-30 | **A ring is two floors high at the spokes and one floor at the farms**, and longer: up to 90 % of the circle | The user: still too high, and boring. The step and the green give it a shape | on trial |
| 2026-12-30 | **A greenhouse is a glass house** with a ridge, white bars, and shelves of plants with lamps | The user: they look nothing like greenhouses. Green is the first strong colour of a station | on trial |
| 2026-12-30 | Below the ring: lattice, plates, machines and blue water tanks in patches, a rib at every tenth block | The user: too monotonous | on trial |
| 2026-12-30 | Streets have lamps behind glass in their roof | Lines that lead along the ring | on trial |
| 2026-12-30 | Glass and plants of greenhouses throw no shadow | The sun shines through glass, and it saves time: the City has 79 instead of 65 frames per second | on trial |
| 2026-12-30 | The tank container has the colour of its content on ball and frame, only the corners and signs are dark | Note of the user on 55 | on trial |
| 2026-12-30 | In the studio a person of 1.8 m in a suit stands beside the components | It shows the size. Before it was a cylinder with a ball that looked like a bollard | on trial |
| 2026-12-31 | **Ships fly after Newton:** only burning bells and engines push or turn them, at the place where they are, against the real mass with cargo and water. No bell burns against the other side of its block. (`Flight`, `Traffic`) | The user: hauler movement with Newtonian physics | decided, the numbers on trial |
| 2026-12-31 | **Leaving a station:** unload, load, the arm of the station pushes the ship out, thrusters carry it on and turn it, reactors start on the way, the main drive burns from 1 km beyond the station | Order from the user. The real distance is 10 km, see COMPONENTS.md, but there nobody would see the drive | on trial |
| 2026-12-31 | **Radiators glow strongly orange and light up what is beside them while the reactors run**, a docked ship is cold and gets its power from the station | Shows from far away which ship is about to leave. The first glow was hardly visible (the user) | on trial |
| 2026-12-31 | Flames of the main drive are long, white-blue and light up the rear of the ship; the ones of thrusters are short | One sees at once which drive burns | on trial |
| 2026-12-31 | A small robot carries every container between ship and pier | Every movement needs a cause that one can see. Crane and rail do not move yet. The user: not bad | replaced by the cargo tug |
| 2026-12-31 | Key T: time runs 1, 5 or 20 times as fast. The camera stays as it is | A full hauler needs minutes to leave | on trial |
| 2026-12-31 | **An arm on the pier moves ships the last 30 m**, in and out. Its carriage runs along the pier, no thruster burns there | The user wanted to try it. No hot gas at the dock | on trial |
| 2026-12-31 | **The way of every ship is drawn on a plane 22 m below it**, like the tactical view of Falling Frontier: one thin line, teal for thrusters, orange for the main drive, white for the arm. What is already flown is dim | Wish of the user. The first version was a lane as wide as the ship, that was too much | on trial |
| 2026-12-31 | The way is not a guess: the same physics flies the voyage in advance. **One dash is 10 seconds**, so long dashes mean fast; a line across is a minute | What you see is true | on trial |
| 2026-12-31 | A dashed ring around a flying ship, with an arrow that shows where it flies, because the nose often points elsewhere. A ship that stands still or turns on the spot has no arrow, on the map it is a dot. A dashed upright line shows how high it is above the plane | Wish of the user. The arrow is the speed, without speed there is none | on trial |
| 2026-12-31 | Only the chosen ship has a bright way and big texts that lie on the plane: TURN, MAIN DRIVE, DOCKED and the time until then. Key P hides them | Calm picture | on trial |
| 2026-12-31 | **Every ship has a grapple fixture on each side** (56): a plate with a pin and a yellow ring to aim at. The arm grabs there and nowhere else | Idea of the user. One sees where a ship can be held | on trial |
| 2026-12-31 | **Far away the game becomes a map:** from 4 km on the labels and the list are gone, names of ships and stations lie on the plane and get smaller when one zooms out. An arrow shows where a ship flies. One can zoom out to 120 km | Wish of the user: see the movement of ships and where they are heading | on trial |
| 2026-12-31 | **Colours of the map:** almost black blue, a faint blue grid (the user: great, one sees at once that this is the tactical view), every way one thin pale blue line. A station is a white disc with a cyan edge in a soft light; the chosen one shines teal. Names are grey-white with wide letters, curved around the station from near. **Orange on the map is kept for warnings.** Only near the ships the lines have dashes and orange for the main drive. No name covers another one: ships that find no free place show only their arrow | Second reference picture of the user (`ff-tactical-view-2`), it shows the true colours; the first one was tinted, my red grid came from there | on trial |
| 2026-12-31 | The letters get smaller more slowly than the stations | So one can still read them; below 14 points of the picture they do not get smaller | on trial |
| 2026-12-31 | **Every berth has its own lane**, the berth nearest to the way out has the nearest one. Every lane has its own direction, together they spread like a fan and never cross. **Every lane also has its own height**, 40 m above the one before, and ships that come fly 240 m higher than ships that go. One sees ships until 40 km | The user: one lane for all might cause collisions, and space has a third direction. Now several ships can fly at the same time | on trial |
| 2026-12-31 | No circles where a ship turns or starts its drive | The user: not needed | decided |
| 2026-12-31 | **The asteroid is a huge dark landscape deep below the station**, 1.4 to 2.3 km large, and not fixed to it. Every station has its own, with its own colour: blue-grey, brown, reddish. In `Data/designs.json`, `asteroid` | The user: not fixed and a lot bigger. Below, it gives depth to the view from above and leaves all lanes free | decided |
| 2026-12-31 | Its shape is the real asteroid Bennu, measured by NASA; the picture of the surface and the loose rocks come from Poly Haven. One picture in three sizes, and a size that would show its repetition fades | A real shape has real boulders and shadows. Both sources are free for a public project, the free models of Epic may not be passed on | decided |
| 2026-12-31 | **9000 stones float below the stations**, 2.5 to 260 m, many small and few big. Never higher than 60 m under the docks, big ones only deep below | Idea of the user: smaller asteroids and debris that lurk in the dark and dust. Ships and lanes stay free | decided |
| 2026-12-31 | Ways and the map are drawn after the fade into the distance | An asteroid behind a line made the line black | decided |
| 2026-12-31 | **The outer rim of the rings carries all that people need**: blue water tanks, pale green air tanks, containers in the colours of their goods. Tanks and containers in turn, evenly spread, the same on both sides of every spoke. The painted-on tank of the underside is gone | Wish of the user: water cannot get over a turning bearing. And the underside looks less monotonous, with real things | decided |
| 2026-12-31 | **At the end of every spoke a thruster on a mast**, with the violet gas bottles close around it | Wish of the user: the station must stop its rings and hold its place. Below the tanks its jets hit nothing | decided |
| 2026-12-31 | Golden radiators lie flat on the rim, at both ends of every arc | Cooling cannot get over the bearing either; the ends are far from the thrusters | decided |
| 2026-12-31 | Below stores the lattice of the rim is open | The tanks and containers are the detail there, more would be busy | decided |
| 2026-12-31 | The text of a station tells when something happens with balance or place, otherwise what it makes | One understands why thrusters burn | decided |
| 2026-12-31 | **Solar panels are long narrow wings**: two rows of dark blue cells with a thin silver grid, a mast between them that begins in a round joint at the spine, and a gap to the next wing | Wish of the user: solar panels on ships and stations. Blue and in stripes, so nobody takes them for the golden radiators, which are one closed area | on trial |
| 2026-12-31 | **Every ship has a pair of solar wings** between the crew and the cargo, as wide as the arms of its thrusters | The panels show at once where the crew ends, and are far from the hot radiators | on trial |
| 2026-12-31 | **A battery is a simple white cube with the warning sign for high voltage on every side**, no scale that shows how full it is | Wish of the user, after a try with dark sides and a green scale. The sign is the usual yellow triangle with a black flash | decided |
| 2026-12-31 | **Yellow and black stripes only where somebody can be crushed or burned:** plate of the grapple fixture, claws of the arm, collar of the docking port, frame and neck of a drive engine, thruster block, edge of the ring bearing | Idea of the user, who likes them. A warning that is everywhere warns of nothing, so they are no decoration | on trial |
| 2026-12-31 | **Ships fly curves into and out of the dock.** The arm speeds a ship up and lets go while it moves, or catches it while it moves; turning, speeding up and braking happen at the same time | The user: stopping, turning on the spot and starting again is slow and wastes momentum. A hauler needs 260 s from the dock to its drive instead of 429 s | on trial |
| 2026-12-31 | **Arrows beside the chosen ship while it moves**, along the ship, sideways, and up or down, at the height of its middle. White is its speed: one step longer when the speed doubles, at most 110 m, because the speed itself has no end. Yellow is what pushes it: a pale arrow of 60 m is all that it could do, the bright part is what it does now. Words say it: "speed 3.3 m/s", "thrusters 80 %", "main drive 100 %", "arm 50 %" | The user: it was not clear what the arrows mean and how long they can get. When a ship brakes, white and yellow are on opposite sides | on trial |
| 2026-12-31 | **Near the ships only the chosen one has its way and its arrows, the tactical map shows the ways of all ships.** Key P hides them | The user: calmer picture | decided |
| 2026-12-31 | **The heavy hauler has eight thruster blocks**, a cross of four at each end. No block blows at another one or at the ship | The user agreed: it weighs 7000 t. Its push sideways is three times as strong | on trial |
| 2026-12-31 | Ships near a station fly up to 18 m/s and take a wider curve into their course | Idea of the user: more speed is worth a longer way. Still wider curves save nothing, and the lanes come too near each other | on trial |
| 2026-12-31 | **The nearest lanes are 220 m farther out, and a ship never stands still in a curve.** It flies to the pier just as fast as its turn needs | The user saw a kink in the last curve and tight curves on the nearest lanes. Measured: haulers there really stopped, now they keep at least 3 m/s | on trial |
| 2026-12-31 | **The words of the arrows lie beside their arrow, along it, always 6 m high.** They get smaller with the distance like the circle of the ship. Of two texts on the way that would cover each other only the later one is written (DOCKED, not ARM) | Wish of the user | on trial |
| 2026-12-31 | Containers with water have the same dark blue as the water tanks | Idea of the user: one colour for water everywhere | on trial |
| 2026-12-31 | **The dust drifts in clouds**, thick and thin places of about 260 m, 6 m/s, without swirls. Each cloud takes a part of the sunlight, so soft shadows and beams wander over ships and stations. No clouds on the map. Key F as before (`MercatorDust`, `M_DustCloud`, `M_DustShade`; `mercator.Clouds` and `mercator.Drift` to try values) | Idea of the user: there is no sky with clouds, so the dust makes the light interesting. Real dust would be far thinner, this is for the look | decided |
| 2026-12-31 | **The light of hot radiators comes from their surfaces**, up and down, with shadows. It lights the shield, the tanks and the end of the cargo | The user asked where the light on top of the containers came from: an invisible lamp above the ship. What you see must be true | on trial |
| 2026-12-31 | **Stones turn and drift slowly**, less than 2 m/s (the user: twice as fast as at first), in closed ellipses, small ones turn faster. They never reach a station or the ways of ships (`FDebris::Stir`) | Idea of the user. Things that go around an asteroid together really move like this, but one ellipse would take hours; here it takes minutes so that one sees it | decided |
| 2026-12-31 | **Stones towards the sun throw wandering shadows on stations and beams in the dust**, 36 for every station, at least 520 m above the docks. One that comes into the picture in front of what the camera looks at fades out, its shadow stays. None on the map (`FDebris::Sunward`, `FDebris::Seen`) | Idea of the user, who feared that stones above a station would hide it when one zooms out | decided |
| 2026-12-31 | **Asteroids are on the map**: a thin grey dashed line around the rock at the height of its middle, a bit wider than the rock and not filled, and the rock hides the back of it (the user: at the height of the docks it looks strange, and it should run around the asteroid), a dashed line up to their station, and around it their designation, small and grey, like `2196 QF3`: year of discovery, half of the month, order in it, as astronomers do today | Wish of the user: they need names, but they are so small that they only get a designation. Dashed like the circles of ships and stations (wish of the user); it is grey and empty, so nobody takes it for a station | on trial |
| 2026-12-31 | On the map ships are only arrows, their models are not drawn. Stations keep their black silhouette up to 10 km | Nobody saw the ships, and moving them made the map slow | on trial |
| 2026-12-31 | **Things move only when one sees it:** a ring or a stone moves when that is half a pixel or more. Beside the picture they move a few times in a second, for their shadows. On the map lines and letters are smoothed in the cheap way (TAA), near the ships in the good one (TSR) | The engine sends every copy on a ring to the graphics card again when it turns, 53 000 of them. Now 88 instead of 66 frames per second at the Town, and 253 instead of 175 on the far map | on trial |
| 2026-12-31 | **A cargo tug is a flat frame on the lid of a container, with four thrusters at the end of each of its four arms, beside the container.** Two violet balls of hydrogen, two small white ones of oxygen, a white battery between them, short stripes at the edges | The user: tugs worked like magic and could not push down while they held a container. In the rows only the lid of a container is free, so one tug with thrusters at the corners works everywhere, a pair above and below does not | decided |
| 2026-12-31 | **Lamps of a tug blink like those of a ship:** green right, red left, white on a mast | Wish of the user | decided |
| 2026-12-31 | **The lid of a container looks away from the ship or pier that holds it.** A tug turns the container on its way when it has to | A tug always holds the lid, and a container must not change its position by itself when it arrives. So some letters stand sideways | decided |
| 2026-12-31 | **Tugs rest on docks on top of the pier**, four for every berth, and get gas there. No tug appears or vanishes | What you see is true. With four, every side of a small ship has its own tug; the user found loading a bit slow | decided |
| 2026-12-31 | Berths are 82 m apart instead of 71 m | A tug with a container has to fit between a pier and the wings of the next ship | decided |
| 2026-12-31 | The close picture of a cargo tug (`v1b`) is taken without shadows; the game keeps them | Idea of the user: the dark sides hide its shape | decided |
| 2026-12-31 | **Signs are painted on top of the tanks**: O₂ on the air tank, H₂ and O₂ on the gas bottles, ²H on the fuel tank. White on dark paint, dark on pale paint; worn paint takes the sign with it. One small picture for all, no extra parts (`Tools/make_signs.py`) | Wish of the user: a texture on top. One can read what is in a tank | decided |
| 2026-12-31 | The air tank has no upper band. Of four gas bottles three hold hydrogen and one oxygen, and they have no valve on top; the line is at the foot | Wish of the user for the band; the sign needs its place. The thrusters burn about 2.7 times as much volume of hydrogen as of oxygen | decided |
| 2026-12-31 | **Searchlights look for the place where something goes.** A ship has two at its nose (61): they turn to the port from 600 m on, also when it leaves. A tug has two beside its container, they look at the lid or the place that it flies to, and never at its own container. At the dock they are off | Wish of the user. A crew needs to see where it docks, and one sees what a ship is about to do | decided |
| 2026-12-31 | Light of searchlights is colder than the lamps of stations, and the dust in it is ten times as bright as in other light (`mercator.Beams`) | So one sees whose light it is, and sees the beam at all. | decided |
| 2026-12-31 | **The film shows the game as it is**: the same level, no picture drawn for it. Texts are short, at the bottom left, dark with an orange edge like the texts of ships; every number in them is one from our documents. Dark scenes are up to one stop brighter than in the game, like with a camera | Wish of the user: a first video that explains physics, graphics and simulation | decided |
| 2026-12-31 | **Texts in space have our own letters** (`Tools/make_letters.py`, Roboto Bold), six times finer than those of the engine. The texts of the arrows and the map are drawn after the smoothing over several pictures | Note of the user: the texts beside the arrows were blurry. The letters of the engine are 26 points high, and the smoothing smears what moves | decided |
| 2026-12-31 | **The beam of a searchlight is a cone that is calculated for every pixel** (`M_Beam`, `FBeam`), not a part of the dust around it. It starts at the lens and ends at what the lamp looks at. What stands in front of it hides it, but nothing throws a shadow into it | Note of the user: in the film the beams looked pixelated from near. The dust is calculated in cells, and a beam is only a few cells wide there | decided |
| 2027-01-01 | **The leaves of solar wings flash in the sun one after the other**, when the camera looks from where they mirror it. Every leaf leans up to 3 degrees to another side, which only its light shows, not its shape (`M_Cells`, `Lean`) | Issue 20. All wings lie flat, so from far away they were all white at once, like paper | decided |
| 2027-01-01 | **Solar panels have round frames of bright metal** (`rail`) instead of flat light paint | Issue 20: the edges catch a thin line of sun. Some part of something round always mirrors it, a flat edge only from one direction | decided |
| 2027-01-01 | **Very bright places get a small star of light**, six thin short rays and a soft halo: leaves of solar wings that flash, searchlights, drives. Weak, 0.3; key G: weak, strong, none (`mercator.Star`, `Tools/make_star.py`) | A screen shows nothing brighter than white, the star tells what is. At full strength the wings looked like fireworks. Costs 0.2 ms of the graphics card for every picture | decided |
| 2027-01-01 | **One hears only the inside of the selected ship**, what its crew hears on the bridge. Outside there is no air, so sounds come through the metal: near thrusters are clear, far ones and the main drive a dull rumble (`FShipSound`). Nothing selected: silence. Key M: off | Issue 16. Physically right, and it explains why one hears anything in space | on trial |
| 2027-01-01 | **All noises are calculated by a MetaSound, only tug, latches and a part of the container are recordings** (`MS_Ship`, `Tools/build_sounds.py`): air from the vents, reactor and pumps, main drive, valves and gas of the thrusters, and a hull that groans when the g shifts and rings when something hits it | Every sound has a cause in the simulation. Nothing shakes from high G, because our ships reach only 0.02 g | on trial |
| 2027-01-01 | **The hull groans with a physical model**, our own MetaSound node (`Groan.h`): a beam is pulled over another one, friction makes it vibrate in its own notes, and that acts back on the friction. Pressed hard it tears loose with all notes at once (it bends), pressed a little it finds one note and sings by itself. Mostly it is pressed half as hard, between both, and one of four times it only sings. A heavy ship groans deeper, more force is louder and longer. `mercator.Groan` 2 never only sings, 3 always | It follows the forces, so it is never twice the same. The user chose from four recordings of metal under stress: bending is best, singing is good sometimes. Of the calculated ones they found the half pressed one good, the hard pressed one bad. Single slips sounded like wood or a train, long high notes like light metal, a gliding note howled | decided |
| 2027-01-01 | **The hull groans when the g shifts**: when the drive starts or stops, and in curves, where both ends of the ship feel something else. Not while the push stays the same, and at most every 8 seconds | This is what bends the metal. Berthing has many small curves, without the pause it groaned all the time | on trial |
| 2027-01-01 | **Containers and the claws of the arm are calculated blows** (`Strike.h`): one to three corners of a container touch down one after the other, and a wall that is hit in its middle rings much longer than at its edge. Three to five claws reach the frame, each at another place. Tug and latches stay recordings, and a recording is mixed into the container | A recording at another pitch is still heard as the same one. The recording of the claws was too distinctive | on trial |
| 2027-01-01 | **Everything sounds inside a ship** (`ShipRoom.h`, key R: normal, strong, none, `mercator.Room`): a faint metallic echo between near walls, a duller answer from the end of the corridor, and a hall of 1.9 s. Short noises get all of it, steady ones only a little | Without it the noises were beside the head and not in a room. A steady noise with much hall becomes mud | on trial |
| 2027-01-01 | **The mix is a table** (`LOUD` in `Tools/build_sounds.py`), balanced by how loud ears hear the loudest 0.4 seconds: vents lowest, then thrusters and reactor, drive, and blows and groans about 12 dB above the vents | The ear hardly hears deep notes, so the peak of a noise says little | on trial |
| 2027-01-01 | **Every crew plays the music of one album**, each ship another one, and it plays on while nobody listens (`FRadio`, `mercator.Music`). It comes from a small cabin loudspeaker: clean, little bass, mono, with the echo of the ship | Issue 31. One can know a ship by its music. The user chose this loudspeaker and its loudness from three: intercom, cabin, old radio | decided |
| 2027-01-01 | **The crew turns the music down to a third while the ship docks or undocks** | Then they work. More rules, such as silence while traffic control talks, come after traffic control (issue 32) | on trial |
| 2027-01-01 | **Clamps are heard in the ship**: a cargo tug sits down on a container or lets go, a container leaves or arrives, claws of the arm, latches of the port. No sound for the motor of the arm and for water: fuelling does not exist yet | Loading and docking are what one sees most. Blows made of pure notes sound like drums, so they are CC0 recordings (`Sounds/`), each time at a slightly different pitch | on trial |
| 2027-01-01 | **Silence while time runs faster, and quieter when the camera is farther from the ship**, in every direction and not only by zooming: full up to 200 m, nothing from 4 km | Wish of the user, good for the game and not physics | on trial |
| 2027-01-01 | **Thrusters are dull and quiet, reactor and drive steady** without quick changes of loudness. The vents give way when drive or thrusters burn | Thrusters were annoying after minutes but tell how the ship manoeuvres; the drive sounded like a fault | on trial |
| 2027-01-01 | **Ships are called after birds, with their type: Hauler Heron. The stations are Lantern, Halden and Meridian** | Short and easy to tell apart on a radio; a number is no name | decided |
| 2027-01-01 | **The radio is always friendly and never jokes**, four wordings for every sentence and never the same twice in a row | One recognizes a joke and notices that texts repeat | decided |
| 2027-01-01 | **One hears only what the selected ship hears. Control gives the dock, then the ship changes to the frequency of its lane, which has a partner of its own** | Nobody has to wait until others have finished talking | decided |
| 2027-01-01 | **Everything that is said is true**: tons, containers, kilometres, height, dock and lane are measured at that moment. Without permission a ship does not leave, burn its drive or come down into the lane | Wish of the user: who mentions a lane must mean the right one | decided |
| 2027-01-01 | The order of the calls follows aviation and harbours: who, where, what; permissions are repeated; the ship tells its mass, because the arm catches heavy ships more slowly | Real traffic control has solved this already, see RADIO.md | on trial |
| 2027-01-01 | The words stand at the bottom while somebody speaks, blue names are ships and orange ones stations. Not in faster time | To judge words and times before there are voices | on trial |
| 2027-01-01 | **Every pier has the number of its dock on its last cell**: on top, readable for somebody who stands at the port and looks out, on both sides of the spine, and on its end for the ship that arrives. White on dark slate, with a weak lamp inside. The position lamp moved into the corner | The radio names the dock, so one must see which one it is, also on the dark side. The user: big enough, one only needs to know where to look | decided |
| 2027-01-01 | **Voices are made with VoxCPM2**, which invents people from a description and takes directions for the mood | The user compared four models: accents and ages are right, and it is the same person in every sentence. Ming sounds great, but has no accents; ZONOS3-Mini and Chatterbox are dropped | decided |
| 2027-01-01 | **Every ship, every Control and every lane has its own person**, 25 now, nobody speaks for two | The user: ship and tower must not have the same voice | on trial |
| 2027-01-01 | **Every call gets 8 wordings**, 4 first and 4 more later, never the same twice in a row | The user wants variations rather than many people who always say the same | decided |
| 2027-01-01 | **The radio sounds narrow (350 to 3000 Hz), pressed together and a little broken**, as in `Tools/make_voices.py` | The user: right | decided |
| 2027-01-01 | Now and then a sigh or a cleared throat, no chuckle. A short pause between the type of a ship and its name: "Hauler, Heron" | The user: a chuckle is difficult to build into a conversation, and "Hauler" was not clear | on trial |
| 2027-01-01 | **Speech instead of writing**: "We're braking", "dock one's free for you". Permissions keep their word: cleared, approved, permission | The user heard both: less stiff. Everything still has to be true | decided |
| 2027-01-01 | **Hesitations are "uh", "ehm", a pause, now and then a sigh or a cleared throat**, before something that one has to look up. Never in a permission, never in two calls in a row. Some people have more of them | The user heard eight spellings: these sound real, the others do not | decided |
| 2027-01-01 | **Everybody speaks at normal speed, and no voice is changed by a filter** | The user heard 85, 115 and 130 %: only 100 % is natural. Moved formants sounded bad or changed nothing | decided |
| 2027-01-01 | **Every sentence is a recording of its own, with its numbers**, the liveliest of several takes that say every number right | Sentences put together from pieces lose the melody, and a wrong number would be a lie | on trial |
| 2027-01-01 | **Voices on the radio have no hall and no echo of the ship** | The user: with the hall it is no radio any more. They speak into close microphones | decided |
| 2027-01-01 | **The same person says the same sentence in several moods**: calm, loud, tired, cheerful and so on, made by directions to the voice model. Loud voices are welcome | The user: the shouting gives character, and in a loud ship it is normal | on trial |
| 2027-01-01 | **The music is off while the crew talks on the radio** | One turns the music off to talk | on trial |
| 2027-01-02 | **A bar at the top of the screen**: time, date and speed of time on the left, the place with its people, docks and the music in the middle, all switches and the frames per second on the right. Dark glass like the texts of the ships, blue is what is on | Ticket #26, after a picture that the user likes. The line at the bottom had become too long | decided |
| 2027-01-02 | **What is in the bar can be clicked**: the four speeds of time, and every switch, the same as its key | One sees what there is, and does not have to know the keys | decided |
| 2027-01-02 | **The game begins on Tuesday, 1 January 2357 at 8:00**, in our calendar. The clock follows the speed of time | The year is an axiom, the day is a guess | decided |
| 2027-01-02 | **The place is the station that is nearest to what the camera looks at**, with the distance when it is more than 1 km | One looks at a place, also without a ship | decided |
| 2027-01-02 | **A ship asks to leave as soon as the last container is on board and its tanks are full**, while the tugs still fly home. The arm waits for them | The user: saves time. The talk needs about as long as the last tugs | decided |
| 2027-01-02 | **A small moving wave beside the name of every ship whose radio is in use**, on the map above the ship. It shows how loud the voice is, not the sound wave itself: blue for the ship, orange for the station, a flat grey line while one waits for the answer. Not for music and noises | The user: one wants to see who talks, and choose this ship | decided |
| 2027-01-02 | **Key O shows all keys on a keyboard**, coloured by what they are for, and a pressed key gets a frame. Time stands still while one reads them. Keys without a use are empty | Ticket #14, like in the older game. Another country has other letters there, so nothing is written on them | decided |
| 2027-01-02 | **The settings of the picture are at the left edge**, behind Tab | One sees at once what they change | decided |
| 2027-01-02 | **The game starts on the full screen**, or in a window that one chooses on the page of the picture. Full screen is a window without a frame in the resolution of the screen; fewer points are the setting Sharpness | The user wants full screen and a choice. Without changing the mode of the screen, other programs stay one key away and texts stay sharp | decided |
| 2027-01-02 | **Esc shows a button that exits the game**, on both pages, without asking again | Nothing is lost yet; when games can be saved, it must ask | decided |
| 2027-01-02 | **The first start measures the graphics card and chooses the settings**: the best ones that should reach about 60 frames per second also close to a bridge. Once, then it is the choice of the player | The release runs on computers that we do not know | on trial |
| 2027-01-02 | **The icon is the front of the hauler's bridge** on orange, the colour of the ships' names | The user wants the hauler; a whole ship is only a line when it is small, its bridge looks like a face. On dark blue it was barely visible in the bar of Windows. Only for now: a good icon takes time and ideas, a screenshot usually looks bad | on trial |
| 2027-01-02 | **One choice for all settings, and behind "advanced" every one alone.** The page has a big number of frames per second, red below 40, orange below 60, then green, and says how long graphics card and processor need, and which one limits. Time goes on there | The user: other computers give other results, and one wants to see every change live. In a game that stands still the number would be too good. So one can see what helps on the own one | decided |
| 2027-01-02 | **Low shadows do not switch off the dust**, as the engine would | The dust makes the place, and it has a key of its own | decided |
| 2027-01-02 | **Every setting of the picture changes something that one can see.** The levels of the engine for effects, glow and textures did nothing visible here, so they became switches of our own: light cones of searchlights, glow and stars, light of hot things (jets, radiators) on what is near; textures really get coarser | The user tried them and saw no difference | decided |
| 2027-01-02 | **Reflections are calculated with rays, and the light where a ray hits too.** Nothing is painted on the glass of a bridge. Without this light there is a blurry, cheaper option | The user: blurry, like old school reflections. Now one recognises the tank and the beams of the dock in it | on trial |
| 2027-01-02 | **The glass of a bridge is more a mirror than a window, and really mirrors the station.** Every pane is flat and mirrors exactly what a flat pane would | The user wants many reflections there. Tried and removed: flat panes that mirror as if they were bent, they showed wrong things and moved wrong. If it is not enough, the glass itself must be curved | on trial |
| 2027-01-02 | **Jets are always drawn**, also with the fastest picture | Every movement has a drive that explains it | decided |
| 2027-01-02 | **A sentence on the radio is joined from parts of two or more words, each spoken alone**, and a number is a part of its own. Little pause after a comma, more after a full stop | The user: single words sound bad, and the timing is the difficult part. Names and numbers change when traders fly everywhere | on trial |
| 2027-01-02 | **Every speaker has only one mood for now**, and a hesitation ("Ehm, let me see.") now and then before a number | The user: a sentence that one knows sounds strange in another mood. This replaces the several moods of 2027-01-01 for the joined sentences | on trial |
| 2027-01-02 | **Every station has its own ten channels**: Lantern 11 and 12, Halden 21 to 24, Meridian 31 to 40 | No two lanes may share one | on trial |
| 2027-01-02 | **The radio sounds more like a walkie-talkie**: 550 to 2400 Hz and pushed too hard, made by the game (`FMusic::ThroughRadio`, `mercator.Radio` 0 to 2) and not in the recordings | The user wants more distortion. In the game it can be changed without recording anything again | on trial |
| 2027-01-02 | **A station clicks before it speaks, has noise behind its voice, and hisses when it goes off.** The own ship has none of that | One hears who talks without looking. The station is far away, the own crew is not. The first noise was a bit too strong, half of it could hardly be heard, so now it is between them, and the voice of a station is narrower and more broken than that of the own ship | on trial |
| 2027-01-02 | **Calm voices are full and clear, never quiet**, and a take that whispers is not used | The captain whispered in some sentences | on trial |
| 2027-01-02 | **Key C opens an encyclopedia of all components**: the list on the left, the real 3D model in the middle, and what it is, needs, provides and where it is used on the right. Time stands still | Ticket #39. The numbers are counted in the ships and stations that the factory builds, so they are always true | on trial |
| 2027-01-02 | **In the encyclopedia one turns the thing, not oneself**: its lamps hang on the camera, the background is black, and a person of 1.8 m stands beside it. It turns slowly until somebody touches it | No side is ever dark, and a sense of size matters most | on trial |
| 2027-01-02 | **Components that no ship and no station has yet are grey in the encyclopedia**, and it says so | What you see is true | on trial |
