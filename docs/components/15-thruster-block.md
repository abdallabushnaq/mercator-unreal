# Thruster block

Five thrusters that burn hydrogen and oxygen. They turn the ship and move it near stations, where the main drive must not burn.

No. 15, 5 t. To build it takes 127 MWh and 358 hours of work.

```mermaid
flowchart LR
  it{{"Thruster block"}}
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
  p_hot_wall -- "1,750 kg" --> it
  p_pipe("Pipes and valves")
  steel["Steel"]
  metal --> steel
  steel --> p_pipe
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_pipe
  plastics["Plastics"]
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_pipe
  p_pipe -- "1,250 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "1,250 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium --> p_motor
  nickel_alloy --> p_motor
  p_motor -- "500 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "250 kg" --> it
  run_power[/"Power"/] -.-> it
  run_gas[/"Hydrogen and oxygen"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
