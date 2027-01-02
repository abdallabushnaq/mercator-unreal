# Container clamp

Holds one container at its four corners.

No. 5, 0.5 t. To build it takes 10.1 MWh and 33 hours of work.

```mermaid
flowchart LR
  it{{"Container clamp"}}
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark(["Dark rock"])
  dark --> magnesium
  magnesium --> p_frame
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_frame
  p_frame -- "250 kg" --> it
  p_joint("Moving joints")
  steel --> p_joint
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_joint
  p_joint -- "225 kg" --> it
  p_electronics("Electronics and sensors")
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_electronics
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "25 kg" --> it
  run_power[/"Power"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
