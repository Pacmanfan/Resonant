# WORK-000041: The Electric Bell: audit, parameterized system and reference configuration

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-30-the-electric-bell-co-req-chat-20261128-057.md
**Requirements:** RES-BELL-001, RES-BELL-002, RES-BELL-003
**Decision:** ADR-000242
**Evidence:** VER-000049
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T015841-250604

## Scope

Prompt 30 (the Electric Bell), step 1 of 17: Part I (the architectural and
scientific audit) and Part II (the parameterized physical system). The
chain's response is the work of the later steps (REQ-CHAT-20261128-058..073).

## Implementation

- **`docs/physics/ELECTRIC_BELL.md`** (new): the audit (reusable models,
  couplings, geometry, materials, accounting, visualization, numerical
  limits, prerequisites), the system's parts, the mounting, the reference
  configuration and the fidelity labels.
- **`src/core/coupling/ElectricBell.{h,cpp}`** (new).
  - `ElectricBellSystem`: source, medium, layered cantilever with its
    mounting, transducer layers with electrodes, connection and load
    network; validation with reasons; one JSON form.
  - `bellParameters`, `bellParameter`, `withBellParameter`: every numeric
    parameter by path, a change returning a validated copy.
  - `describeBell`: the lumped cantilever built from the layers
    (`mechanics/PiezoelectricBeam`, reused), areas, acoustic geometry,
    assumptions and what lies outside the accounting boundary.
  - `BellFidelity` and its statements.
  - `ElectricBellSystem::reference()`: drive and load derived from the
    definition (224 Hz, 36 kilohm).
- **Requirement and decision:** `docs/requirements/electric_bell.md`
  (RES-BELL-001..003), ADR-000242.

## Tests

- `tests/core/test_electric_bell.cpp` (new), five tests:
  - the reference system is valid and survives its JSON form;
  - the resonator's frequency against the Euler-Bernoulli closed form
    computed in the test from the layers, the open-circuit relation, the
    areas, mass and acoustic geometry;
  - the four fidelity labels;
  - parameters read and changed by path (length as L^-2, electrode area,
    poling sign, the fluid), with refusals;
  - twenty-four refusals with their reasons, also through the JSON form.
- The t2 run is linked below.

## Regression impact and documentation

- New files only in the source tree; no existing model is changed.
- `IMPLEMENTATION_STATUS.md` gains the milestone's section: the definition
  is tested, the chain's response is listed as missing.
- `docs/README.md`, `docs/requirements/requirements.txt`, `DECISIONS.md` and
  `docs/decisions/decisions.txt` name the new documents.
- The scenario file `demos/scenarios/electric-bell.json` is unchanged: no
  missing stage became real in this step.

## Limitations

- The definition computes no response by itself.
- The source is prescribed; a bell's shell is not modelled.
- The resonator is a layered cantilever, baffled or over a sealed housing.
- The lumped properties are those of one Rayleigh mode.

## Traceability

REQ-CHAT-20261128-057 -> RES-BELL-001, RES-BELL-002, RES-BELL-003 -> WORK-000041 -> evidence (pending)

## Transitions

- 2026-11-29T02:40:49.719054+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T07:08:45.732370+00:00 active -> completed by agent-dev-20261128212938-380e63
