# WORK-000174: Compute networks from material states: programmed elements and the piston path (Prompt 37, stage 3)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-interference-as-physical-com-req-chat-20261128-165.md
**Requirements:** RES-PHC-060, RES-PHC-061, RES-PHC-062, RES-PHC-063
**Decision:** ADR-000294
**Evidence:** VER-000178
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261202T121430-4109656

## Scope

Prompt 37, stage 3 of 10 (REQ-CHAT-20261128-165): programmed element parameters and the programmed network.

## Implementation

- **`coupling/ComputingProgrammable.{h,cpp}`** (new): `resolveMaterialConfiguration` (computed
  parameters written into the configurations, the elements removed; resistive configurations at
  a frequency, their loss a damper), `programmedTransfer`, `runProgrammedOperation`.
- **Helmholtz backend**: the `acoustic-piston` coupling (M = m / S^2 plus its faces' fluid mass,
  stiffness k / S^2, suspension resistance c / S^2); the `axial-strip` geometry implemented.

## Tests

- `ComputingProgrammable.*`; registry rows for `couplings.acoustic-piston` and
  `programmableGeometries.axial-strip`; `ProgrammableComputingModel` follows the stage.

## Regression impact and documentation

- **Regression impact.** A new coupling kind for Helmholtz networks; existing networks unchanged.
- **Limitations:** a rigid piston and quasi-static strips; frequency-dependent configurations need a frequency.
- **Documentation.** `docs/computing/PROGRAMMED_NETWORKS.md` (new); RES-PHC-060..063; the registry rows.

## Traceability

REQ-CHAT-20261128-165 -> RES-PHC-060, RES-PHC-061, RES-PHC-062, RES-PHC-063 -> WORK-000174 -> evidence (pending)

## Transitions

- 2026-12-01T00:08:10.712566+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-12-02T17:17:08.285275+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
