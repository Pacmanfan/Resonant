# WORK-000053: The Electric Bell: prescribed acoustic excitation, the environment and the pressure load on the face

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-2-1-acoustic-source-support-an-req-chat-20261128-058.md
**Requirements:** RES-BELL-004, RES-BELL-005, RES-BELL-006
**Decision:** ADR-000242
**Evidence:** VER-000052
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T033708-996249

## Scope

Prompt 30 (the Electric Bell), step 2 of 17: Part II.1 (the acoustic source),
II.2 (the acoustic environment) and III.1 (acoustic-to-mechanical coupling).

## Implementation

- **`src/core/acoustics/SourceExcitation.{h,cpp}`** (new): a prescribed monopole,
  dipole or plane wave; harmonic, tone-burst and swept waveforms; exact
  pressure, particle velocity and intensity with a complex wavenumber;
  radiated power; transient pressure by travel time, the dipole with its
  near-field integral.
- **`src/core/coupling/AcousticLoading.{h,cpp}`** (new): the coupling
  `acoustic.pressure-to-structure` for a flat shielded face.
  - The generalized force integrates the blocked pressure with the mode's
    shape over the face (Gauss-Legendre), in amplitude and phase.
  - The uniform-pressure force and the field's non-uniformity are reported
    beside it.
  - The face's radiation resistance (simple source, k L < 1), and an
    added-mass estimate that is not applied.
  - The generalized force in time.
- **`src/core/coupling/ElectricBell.{h,cpp}`:** the system's source, medium
  and face handed to those modules; `bellAcousticLoad`; air, water and the
  acoustic module's media.
- **`src/core/coupling/CouplingModels.cpp`:** the coupling is "external"
  (implemented outside the engine) with its tests and limits. The engine
  still refuses a system that names it.
- **`demos/scenarios/electric-bell.json`:** the stage "field drives
  resonator" is partial: the load exists, the coupled response does not yet.

## Tests

- `tests/core/test_acoustic_loading.cpp` (new), eleven cases:
  - the monopole's and dipole's power through spheres in the near and the
    far field (a numerical integral of the intensity);
  - the particle velocity against a finite difference of the pressure;
  - waveforms; transients settling to the harmonic field;
  - the closed-form force of a uniform pressure; an oblique wave against a
    fine trapezoid sum; a near point source against a midpoint sum;
  - the largest absorption cross-section of a simple source, from the
    separately computed load and radiation resistance;
  - the transient force; Gauss-Legendre exactness.
- `tests/core/test_electric_bell.cpp`: the reference load by hand; source
  model, medium and mounting; the catalog entry.
- `tests/core/test_reference_results.cpp`: the coupling's registry entry.
- The t2 run is linked below.

## Regression impact and documentation

- The coupling catalog changes one entry from planned to external; the
  multiphysics validation tests still see it refused by the engine.
- `docs/physics/ELECTRIC_BELL.md` (the field, the load, the radiation, the
  limits), `docs/physics/COUPLING_ARCHITECTURE.md`,
  `docs/verification/REFERENCE_RESULTS.md`, `docs/demos/DEMO_SCENARIOS.md`,
  `IMPLEMENTATION_STATUS.md`, the requirement manifest.

## Limitations

- The source is prescribed; a free field in front of the face.
- An infinite baffle or a small sealed housing; no finite-baffle diffraction.
- The radiation resistance holds for k L < 1; above it is reported as
  unknown.
- The fluid's added mass is estimated and not applied.
- Transient fields need a lossless medium.
- The coupled response of the chain is the work of REQ-CHAT-20261128-062.

## Traceability

REQ-CHAT-20261128-058 -> RES-BELL-004, RES-BELL-005, RES-BELL-006 -> WORK-000053 -> evidence (pending)

## Transitions

- 2026-11-29T07:15:39.361162+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T08:50:46.779495+00:00 active -> completed by agent-dev-20261128212938-380e63
