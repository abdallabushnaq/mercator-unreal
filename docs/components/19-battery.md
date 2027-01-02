# Battery

Keeps 2.5 MWh. It bridges a failure of the reactor, the sun or the bearing of a ring.

No. 19, 5 t. To build it takes 124 MWh and 178 hours of work.

```mermaid
flowchart LR
  it{{"Battery"}}
  p_battery_cell("Battery cell")
  sodium["Sodium"]
  dark(["Dark rock"])
  dark --> sodium
  sodium --> p_battery_cell
  sulfur["Sulfur"]
  dark --> sulfur
  sulfur --> p_battery_cell
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_battery_cell
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_battery_cell
  ceramics["Ceramics"]
  silicon["Silicon"]
  dark --> silicon
  silicon --> ceramics
  carbon --> ceramics
  ceramics --> p_battery_cell
  p_battery_cell -- "4,100 kg" --> it
  p_wall("Pressure wall")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_wall
  aluminium --> p_wall
  plastics --> p_wall
  carbon_fibre["Carbon fibre"]
  plastics --> carbon_fibre
  carbon_fibre --> p_wall
  glass["Glass"]
  dark --> glass
  glass --> p_wall
  p_wall -- "400 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "250 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass --> p_electronics
  p_electronics -- "150 kg" --> it
  p_cooler("Heat exchanger")
  nickel_alloy["Heat-proof alloy"]
  metal(["Metal rock"])
  metal --> nickel_alloy
  nickel_alloy --> p_cooler
  steel["Steel"]
  metal --> steel
  steel --> p_cooler
  p_cooler -- "100 kg" --> it
  run_power[/"Power"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
