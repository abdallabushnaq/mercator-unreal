# Ice melter

Makes water from the ice of the asteroid.

No. 45, 20 t. To build it takes 436 MWh and 976 hours of work.

```mermaid
flowchart LR
  it{{"Ice melter"}}
  p_tank("Tank shell")
  carbon_fibre["Carbon fibre"]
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
  plastics --> carbon_fibre
  carbon_fibre --> p_tank
  plastics --> p_tank
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_tank
  p_tank -- "6,000 kg" --> it
  p_cooler("Heat exchanger")
  nickel_alloy["Heat-proof alloy"]
  metal(["Metal rock"])
  metal --> nickel_alloy
  nickel_alloy --> p_cooler
  steel["Steel"]
  metal --> steel
  steel --> p_cooler
  p_cooler -- "6,000 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "4,000 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium --> p_motor
  nickel_alloy --> p_motor
  p_motor -- "2,000 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "1,600 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "400 kg" --> it
  run_power[/"Power"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
