# The components of ships and stations

It follows from [AXIOMS.md](AXIOMS.md). **Decided:** one container size; a main drive made of several equal engines, with which the ship turns
around to brake; fusion heats water for this drive; living parts of a station turn to give weight; ships have everything that a crew needs for weeks.
Everything else, and every number, is **proposed**.
What they are made of and what it costs to build them is in [docs/resources.md](docs/resources.md).

## One grid

There is one container size, about three people high: a cube of 5.5 m. It is the measure for everything else. Two decks for people fit into its
height. Components should fit into this grid. Then a spare part travels as normal cargo, fits every ship and station, and can be changed at every
dock. Large things consist of several equal components: a bigger ship has more engines, not a bigger engine.

## How a hauler flies

1. **Leave.** An arm of the station lets the ship go. Only thrusters burn. After 1 km the ship is out of the traffic, after 10 km the drive may start.
2. **Speed up** with the main drive. To the next station, 10,000 km away, this takes almost 2 hours and reaches 1.5 km/s.
3. **Turn around** halfway with the thrusters.
4. **Brake** with the same drive, for almost 2 hours. The ship is a little lighter now.
5. **Drift** only on very long journeys: full tanks are enough for 10 km/s, then the drive is off and everything floats.
6. **Arrive.** The drive stops 10 km before the station, the thrusters do the rest.

**Why not start the drive after 1 km?** The jet of a hauler carries 12 GW. At 1 km it would still hit with about 120 kW/m², 90 times the sunlight at Earth.
Radiation also goes to the sides: next to the jet, a person without protection would get a deadly dose within minutes. At 10 km both are 100
times weaker. The ship also never points the jet at a station, and people go inside while a drive starts.
*Open:* in the level Yard the drive already burns 1 km beyond the station, because nobody could see it at 10 km.

| A hauler with 20 containers | Full | Empty |
|---|---|---|
| Ship without propellant | 910 t | 910 t |
| Cargo, 50 t in every container | 1000 t | 0 |
| Water for the drive | 940 t | 450 t |
| Acceleration | 0.017 to 0.026 g | 0.036 to 0.054 g |
| 10,000 km, to the next station | 4 hours | 3 hours |
| 190,000 km, from edge to edge of the group | 16 hours | 12 hours |
| 270,000 km, from corner to corner | 20 hours | 15 hours |
| 1 million km, a journey with full tanks | 1.7 days | 1.5 days |

*Decided 2027-01-02, not built yet:* today the tanks are made for 1 million km. They will be enough for one way from corner to corner of the group, that is six tanks instead of eight. This is done
together with the places of the stations (ticket 25). To the next station a loaded hauler needs only 124 t, see [docs/resources.md](docs/resources.md).

Assumed: 12 engines with 1 GW each in the jet, exhaust speed 50 km/s, 1 % of the power stays as heat, 0.1 % leaves as hard radiation, radiators at 1500 K.

**Water is the propellant.** It comes from the ice of dark asteroids. The same tanks supply the drive, the air and the crew, and protect
against radiation. Four people need about 1.2 t of it in 30 days, even without recycling: nothing, compared with the drive.

## How the main drive works

*Decided:* the main drive is a **fusion drive with water as propellant**. The numbers are still proposed. The energy comes from deuterium, the push comes from the water.

1. **Energy.** Deuterium atoms fuse in the engine.
2. **Propellant.** The fusion heats water to a plasma of very roughly 100,000 °C. No wall survives that, so magnetic fields hold and guide it.
3. **Push.** The ship throws the plasma backwards and is pushed forwards.

| | One engine | A hauler with 12 |
|---|---|---|
| Power of the jet | 1 GW | 12 GW |
| Push: 2 x power / exhaust speed | 40 kN | 480 kN |
| Water: push / exhaust speed | 0.8 kg/s | 9.6 kg/s |
| Waste heat, 1 % of the power | 10 MW | 120 MW |
| Radiator area at 1500 K, both sides glow | 17 m² | 210 m², it has 12 radiators with 30 m² each |

A full hauler starts with 0.17 m/s² and reaches 0.25 m/s² when its water is used up. All its water burns for 27 hours and changes its speed by 20 km/s:
10 to speed up, 10 to brake. The energy for that is in 3.4 kg of deuterium, if all of it fuses.

**Why the push is weak.** With the same power, a faster exhaust saves water but pushes less. At 50 km/s a ship speeds up slowly, but it can burn for many hours.

