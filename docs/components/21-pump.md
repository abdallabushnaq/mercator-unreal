# Pump

Moves water, fuel and coolant.

No. 21, 2 t. To build it takes 42.6 MWh and 146 hours of work.

```mermaid
flowchart LR
  it{{"Pump"}}
  p_motor("Motors, pumps, turbines")
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_motor
  aluminium["Aluminium"]
  dark(["Dark rock"])
  dark --> aluminium
  aluminium --> p_motor
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_motor
  p_motor -- "1,300 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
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
  p_pipe -- "400 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "200 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "100 kg" --> it
  run_power[/"Power"/] -.-> it
  run_water[/"Water"/] -.-> it
  run_fuel[/"Deuterium"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
