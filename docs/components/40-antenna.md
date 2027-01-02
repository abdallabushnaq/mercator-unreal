# Antenna

Prices, news, radio and emergency calls. It is 12 m high.

No. 40, 1 t. To build it takes 64.8 MWh and 132 hours of work.

```mermaid
flowchart LR
  it{{"Antenna"}}
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark(["Dark rock"])
  dark --> magnesium
  magnesium --> p_frame
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_frame
  p_frame -- "650 kg" --> it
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
  p_electronics -- "250 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "100 kg" --> it
  run_power[/"Power"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
