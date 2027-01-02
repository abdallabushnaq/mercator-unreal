# Greenhouse

Grows food: three rows of shelves with plants and lamps behind glass.

No. 26, 20 t. To build it takes 388 MWh and 634 hours of work.

```mermaid
flowchart LR
  it{{"Greenhouse"}}
  p_plant_bed("Plant bed")
  water["Water"]
  dark(["Dark rock"])
  dark --> water
  water --> p_plant_bed
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_plant_bed
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_plant_bed
  p_plant_bed -- "8,000 kg" --> it
  p_wall("Pressure wall")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_wall
  aluminium --> p_wall
  plastics --> p_wall
  carbon_fibre["Carbon fibre"]
  plastics --> carbon_fibre
  carbon_fibre --> p_wall
  glass["Glass"]
  dark --> glass
  glass --> p_wall
  p_wall -- "4,400 kg" --> it
  p_lamp("Lamp")
  aluminium --> p_lamp
  glass --> p_lamp
  plastics --> p_lamp
  p_lamp -- "2,400 kg" --> it
  p_window("Window")
  glass --> p_window
  plastics --> p_window
  aluminium --> p_window
  p_window -- "2,000 kg" --> it
  p_pipe("Pipes and valves")
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "1,600 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium --> p_motor
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_motor
  p_motor -- "800 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "600 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass --> p_electronics
  p_electronics -- "200 kg" --> it
  run_power[/"Power"/] -.-> it
  run_water[/"Water"/] -.-> it
  run_air[/"Air"/] -.-> it
  run_cooling[/"Cooling"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
