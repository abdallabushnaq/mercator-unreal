# Radiation shield

Protects people from the radiation of drive and reactor. It always stands between them and the crew.

No. 7, 10 t. To build it takes 182 MWh and 100 hours of work.

```mermaid
flowchart LR
  it{{"Radiation shield"}}
  p_shield("Neutron shield")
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
  plastics --> p_shield
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_shield
  p_shield -- "9,000 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "1,000 kg" --> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
