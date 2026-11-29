# WORK-000073: REH-1A, the adaptive resonant energy harvester, with net useful energy

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-10-adaptive-resonant-energy-ha-req-chat-20261128-129.md
**Requirements:** RES-ADS-023, RES-ADS-024, RES-ADS-025
**Decision:** ADR-000244
**Evidence:** VER-000081
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T150547-2221536

## Scope

Prompt 34, section 10 (the adaptive resonant energy harvester REH-1A, its
operating modes, net useful energy, changing environmental conditions).

## Implementation

- **`src/core/coupling/AdaptiveHarvester.{h,cpp}`** (new): the reference
  cantilever (the existing harvester model with stated layers and sizes) and
  the five operating modes built on the adaptive plant and loop; arrays of the
  same total material; a physical mechanism's range taken from its actuator.
- **`src/core/coupling/AdaptiveHarvesterStudies.cpp`** (new): the study kind
  `adaptive-harvester`: every mode under one environment and one energy
  boundary, with gross output, control consumption by term, net energy, and
  the verdict of each mode against the fixed baseline on net energy.

## Tests

- `AdaptiveHarvester.*` (4): the baseline is the existing cantilever and its
  fixed mode settles on the phasor model's power; the array's material and its
  coupled or uncoupled label; the modes compared on net energy under a drift;
  adaptation that costs more than it gains, the effect of the boundary, and a
  steady excitation under which nothing beats the fixed harvester.
- `ReferenceResults.*`: the entry `adaptive/adaptive-harvester`.

## Regression impact and documentation

- **Regression impact.** New files only.
- **Limitations, stated in `IMPLEMENTATION_STATUS.md` and the document.**
  REH-1 of Prompt 33 is not part of the application: the baseline is the
  existing cantilever model; the acoustic stage is not modelled (the base
  acceleration is the environment); one mode per resonator, a resistive load,
  no storage element; peak stress is not computed; the experimental-validation
  workflow of the prompt's section 17 is not extended here: no measured
  harvester data exists, and nothing is presented as validated.
- **Documentation.** `docs/physics/ADAPTIVE_ENERGY_HARVESTING.md` (new);
  `adaptive_systems.md` RES-ADS-023..025; `REFERENCE_RESULTS.md`;
  `IMPLEMENTATION_STATUS.md`; `docs/README.md`; `requirements.txt`.

## Traceability

REQ-CHAT-20261128-129 -> RES-ADS-023, RES-ADS-024, RES-ADS-025 -> WORK-000073 -> evidence (pending)

## Transitions

- 2026-11-29T16:24:39.051787+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-29T20:17:13.806107+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
