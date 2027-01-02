# Air tank

Oxygen and nitrogen for the people. One tank is enough for 200 people for 90 days.

No. 58, 34 t. To build it takes 503 MWh and 456 hours of work.

```mermaid
flowchart LR
  it{{"Air tank"}}
  oxygen["Oxygen"]
  water["Water"]
  dark(["Dark rock"])
  dark --> water
  water --> oxygen
  oxygen -- "15,600 kg" --> it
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
  p_tank -- "11,600 kg" --> it
  nitrogen["Nitrogen"]
  dark --> nitrogen
  nitrogen -- "4,080 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_frame
  p_frame -- "1,360 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "1,020 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "340 kg" --> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
