# WORK-000155: The energy harvester's scene, instant, presentation styles, service and workspace

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-12-visualization-and-scientifi-req-chat-20261128-119.md
**Requirements:** RES-REH-034, RES-REH-035, RES-REH-036, RES-REH-037, RES-REH-038
**Decision:** ADR-000276
**Evidence:** VER-000162
**Test-Suites:** core, app
**Test-Run:** 20261130T190125-4056459

## Scope

Prompt 33 stage 6 (sections 12, 12.1, 12.2, 13): the harvester visually
understandable as one physical system, through the visualization engine
(Milestone 28):
- synchronized views of every domain from one state;
- a selected instant across the domains;
- presentation styles whose every encoding has a physical meaning;
- the dedicated Energy Harvester workspace;
- the service and the automation interface behind them.

## Implementation

- **`src/core/coupling/HarvesterOperations.{h,cpp}`** (new): every evaluation
  by name, read-only:
  - describe, parameters, stages;
  - harmonic, transient, natural-frequencies, frequency-response, load-sweep,
    band;
  - ledger, diagnostics, compare, array;
  - scene, state.

  Every result carries the device, its revision, the fidelity, the
  configuration (the request's settings) and the definition evaluated.
- **`src/core/coupling/HarvesterVisualization.{h,cpp}`** (new):
  - **`harvesterScene`:** every harmonic dataset from one steady solution:
    - the device's cutaway;
    - the pressure, the particle velocity (-grad p / j omega rho) and the
      intensity on a plane in front of the wall;
    - the standing wave along the normal;
    - the collector's state;
    - along a structure's channel, the pressure, the concentration and the
      power passed on; a resonator duct's unit cell;
    - along the beam, the deflection, velocity, strain, stress, strain
      energy and mode shape; its deformed geometry; the coupled natural
      frequencies; the architected layers' moduli;
    - the piezoelectric field, potential, charge and electric displacement;
    - the electrical curves against frequency and the load, and in time;
    - the energy flow, where the work goes, the efficiency's factors.
  - **The styles:** engineering, analytical, material science and cinematic.
    Each gives every dataset an encoding with its physical meaning and a
    built-in colour map of the engine; a dataset without one is refused.
  - **`harvesterInstant`:** every domain's value at a phase of the steady
    state or a time of a run.
- **`src/core/coupling/HarvesterStructures`**: `structureStations`, the state
  along a channel.
- **`EnergyHarvesterResponse`**: the structure's end state and the current
  against frequency.
- **`src/core/services/HarvesterServices.cpp`**, `Services.h`,
  `ProjectServices.cpp`: `EnergyHarvesterService`:
  - the catalog, devices and revisions, and evaluations;
  - storing and deleting a device and keeping a revision, each undoable.
- **The automation interface:**
  - `proto/resonant/v1/harvester/energy_harvester_service.proto` (six
    methods) and its handlers in `src/automation_api/Handlers.cpp`;
  - the MCP tools in `python/resonant_api/mcp.py`;
  - `docs/reference/PROTOBUF_API.md` regenerated.
- **The workspace:** `src/app/EnergyHarvesterPanel` with
  `forms/EnergyHarvesterPanel.ui` and `EnergyHarvesterController`, docked in
  `MainWindow` (Panels > Energy Harvester), in nine sections:
  1. device architecture;
  2. acoustic environment;
  3. structure and materials;
  4. transducer and circuit;
  5. simulation;
  6. results;
  7. optimization: adds the template problem in the Optimization panel and
     shows each run's history;
  8. validation;
  9. comparison.
- **The help topic:** `help/src/ui/energy-harvester-panel.md`.

## Tests

- `tests/core/test_harvester_operations.cpp`: every operation of the catalog
  runs, names its revision and its configuration, and changes nothing.
- `tests/core/test_harvester_scene.cpp` (4 cases):
  - every domain on one frequency;
  - the linked views on one state:
    - the standing wave and the velocity by hand;
    - j omega times the electrode's charge against the current;
    - the strain energy against the elastic energy;
    - the work's destinations against the work;
  - every style giving every dataset a meaning and a matching colour map;
  - the instant's averages against the time-averaged powers.
- `tests/app/test_energy_harvester_panel.cpp` (3 cases): the workflow from
  the device to its comparison, the scene and the instant, the optimization
  problem.
- `python/tests/test_energy_harvester_api.py`.
- t2 20261130T121815-527376 (core 1555 cases in four shards, app/gui 197, the GUI demonstrations 14: PASS; audits/drift failed only on master's duplicate WORK-000114 row, since fixed) and 20261130T190125-4056459 PASS (the audits re-run, core and app/gui cached), with REQ-CHAT-20261128-120's core part applied in the same tree (ADR-000277).

## Regression impact and documentation

- New files, apart from the shared registrations (services, handlers, MCP,
  MainWindow).
- Documentation:
  - `docs/requirements/energy_harvester.md` (RES-REH-034..038);
  - `docs/physics/ENERGY_HARVESTER.md` (the stage's section);
  - the help topic;
  - `requirements.txt`, `IMPLEMENTATION_STATUS.md`.

## Limitations

- **What the scene draws.**
  - The scene computes what the reduced-order device gives: the beam's
    fields are reconstructed from its lumped state.
  - The air's field is the incident wave with its reflection and the
    aperture's simple source, which does not stand for the field within the
    aperture's radius.
  - There is no particle visualization: no particle model is computed.
- **What the workspace leaves elsewhere.** Measurements are the laboratory's
  (REQ-CHAT-20261128-120). Optimization runs in the Optimization panel.

## Traceability

REQ-CHAT-20261128-119 -> RES-REH-034, RES-REH-035, RES-REH-036, RES-REH-037, RES-REH-038 -> WORK-000155 -> evidence (pending)

## Transitions

- 2026-11-30T09:13:50.260471+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-12-01T00:02:30.553806+00:00 active -> completed by agent-dev-20261128230417-d19bcd
