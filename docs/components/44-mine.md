# Mine

Takes ore from the asteroid.

No. 44, 30 t. To build it takes 446 MWh and 1,950 hours of work.

```mermaid
flowchart LR
  it{{"Mine"}}
  p_joint("Moving joints")
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_joint
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_joint
  p_joint -- "10,500 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium["Aluminium"]
  dark(["Dark rock"])
  dark --> aluminium
  aluminium --> p_motor
  nickel_alloy --> p_motor
  p_motor -- "9,000 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "6,600 kg" --> it
  p_hot_wall("Hot wall")
  ceramics["Ceramics"]
  silicon["Silicon"]
  dark --> silicon
  silicon --> ceramics
  carbon["Carbon"]
  dark --> carbon
  carbon --> ceramics
  ceramics --> p_hot_wall
  nickel_alloy --> p_hot_wall
  carbon --> p_hot_wall
  p_hot_wall -- "2,400 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics["Plastics"]
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_cable
  p_cable -- "900 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "600 kg" --> it
  run_power[/"Power"/] -.-> it
  run_cooling[/"Cooling"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