**Thrusters are different.** They burn hydrogen and oxygen, which leave at 3 km/s. One thruster pushes with 100 kN, more than a main engine, but
uses 33 kg/s. That is good for docking and much too thirsty for traveling.

**Where we are optimistic.** The formulas are real, the engine is not: nobody can build one this small and strong today.
- **Radiation.** We assume that 0.1 % of the power leaves as hard radiation. In real deuterium fusion more than a third of the energy goes into fast neutrons.
  The water around the reaction would have to catch almost all of them.
- **Waste heat.** 1 % is very little. With 10 % the radiators would have to be ten times larger.

The game flies with the same push and exhaust speeds: `ThrustPerEngine` in `Factory.h`, `MainExhaust` and `ThrusterForce` in `Flight.h`.
*Open:* it counts the water of the main drive, but not yet the gas of the thrusters.

## How ships dock at a station that turns

A ship cannot simply dock at a turning ring: the rim moves with about 30 m/s. So a station has a part that turns and a part that stands still.

```
            ship  | ship  |                 ||  ||
             |    |  |    |                 ||  ||
     mines ==+=======+=======================  = =   spine, seen from above; the asteroid is deep below
             |    |  |    |                 ||  ||
            ship  | ship  |                 ||  ||
     industry,     piers with       gap     rings that turn
     energy        containers
```

- **The spine stands still.** It is a long beam in the axis of the ring. It is not fixed to anything.
- **The asteroid is far below** (*decided*), about 2 km large, its highest point 450 m under the spine. The station goes around it once in about five hours, so nobody sees it move.
  The gravity of the asteroid is 20,000 times weaker than on Earth. Small craft will bring ice and ore up to the mines at the end of the spine (*open*, they do not exist yet).
- **Docks sit left and right of the spine** (*decided*), so that everything is visible from above. A ship lies at right angles to the spine, the nose at the
  station and the drive away from it. Beside every ship is a pier with a rail, a crane and containers. More berths make the spine longer.
- **The rings stand at the far end** (*decided*), behind a gap of 0.8 times their radius. So the wheel never hides a dock in the normal view from above.
- **Berthing.** The ship stops about 50 m before its berth, and an arm of the station pulls it in, and pushes it out later. No thruster burns close to the dock. In the level
  Yard it is 30 m, because the piers are short. The arm holds the ship at its **grapple fixture** (56), one on each side behind the nose; its carriage runs along the pier.
  It does not stop the ship: it lets go or takes it while the ship moves with up to 2 m/s, so no momentum is wasted.
- **Cargo tugs** (59) carry the containers between ship and pier (*on trial*). A tug holds the lid of a container. It obeys Newton's laws, only its jets change its speed and spin (`Tug.h`):
  - It weighs 3 t and has 3.6 t of hydrogen and oxygen; a container weighs 50 t. 16 small thrusters of 18 kN sit at its four corners, beside the container, so it can push to all sides and turn while it carries one.
  - A container is pushed off by its clamp with 1.2 m/s and drifts out of its row, then the jets start. It drifts into the other row in the same way and the clamp there catches it. So no jet blows at the neighbours.
  - With a container it speeds up with 0.42 m/s² to at most 5 m/s. One container takes about 45 seconds and 600 kg of gas. Full tanks are enough for four containers (wish of the user); with less than 1 t it flies home for more.
  - Before a tug starts it looks where all other tugs will be, and waits or takes the other way if one would come too near.
  - *Open:* the clamps push the station and the ship a little, that is not counted. Crane and rail do not move yet.
- **Cargo stays weightless.** Containers are heavy to push but need no lifting. They travel on rails along the spine and are always locked.
- **The ring turns around the spine** on a magnetic bearing. The rings give half of the weight of Earth (*decided*), so they turn slowly: with a
  radius of 208 m one turn takes 41 seconds, with 164 m 36 seconds.
- **People change in the hub.** A transfer cabin starts to turn with the ring, then a lift goes down a spoke. Weight grows on the way.
- **A bigger station has more rings, not bigger ones** (*decided*: ships and stations are built from the same components, so a station must not be many times bigger
  than a ship). There are two sizes: 164 m radius for an outpost, 208 m for all others.
  They are made of up to 172 and 220 straight blocks with a thin connector between them, see [DESIGN.md](DESIGN.md). At most nine tenths of a ring are filled, so a station can grow.
