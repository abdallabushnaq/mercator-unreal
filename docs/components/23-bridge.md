# Bridge

The crew steers here. On a station it is the control tower at the docks.

No. 23, 15 t. To build it takes 730 MWh and 1,510 hours of work.

```mermaid
flowchart LR
  it{{"Bridge"}}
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
  p_wall -- "7,500 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass --> p_electronics
  p_electronics -- "2,250 kg" --> it
  p_furniture("Interior")
  plastics --> p_furniture
  magnesium --> p_furniture
  glass --> p_furniture
  p_furniture -- "2,250 kg" --> it
  p_window("Window")
  glass --> p_window
  plastics --> p_window
  aluminium --> p_window
  p_window -- "1,500 kg" --> it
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
  p_cable -- "600 kg" --> it
  p_lamp("Lamp")
  aluminium --> p_lamp
  glass --> p_lamp
  plastics --> p_lamp
  p_lamp -- "300 kg" --> it
  run_power[/"Power"/] -.-> it
  run_air[/"Air"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
