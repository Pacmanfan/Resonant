# WORK-000257: Particle dynamics in acoustic fields: trapping fields, traps, force balance, contact and the energy ledger

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-30-particle-dynamics-in-acoustic--req-chat-20261130-014.md
**Requirements:** RES-VMF-034, RES-VMF-035, RES-VMF-036, RES-VMF-037, RES-VMF-038, RES-VMF-039
**Decision:** ADR-000293
**Evidence:** VER-000262
**Test-Suites:** core
**Test-Run:** 20261205T051610-2941959 (t2, affected suites, PASS)

## Scope

Prompt 40 stage 4b (MATTER_FABRICATOR_ARCHITECTURE.md sections 4.5 and 4.6, ADR-000293): particle trajectories
under the radiation force of stage 4a (REQ-CHAT-20261130-013) with drag (Stokes, Schiller-Naumann correction),
buoyant weight, added mass, inertia or the stated overdamped limit, particle-particle and wall contact (Hertz,
Tsuji damping); programmable trapping fields from phased arrays and a rigid wall by image sources; traps from the
computed potential with stiffness, depth, holding force and escape measures; the energy ledger; trajectories as
particle datasets; the air (40 kHz levitation) and liquid (megahertz, overdamped) regimes.

## Implementation

- `src/core/coupling/TrappingField.h/.cpp` (new): `PhasedArray` (planar grid of omnidirectional point sources),
  `RigidPlane` (image sources), `TrappingSetup`, `opposedArrays`, `airLevitatorSetup`; `programDrive` (focus and
  node phase signatures, several traps by phase-only superposition); `trappingField` (free-field superposition
  with the wall's images); `TrappingProgram` / `ProgramStep` / `programSchedule` (traps moved per step, the
  array updated at a stated rate) and `FieldSchedule`; `findTraps` (grid minima of U + U_g refined by Newton,
  stiffness eigen-decomposition, natural frequencies and damping ratios, watershed depth over a saddle or the
  region's edge, holding force and ratio, escape flow speed, thermal ratio; JSON `resonant.trap-search` v1).
- `src/core/coupling/ParticleDynamics.h/.cpp` (new): the drag law and terminal speed; `ContactMaterial` and the
  nominal materials; `tsujiAlpha` (the dashpot coefficient that restores a stated restitution), `hertzContact`,
  Hertz's contact time and overlap; `runParticles` (the regime chosen by the response time against the force's
  time scale, stated, overdamped refused where invalid; inertial Dormand-Prince on scaled states in sub-intervals
  limited by motion, trap period and collisions; overdamped with implicit elastic contacts by nonlinear
  Gauss-Seidel; lost particles; the radiation model's region check on every field; collision counts; the energy
  ledger with the field's work at updates; JSON `resonant.particle-run` v1); `particleTrajectories` (a simulated
  grain `ParticleDataset` with speed, radiation force and radius).

## Tests

- `tests/core/test_particle_dynamics.cpp` (new, 11 tests): the rigid plane's image (zero normal velocity, twice the
  pressure); the focus's in-phase arrival, the node between opposed arrays, twin traps; the 1-D standing wave with
  gravity (equilibria, stiffness, holding force, depth against dense sampling); the air levitator's trap (sag w/k,
  holding, target following); Hertz's collision (duration, overlap) and the restitution at two speeds with its
  dissipation; a bead dropped on a wall (e^2 h); a trapped bead's damped frequency and drag decay; Bruus's
  overdamped acoustophoresis (Stokes and corrected drag) and the inertial agreement; overdamped particles meeting
  at a node; a moving trap carrying two beads with the ledger closed and the dataset; refusals.
- `tests/core/test_reference_results.cpp`: `coupling.trapping-field` and `coupling.particle-dynamics` registered
  (closed form, RES-REL-006).

## Regression impact and documentation

- New modules only; no existing code changed. `docs/physics/PARTICLE_DYNAMICS.md` (new),
  `docs/requirements/matter_fabricator.md` (RES-VMF-034..039), `docs/requirements/requirements.txt`,
  `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` (audit row 9, status), `IMPLEMENTATION_STATUS.md` (two rows),
  `docs/physics/ACOUSTIC_RADIATION_FORCE.md` (link), `docs/verification/REFERENCE_RESULTS.md` (two rows),
  `docs/README.md`.

## Traceability

REQ-CHAT-20261130-014 -> RES-VMF-034, RES-VMF-035, RES-VMF-036, RES-VMF-037, RES-VMF-038, RES-VMF-039 -> WORK-000257 -> evidence (pending)

## Transitions

- 2026-12-05T10:15:22.265122+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T10:25:38.403467+00:00 active -> completed by agent-dev-20261204224355-fd84e4
