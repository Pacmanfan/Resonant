# WORK-000098: Programmable structures stage 2: constraints, interference, connectivity, switching

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-reconfigurable-geometry-impl-req-chat-20261128-134.md
**Requirements:** RES-PGM-009, RES-PGM-010, RES-PGM-011, RES-PGM-012, RES-PGM-013, RES-PGM-014
**Decision:** ADR-000258
**Evidence:** VER-000096
**Test-Suites:** core, layering, audits
**Test-Run:** 20261129T213713-1519131

## Scope

REQ-CHAT-20261128-134, stage 2 of 10 of Prompt 35: reconfigurable geometry (section 4: joints,
geometric constraints represented mathematically and enforced by a solver, collision and
interference with the limits of discrete checks), reconfigurable connectivity and topology
(section 5: an explicit connection network, switchable coupling with the physical meaning of
every state and of switching, topology analysis that is not confused with stiffness).

## Implementation

- `src/core/programmable/LoopClosure.{h,cpp}`: coincident, distance, point-on-line, angle and
  contact constraints with their stated equations; the passive joints of closed loops solved by
  Levenberg-Marquardt within their limits; rank, mobility, redundancy; refusal when a loop cannot
  close.
- `src/core/programmable/Interference.{h,cpp}`: exact convex distances (GJK on support functions;
  spheres and capsules as point and segment with a margin), world bounds, interference of a state
  (pairs except jointed ones and design allowances, clearance, envelope), and path checks at
  samples and between them by conservative advancement with stated limitations; continuation of
  closed loops along a path, refusing a change of assembly mode.
- `src/core/programmable/ConfigurationCheck.{h,cpp}`: every reason a state is not a physical
  configuration (state rules, constraints, connection integrity at the rest length,
  interference); saved configurations and the current state must pass it.
- `src/core/programmable/Connectivity.{h,cpp}`: the mechanical element of each connection state,
  the connectivity graph and its metrics (components, detached parts, loops, bridges, algebraic
  connectivity, chains, edge-disjoint redundancy), topology changes, and the energy and momentum of
  switching a connection.
- `src/core/coupling/ProgrammableNetworks.{h,cpp}`: the lumped translational resonator network of
  a configuration along a direction (oscillators::Network).
- Description (`ProgrammableStructure`, `StructureDesign`, `Serialization`, `Configurations`):
  constraints, contact allowances, the envelope and connection rest lengths with their rules,
  edits and schema version 2 (migration 1 -> 2); `placeComponents`; configuration validity on
  save, define and set.

## Tests

- Core: `ProgrammableGeometry.*` (14 cases): convex distances against closed forms; 400 random
  box pairs against an independent separating-axis test; a four-bar linkage against the
  Freudenstein equation (mobility 0, one redundant planar equation); a slider-crank against
  x = a cos t + sqrt(b^2 - a^2 sin^2 t) and a loop outside its limits; distance, angle, slider and
  contact residuals; impossible configurations refused (intersection, clearance, envelope,
  allowances, latch integrity, contact); a path that hits a block between its samples found by the
  continuous check and missed - and said so - by the discrete one; a four-bar path refusing a jump
  of assembly mode; the connectivity graph following connection states; the path-graph algebraic
  connectivity 2(1 - cos(pi/5)); mechanical elements; switching against momentum and kinetic
  energy; a resonator pair (uncoupled, coupled sqrt((k + 2 kc)/m), locked); the migration of a
  version-1 document. `ProgrammableStructure.*` keeps passing with the latch's hole placed at the
  gate's stroke end.
- The scripts/run_tests.py run is linked below as **Test-Run:**.

## Regression impact and documentation

- `src/core/programmable` and a new coupling module only; existing behaviour unchanged.
- Documentation: RES-PGM-009..014 (`docs/requirements/programmable_structures.md`),
  `docs/programmable/JOINTS_AND_CONNECTIONS.md`, `docs/programmable/CONFIGURATION_MODEL.md`,
  `docs/architecture/PROGRAMMABLE_STRUCTURES_ARCHITECTURE.md`, `docs/requirements/requirements.txt`,
  `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- No penetration depth; the passive joints of closed loops are assumed monotone between path
  samples (stated with every result); Levenberg-Marquardt closure from a guess (another assembly mode is
  reported, not searched).
- The lumped network is one-dimensional and translational; contact and controlled connections
  are refused there; variable coupling strength is a set of discrete states.

## Traceability

REQ-CHAT-20261128-134 -> RES-PGM-009, RES-PGM-010, RES-PGM-011, RES-PGM-012, RES-PGM-013, RES-PGM-014 -> WORK-000098 -> evidence (pending)

## Transitions

- 2026-11-30T01:00:57.422093+00:00 created in active by agent-dev-20261129104852-c8369e
- 2026-11-30T03:03:49.054468+00:00 active -> completed by agent-dev-20261129104852-c8369e
