# Workshop and spare parts

Repairs other components, and keeps spare parts for them.

No. 25, 12 t. To build it takes 340 MWh and 853 hours of work.

```mermaid
flowchart LR
  it{{"Workshop and spare parts"}}
  p_wall("Pressure wall")
  magnesium["Magnesium alloy"]
  dark(["Dark rock"])
  dark --> magnesium
  magnesium --> p_wall
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_wall
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_wall
  carbon_fibre["Carbon fibre"]
  plastics --> carbon_fibre
  carbon_fibre --> p_wall
  glass["Glass"]
  dark --> glass
  glass --> p_wall
  p_wall -- "5,040 kg" --> it
  p_joint("Moving joints")
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_joint
  nickel_alloy["Heat-proof alloy"]
  metal --> nickel_alloy
  nickel_alloy --> p_joint
  p_joint -- "2,160 kg" --> it
  p_furniture("Interior")
  plastics --> p_furniture
  magnesium --> p_furniture
  glass --> p_furniture
  p_furniture -- "1,920 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium --> p_motor
  nickel_alloy --> p_motor
  p_motor -- "1,680 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass --> p_electronics
  p_electronics -- "720 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "360 kg" --> it
  p_lamp("Lamp")
  aluminium --> p_lamp
  glass --> p_lamp
  plastics --> p_lamp
  p_lamp -- "120 kg" --> it
  run_power[/"Power"/] -.-> it
  run_air[/"Air"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
