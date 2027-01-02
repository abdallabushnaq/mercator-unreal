# Rescue capsule

Keeps the crew alive until help comes.

No. 31, 6 t. To build it takes 213 MWh and 389 hours of work.

```mermaid
flowchart LR
  it{{"Rescue capsule"}}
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
  p_wall -- "3,000 kg" --> it
  p_furniture("Interior")
  plastics --> p_furniture
  magnesium --> p_furniture
  glass --> p_furniture
  p_furniture -- "900 kg" --> it
  p_tank("Tank shell")
  carbon_fibre --> p_tank
  plastics --> p_tank
  aluminium --> p_tank
  p_tank -- "600 kg" --> it
  p_battery_cell("Battery cell")
  sodium["Sodium"]
  dark --> sodium
  sodium --> p_battery_cell
  sulfur["Sulfur"]
  dark --> sulfur
  sulfur --> p_battery_cell
  plastics --> p_battery_cell
  aluminium --> p_battery_cell
  ceramics["Ceramics"]
  silicon["Silicon"]
  dark --> silicon
  silicon --> ceramics
  carbon --> ceramics
  ceramics --> p_battery_cell
  p_battery_cell -- "600 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass --> p_electronics
  p_electronics -- "420 kg" --> it
  p_hot_wall("Hot wall")
  ceramics --> p_hot_wall
  nickel_alloy["Heat-proof alloy"]
  metal(["Metal rock"])
  metal --> nickel_alloy
  nickel_alloy --> p_hot_wall
  carbon --> p_hot_wall
  p_hot_wall -- "300 kg" --> it
  p_membrane("Filters and membranes")
  nickel_alloy --> p_membrane
  plastics --> p_membrane
  ceramics --> p_membrane
  steel["Steel"]
  metal --> steel
  steel --> p_membrane
  p_membrane -- "180 kg" --> it
  run_power[/"Power"/] -.-> it
  run_air[/"Air"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
