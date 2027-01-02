# Docking port

Holds ship and station together. People and pipes go through it. Twelve latches lock it.

No. 4, 4 t. To build it takes 82 MWh and 253 hours of work.

```mermaid
flowchart LR
  it{{"Docking port"}}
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
  p_wall -- "1,800 kg" --> it
  p_joint("Moving joints")
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_joint
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_joint
  p_joint -- "1,520 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "400 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "160 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass --> p_electronics
  p_electronics -- "120 kg" --> it
  run_power[/"Power"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
