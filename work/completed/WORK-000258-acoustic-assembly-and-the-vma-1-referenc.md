# WORK-000258: Acoustic assembly and the VMA-1 reference study

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-30-acoustic-assembly-and-the-vma--req-chat-20261130-015.md
**Requirements:** RES-VMF-034, RES-VMF-040, RES-VMF-041, RES-VMF-042, RES-VMF-043, RES-VMF-044
**Decision:** ADR-000293
**Evidence:** VER-000263
**Test-Suites:** core
**Test-Run:** 20261205T064154-3193997 (t2, affected suites, PASS)

## Scope

Prompt 40 stage 5 (MATTER_FABRICATOR_ARCHITECTURE.md section 4.7, ADR-000293): assembly targets with tolerances
(line, ring, square lattice, three-dimensional grid, user-defined object); field programs that capture particles
where they are, move them to the targets of least travel and reconfigure them, integrated through the stage 4b
particle dynamics; metrics measured from the trajectories; the stability after the field is removed, calculated;
the VMA-1 reference study (the corners of a cube, reduced in count when it cannot be assembled; the ten steps of
the request; consolidation not performed).

## Implementation

- `src/core/coupling/AcousticAssembly.h/.cpp` (new): `AssemblyTarget` (validation, JSON `resonant.assembly-target`
  v1) and the generators `lineTarget`, `ringTarget`, `squareLatticeTarget`, `gridTarget`, `objectTarget`,
  `transformedTarget`; `assignTargets` (Hungarian method); `alignedDeviation` (Kabsch); `radiatedPower` (point
  sources with mutual radiation); `findTrapsNear`; `runAssembly` (a capturable disordered start, capture, move,
  hold, reconfigure, hold, ramp down, field off, with the drive designed at every update; every metric of
  RES-VMF-042 from the trajectories; stability after removal; JSON `resonant.assembly-run` v1); `runVma1Study`
  (the cube from two opposed 16 x 16 arrays, the reductions, the ten steps).
- `src/core/coupling/TrappingField.h/.cpp`: `TrapSpec::phase` (a trap's own phase); `balanceTraps` (iterative
  backpropagation with the signatures, deterministic restarts); `designDrive` (the phase-only drive designed from
  the radiation force: net force with the buoyant weight and the stiffness's eigenvalues at every trap, analytic
  gradient, limited-memory BFGS); phases interpolated the shorter way round in programs (extends RES-VMF-034).
- `src/core/coupling/ParticleDynamics.cpp`: a field switched off is not region-checked (it exerts no force); the
  collision sub-interval applies to approaching pairs not yet in contact (pairs in contact are left to the
  adaptive steps).

## Tests

- `tests/core/test_acoustic_assembly.cpp` (new, 9 tests): the targets' shapes, transforms and JSON; the
  assignment against every permutation; the rigid alignment; the radiated power against the intensity through a
  far sphere; balanced traps against cancelling equal phases; designed drives against superposed traps (eight traps
  in disorder, the design's force against the model's); one bead carried, held and released, its fall against the
  one-dimensional fall; refusals; the VMA-1 study.
- `tests/core/test_particle_dynamics.cpp` (TrappingField, ParticleDynamics): rerun unchanged after the
  ParticleDynamics and TrappingField changes.
- `tests/core/test_reference_results.cpp`: `coupling.acoustic-assembly` registered (closed form, RES-REL-006).

## Regression impact and documentation

- TrappingField: `TrapSpec` gains a phase (default 0: unchanged drives); `designDrive` and `balanceTraps` are new
  functions, used by the assembly.
- Result: VMA-1 assembles the full cube (eight beads within 0.0066 mm of their corners after 290 ms, the
  reconfiguration within 0.0079 mm, no collision or loss); it leaves its tolerance 5 ms after the field is off.
  ParticleDynamics: the sub-interval change affects runs with contacts; the 014 tests pass unchanged.
- Documentation: `docs/physics/ACOUSTIC_ASSEMBLY.md` (new); `docs/physics/PARTICLE_DYNAMICS.md` (balanced traps,
  designed drives); `docs/requirements/matter_fabricator.md` (RES-VMF-034 extended, RES-VMF-040..044);
  `docs/requirements/requirements.txt`; `docs/README.md`; `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md`
  (section 4.7, status); `IMPLEMENTATION_STATUS.md`; `docs/verification/REFERENCE_RESULTS.md`.

## Traceability

REQ-CHAT-20261130-015 -> RES-VMF-034, RES-VMF-040, RES-VMF-041, RES-VMF-042, RES-VMF-043, RES-VMF-044 -> WORK-000258 -> evidence (pending)

## Transitions

- 2026-12-05T10:49:48.421605+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T11:52:53.809763+00:00 active -> completed by agent-dev-20261204224355-fd84e4
