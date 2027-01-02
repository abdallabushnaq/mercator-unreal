# Refinery

Makes material from ore.

No. 46, 25 t. To build it takes 495 MWh and 1,850 hours of work.

```mermaid
flowchart LR
  it{{"Refinery"}}
  p_hot_wall("Hot wall")
  ceramics["Ceramics"]
  silicon["Silicon"]
  dark(["Dark rock"])
  dark --> silicon
  silicon --> ceramics
  carbon["Carbon"]
  dark --> carbon
  carbon --> ceramics
  ceramics --> p_hot_wall
  nickel_alloy["Heat-proof alloy"]
  metal(["Metal rock"])
  metal --> nickel_alloy
  nickel_alloy --> p_hot_wall
  carbon --> p_hot_wall
  p_hot_wall -- "8,000 kg" --> it
  p_cooler("Heat exchanger")
  nickel_alloy --> p_cooler
  steel["Steel"]
  metal --> steel
  steel --> p_cooler
  p_cooler -- "5,000 kg" --> it
  p_converter("Power converter")
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_converter
  steel --> p_converter
  plastics["Plastics"]
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_converter
  p_converter -- "3,500 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium --> p_motor
  nickel_alloy --> p_motor
  p_motor -- "3,250 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "2,500 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "2,250 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "500 kg" --> it
  run_power[/"Power"/] -.-> it
  run_water[/"Water"/] -.-> it
  run_cooling[/"Cooling"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