- **Rings are always in balance.** The arcs lie on opposite sides. The heaviest rooms are placed first, always in the lightest arc. The rest is
  done with water, see [Balance and place](#balance-and-place).
- **Windows are in the side walls** (*decided*), because down is outwards. Every home has two bands of them, over its whole width; greenhouses are of glass and have lamps. Two rings are 100 m apart, so whoever looks
  out sees the other ring as a distant row of lights.
- **Neighbouring rings turn against each other.** Then the station does not start to turn itself when a ring speeds up or brakes.

## Numbers and categories

*Decided:* every component has a `number` in `Data/components.json`. It never changes and is never used again; a new component gets the next one.

*Decided:* first only the components of category A are designed and built. The others stay in the code and wait.

| Category | Rule | Components |
|---|---|---|
| **A** | what we design and build first | all others, antenna, position lamp |
| **B** | not needed, but probably important soon | power distributor, pump, sickbay, shelter, workshop and spare parts, airlock with suits, rescue capsule, water splitter, air cleaner, water recycler, heating and cooling, fire protection, computer, sensors, container clamp, mine (it will be on the asteroid, not in the station), ice melter, crane, transfer cabin, cargo rail |
| **C** | not known when it becomes important | repair robot, school, shop, meeting room |

`category` in `Data/components.json` says it for every component, and `build` in the same file which categories the factory uses: `A` now, `ABC` for everything.
The factory test checks both, so the waiting components still work when they come back. A line that only waiting components give, like air now, is not missed.

## Small components

A small machine is an eighth of a block, so up to eight of them share the space of one block. **They are not a fixed group:** the factory fills a block with
whatever is needed, two pumps and three batteries for example.

*Decided:* they can connect on all six sides, and show a link only where a neighbour is. In `Data/components.json` they have `"joins": true`: every line that reaches one of them reaches all that touch it.
The factory test tries all six sides.

They are: pump, battery, power distributor, water splitter, air cleaner, water recycler, heating and cooling, fire protection, computer. All of them except the battery wait (B) for now.
Sensors and the repair robot are as small, but they stand outside and alone.

## The factory

`Factory.h` builds ships and stations from the components. A design in `Data/designs.json` only says what something must be able to do: 20 containers and
4 people, or 1200 people who grow all of their food. The factory works in steps:

1. **Bill:** which components does that need? More cargo needs more engines, they need more water, that needs more tanks, and so on until it fits.
   People need the same components on a ship and on a station, both use the same list.
2. **Arrangement:** rules put slice after slice along the axis. Places come in opposite pairs, so a ship stays in balance.
   *Decided:* containers sit around the beam, so that the drive pushes through the centre of mass.
3. **Check:** nothing is inside of something else, everything touches something, nothing necessary is missing, drive and rings are in balance.
4. **Drawing:** every component has its shape, see [DESIGN.md](DESIGN.md). Beams, passages, rooms and the shield look at their neighbours first
   (`FAssembly::Pieces`): `look` in `Data/components.json` says by which rules, `walk` where people can go.

`Data/components.json` has size, mass and colour of every component. The level `Yard` shows the results.

The idea to write rules instead of finished models comes from shape grammars, for example Crumley's thesis with a grammar for space stations (University
of Cape Town), and Krecklau and Kobbelt, Procedural Modeling of Interconnected Structures (Eurographics 2011). Ours is simpler: plain code, no language of its own.

## Lines

*Decided:* a beam does not only carry, it is also the plumbing. Power, water, air, fuel, gas for the thrusters and cooling run through the beams, and in
the living parts through passages and spokes.

- **Every component that needs something touches a beam, a passage or a spoke.** Small machines in the space of one container share one connection.
- **A few components pass a line on:** a radiator cooling to the next radiator, a solar panel, a cargo rail, a crane and a thruster block power.
- **Thick parts have side beams.** The spine of larger stations and their spokes are bundles of three of the same beams that ships have.
- **People have a way of their own:** from every docking port passages lead through the middle of the spine to the rings. The test walks it and
  finds every step where two passages do not meet exactly.
- **The beam goes through the radiation shield** to the engines. The reactors sit beside it, always two, so that they balance each other.
- **Rings have two streets on each floor.** Around a spoke are two floors of homes: they lie outside of the streets and keep their window. The farms at both ends have one floor,
  with greenhouses on both sides of each street.
