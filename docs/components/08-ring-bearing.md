# Ring bearing

Carries a turning ring without touching it. Only power gets over it, through sliding contacts. Four of them surround the spine.

No. 8, 30 t. To build it takes 562 MWh and 2,130 hours of work.

```mermaid
flowchart LR
  it{{"Ring bearing"}}
  p_magnet("Magnet coil")
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_magnet
  superconductor["Superconductor"]
  dark(["Dark rock"])
  dark --> superconductor
  superconductor --> p_magnet
  p_magnet -- "12,000 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "10,500 kg" --> it
  p_converter("Power converter")
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_converter
  steel --> p_converter
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_converter
  p_converter -- "4,500 kg" --> it
  p_joint("Moving joints")
  steel --> p_joint
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_joint
  p_joint -- "2,100 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "900 kg" --> it
  run_power[/"Power"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
