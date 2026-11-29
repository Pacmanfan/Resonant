# WORK-000068: Visualization audit and the unified scientific data model

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-28-universal-scientific-req-chat-20261128-012.md
**Requirements:** RES-VIS-001, RES-VIS-002, RES-VIS-003, RES-VIS-004, RES-VIS-005, RES-VIS-006, RES-VIS-007, RES-VIS-008, RES-VIS-009, RES-VIS-010, RES-VIS-011, RES-VIS-012
**Decision:** ADR-000248
**Evidence:** VER-000073
**Test-Suites:** core
**Test-Run:** 20261129T125943-1129563

## Scope

Prompt 28 (the universal scientific visualization engine), Part I (the
architecture and gap audit) and Part II (the unified scientific data model),
the prompt's implementation step 1. The renderer and the panels are not
changed here; the later parts (REQ-CHAT-20261128-013..032) build on the model.

## Implementation

- `docs/visualization/VISUALIZATION_AUDIT.md`: the audit (graphics stack, the
  techniques that exist, the data each solver produces, copies and CPU work,
  memory and precision, reuse by part).
- `src/core/visualization/` (new core module, no physics): `ValueBuffer`
  (typed strided views with a shared owner), `DataMetadata` (quantity, unit,
  frame, time, interpolation, precision, provenance, uncertainty by source,
  declared unknowns), `DataGeometry` (point sets, structured grids, cell meshes,
  sampled axes, regions, features), `FieldDataset`, `ParticleDataset`,
  `DerivedQuantities`, `FrameTransform`, `FieldSampling`, `DatasetJson`.
- `src/core/coupling/VisualizationAdapters`: the acoustic field, full-wave
  snapshots / statistics / harmonic field / materials, EM fields, layered-solid
  geometry, displacement and stress, the matter view, measurement records,
  structures and MD trajectories as datasets, wrapping the results' memory.
- `src/core/atomistic/MolecularDynamics`: an opt-in trajectory
  (`MdSettings::trajectoryEvery`, default 0; the calculation is unchanged),
  with the masses, species and cell of the run.
- `tools/check_layering.py`: the visualization module includes no physics
  domain, no coupling, no experiments, laboratory, matter, materials or
  multiphysics module.

## Tests

- `tests/core/test_visualization_model.cpp` (16 tests): wrapped and strided
  views, units and declared facts, grid index convention and mesh
  connectivity, tensor storage order and shear convention, cell values never
  interpolated, phase wrapping to (-pi, pi] and unwrapping, complex derivations
  under the stated convention, von Mises of uniaxial stress and pure shear,
  invariance of principal values, trace and von Mises under rotation, Mohr's
  circle of a rotated engineering strain, levels with references and masks,
  grid / mesh (tetrahedron, curved 20-node hexahedron) / axis sampling, particle
  validation, bit-exact JSON round trips and the refused newer version.
- `tests/core/test_visualization_adapters.cpp` (7 tests): pointer identity for
  every wrapped array; the monopole closed form |p| = A / r and arg p = -k r;
  the EM module's own |E|; the layered solver's own von Mises stresses and
  nodal displacements; the matter view's per-element and per-node fields; the
  uncertainty budget kept by source; the MD run's own kinetic energy from the
  wrapped velocities, and an unchanged run with the trajectory recorded.

## Regression impact and documentation

- Behaviour of the application is unchanged (no renderer, panel or controller
  edits). The MD settings gain a field with a default that records nothing;
  `MdResult` gains the run's species, masses, cell and the optional trajectory.
- Documentation: `docs/requirements/visualization.md` (RES-VIS-001..012),
  `docs/decisions/ADR-000248-...`, `docs/visualization/VISUALIZATION_AUDIT.md`,
  `docs/visualization/DATA_MODEL.md`, `docs/architecture/overview.md`,
  `docs/README.md`, `IMPLEMENTATION_STATUS.md` (the prompt's four states),
  `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-012 -> RES-VIS-001, RES-VIS-002, RES-VIS-003, RES-VIS-004, RES-VIS-005, RES-VIS-006, RES-VIS-007, RES-VIS-008, RES-VIS-009, RES-VIS-010, RES-VIS-011, RES-VIS-012 -> WORK-000068 -> evidence (pending)

## Transitions

- 2026-11-29T15:48:03.593844+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-29T18:23:39.050680+00:00 active -> completed by agent-dev-20261129101237-91b41e