- **Only power gets over the ring bearing** (*decided*), through sliding contacts. No seal that turns for years holds water, gas, cooling or air. So every ring
  has its own water, air, gas and radiators, and the still part has its own too. The factory test follows each line in each of them alone.
- **The outer rim is the plumbing of a ring:** all lines run through the ring floor, and all tanks hang on it.

`Data/components.json` says what every component `needs`, `gives` and `leads`. The factory test follows every line and finds each component that is not
connected. In the level `Yard` the key L shows one line after the other: bright where it comes from, red where it is missing.
*Not yet:* a line that breaks in the running game, and how much flows through it.

## Energy

*Decided:* ships and stations have solar panels and batteries. The numbers are in `Factory.h`, the test checks them.

- **Reactors do the work.** The sun has only a fifth of its strength at Earth here, so a panel of 30 m2 gives about 2 kW. A town needs 14 MW: that would be 7000 panels.
- **Solar panels keep everybody alive** when all reactors are off: 200 W for each person, for air, water, a little light and heat, and the radio. That is one panel for
  10 people. A ship has two wings of them before its cargo, far from the hot radiators. On a station they are between shield and radiators, far from the jets of the ships.
- **Batteries behind the shield** do the same for three days without sun, or run everything for an hour, until another reactor has started.
- **Batteries on the rim of every ring** give a normal life for a day, without the lamps over the plants, because the bearing is the only way for power into a ring.

| | Reactors | Sun | Batteries |
|---|---|---|---|
| Hauler | 10 MW | 16 kW | 10 MWh |
| Outpost, 150 people | 10 MW | 32 kW | 20 MWh |
| Town, 1200 people | 20 MW | 240 kW | 80 MWh |
| City, 4500 people | 40 MW | 900 kW | 305 MWh |

*Decided:* a battery has 5 t and 2.5 MWh, half a kWh for every kg, about twice as good as today. Cells fill only a part of the cube, the rest is cooling, walls against fire and casing.
It is a small component, so that ships stay light and stations show groups of them.

*Not yet:* energy that flows and runs out in the game, and wings that turn to the sun.

## Balance and place

*Decided:* a ring that is not in balance shakes the station, so it has sensors, pumps and thrusters. The rules are in `RingKeeper.h`.

1. **Sensors** measure how far the centre of mass is beside the axis, and on which side.
2. **Tanks:** people use water always from the tank where it helps the balance most. The tanks are 85 % full, so there is space to pump.
3. **Pumps** start at 2 cm and move 0.2 t a second from the heavy side to the light one.
4. **Thrusters** at the end of every spoke brake the ring when it is more than 0.5 m off. When the pumps have repaired the balance, the thrusters start it again.
   A full stop takes about 35 minutes in a big ring and 8 in an outpost, with half of the gas.

The same thrusters hold the station at its place. Each arm that pushes a ship away pushes the station the other way, and the asteroid pulls a little unevenly. From 5 mm
a second on, the thrusters stop the drift; as they turn with the ring, each bell burns only while it points the right way.
A thruster stands on a **mast** (57), so that its jets pass below the tanks. The test checks that no jet hits a part of its ring.

Key B in the level `Yard` breaks a water tank of the chosen station: it loses 2 t a second, and one can watch all of this. The text of the station tells what happens.
*Not yet:* the station does not visibly move while it drifts, people and goods that move do not disturb the balance yet, and nobody brings new gas.

## Stores and products

Every station makes something for sale (`makes` in `Data/designs.json`), and its stores follow from that and from the number of its people. One container holds 45 t.

| Store | Rule | Where |
|---|---|---|
| Food | *decided:* 90 days, about one harvest, at 2 kg a day: 1 container for 250 people | rim |
| Medicine, media, electronics, machines, plastics | 90 days of what is not made here, see `people` in `Data/goods.json`; together about 1 container for 110 people | rim |
| Ore | 1 container for each refinery | racks |
| Material for the products | 1 container for each factory, `from` in `Data/goods.json` | racks |
| Goods for sale | a full hauler, 20 containers, for each berth | piers |
| Water | 1 tank for 50 people, and 8 for each berth, enough to fill a hauler | people: rim; ships: racks |
| Air | oxygen for 90 days: 1 air tank for 200 people, and 2 for docks and bridge | rim; spine |
| Gas for the thrusters | enough to stop a ring once and to start it again, about 2 % of its weight | rim, around the end of each spoke |

