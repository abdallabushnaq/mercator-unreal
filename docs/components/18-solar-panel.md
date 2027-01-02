# Solar panel

Makes 2 kW from sunlight, which is only a fifth as strong here as at Earth. It is the reserve for the time when all reactors are off.

No. 18, 0.5 t. To build it takes 15.9 MWh and 19.4 hours of work.

```mermaid
flowchart LR
  it{{"Solar panel"}}
  p_solar_sheet("Solar sheet")
  glass["Glass"]
  dark(["Dark rock"])
  dark --> glass
  glass --> p_solar_sheet
  aluminium["Aluminium"]
  dark --> aluminium
  aluminium --> p_solar_sheet
  carbon_fibre["Carbon fibre"]
  plastics["Plastics"]
  carbon["Carbon"]
  dark --> carbon
  carbon --> plastics
  hydrogen["Hydrogen"]
  water["Water"]
  dark --> water
  water --> hydrogen
  hydrogen --> plastics
  plastics --> carbon_fibre
  carbon_fibre --> p_solar_sheet
  silicon["Silicon"]
  dark --> silicon
  silicon --> p_solar_sheet
  plastics --> p_solar_sheet
  p_solar_sheet -- "350 kg" --> it
  p_frame("Frame")
  magnesium["Magnesium alloy"]
  dark --> magnesium
  magnesium --> p_frame
  steel["Steel"]
  metal(["Metal rock"])
  metal --> steel
  steel --> p_frame
  p_frame -- "100 kg" --> it
  p_cable("Cable")
  aluminium --> p_cable
  plastics --> p_cable
  p_cable -- "35 kg" --> it
  p_electronics("Electronics and sensors")
  plastics --> p_electronics
  aluminium --> p_electronics
  glass --> p_electronics
  p_electronics -- "15 kg" --> it
```

Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.

[All components](README.md), [what everything is made of](../resources.md)

Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand.
