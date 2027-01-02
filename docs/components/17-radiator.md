# Radiator

Gives heat to space. In space nothing else takes heat away. It glows when it is hot.

No. 17, 1.5 t. To build it takes 33.1 MWh and 56.1 hours of work.

```mermaid
flowchart LR
  it{{"Radiator"}}
  p_radiator_sheet("Radiator sheet")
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
  carbon_fibre --> p_radiator_sheet
  carbon --> p_radiator_sheet
  nickel_alloy["Heat-proof alloy"]
  metal(["Metal rock"])
  metal --> nickel_alloy
  nickel_alloy --> p_radiator_sheet
  sodium["Sodium"]
  dark --> sodium
  sodium --> p_radiator_sheet
  p_radiator_sheet -- "1,200 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel["Steel"]
  metal --> steel
  steel --> p_frame
  p_frame -- "150 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "120 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium --> p_motor
  nickel_alloy --> p_motor
  p_motor -- "30 kg" --> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
