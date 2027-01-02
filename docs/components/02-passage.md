# Passage

The way for people, with all lines in its wall. It opens only where one can walk on.

No. 2, 4 t. To build it takes 78.4 MWh and 123 hours of work.

```mermaid
flowchart LR
  it{{"Passage"}}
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
  p_wall -- "2,800 kg" --> it
  p_pipe("Pipes and valves")
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "480 kg" --> it
  p_furniture("Interior")
  plastics --> p_furniture
  magnesium --> p_furniture
  glass --> p_furniture
  p_furniture -- "320 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "280 kg" --> it
  p_lamp("Lamp")
  aluminium --> p_lamp
  glass --> p_lamp
  plastics --> p_lamp
  p_lamp -- "120 kg" --> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
