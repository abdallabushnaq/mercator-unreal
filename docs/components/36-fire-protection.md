# Fire protection

Finds fire and stops it.

No. 36, 1 t. To build it takes 40.6 MWh and 81 hours of work.

```mermaid
flowchart LR
  it{{"Fire protection"}}
  p_pipe("Pipes and valves")
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_pipe
  aluminium["Aluminium"]
  dark(["Dark rock"])
  dark --> aluminium
  aluminium --> p_pipe
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_pipe
  p_pipe -- "450 kg" --> it
  p_tank("Tank shell")
  carbon_fibre["Carbon fibre"]
  plastics --> carbon_fibre
  carbon_fibre --> p_tank
  plastics --> p_tank
  aluminium --> p_tank
  p_tank -- "350 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium --> p_motor
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_motor
  p_motor -- "100 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "100 kg" --> it
  run_power[/"Power"/] -.-> it
  run_water[/"Water"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
