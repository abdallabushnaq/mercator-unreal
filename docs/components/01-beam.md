# Beam

Carries everything, and all lines run through it: power, water, air, fuel, gas and cooling. Beams change their shape with their neighbours: a stronger knot where lines meet, and one thick beam where four lie side by side.

No. 1, 3 t. To build it takes 38.9 MWh and 46.2 hours of work.

```mermaid
flowchart LR
  it{{"Beam"}}
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark(["Dark rock"])
  dark --> magnesium
  magnesium --> p_frame
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_frame
  p_frame -- "2,160 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium["Aluminium"]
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
  p_pipe -- "540 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "300 kg" --> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
