# WORK-000111: Programmable structures stage 4: configuration-dependent structures, load paths, manufacturing

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-8-reconfigurable-mechanical-la-req-chat-20261128-136.md
**Requirements:** RES-PGM-021, RES-PGM-022, RES-PGM-023, RES-PGM-024, RES-PGM-025, RES-PGM-026
**Decision:** ADR-000258
**Evidence:** VER-000106
**Test-Suites:** core, layering, audits
**Test-Run:** 20261130T002918-3518730

## Scope

REQ-CHAT-20261128-136, stage 4 of 10 of Prompt 35: reconfigurable mechanical lattices and
structures (sections 8, 10 and 15): each configuration analysed as its own structure - static,
modal, forced and stability response, load paths compared across configurations - and the
manufacturing constraints and export of a configuration.

## Implementation

- `src/core/mechanics/StructuralModel.{h,cpp}` (shared, additive): frame member end releases
  (static condensation in the element matrices and stresses), point masses and node springs in
  the assembly, internal forces and reactions; validation of the new items.
- `src/core/mechanics/Buckling.{h,cpp}`: the frame's geometric stiffness from the axial forces
  of a static solution and the linear buckling load factors.
- `src/core/coupling/ProgrammableMechanics.{h,cpp}`: the frame model of a configuration (members
  from components, joints and connection states: rigid, released, springs; stowed components out;
  materials and material states from the library), load cases and monitors, the structural result
  (displacements, member forces, stresses, reactions, modes, buckling), forced response, and the
  comparison of load paths across configurations with its reasons.
- `src/core/coupling/ProgrammableManufacturing.{h,cpp}`: geometric validity against stated process
  constraints (minimum feature, clearance, joint tolerance) and what is not assessed; the STEP
  export of a configuration's components with the assembly document and what the format loses.

## Tests

- Core: `FrameReleases.*` (3 cases: a pin-jointed truss carries axial forces only; a tip spring in
  parallel with 3 E I / L^3 and Rayleigh's tip-mass frequency; Euler buckling loads),
  `ProgrammableMechanics.*` (8 cases: each configuration assembled from its own connections; the
  brace's load path P / cos 45 deg; a material state changing the stiffness and not the geometry;
  an unsupported frame and contact refused; the forced response's static limit; buckling by
  configuration; manufacturability; the STEP export).
- The scripts/run_tests.py run is linked below as **Test-Run:**.

## Regression impact and documentation

- `mechanics/StructuralModel` gains optional items (empty by default: existing models assemble
  as before; their tests keep passing); announced to all agents.
- Documentation: RES-PGM-021..026, `docs/programmable/RECONFIGURABLE_STRUCTURES.md`,
  `docs/requirements/requirements.txt`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- Linear frame models (Euler-Bernoulli); contact connections are not linear springs and are
  refused; manufacturing checks are geometric against stated constraints (no process model).

## Traceability

REQ-CHAT-20261128-136 -> RES-PGM-021, RES-PGM-022, RES-PGM-023, RES-PGM-024, RES-PGM-025, RES-PGM-026 -> WORK-000111 -> evidence (pending)

## Transitions

- 2026-11-30T05:13:00.077200+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-11-30T05:43:09.912144+00:00 active -> completed by agent-dev-20261129104852-c8369e
