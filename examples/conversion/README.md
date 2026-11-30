# Energy conversion examples

| Project | Shows | Assumptions and limits |
|---|---|---|
| `electric-bell.resonant` | The Electric Bell's reference configuration (project extension `electricBell`): a prescribed 224 Hz monopole 0.5 m above a 30 x 10 mm brass / PZT-5A unimorph cantilever flush in a rigid baffle, wired to a 36 kOhm resistor; the scene shows the parts for orientation | the bell's definition is what is solved (`docs/physics/ELECTRIC_BELL.md`); the scene objects are labels (the baffle is drawn finite, the resistor schematic); handbook constants of an illustrative design, nothing measured. Demonstration I runs on it (`docs/demos/ELECTRIC_BELL_DEMO.md`) |

## Data

| File | What it is |
|---|---|
| `data/bell-voltage-run1.csv` | **Synthetic**, not a measurement: the reference bell's terminal voltage between 200 and 250 Hz from its own model with a modal damping ratio of 0.013 and 1 % noise (seed 1), for the laboratory's calibration of the bell (`conversion.electric-bell`, REQ-CHAT-20261128-072) |
| `data/bell-voltage-run2.csv` | **Synthetic**: an independent repeat (other frequencies, seed 2) for the validation |