- **What people need hangs on the outer rim of the rings** (*decided*), because it cannot get over the bearing. It is the same on both sides of every spoke and in
  every arc, and it is used up evenly, so the ring stays in balance.
- **What industry and ships need hangs in racks below the spine**: ore, material for the factories, water for the ships. Refineries, factories and docks do not turn either.
  The racks are built like the cargo part of a ship: a beam with containers on four sides.
- *Open:* how a container or fresh water gets from the docks to the rim. The user leans towards something like the container tugs; to be designed later.
- **A quarter of the places in the racks is free** for deliveries. The spine is as long as the racks need: space costs nothing out here.
- **Nothing is decoration.** Every container has a content, and later the racks show how the economy goes: a famine begins with empty food racks.
- **Factories** carry the colour of their product. A station that sells only food or water has two small ones for its own spare parts.

*Not yet:* how fast a factory works, and so whether 20 containers at a berth fit to how often a ship comes. The economy has to answer that.

## Light

The neighbourhood is in the inner part of the belt, 2.2 times as far from the sun as Earth (*proposed*).

| | Distance | Sunlight | Compared with Earth |
|---|---|---|---|
| Earth | 1 AU | 1361 W/m² | 100 % |
| Inner belt, our place | 2.2 AU | 281 W/m² | 21 % |
| Middle of the belt | 2.7 AU | 187 W/m² | 14 % |
| Outer belt | 3.2 AU | 133 W/m² | 10 % |

There is no other light: nothing scatters it, so a side without sun is black unless a lamp or a sunlit wall shines on it. That is why stations have flood lights.
In the level `Yard` the sun has 21 % of its strength at Earth, with the same camera, and there is no light from the sky.

One thing is not true to life: 21 % is still about fifty times brighter than a lit room, so beside a sunlit wall a real home window would look almost dark. Ours
are much brighter, because they are beautiful. Greenhouses are of glass, but lamps give most of their light.

## The components

"Damaged" fails now and then, "broken" fails completely. S: ship, T: station.

### Drive and movement

| Component | Function | Where | Damaged | Broken |
|---|---|---|---|---|
| **Drive engine** | pushes the ship between stations | S, 1 to many | goes out during a burn | the others burn longer; with none left the ship needs rescue |
| **Fuel tank** | stores deuterium for drive and reactor, a few kilograms; ²H is painted on top | S T | loses fuel | its engines stay off |
| **Water tank** | propellant, drink, air, radiation protection | S T | a trail of ice | its water is lost |
| **Pump** | moves water, fuel and coolant | S T | flow stutters | what hangs on it stops, unless there is a second one |
| **Thruster block** | five thrusters: turn and dock. Two at the nose, two at the engines, always left and right, as far from the middle as possible. A heavy ship has eight, a cross of four at each end | S T | one flame stutters | the other blocks take over, slowly |
| **Air tank** (58) | oxygen and nitrogen for the rings, and for docks and bridge; O₂ is painted on top | T | loses air | the ring lives from what is in the rooms |
| **Thruster mast** (57) | holds a thruster below the rim of a ring, away from the tanks | T | one flame stutters | this spoke cannot help to brake |
| **Gas bottles** | hydrogen (three bottles, H₂) and oxygen (one, O₂) for thrusters | S T | lose gas | less reserve for docking |

### Energy and heat

| Component | Function | Where | Damaged | Broken |
|---|---|---|---|---|
| **Reactor** | makes electricity | S T | lamps flicker | only batteries are left |
| **Solar panel** | the reserve when all reactors are off, at 21 % of the light at Earth: 2 kW | S T | less power | none from it |
| **Battery** | bridges a failure of the reactor, the sun or the ring bearing: 2.5 MWh | S T | lasts shorter | no reserve |
| **Power distributor** | brings electricity to every component | S T | parts of the ship go dark for moments | its part stays dark |
| **Radiator** | gives heat to space, glows when hot | S T | leaks, less drive power | drive off, reactor on minimum |
| **Radiation shield** | protects the crew from drive and reactor | S T | less drive power | drive stays off |
| **Shield rods** | hold the shield away from everything | S T | the shield shakes, less drive power | drive stays off |

### Crew

