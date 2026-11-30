# WORK-000113: Programmable structures stage 5: programmable waveguides, routing and periodic cells

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-6-reconfigurable-metamaterials-req-chat-20261128-137.md
**Requirements:** RES-PGM-027, RES-PGM-028, RES-PGM-029, RES-PGM-030
**Decision:** ADR-000258
**Evidence:** VER-000111
**Test-Suites:** core, layering, audits
**Test-Run:** 20261130T011200-3946250

## Scope

REQ-CHAT-20261128-137, stage 5 of 10 of Prompt 35: reconfigurable metamaterials and wave
structures (sections 11 and 12): configuration-dependent wave propagation, routing and resonance
in a waveguide built from the structure's components, and the dispersion of a periodic cell.

## Implementation

- `src/core/acoustics/DuctNetwork.{h,cpp}`: plane-wave networks of ducts - exact duct transfer
  matrices as nodal admittances with Kirchhoff wall losses, junctions, side Helmholtz resonators
  (the existing lumped model without free-field radiation), series apertures (orifice inertance
  with end corrections reduced by the duct's walls, Ingard's interaction factor, and viscous
  resistance), rigid, anechoic, open and stated terminations, sources; the complete power balance
  with its residual; the cut-off of every duct; the field along a duct.
- `src/core/coupling/ProgrammableWaves.{h,cpp}`: the waveguide of a configuration from its
  channels, apertures and resonators (junctions from coincident ends, stowed resonators sealed,
  apertures never wider than their channels), the response per port, the comparison of
  configurations, and the Bloch dispersion of a resonator cell.
- Description: parameters driven by a joint coordinate (schema 4); `parameterValue`; driven
  parameters in the comparison.

## Tests

- Core: `DuctNetwork.*` (6 cases: ((S1 - S2)/(S1 + S2))^2 and 4 S1 S2/(S1 + S2)^2; the quarter-wave
  stop of a closed branch; the 1/9 and 4/9 junction split; the Helmholtz shunt 2 Z_H/(2 Z_H + Z_0)
  and an independent cell model; the series orifice in a wall and in a duct, exp(-2 alpha L); the
  cut-off), `ProgrammableWaves.*` (4 cases: routing and resonator switching; a telescoping neck
  retuning the resonance; the cell's stop band predicting the finite structure's; the model's
  limits).
- The scripts/run_tests.py run is linked below as **Test-Run:**.

## Regression impact and documentation

- New acoustics and coupling modules; existing behaviour unchanged.
- Documentation: RES-PGM-027..030, `docs/programmable/PROGRAMMABLE_WAVEGUIDES.md`,
  `docs/requirements/requirements.txt`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- Plane waves below the first cross mode; no junction mass or evanescent fields; linear
  acoustics; an aperture is a circular orifice of equal area centred in its duct.

## Traceability

REQ-CHAT-20261128-137 -> RES-PGM-027, RES-PGM-028, RES-PGM-029, RES-PGM-030 -> WORK-000113 -> evidence (pending)

## Transitions

- 2026-11-30T05:43:46.770826+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-11-30T06:24:11.909414+00:00 active -> completed by agent-dev-20261129104852-c8369e
