# Cargo rail

The crane drives on it.

No. 51, 2 t. To build it takes 25.2 MWh and 35 hours of work.

```mermaid
flowchart LR
  it{{"Cargo rail"}}
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark(["Dark rock"])
  dark --> magnesium
  magnesium --> p_frame
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_frame
  p_frame -- "1,500 kg" --> it
  p_cable("Cable")
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_cable
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_cable
  p_cable -- "240 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium --> p_motor
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_motor
  p_motor -- "160 kg" --> it
  p_joint("Moving joints")
  steel --> p_joint
  nickel_alloy --> p_joint
  p_joint -- "100 kg" --> it
  run_power[/"Power"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
