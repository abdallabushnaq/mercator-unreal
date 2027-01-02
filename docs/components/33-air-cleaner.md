# Air cleaner

Removes carbon dioxide and moves the air. Without gravity warm air does not rise by itself.

No. 33, 1.5 t. To build it takes 40.1 MWh and 110 hours of work.

```mermaid
flowchart LR
  it{{"Air cleaner"}}
  p_membrane("Filters and membranes")
  nickel_alloy["Heat-proof alloy"]
  metal(["Metal rock"])
  metal --> nickel_alloy
  nickel_alloy --> p_membrane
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
  plastics --> p_membrane
  ceramics["Ceramics"]
  silicon["Silicon"]
  dark --> silicon
  silicon --> ceramics
  carbon --> ceramics
  ceramics --> p_membrane
  steel["Steel"]
  metal --> steel
  steel --> p_membrane
  p_membrane -- "675 kg" --> it
  p_motor("Motors, pumps, turbines")
  steel --> p_motor
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_motor
  nickel_alloy --> p_motor
  p_motor -- "375 kg" --> it
  p_pipe("Pipes and valves")
  steel --> p_pipe
  aluminium --> p_pipe
  plastics --> p_pipe
  p_pipe -- "225 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel --> p_frame
  p_frame -- "180 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass["Glass"]
  dark --> glass
  glass --> p_electronics
  p_electronics -- "45 kg" --> it
  run_power[/"Power"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