| Component | Function | Where | Damaged | Broken |
|---|---|---|---|---|
| **Bridge** | the crew steers here. On a station it is the control tower at the docks | S T | wrong displays | steer from the quarters, slowly |
| **Quarters** | sleep, wash, private space: two decks of 30 m². In a ship one deck for each of the crew, on a station and for passengers four people in a block | S T | crew gets tired | crew sleeps elsewhere, makes mistakes |
| **Galley and food store** | food for the trip and 30 days more | S T | food spoils | emergency rations |
| **Water splitter** | makes oxygen to breathe and gas for the bottles | S T | bottles fill slowly | reserves only |
| **Air cleaner** | removes carbon dioxide, moves the air | S T | headaches, tired crew | suits, or hours to repair it |
| **Water recycler** | cleans used water | S T | water tastes bad | fresh water from the tank |
| **Heating and cooling** | keeps the cabin at 20 °C | S T | too cold or too warm | crew moves to another part |
| **Shelter** | behind water, against solar storms | S T | less protection | dangerous during a storm |
| **Sickbay** | treats injuries | S T | fewer treatments | needs help from outside |
| **Airlock with suits** | way out, for repairs | S T | slow | nobody can go out there |
| **Workshop and spare parts** | repairs other components | S T | repairs take longer | only parts can be swapped |
| **Fire protection** | finds and stops fire | S T | false alarms | fire spreads |
| **Rescue capsule** | keeps the crew alive until help comes | S T | shorter time | none |

### Structure, cargo, control

| Component | Function | Where | Damaged | Broken |
|---|---|---|---|---|
| **Beam** | carries everything, all lines run through it | S T | one line leaks: everything behind it lacks water, for example | nothing behind it works |
| **Tank container** | holds water or gas under high pressure, as large as a container | S T | leaks slowly | its content is lost |
| **Container clamp** | holds one container | S T | opens late | the container is stuck |
| **Docking port** | holds ship and station together, people and pipes go through | S T | several attempts | use another berth |
| **Grapple fixture** | a pin on each side of a ship, there the arm of a station holds it | S | the arm needs several attempts | dock with the other side, or with weak thrusters |
| **Computer** | navigates, controls the others | S T | restarts | steer by hand, no main drive |
| **Antenna** | prices, news, emergency calls | S T | old prices | nobody hears the ship |
| **Sensors** | see distance, speed, obstacles | S T | docking takes longer | docking only with help |
| **Position lamps** | others see the ship and which way it points: red left, green right, white in the middle | S T | blink | hard to see, waits for a free way |
| **Flood light** | light for docks and spine | T | flickers | that place is dark |
| **Searchlight** (61) | two at the nose light the port when a ship docks or leaves; its head turns 12 degrees in a second (`Searchlight.h`). Cargo tugs have two small ones | S | flickers | docks with the light of the station |
| **Repair robot** | works outside without a person | S T | slow | somebody has to go out |

### Only on stations

| Component | Function | Damaged | Broken |
|---|---|---|---|
| **Ring segment** | homes, schools, shops, with weight | leaks, is evacuated | closed off from the others |
| **Ring connector** | joins two straight parts: pressure doors and lines | doors close slowly | the part behind it is cut off |
| **Free room** | space for more people | - | - |
| **Balance tank** | half empty water tank on the rim, for the first pumping | ring shakes a little | ring has to turn slower |
| **Ring bearing** | carries the turning ring without touching it | ring vibrates, turns slower | ring has to stop, everybody floats |
| **Spoke with lift** | connects ring and hub | long queues | use another spoke |
| **Transfer cabin** | from the still part to the turning one | long queues | use another cabin |
| **Cargo tug** (59) | carries one container between ship and pier, see Berthing | T | one flame stutters, it flies slower | the other tugs do its work |
| **Tug dock** (60) | a tug rests here, gets gas and power, and is pushed off | T | fills slowly | its tug needs another dock |
| **Berthing arm** | pulls ships in and lets them go | slow | that berth is closed |
| **Cargo rail and crane** | moves containers | loads slowly | that dock stands still |
| **Greenhouse** | grows food | smaller harvest | famine if no ship comes |
| **Mine, ice melter** | takes ice and ore from the asteroid | produces less | raw material must be bought |
| **Refinery, factory** | makes the goods of the station | produces less | nothing to sell |

## Open

- The hydraulic legs of the hauler: without weight they catch nothing. To be decided after the stations.
- Do components wear with use, with age, or both? How long does a repair take?
- How many people are the crew of a hauler? The numbers above assume four.
- How many berths does a station need? The economy will tell.
