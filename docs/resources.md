# What everything is made of

Ticket 27. This document answers three questions: what is in the rocks of the belt, what do ships and stations need to be **built** and to **run**, and how fast
can people build more of them. It is the base for the economy, but it has no prices and no trade.

**Everything here is proposed.** The tables are calculated from `Data/resources.json`; change the numbers there and run `python Tools/resources.py write`.
The tool also checks that no mass comes from nowhere and that nothing is better than physics allows. `python Tools/resources.py show drive_engine` takes one thing apart.

Agreed so far: the belt makes everything itself and gets nothing from Earth. Technology is today's best, improved at most halfway to the limit of physics;
only fusion is a bigger step. Machines do the heavy work, people run, repair and decide. Components wear out.

## The chain

**Rock → basic materials → parts → components → ships and stations.** A real drive engine has perhaps 10,000 pieces. We do not count screws: we use 21 kinds of
essential parts, and every one leads back to a few basic materials and to rock. **The game itself needs far less detail, see [chapter 9](#9-what-the-game-could-trade).**

The drive engine as an example. Dotted is what it needs to run, and very small amounts are left out. [components](components/README.md) has such a graph for every component.

<!-- table graph -->
```mermaid
flowchart LR
  it{{"Drive engine"}}
  p_magnet("Magnet coil")
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_magnet
  superconductor["Superconductor"]
  dark(["Dark rock"])
  dark --> superconductor
  superconductor --> p_magnet
  p_magnet -- "8,000 kg" --> it
  p_shield("Neutron shield")
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_shield
  steel --> p_shield
  p_shield -- "2,800 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "2,400 kg" --> it
  p_hot_wall("Hot wall")
  ceramics["Ceramics"]
  silicon["Silicon"]
  dark --> silicon
  silicon --> ceramics
  carbon --> ceramics
  ceramics --> p_hot_wall
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_hot_wall
  carbon --> p_hot_wall
  p_hot_wall -- "2,400 kg" --> it
  p_converter("Power converter")
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_converter
  steel --> p_converter
  plastics --> p_converter
  p_converter -- "1,600 kg" --> it
  p_cooler("Heat exchanger")
  nickel_alloy --> p_cooler
  steel --> p_cooler
  p_cooler -- "1,000 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "800 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium --> p_motor
  nickel_alloy --> p_motor
  p_motor -- "600 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "200 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "200 kg" --> it
  run_power[/"Power"/] -.-> it
  run_water[/"Water"/] -.-> it
  run_fuel[/"Deuterium"/] -.-> it
  run_cooling[/"Cooling"/] -.-> it
```
<!-- end -->

## 1. What is in the belt

Two thirds of the belt is dark rock. The numbers leave out the four largest asteroids, Ceres, Vesta, Pallas and Hygiea, which are more than half of everything.
Asteroids of type M are counted as metal, although not all of them are.

<!-- table belt -->
| Rock | Of the mass of the belt | Types of asteroids | Like these samples | Water | Iron | Magnesium | Silicon | Carbon | Aluminium | Nickel |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Dark rock | 69 % | C B P D | CI and CM meteorites, the asteroids Ryugu and Bennu | 10 % | 18 % | 9.54 % | 10.7 % | 3.5 % | 0.87 % | 1.1 % |
| Stony rock | 23 % | S K L A | ordinary chondrites (group H) | - | 27.5 % | 14 % | 17.1 % | 0.1 % | 1.13 % | 1.7 % |
| Metal rock | 7 % | M | iron meteorites (group IIIAB) | - | 90 % | - | - | 0.01 % | - | 8.5 % |
<!-- end -->

**The rare ones decide.** So much is in one tonne:

<!-- table elements -->
| In 1 t of rock | Dark rock | Stony rock | Metal rock |
| --- | --- | --- | --- |
| sulfur | 51.4 kg | 20 kg | 7 kg |
| calcium | 9.22 kg | 12.5 kg | - |
| sodium | 5.05 kg | 6 kg | - |
| chromium | 2.6 kg | 3.5 kg | 50 g |
| nitrogen | 1 kg | 50 g | - |
| phosphorus | 979 g | 1 kg | 2 kg |
| potassium | 560 g | 800 g | - |
| titanium | 450 g | 600 g | - |
| zinc | 324 g | 50 g | - |
| chlorine | 698 g | - | - |
| copper | 131 g | 90 g | 150 g |
| gallium | 9.71 g | 6 g | 19 g |
| barium | 2.34 g | 4 g | - |
| yttrium | 1.57 g | 2 g | - |
| lithium | 1.47 g | 1.7 g | - |
| platinum | 0.944 g | 1.5 g | 5 g |
| boron | 0.775 g | 0.4 g | - |
<!-- end -->

What follows from that:

- **Dark rock has everything.** Water, carbon, nitrogen and all metals. Its iron is rust and stone, so steel from it costs six times more energy.
- **Metal rock is ready steel,** and has almost nothing else: no water, no carbon, no light metals.
- **Stony rock** has light metals and sand, but hardly any water, carbon or nitrogen.
- **Magnesium instead of aluminium.** Dark rock has eleven times more of it. Frames are made of magnesium.
- **Aluminium instead of copper.** A wire of aluminium must be 1.6 times thicker than one of copper, but it is still only half as heavy. Power lines on Earth are made of it for this reason.
  And dark rock has 66 times more of it. On Earth hot water collected copper into ore; here nothing did. Copper stays where there is no space: in chips and small coils.
- **Sodium instead of lithium.** Sodium is 3,400 times more common. Batteries are made of sodium and sulfur. They reach our 0.5 kWh for 1 kg only if they use
  four fifths of what is possible in theory, which is optimistic.
- **No boron.** It would protect best against neutrons, but 2 % of it in the shields of one hauler would need 15 million tonnes of rock.

## 2. Basic materials

Sure: **M** measured, **P** calculated from physics, **E** estimated by us. Energy is electricity and heat together.

<!-- table materials -->
| Material | How it is made | For | kWh for 1 kg: today | limit of physics | **in the game** | Sure |
| --- | --- | --- | --- | --- | --- | --- |
| **Water** | baked out of dark rock at about 600 °C and frozen out again | propellant, drink, air, plants, protection against radiation | ? | 0.7 | **1.5** | P |
| **Deuterium** | separated from ordinary water, 20 g are in a tonne. The water is used for the drive afterwards | fuel of drive and reactor | ? | ? | **30,000** | E |
| **Oxygen** | water split by electricity. Energy for the hydrogen is counted there | to breathe, thrusters | 0 | 0 | **0.1** | P |
| **Hydrogen** | water split by electricity | thrusters, plastics, taking oxygen out of ores | 50 | 39.4 | **45** | P |
| **Nitrogen** | driven out of the organic matter in dark rock | most of the air in the rings, plant food | ? | ? | **2** | E |
| **Steel** | melted from metal rock, which is already iron with nickel. From dark or stony rock the oxygen has to go first: 3 kWh | everything that has to be strong and may be heavy | 0.63 | 0.37 | **0.5** | M |
| **Heat-proof alloy** | nickel, chromium and iron | what gets hot: pipes of coolant, turbines | ? | ? | **5** | E |
| **Magnesium alloy** | electricity in molten salt | light frames and furniture, instead of aluminium | 13.3 | 6.9 | **10** | M |
| **Aluminium** | electricity in molten salt; it has to be collected from ordinary rock first | electric wires instead of copper, thin walls | 22.3 | 9.2 | **16** | M |
| **Silicon** | oxygen taken out of sand, then cleaned very well | chips, solar cells, power electronics | 30 | 9 | **20** | E |
| **Glass** | melted from sand, sodium and lime | windows, fibres for insulation and cloth | 1.5 | 0.4 | **1** | P |
| **Ceramics** | silicon carbide, baked from sand and carbon | walls next to the plasma, insulators | ? | ? | **8** | E |
| **Carbon** | the black matter of dark rock, heated without air | graphite, electrodes, hot walls | ? | ? | **2** | E |
| **Carbon fibre** | threads of plastic, burned to carbon | tanks, radiators: very strong and very light | 73 | 13 | **43** | M |
| **Plastics** | carbon and hydrogen joined; from carbon dioxide and water 41 kWh | everything that is soft, tight or insulates, and protection against neutrons | 41 | 12.9 | **27** | M |
| **Copper** | collected from metal and sulfides, very thin in all rocks | only where nothing else works: chips, superconductors | ? | ? | **50** | E |
| **Sodium** | electricity in molten salt | batteries instead of lithium, coolant of hot radiators | 10 | 5 | **8** | P |
| **Sulfur** | driven out of iron sulfide | batteries | ? | ? | **1** | E |
| **Superconductor** | yttrium, barium and copper oxide, a film on a steel tape | the coils of the magnets | ? | ? | **1,000** | E |
| **Platinum metals** | left over when nickel is cleaned | catalyst in water splitters and air cleaners | ? | ? | **2,000** | E |
| **Gallium** | left over when metal is cleaned | lamps and power electronics | ? | ? | **500** | E |
| **Plant food** | salts with nitrogen, phosphorus and potassium | what plants take out of the water; comes back with the waste | ? | ? | **5** | E |
<!-- end -->

**Deuterium is no problem.** The water of the asteroids has about 20 g in a tonne. The water that a ship uses as propellant contains more deuterium than it
burns on the way, even if we get only 60 % of it.

## 3. Parts

Work is what people do; machines do the rest. These hours are our choice, not a measurement: simple things need 10 hours for a tonne, electronics 500.

<!-- table parts -->
| Part | What it is | Made of | kWh for 1 kg | Work for 1 t |
| --- | --- | --- | --- | --- |
| **Frame** | beams, ribs and feet that hold everything | magnesium alloy 60 %, steel 30 %, carbon fibre 6 %, plastics 4 % | 2 | 10 h |
| **Pressure wall** | keeps the air in: skin, ribs, insulation, shield against dust | magnesium alloy 40 %, aluminium 20 %, plastics 20 %, carbon fibre 10 %, glass 10 % | 3 | 30 h |
| **Tank shell** | a thin tight liner, wound with fibre | carbon fibre 45 %, plastics 30 %, aluminium 20 %, steel 5 % | 3 | 20 h |
| **Pipes and valves** | for water, gas and coolant | steel 50 %, aluminium 35 %, plastics 15 % | 3 | 40 h |
| **Motors, pumps, turbines** | everything that turns to move something | steel 60 %, aluminium 25 %, heat-proof alloy 15 % | 5 | 60 h |
| **Moving joints** | gears, bearings, hinges, locks | steel 85 %, heat-proof alloy 10 %, plastics 5 % | 5 | 80 h |
| **Magnet coil** | superconducting tape in a strong steel case, because the coil tries to burst | steel 90 %, aluminium 7.48 %, glass 1.5 %, plastics 1 %, superconductor 0.02 % | 8 | 80 h |
| **Hot wall** | the wall around the plasma, with cooling channels | ceramics 50 %, heat-proof alloy 30 %, carbon 20 % | 15 | 80 h |
| **Neutron shield** | hydrogen slows neutrons down and catches them, steel stops the gamma rays. Boron would catch them better, but is far too rare | plastics 62 %, steel 38 % | 2 | 10 h |
| **Radiator sheet** | black sheet with heat pipes, in which sodium boils and condenses | carbon fibre 40 %, carbon 30 %, heat-proof alloy 20 %, sodium 10 % | 5 | 40 h |
| **Heat exchanger** | gives heat from one liquid to another | heat-proof alloy 60 %, steel 40 % | 6 | 60 h |
| **Power converter** | switches, coils and capacitors that make the right voltage | aluminium 40 %, steel 30 %, plastics 12 %, ceramics 9.9 %, silicon 7 %, copper 1 %, gallium 0.1 % | 10 | 100 h |
| **Cable** | wires with insulation | aluminium 70 %, plastics 30 % | 2 | 10 h |
| **Electronics and sensors** | chips, boards, instruments, screens | plastics 35 %, aluminium 35 %, glass 10 %, silicon 8 %, ceramics 7 %, copper 5 % | 200 | 500 h |
| **Lamp** | light for people, plants and docks | aluminium 51.5 %, glass 25 %, plastics 20 %, silicon 3 %, copper 0.49 %, gallium 0.01 % | 20 | 60 h |
| **Window** | several panes with plastic between them | glass 80 %, plastics 10 %, aluminium 10 % | 3 | 30 h |
| **Solar sheet** | cells behind thin glass | glass 40 %, aluminium 25 %, carbon fibre 15 %, silicon 10 %, plastics 10 % | 15 | 30 h |
| **Battery cell** | sodium and sulfur, divided by ceramic | sodium 36 %, sulfur 25 %, plastics 11 %, aluminium 10 %, ceramics 10 %, carbon 8 % | 10 | 20 h |
| **Interior** | floors, beds, tables, cloth, kitchen, doors | plastics 45 %, magnesium alloy 35 %, glass 15 %, steel 5 % | 3 | 30 h |
| **Filters and membranes** | splits water, cleans air and water | heat-proof alloy 35 %, plastics 30 %, ceramics 20 %, steel 15 %, platinum metals 0.01 % | 20 | 80 h |
| **Plant bed** | troughs, pipes, water and the food in it | water 50 %, plastics 35 %, aluminium 13 %, plant food 2 % | 2 | 10 h |
<!-- end -->

## 4. An example: the drive engine

20 tonnes, and what each part is for:

- the **magnet coils** hold the plasma, because no wall survives it, and guide it out at the back
- the **hot wall** sits around it and takes the heat that escapes
- the **neutron shield** protects the coils and the ship
- the **power converter** feeds the coils and heats the plasma until it burns by itself
- **heat exchanger, pipes and pumps** bring water into the jet and carry waste heat to the radiators

<!-- table engine -->
| Part | Mass | Made of |
| --- | --- | --- |
| **Magnet coil** | 8,000 kg | steel 90 %, aluminium 7.48 %, glass 1.5 %, plastics 1 %, superconductor 0.02 % |
| **Neutron shield** | 2,800 kg | plastics 62 %, steel 38 % |
| **Frame** | 2,400 kg | magnesium alloy 60 %, steel 30 %, carbon fibre 6 %, plastics 4 % |
| **Hot wall** | 2,400 kg | ceramics 50 %, heat-proof alloy 30 %, carbon 20 % |
| **Power converter** | 1,600 kg | aluminium 40 %, steel 30 %, plastics 12 %, ceramics 9.9 %, silicon 7 %, copper 1 %, gallium 0.1 % |
| **Heat exchanger** | 1,000 kg | heat-proof alloy 60 %, steel 40 % |
| **Pipes and valves** | 800 kg | steel 50 %, aluminium 35 %, plastics 15 % |
| **Motors, pumps, turbines** | 600 kg | steel 60 %, aluminium 25 %, heat-proof alloy 15 % |
| **Cable** | 200 kg | aluminium 70 %, plastics 30 % |
| **Electronics and sensors** | 200 kg | plastics 35 %, aluminium 35 %, glass 10 %, silicon 8 %, ceramics 7 %, copper 5 % |

| Basic material | Mass |
| --- | --- |
| Steel | 10,600 kg |
| Plastics | 2,350 kg |
| Aluminium | 1,880 kg |
| Magnesium alloy | 1,440 kg |
| Heat-proof alloy | 1,410 kg |
| Ceramics | 1,370 kg |
| Carbon | 480 kg |
| Carbon fibre | 144 kg |
| Glass | 140 kg |
| Silicon | 128 kg |
| Copper | 26 kg |
| Superconductor | 1.6 kg |
| Gallium | 1.6 kg |
<!-- end -->

How much rock is that? Every tonne of rock gives all its elements at once, so the longest line decides and the others are left over:

<!-- table rock_engine -->
| Needs most of this rock for | Dark rock | Stony rock | Metal rock |
| --- | --- | --- | --- |
| 1. | barium: 564 t | hydrogen (from water): **not there** | aluminium: **not there** |
| 2. | copper: 404 t | carbon: 3,290 t | silicon: **not there** |
| 3. | gallium: 330 t | copper: 588 t | sodium: **not there** |
| 4. | yttrium: 272 t | gallium: 533 t | calcium: **not there** |
| 5. | aluminium: 257 t | barium: 330 t | magnesium: **not there** |
| 6. | nickel: 182 t | nitrogen: 288 t | hydrogen (from water): **not there** |
<!-- end -->

**How good is this engine?** The ARC study of MIT has a reactor of about 500 MW of fusion that weighs 7,190 t. Ours has 1 GW and weighs 20 t. This is our one big step beyond today, and it is a very big one.

## 5. All components

<!-- table components -->
| No. | Component | Mass | Parts | Energy | Work |
| --- | --- | --- | --- | --- | --- |
| 1 | **Beam** | 3 t | frame 72 %, pipes and valves 18 %, cable 10 % | 38.9 MWh | 46.2 h |
| 2 | **Passage** | 4 t | pressure wall 70 %, pipes and valves 12 %, interior 8 %, cable 7 %, lamp 3 % | 78.4 MWh | 123 h |
| 3 | **Spoke with lift** | 5 t | pressure wall 50 %, frame 16 %, motors, pumps, turbines 12 %, pipes and valves 12 %, cable 7 %, electronics and sensors 3 % | 114 MWh | 222 h |
| 4 | **Docking port** | 4 t | pressure wall 45 %, moving joints 38 %, pipes and valves 10 %, cable 4 %, electronics and sensors 3 % | 82 MWh | 253 h |
| 5 | **Container clamp** | 0.5 t | frame 50 %, moving joints 45 %, electronics and sensors 5 % | 10.1 MWh | 33 h |
| 6 | **Ring floor and roof** | 6 t | frame 66 %, pressure wall 18 %, pipes and valves 11 %, cable 5 % | 83.3 MWh | 101 h |
| 7 | **Radiation shield** | 10 t | neutron shield 90 %, frame 10 % | 182 MWh | 100 h |
| 8 | **Ring bearing** | 30 t | magnet coil 40 %, frame 35 %, power converter 15 %, moving joints 7 %, electronics and sensors 3 % | 562 MWh | 2,130 h |
| 9 | **Ring connector** | 8 t | pressure wall 50 %, moving joints 25 %, pipes and valves 15 %, cable 7 %, electronics and sensors 3 % | 175 MWh | 454 h |
| 10 | **Water tank** | 4 t | tank shell 75 %, frame 12 %, pipes and valves 9 %, motors, pumps, turbines 2 %, electronics and sensors 2 % | 130 MWh | 124 h |
| 11 | **Balance tank** | 4 t | tank shell 65 %, frame 12 %, pipes and valves 10 %, motors, pumps, turbines 10 %, electronics and sensors 3 % | 129 MWh | 157 h |
| 12 | **Gas bottles** | 10 t | tank shell 80 %, frame 10 %, pipes and valves 9 %, electronics and sensors 1 % | 315 MWh | 256 h |
| 13 | **Fuel tank** | 6 t | tank shell 70 %, frame 10 %, heat exchanger 8 %, pipes and valves 7 %, motors, pumps, turbines 3 %, electronics and sensors 2 % | 187 MWh | 206 h |
| 14 | **Drive engine** | 20 t | magnet coil 40 %, neutron shield 14 %, frame 12 %, hot wall 12 %, power converter 8 %, heat exchanger 5 %, pipes and valves 4 %, motors, pumps, turbines 3 %, cable 1 %, electronics and sensors 1 % | 323 MWh | 1,270 h |
| 15 | **Thruster block** | 5 t | hot wall 35 %, pipes and valves 25 %, frame 25 %, motors, pumps, turbines 10 %, electronics and sensors 5 % | 127 MWh | 358 h |
| 16 | **Reactor** | 60 t | neutron shield 30 %, magnet coil 25 %, hot wall 10 %, heat exchanger 10 %, motors, pumps, turbines 8 %, power converter 7 %, frame 5 %, pipes and valves 3 %, cable 1 %, electronics and sensors 1 % | 1,020 MWh | 3,340 h |
| 17 | **Radiator** | 1.5 t | radiator sheet 80 %, frame 10 %, pipes and valves 8 %, motors, pumps, turbines 2 % | 33.1 MWh | 56.1 h |
| 18 | **Solar panel** | 0.5 t | solar sheet 70 %, frame 20 %, cable 7 %, electronics and sensors 3 % | 15.9 MWh | 19.4 h |
| 19 | **Battery** | 5 t | battery cell 82 %, pressure wall 8 %, cable 5 %, electronics and sensors 3 %, heat exchanger 2 % | 124 MWh | 178 h |
| 20 | **Power distributor** | 2 t | power converter 70 %, cable 20 %, frame 7 %, electronics and sensors 3 % | 55.5 MWh | 175 h |
| 21 | **Pump** | 2 t | motors, pumps, turbines 65 %, pipes and valves 20 %, frame 10 %, electronics and sensors 5 % | 42.6 MWh | 146 h |
| 22 | **Quarters** | 12 t | pressure wall 52 %, interior 32 %, window 6 %, pipes and valves 5 %, cable 3 %, lamp 2 % | 227 MWh | 366 h |
| 23 | **Bridge** | 15 t | pressure wall 50 %, electronics and sensors 15 %, interior 15 %, window 10 %, pipes and valves 4 %, cable 4 %, lamp 2 % | 730 MWh | 1,510 h |
| 24 | **School, shop, meeting room** | 10 t | pressure wall 55 %, interior 35 %, pipes and valves 4 %, cable 3 %, lamp 2 %, electronics and sensors 1 % | 216 MWh | 351 h |
| 25 | **Workshop and spare parts** | 12 t | pressure wall 42 %, moving joints 18 %, interior 16 %, motors, pumps, turbines 14 %, electronics and sensors 6 %, cable 3 %, lamp 1 % | 340 MWh | 853 h |
| 26 | **Greenhouse** | 20 t | plant bed 40 %, pressure wall 22 %, lamp 12 %, window 10 %, pipes and valves 8 %, motors, pumps, turbines 4 %, cable 3 %, electronics and sensors 1 % | 388 MWh | 634 h |
| 27 | **Galley and food store** | 12 t | pressure wall 48 %, interior 35 %, pipes and valves 7 %, motors, pumps, turbines 5 %, cable 3 %, lamp 2 % | 227 MWh | 386 h |
| 28 | **Sickbay** | 5 t | pressure wall 48 %, interior 32 %, electronics and sensors 11 %, pipes and valves 4 %, cable 3 %, lamp 2 % | 208 MWh | 410 h |
| 29 | **Shelter** | 12 t | neutron shield 55 %, pressure wall 30 %, interior 10 %, pipes and valves 3 %, cable 2 % | 229 MWh | 227 h |
| 30 | **Airlock with suits** | 5 t | pressure wall 62 %, moving joints 18 %, interior 8 %, pipes and valves 6 %, electronics and sensors 4 %, cable 2 % | 126 MWh | 290 h |
| 31 | **Rescue capsule** | 6 t | pressure wall 50 %, interior 15 %, tank shell 10 %, battery cell 10 %, electronics and sensors 7 %, hot wall 5 %, filters and membranes 3 % | 213 MWh | 389 h |
| 32 | **Water splitter** | 2 t | filters and membranes 55 %, pipes and valves 20 %, power converter 15 %, frame 8 %, electronics and sensors 2 % | 57.6 MWh | 156 h |
| 33 | **Air cleaner** | 1.5 t | filters and membranes 45 %, motors, pumps, turbines 25 %, pipes and valves 15 %, frame 12 %, electronics and sensors 3 % | 40.1 MWh | 110 h |
| 34 | **Water recycler** | 2 t | filters and membranes 45 %, motors, pumps, turbines 20 %, pipes and valves 20 %, frame 12 %, electronics and sensors 3 % | 53.8 MWh | 144 h |
| 35 | **Heating and cooling** | 2 t | heat exchanger 45 %, motors, pumps, turbines 30 %, pipes and valves 15 %, frame 8 %, electronics and sensors 2 % | 28.9 MWh | 124 h |
| 36 | **Fire protection** | 1 t | pipes and valves 45 %, tank shell 35 %, motors, pumps, turbines 10 %, electronics and sensors 10 % | 40.6 MWh | 81 h |
| 37 | **Computer** | 1 t | electronics and sensors 65 %, heat exchanger 15 %, cable 10 %, frame 10 % | 148 MWh | 336 h |
| 38 | **Repair robot** | 1 t | moving joints 38 %, frame 22 %, battery cell 20 %, electronics and sensors 15 %, motors, pumps, turbines 5 % | 42.6 MWh | 115 h |
| 39 | **Sensors** | 1 t | electronics and sensors 60 %, frame 25 %, moving joints 10 %, window 5 % | 136 MWh | 312 h |
| 40 | **Antenna** | 1 t | frame 65 %, electronics and sensors 25 %, cable 10 % | 64.8 MWh | 132 h |
| 41 | **Flood light** | 0.2 t | lamp 50 %, frame 40 %, cable 10 % | 4.85 MWh | 7 h |
| 42 | **Position lamp** | 0.1 t | lamp 80 %, cable 15 %, electronics and sensors 5 % | 4.2 MWh | 7.45 h |
| 44 | **Mine** | 30 t | moving joints 35 %, motors, pumps, turbines 30 %, frame 22 %, hot wall 8 %, cable 3 %, electronics and sensors 2 % | 446 MWh | 1,950 h |
| 45 | **Ice melter** | 20 t | tank shell 30 %, heat exchanger 30 %, pipes and valves 20 %, motors, pumps, turbines 10 %, frame 8 %, electronics and sensors 2 % | 436 MWh | 976 h |
| 46 | **Refinery** | 25 t | hot wall 32 %, heat exchanger 20 %, power converter 14 %, motors, pumps, turbines 13 %, frame 10 %, pipes and valves 9 %, electronics and sensors 2 % | 495 MWh | 1,850 h |
| 47 | **Factory** | 20 t | moving joints 32 %, motors, pumps, turbines 22 %, frame 20 %, electronics and sensors 9 %, power converter 7 %, pressure wall 5 %, pipes and valves 3 %, cable 2 % | 602 MWh | 1,910 h |
| 48 | **Container** | 5 t | pressure wall 80 %, frame 15 %, moving joints 5 % | 90.7 MWh | 148 h |
| 49 | **Crane** | 10 t | frame 55 %, moving joints 22 %, motors, pumps, turbines 15 %, cable 5 %, electronics and sensors 3 % | 173 MWh | 476 h |
| 50 | **Transfer cabin** | 8 t | pressure wall 50 %, moving joints 20 %, interior 15 %, motors, pumps, turbines 10 %, electronics and sensors 5 % | 210 MWh | 532 h |
| 51 | **Cargo rail** | 2 t | frame 75 %, cable 12 %, motors, pumps, turbines 8 %, moving joints 5 % | 25.2 MWh | 35 h |
| 52 | **Berthing arm** | 6 t | frame 55 %, moving joints 30 %, motors, pumps, turbines 10 %, electronics and sensors 5 % | 124 MWh | 363 h |
| 53 | **Free room** | 6 t | pressure wall 90 %, pipes and valves 5 %, cable 4 %, lamp 1 % | 119 MWh | 180 h |
| 54 | **Shield rods** | 0.5 t | frame 100 % | 5.91 MWh | 5 h |
| 55 | **Tank container** | 7 t | tank shell 75 %, frame 15 %, pipes and valves 8 %, electronics and sensors 2 % | 227 MWh | 208 h |
| 56 | **Grapple fixture** | 0.5 t | frame 60 %, moving joints 40 % | 5 MWh | 19 h |
| 57 | **Thruster mast** | 4 t | frame 50 %, hot wall 20 %, pipes and valves 20 %, motors, pumps, turbines 7 %, electronics and sensors 3 % | 79.9 MWh | 193 h |
| 58 | **Air tank** | 34 t | oxygen 46 %, tank shell 34 %, nitrogen 12 %, frame 4 %, pipes and valves 3 %, electronics and sensors 1 % | 503 MWh | 456 h |
| 59 | **Cargo tug** | 6.6 t | oxygen 48.5 %, tank shell 14 %, frame 14 %, hydrogen 6.05 %, hot wall 6 %, moving joints 4.45 %, electronics and sensors 4 %, pipes and valves 3 % | 131 MWh | 223 h |
| 60 | **Tug dock** | 1 t | frame 55 %, moving joints 20 %, pipes and valves 15 %, cable 5 %, electronics and sensors 5 % | 21.9 MWh | 53 h |
| 61 | **Searchlight** | 0.1 t | lamp 65 %, moving joints 20 %, cable 10 %, electronics and sensors 5 % | 3.72 MWh | 8.1 h |
<!-- end -->

The tug and the air tank are weighed with their gas, and the greenhouse with its water.

## 6. Ships and stations

Counted from the designs of today, without water and goods, ships with empty containers. Energy is for steel from dark rock.

<!-- table bills -->
|  | Mass | Steel | Plastics | Aluminium | Magnesium | Carbon fibre | Other | Energy to build | Work |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Courier | 558 t | 175 t | 125 t | 61.9 t | 81.5 t | 38.4 t | 76.2 t | 11.7 GWh | 22,100 h |
| Hauler | 1,050 t | 346 t | 260 t | 103 t | 165 t | 58.4 t | 117 t | 20.8 GWh | 38,300 h |
| Passenger ship | 950 t | 239 t | 213 t | 122 t | 186 t | 58.8 t | 131 t | 19.1 GWh | 36,500 h |
| Heavy hauler | 1,820 t | 564 t | 369 t | 208 t | 362 t | 125 t | 196 t | 35.5 GWh | 67,800 h |
| Lantern | 4,400 t | 781 t | 867 t | 707 t | 1,040 t | 396 t | 610 t | 90.9 GWh | 145,000 h |
| Halden | 31,400 t | 4,770 t | 5,910 t | 5,620 t | 7,760 t | 1,770 t | 5,610 t | 602 GWh | 1,000,000 h |
| Meridian | 84,600 t | 12,800 t | 15,800 t | 15,000 t | 21,500 t | 4,960 t | 14,500 t | 1,640 GWh | 2,790,000 h |
<!-- end -->

The rock for one hauler:

<!-- table rock_hauler -->
| Needs most of this rock for | Dark rock | Stony rock | Metal rock |
| --- | --- | --- | --- |
| 1. | aluminium: 15,100 t | hydrogen (from water): **not there** | aluminium: **not there** |
| 2. | copper: 11,500 t | carbon: 321,000 t | silicon: **not there** |
| 3. | carbon: 9,180 t | nitrogen: 117,000 t | sodium: **not there** |
| 4. | barium: 8,880 t | copper: 16,800 t | calcium: **not there** |
| 5. | gallium: 5,730 t | aluminium: 11,600 t | magnesium: **not there** |
| 6. | nickel: 5,340 t | gallium: 9,270 t | hydrogen (from water): **not there** |
<!-- end -->

## 7. What it costs to run

<!-- table running -->
| What | Uses | Gives |
| --- | --- | --- |
| **One person**, for a day | 0.82 kg oxygen, 2 kg food (0.62 kg without its water), 25 kg water, 2 kW | 1.04 kg carbon dioxide, 24.5 kg of the water again, work |
| **Greenhouse**, for a day | 24 kW for lamps, 3.12 kg carbon dioxide, water and plant food that come back | food and oxygen for 3 people |
| **Reactor**, for a year | 1.1 kg deuterium | 5 MW electricity, 7.5 MW heat for the radiators |
| **Drive engine**, for a second | 0.8 kg water, 2.9 mg deuterium | 40 kN push |
| **Thruster**, for a second | 33 kg of hydrogen and oxygen | 100 kN push |
| **Cargo tug**, for a container | 600 kg of hydrogen and oxygen, which is 3.02 MWh to split the water | a container on the other side |
| **Splitting 1 t of water** | 5.04 MWh | 889 kg oxygen, 111 kg hydrogen |
<!-- end -->

**Flying needs more water than living.** A person uses about half a kilogram of new water in a day, because the rest is cleaned: 220 t in a year for the 1,200 people of Halden. A loaded hauler burns
half of that on one flight to the next station. These are journeys inside the group, with only the water that is needed on board:

<!-- table journeys -->
| A hauler flies | Full: time | Water | Empty: time | Water |
| --- | --- | --- | --- | --- |
| 10,000 km, to the next station | 3.6 hours | 124 t | 2.65 hours | 91.7 t |
| 100,000 km, half across the group | 11.8 hours | 406 t | 8.77 hours | 303 t |
| 190,000 km, from edge to edge | 16.5 hours | 570 t | 12.4 hours | 428 t |
| 270,000 km, from corner to corner | 19.9 hours | 688 t | 15 hours | 516 t |
<!-- end -->

The ships of today have tanks for much more:

<!-- table flight -->
| Full tanks | Water | Dark rock for it | Deuterium that is burned | Deuterium that is in this water |
| --- | --- | --- | --- | --- |
| Courier | 363 t | 4,030 t | 1.3 kg | 4.3 kg |
| Hauler | 959 t | 10,700 t | 3.5 kg | 11.5 kg |
| Passenger ship | 556 t | 6,180 t | 2.0 kg | 6.6 kg |
| Heavy hauler | 2,310 t | 25,700 t | 8.4 kg | 27.6 kg |
<!-- end -->

The rock that is baked out for eleven flights to the next station is enough to build a new hauler. **So the rock that is left over from the water for flying feeds the other industries.**
An asteroid of 8 billion tonnes of dark rock has water for almost 6 million such flights.

## 8. How fast can a station build a second one?

The idea behind it is old: in 1980 NASA studied a factory on the Moon that builds itself again. 63 to 146 t of machines would make 100 t in a year. So we say: **industry makes its own mass
once in a year.** Everything wears out after 30 years, and 95 % of the old material is used again.

<!-- table growth -->
|  | Lantern | Halden | Meridian |
| --- | --- | --- | --- |
| People | 150 | 1,200 | 4,500 |
| Mass without water and goods | 4,400 t | 31,400 t | 84,600 t |
| for every person | 29.3 t | 26.2 t | 18.8 t |
| Its refineries and factories | 140 t | 1,100 t | 4,180 t |
| They make in a year | 140 t | 1,100 t | 4,180 t |
| Wears out in a year | 147 t | 1,050 t | 2,820 t |
| New material for it, the rest is used again | 7.33 t | 52.4 t | 141 t |
| Power that this industry needs | 0.33 MW | 2.4 MW | 9.23 MW |
| Power that is left over today | 9.34 MW | 6.08 MW | 5.8 MW |
| **Left to grow** | **-6.65 t** | **51.8 t** | **1,360 t** |
| **Years to build a second one** | **never** | **607** | **62.2** |
| Energy to build it | 90.9 GWh | 602 GWh | 1,640 GWh |
| Work to build it | 145,000 h | 1,000,000 h | 2,790,000 h |
| Work that its people can do in a year | 120,000 h | 960,000 h | 3,600,000 h |
<!-- end -->

- **Industry is the limit,** not rock or people. Lantern cannot even repair itself, and Halden only just. Meridian also lacks power: its factories need more than its reactors have left.
- A ship is small beside that: Halden could build a hauler in one year if nothing wore out, but today it needs twenty years for it.

So much industry is needed, compared with today:

<!-- table industry -->
| Double in | Lantern | Halden | Meridian |
| --- | --- | --- | --- |
| 70 years | 1.4 times | 1.2 times | 0.9 times |
| 35 years | 1.7 times | 1.5 times | 1.1 times |
| 20 years | 2.2 times | 2.0 times | 1.4 times |
| 10 years | 3.5 times | 3.2 times | 2.2 times |
<!-- end -->

- **People are the next limit.** With nine children in a family, the Hutterites in North America grew by about 4 % a year and doubled in under 20 years; that is close to the fastest ever seen.
  With 2 % it takes 35 years. Faster growth of stations only makes empty stations.

**What stops a station from building everything itself?** With dark rock: nothing but the size of its industry. With metal or stony rock it lacks water, carbon and nitrogen. So the reason to trade is the rock.

## 9. What the game could trade

Nobody can play with 22 materials and 21 parts. So we put them together into nine goods, and food. The long tables above stay as the reason for the numbers, and the game and the economy
only see this:

<!-- table game_graph -->
```mermaid
flowchart LR
  rock_dark(["Dark rock"])
  rock_metal(["Metal rock"])
  water["Water"]
  metal["Metal"]
  plastics["Plastics"]
  minerals["Glass and ceramics"]
  rare["Rare metals"]
  plant_food["Plant food"]
  structure["Structure"]
  machines["Machines"]
  electronics["Electronics"]
  plants("Greenhouses")
  food["Food"]
  people(("People"))
  ships{{"Ships"}}
  stations{{"Stations"}}
  rock_dark --> water
  rock_metal --> metal
  rock_dark --> metal
  rock_dark --> plastics
  rock_dark --> minerals
  rock_dark --> rare
  rock_metal --> rare
  rock_dark --> plant_food
  plastics --> structure
  metal --> structure
  minerals --> structure
  water --> structure
  metal --> machines
  minerals --> machines
  plastics --> machines
  rare --> machines
  plastics --> electronics
  metal --> electronics
  rare --> electronics
  minerals --> electronics
  water --> plastics
  structure --> ships
  structure --> stations
  machines --> ships
  machines --> stations
  electronics --> ships
  electronics --> stations
  plant_food --> plants
  water --> plants
  plants --> food
  food --> people
  water --> people
  water -. "to fly" .-> ships
  people -. "work" .-> stations
```
<!-- end -->

<!-- table goods -->
| Good | What is in it | 1 t is made of |
| --- | --- | --- |
| **Water** | to drink and to fly; deuterium, oxygen and hydrogen are made from it where they are needed | rock |
| **Metal** | steel and light metals | rock |
| **Plastics** | plastics, graphite and carbon fibre | rock |
| **Glass and ceramics** | everything from sand and salt | rock |
| **Rare metals** | very little is needed, but nothing works without it | rock |
| **Plant food** | nitrogen and salts for plants and air | rock |
| **Structure** | everything that holds, closes or protects | metal 59 %, plastics 27.2 %, glass and ceramics 7.72 %, water 5.84 %, plant food 0.233 % |
| **Machines** | everything that moves, burns, heats, cools or lights | metal 68.8 %, glass and ceramics 16.4 %, plastics 14.6 %, rare metals 0.188 % |
| **Electronics** | chips, instruments, screens | plastics 35 %, metal 35 %, glass and ceramics 25 %, rare metals 5 % |
<!-- end -->

**Every component is then built from only three goods:** structure, machines and electronics. A few are delivered with water or nitrogen inside.

<!-- table game_components -->
| To build | Structure | Machines | Electronics | Water and nitrogen |
| --- | --- | --- | --- | --- |
| Drive engine | 6.2 t | 13.6 t | 0.2 t | 0 t |
| Reactor | 23.4 t | 36 t | 0.6 t | 0 t |
| Greenhouse | 16.6 t | 3.2 t | 0.2 t | 0 t |
| Quarters | 11.8 t | 0.24 t | 0 t | 0 t |
| Beam | 3 t | 0 t | 0 t | 0 t |
| Hauler | 750 t | 290 t | 9.25 t | 0 t |
| Halden | 27,000 t | 3,930 t | 289 t | 255 t |
<!-- end -->

That is as simple as `Data/goods.json` today, which has nine goods too, but every number has a reason. Deuterium is not traded: every station with water makes it.

## What we do not know yet

- **The lifetime of 30 years and the speed of industry decide everything in chapter 8.** Both are estimates. With 60 years Halden would have 580 t a year left to grow, not 52.
- **Rock at a station.** The group (axiom 7) needs all three kinds of rock, or it lacks something. People could choose the small asteroids that they brought. Which station has which rock is not decided.
- **Mines and melters** are not built by the factory yet (category B), so their mass is missing in chapter 8.
- **`Data/goods.json` does not fit to this.** It says that one person uses 180 kg of medicine and 230 kg of electronics in a year.
- **Lost air** is not counted, and nitrogen is the one thing that a ring cannot easily replace.
- The average composition of stony and metal rock is partly from memory of the usual tables and has to be compared with them.

## Sources

- Kinds of asteroids and their mass: DeMeo and Carry 2013, [arXiv 1307.2424](https://arxiv.org/abs/1307.2424), table 5
- Elements in dark rock: Lodders, Palme and Gail 2009, [arXiv 0901.1149](https://arxiv.org/abs/0901.1149), for CI meteorites. Gallium and the share of oxygen are not from there.
- Hydrogen, carbon and nitrogen in meteorites, and the deuterium in their water: [PMC6398961](https://pmc.ncbi.nlm.nih.gov/articles/PMC6398961/). We take the water of CM meteorites. Carbon and nitrogen of Bennu are similar: 4.4 % and 0.1 %.
- Steel: [Theoretical Minimum Energies to Produce Steel](https://www.energy.gov/sites/prod/files/2013/11/f4/theoretical_minimum_energies.pdf), US Department of Energy 2000
- Aluminium: [U.S. Energy Requirements for Aluminum Production](https://www.energy.gov/sites/prod/files/2013/11/f4/al_theoretical.pdf), US Department of Energy
- Plastics from carbon dioxide, 41 kWh for 1 kg: [Cuevas-Castillo and others 2024](https://hull-repository.worktribe.com/output/4737929)
- Carbon fibre, 262 to 498 MJ for 1 kg: [review on its production](https://pmc.ncbi.nlm.nih.gov/articles/PMC10780919/)
- Sodium and sulfur, 1274 Wh for 1 kg in theory: [Nature Communications 2018](https://opus.lib.uts.edu.au/bitstream/10453/128169/1/s41467-018-06443-3.pdf)
- Oxygen and carbon dioxide of people: [NASA 2021](https://ntrs.nasa.gov/api/citations/20205010692/downloads/ICES-2021_Metabolic_Paper-Final.pdf). Water used again, 98 %: [NASA 2023](https://www.nasa.gov/missions/station/iss-research/nasa-achieves-water-recovery-milestone-on-international-space-station)
- Plants: 12 to 30 m² of wheat feed one person, with about 600 W/m² for lamps: [Bugbee and Salisbury](https://digitalcommons.usu.edu/psc_facpub/311). That is 7 to 18 kW; we take 8 kW.
- Reactor: ARC, Sorbom and others 2015, [arXiv 1409.3540](https://arxiv.org/abs/1409.3540), table 11
- Factory that builds itself: [Advanced Automation for Space Missions](https://nss.org/wp-content/uploads/2017/07/1982-Self-Replicating-Lunar-Factory.pdf), NASA 1982, table 5.1. A newer study: Metzger and others, [arXiv 1612.03238](https://arxiv.org/abs/1612.03238)
- Growth of the [Hutterites](https://www.encyclopedia.com/humanities/encyclopedias-almanacs-transcripts-and-maps/hutterites)
