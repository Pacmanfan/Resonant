# WORK-000110: REH-1's coupled response: from the incident wave to the load, two-way through the collector

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-4-acoustic-energy-collection-a-req-chat-20261128-115.md
**Requirements:** RES-REH-009, RES-REH-010, RES-REH-011, RES-REH-012, RES-REH-013, RES-REH-014, RES-REH-015, RES-REH-016
**Decision:** ADR-000276
**Evidence:** VER-000117
**Test-Suites:** core
**Test-Run:** 20261130T020157-206007

## Scope

Prompt 33 stage 2 (sections 4, 4.1, 5, 5.1, 5.2, 7, 7.1): the coupled device
simulation from the incident wave through the collector into the cantilevers,
their transducers and loads, with the energy transfer verified at every
junction; single tones, sweeps, bands and time-dependent excitation; resonance
characterization; coupled resonators; load matching.

## Implementation

- **`src/core/coupling/CavityResonators.{h,cpp}`** (new): the Helmholtz neck's
  air, the cavity and N cantilevers in its back wall as one linear system.
  - Two-way: each swept volume loads the cavity, so the cantilevers are coupled
    through its air.
  - The steady state, scaled, accepted below a normwise backward error of
    1e-10; resistances at the solve's frequency, or at the resonance.
  - The coupled undamped natural frequencies, shorted and open.
  - With one cantilever and the resistances at the resonance it is the hand
    bell's cavity chain steady state (`cavityChainHarmonic`, to 1e-9, tested);
    HandBell is unchanged.
- **`src/core/coupling/EnergyHarvesterResponse.{h,cpp}`** (new):
  - `solveHarvesterHarmonic`: behind a baffle or a housing, the bell's own
    solution; behind a Helmholtz resonator, the cavity network. Four chain
    stages (collector, resonators, transducer, load), each balance from
    separately computed terms, every join checked. Ratios named by numerator
    and denominator (capture, conversion, delivery, overall, effective area),
    against the boundary's incident reference.
  - `harvesterNaturalFrequencies`, `harvesterFrequencyResponse` (power peaks
    refined by golden section), `harvesterLoadSweep` (a refined optimum with its
    validity), `harvesterBandResponse` (a band of plane-wave noise,
    spectrum-weighted).
  - `solveHarvesterTransient`: the cavity chain in time with one cantilever, the
    bell's transient behind a baffle or a housing (the rectifier included).
- **`src/core/coupling/EnergyHarvester.{h,cpp}`**: further cantilevers in the
  cavity's back wall (`cavityResonators`), validated (Helmholtz only, they fit,
  their faces together within the back wall, linear loads, rigid roots, the
  device's medium) and in the JSON form.

## Tests

- `tests/core/test_energy_harvester_response.cpp` (9 cases):
  - the cavity chain's steady state to 1e-9;
  - every stage and join over five frequencies and three collectors;
  - no design absorbing more than the available power (with and without the
    neck's viscous loss, five loads);
  - the coupled modes against the uncoupled ones (their squared product by
    hand), the power peaks at the coupled modes, open terminals raising them;
  - two identical cantilevers in one cavity keeping their own frequency in the
    antisymmetric mode;
  - the load optimum with its validity and the level independence;
  - a band against tones of its spectral share;
  - the transient settling on the steady state within 1 % (0.1 % found);
  - the Helmholtz device against the bare face, with the ratios'
    multiplication.
- `ReferenceResults`: the entry `conversion/conversion.energy-harvester`.
- t2 20261130T020157-206007 PASS (core 1364 cases, app/gui 195, audits, layering).

## Regression impact and documentation

- New files; the definition gains an optional field (older device forms read
  unchanged).
- Documentation:
  - `docs/requirements/energy_harvester.md` (RES-REH-009..016);
  - `docs/physics/ENERGY_HARVESTER.md` ("The coupled response" with REH-1's
    numbers);
  - `docs/verification/REFERENCE_RESULTS.md`;
  - `IMPLEMENTATION_STATUS.md`, `requirements.txt`.

## Limitations

- Reduced-order throughout: the lumped collector, the cantilevers' first mode,
  rigid roots, linear loads behind the cavity.
- Several cantilevers in one cavity in the frequency domain only.
- The incident wave is prescribed.
- REH-1 absorbs a few percent of the available power; design comparisons and
  optimization are the later stages'.

## Traceability

REQ-CHAT-20261128-115 -> RES-REH-009, RES-REH-010, RES-REH-011, RES-REH-012, RES-REH-013, RES-REH-014, RES-REH-015, RES-REH-016 -> WORK-000110 -> evidence (pending)

## Transitions

- 2026-11-30T05:09:18.485607+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-11-30T07:13:27.222414+00:00 active -> completed by agent-dev-20261128230417-d19bcd
