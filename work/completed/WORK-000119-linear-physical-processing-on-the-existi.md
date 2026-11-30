# WORK-000119: Linear physical processing on the existing solvers: backends, operations, references

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-wave-interference-as-a-compu-req-chat-20261128-145.md
**Requirements:** RES-PHC-013, RES-PHC-014, RES-PHC-015, RES-PHC-016, RES-PHC-017, RES-PHC-018, RES-PHC-019, RES-PHC-020
**Decision:** ADR-000259
**Evidence:** VER-000124
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T023502-541219

## Scope

Prompt 36, stage 3 of 10: sections 4 (interference), 5 (resonator networks) and 6 (physical
filtering and signal transformation).

## Implementation

- **`src/core/oscillators/TransferMatrix.{h,cpp}`** (new): the transfer matrix and harmonic
  balance of lumped networks.
- **`src/core/coupling/ComputingBackends.{h,cpp}`** (new): the four backends on the existing
  solvers; `manipulators/Helmholtz` exposes its model's pieces.
- **`src/core/computing/References.{h,cpp}`**, **`src/core/coupling/ComputingOperations.{h,cpp}`**
  (new): digital references, error metrics and the operations end to end.
- `ComputingCatalog.cpp`: the implemented backends, operations, nodes, couplings and quantities.

## Tests

- `TransferMatrix.*` (3), `ComputingBackends.*` (3: the Helmholtz network against
  `analyzeHelmholtz` and `coupledHelmholtz`, the FDTD against the free field) and
  `ComputingOperations.*` (8) in `test_transfer_matrix.cpp` and `test_computing_operations.cpp`.
- `PhysicalComputingModel.*` adjusted to the backends that now run; `ReferenceResults.*`.

## Regression impact and documentation

- **Regression impact.** New files; `manipulators/Helmholtz` gains functions, its existing ones
  are unchanged.
- **Limitations:** lumped models are reduced-order and say so; the FDTD backend models
  free-field devices only; ideal readout inside these runs; no physical correlator.
- **Documentation.** `docs/computing/PHYSICAL_NETWORKS.md`, `OPERATIONS_AND_REFERENCES.md` (new);
  RES-PHC-013..020; the manifests.

## Traceability

REQ-CHAT-20261128-145 -> RES-PHC-013, RES-PHC-014, RES-PHC-015, RES-PHC-016, RES-PHC-017, RES-PHC-018, RES-PHC-019, RES-PHC-020 -> WORK-000119 -> evidence (pending)

## Transitions

- 2026-11-30T06:41:50.641747+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-30T07:47:52.746473+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
