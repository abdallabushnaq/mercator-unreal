# Quarters

Here people sleep, wash and are alone. Two decks of 30 m²: in a ship one deck for each of the crew, on a station four people in a block.

No. 22, 12 t. To build it takes 227 MWh and 366 hours of work.

```mermaid
flowchart LR
  it{{"Quarters"}}
  p_wall("Pressure wall")
  magnesium["Magnesium alloy"]
  dark(["Dark rock"])
  dark --> magnesium
  magnesium --> p_wall
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_wall
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_wall
  carbon_fibre["Carbon fibre"]
  plastics --> carbon_fibre
  carbon_fibre --> p_wall
  glass["Glass"]
  dark --> glass
  glass --> p_wall
  p_wall -- "6,240 kg" --> it
  p_furniture("Interior")
  plastics --> p_furniture
  magnesium --> p_furniture
  glass --> p_furniture
  p_furniture -- "3,840 kg" --> it
  p_window("Window")
  glass --> p_window
  plastics --> p_window
  aluminium --> p_window
  p_window -- "720 kg" --> it
  p_pipe("Pipes and valves")
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "600 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "360 kg" --> it
  p_lamp("Lamp")
  aluminium --> p_lamp
  glass --> p_lamp
  plastics --> p_lamp
  p_lamp -- "240 kg" --> it
  run_power[/"Power"/] -.-> it
  run_water[/"Water"/] -.-> it
  run_air[/"Air"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
