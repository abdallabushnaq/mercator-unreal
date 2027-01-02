# Position lamp

Shows others where the ship is and which way it points: red is left, green is right, white is the middle.

No. 42, 0.1 t. To build it takes 4.2 MWh and 7.45 hours of work.

```mermaid
flowchart LR
  it{{"Position lamp"}}
  p_lamp("Lamp")
  aluminium["Aluminium"]
  dark(["Dark rock"])
  dark --> aluminium
  aluminium --> p_lamp
  glass["Glass"]
  dark --> glass
  glass --> p_lamp
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> p_lamp
  p_lamp -- "80 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "15 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass --> p_electronics
  p_electronics -- "5 kg" --> it
  run_power[/"Power"/] -.-> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
