# Cargo tug

Carries one container between ship and pier. It sits on the lid of the container, four arms hold four thrusters each, and it flies without a pilot.

No. 59, 6.6 t. To build it takes 131 MWh and 223 hours of work.

```mermaid
flowchart LR
  it{{"Cargo tug"}}
  oxygen["Oxygen"]
  water["Water"]
  dark(["Dark rock"])
  dark --> water
  water --> oxygen
  oxygen -- "3,200 kg" --> it
  p_tank("Tank shell")
  carbon_fibre["Carbon fibre"]
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water --> hydrogen
  hydrogen --> plastics
  plastics --> carbon_fibre
  carbon_fibre --> p_tank
  plastics --> p_tank
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_tank
  p_tank -- "924 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_frame
  p_frame -- "924 kg" --> it
  hydrogen -- "399 kg" --> it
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
  p_hot_wall -- "396 kg" --> it
  p_joint("Moving joints")
  steel --> p_joint
  nickel_alloy --> p_joint
  p_joint -- "294 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "264 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "198 kg" --> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
