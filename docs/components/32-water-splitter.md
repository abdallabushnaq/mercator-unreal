# Water splitter

Splits water into oxygen to breathe and gas for the bottles.

No. 32, 2 t. To build it takes 57.6 MWh and 156 hours of work.

```mermaid
flowchart LR
  it{{"Water splitter"}}
  p_membrane("Filters and membranes")
  nickel_alloy["Heat-proof alloy"]
  metal(["Metal rock"])
  metal --> nickel_alloy
  nickel_alloy --> p_membrane
  plastics["Plastics"]
  carbon["Carbon"]
  dark(["Dark rock"])
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_membrane
  ceramics["Ceramics"]
  silicon["Silicon"]
  dark --> silicon
  silicon --> ceramics
  carbon --> ceramics
  ceramics --> p_membrane
  steel["Steel"]
  metal --> steel
  steel --> p_membrane
  p_membrane -- "1,100 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "400 kg" --> it
  p_converter("Power converter")
  aluminium --> p_converter
  steel --> p_converter
  plastics --> p_converter
  p_converter -- "300 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "160 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "40 kg" --> it
  run_power[/"Power"/] -.-> it
  run_water[/"Water"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
