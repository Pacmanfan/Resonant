# WORK-000103: REH-1: the energy harvester as a device of nine replaceable stages

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-prompt-33-resonant-energy-harv-req-chat-20261128-114.md
**Requirements:** RES-REH-001, RES-REH-002, RES-REH-003, RES-REH-004, RES-REH-005, RES-REH-006, RES-REH-007, RES-REH-008
**Decision:** ADR-000276
**Evidence:** VER-000103
**Test-Suites:** core
**Test-Run:** 20261129T234447-2964594

## Scope

Prompt 33 (the Resonant Energy Harvester), stage 1 (sections 1-3, 20, 21, 23):
the audit and capability matrix before the device, the device as nine
replaceable stages over the existing models, the reference device REH-1 with the
basis of every value, model fidelity, the energy boundary, devices and revisions
in the project. The coupled solution is REQ-CHAT-20261128-115.

## Implementation

- **`src/core/coupling/EnergyHarvester.{h,cpp}`** (new): `HarvesterDevice`, nine
  stages (source, collection, structure, resonator, material, transducer, load,
  conditioning, boundary).
  - Stages 1, 4, 6, 7, 8 are one `ElectricBellSystem`, so the Electric Bell's
    models solve them unchanged.
  - The collector is the bell's baffle or housing, or a Helmholtz resonator
    (`manipulators/Helmholtz`) with the cantilever in its cavity's back wall.
  - Structure (`none`) and layer architecture (`homogeneous`) are slots for the
    later stages.
  - One JSON form (`resonant.energy-harvester`, version 1) and the validation:
    what the models cannot represent is refused by name.
  - Parameters by path with their basis (assumed, literature, measured,
    derived); stage replacement by a merge patch of the stage's form.
  - `describeHarvester`:
    - the incident field (the active intensity; p_rms^2/(rho c) only for a
      plane wave);
    - the aperture and its available power I lambda^2/2pi (housing
      lambda^2/4pi);
    - the collector's tuning, each stage's fidelity, the control volume.
- **`src/core/coupling/EnergyHarvesterWorkspace.{h,cpp}`** (new): devices and
  never-overwritten revisions in the project's extension `energyHarvester`.
- REH-1: a plane wave of 100 dB in air, a Helmholtz resonator (neck 4 mm x 6 mm,
  cavity 30 mm radius, 86.5 mm long, tuned to 224 Hz) with the bell's brass /
  PZT-5A cantilever in its back wall, a 36 kOhm load.

## Tests

- `tests/core/test_energy_harvester.cpp` (10 cases):
  - nine stages and the JSON form;
  - stage replacement and refusals;
  - every parameter's basis (none measured; three derived);
  - the plane-wave relation against a near dipole's (1 + 1/(kr)^2) by hand;
  - the available power by hand and from the bell's blocked force and face
    radiation resistance |F|^2/8R;
  - the Helmholtz tuning, compactness and compliance by hand;
  - fidelity labels, the control volume, the refusals, the project round trip.
- t2 20261129T234447-2964594 PASS (core 1309 cases, app/gui 195, CMake build and CTest, audits, layering).

## Regression impact and documentation

- New files only; the bell's definition and solvers are unchanged.
- Documentation:
  - `docs/requirements/energy_harvester.md` (RES-REH-001..008);
  - `docs/architecture/ENERGY_HARVESTER_ARCHITECTURE.md` (audit, map,
    capability matrix, the milestone's stages);
  - `docs/physics/ENERGY_HARVESTER.md`;
  - ADR-000276;
  - the hubs: requirements.txt, decisions.txt, DECISIONS.md, docs/README.md,
    the architecture README, IMPLEMENTATION_STATUS.md.

## Limitations

- The coupled response is the next stage's.
- One structure kind (none) and one layer architecture (homogeneous).
- One cantilever.
- The Helmholtz collector's chain is linear and rigidly clamped.
- Nothing is measured; REH-1 is an illustrative design.

## Traceability

REQ-CHAT-20261128-114 -> RES-REH-001, RES-REH-002, RES-REH-003, RES-REH-004, RES-REH-005, RES-REH-006, RES-REH-007, RES-REH-008 -> WORK-000103 -> evidence (pending)

## Transitions

- 2026-11-30T03:26:59.099268+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-11-30T05:07:47.801686+00:00 active -> completed by agent-dev-20261128230417-d19bcd
