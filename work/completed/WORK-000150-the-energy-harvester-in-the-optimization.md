# WORK-000150: The energy harvester in the optimization framework; robust tolerances outside the design

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-9-integrated-design-optimizati-req-chat-20261128-118.md
**Requirements:** RES-REH-030, RES-REH-031, RES-REH-032, RES-REH-033, RES-OPT-016
**Decision:** ADR-000276
**Evidence:** VER-000146
**Test-Suites:** core
**Test-Run:** 20261130T041218-1548238
**Test-Run:** 20261130T034104-1229641

## Scope

Prompt 33 stage 5 (sections 15, 15.1, 15.2): integrated design optimization of
the device through the existing optimization framework - its parameters as
design variables, its figures of merit as quantities, constraints that reject
with the reason, an optimum verified independently, and robustness under stated
tolerances.

## Implementation

- **`src/core/coupling/HarvesterOptimization.{h,cpp}`** (new): the adapter
  `conversion.energy-harvester`.
  - **Design variables** are the device's parameters by path: the collector,
    the cantilever, the transducer's electrodes, the load and the transducer's
    material as a choice.
  - **Each candidate** is evaluated at its own power resonance in a stated
    range.
  - **Its quantities:**
    - power, energy, efficiencies, the band;
    - mass, power per mass, collector volume, power density;
    - stress, strain, deflection, voltage, current.
  - **The lumped model's validity** is a required constraint (k max(2R, L) of
    the cavity, k L_eff of the neck, Ingard's ratio, a compact aperture, plane
    waves in a structure). A candidate outside it is rejected with the reason.
  - **Stated limits** are constrained or reported; each violation is named.
  - **The template `harvester.load-and-tuning`:** the load and the cavity's
    length of the project's first device, scaled by its available power.
- **`src/core/coupling/OptimizationRegistry.cpp`**: the adapter registered.
- **`src/core/optimization/Engine.cpp`** (a defect fixed): a relative
  tolerance of a binding outside the design space was perturbed about zero, so
  every robust sample was silently the nominal design. It now uses the
  binding's present value (RES-OPT-016 amended).

## Tests

- `tests/core/test_harvester_optimization.cpp` (6 cases):
  - the variables and quantities;
  - an invalid candidate rejected with the reason;
  - the optimum against a direct load sweep (a separate code path) within
    5 %, reproducible;
  - power against mass on a Pareto front;
  - a robust evaluation that is not the nominal one (fails without the
    engine's fix);
  - the template from the project's device.
- `test_optimization_domains.cpp` and `test_optimization_ui.cpp`: the
  templates now cover four adapters.
- t2 20261130T041218-1548238 PASS: the audits and layering run; core and app/gui cached from 20261130T034104-1229641 (core 1505, app/gui 203), which ran with this request's code applied (ADR-000277).

## Regression impact and documentation

- **The engine's fix** changes robust runs whose uncertain parameters lie
  outside the design space. Before, they were the nominal design; now they
  are perturbed as stated.
- **Documentation:**
  - `docs/requirements/energy_harvester.md` (RES-REH-030..033);
  - the optimization requirement RES-OPT-016;
  - `docs/physics/ENERGY_HARVESTER.md`;
  - `requirements.txt`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- Every candidate is evaluated by the reduced-order model; outside its
  validity a candidate is rejected, not extrapolated.
- A rectifier has no steady figures of merit to optimize.

## Traceability

REQ-CHAT-20261128-118 -> RES-REH-030, RES-REH-031, RES-REH-032, RES-REH-033, RES-OPT-016 -> WORK-000150 -> evidence (pending)

## Transitions

- 2026-11-30T08:50:22.765430+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-11-30T09:12:41.468003+00:00 active -> completed by agent-dev-20261128230417-d19bcd
