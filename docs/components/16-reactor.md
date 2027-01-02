# Reactor

Makes electricity from fusion, 5 MW. It needs cooling all the time.

No. 16, 60 t. To build it takes 1,020 MWh and 3,340 hours of work.

```mermaid
flowchart LR
  it{{"Reactor"}}
  p_shield("Neutron shield")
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
  plastics --> p_shield
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_shield
  p_shield -- "18,000 kg" --> it
  p_magnet("Magnet coil")
  steel --> p_magnet
  superconductor["Superconductor"]
  dark --> superconductor
  superconductor --> p_magnet
  p_magnet -- "15,000 kg" --> it
  p_hot_wall("Hot wall")
  ceramics["Ceramics"]
  silicon["Silicon"]
  dark --> silicon
  silicon --> ceramics
  carbon --> ceramics
  ceramics --> p_hot_wall
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_hot_wall
  carbon --> p_hot_wall
  p_hot_wall -- "6,000 kg" --> it
  p_cooler("Heat exchanger")
  nickel_alloy --> p_cooler
  steel --> p_cooler
  p_cooler -- "6,000 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_motor
  nickel_alloy --> p_motor
  p_motor -- "4,800 kg" --> it
  p_converter("Power converter")
  aluminium --> p_converter
  steel --> p_converter
  plastics --> p_converter
  p_converter -- "4,200 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "3,000 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "1,800 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "600 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "600 kg" --> it
  run_fuel[/"Deuterium"/] -.-> it
  run_cooling[/"Cooling"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
