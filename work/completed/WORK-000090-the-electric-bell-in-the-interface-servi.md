# WORK-000090: The Electric Bell in the interface: service, API, MCP and panel

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-x-user-interface-integrat-req-chat-20261128-069.md
**Requirements:** RES-BELL-031
**Evidence:** VER-000087
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T165713-3230956

## Scope

Prompt 30 (the Electric Bell), Part X: the bell in the existing
application - a service, the automation API and MCP, a workspace panel,
the example project and help.

## Implementation

- **`src/core/coupling/ElectricBellOperations.{h,cpp}`** (new): the catalog
  (operations with their options, parameters by path, tabulated materials,
  circuits, fidelities with the one that is not available, the reference)
  and every evaluation by name on a system of the project or an inline
  definition, with changes by parameter path applied to a copy: describe,
  parameters, acoustic load, modes, harmonic, transient, metrics, frequency
  response, resonance exploration, sweep, validate, spatial, spatial modes,
  pressure field, ledger, compare, scene, and the struck hand bell's modes,
  strike and ringing (with its two-way Helmholtz resonator). Every result
  names the fidelity that computed it.
- **`src/core/services/ElectricBellServices.cpp`**, `Services.h`,
  `ProjectServices.cpp`: `ElectricBellService` - catalog, systems and
  revisions, evaluate (read-only), set and delete a system and keep a
  revision as undoable changes made on a copy of the project; permissions
  enforced.
- **`proto/resonant/v1/electricbell/electric_bell_service.proto`** (new),
  `src/automation_api/Handlers.cpp`: six RPCs; `python/resonant_api/mcp.py`:
  six tools at the read and modify levels;
  `docs/reference/PROTOBUF_API.md` regenerated.
- **`src/app/ElectricBellController.{h,cpp}`, `ElectricBellPanel.{h,cpp}`,
  `forms/ElectricBellPanel.ui`** (new), `MainWindow.{h,cpp}`,
  `forms/MainWindow.ui`: Panels > Electric Bell - the project's systems and
  a guided setup of the reference, the main parameters with the advanced
  ones folded away, solver controls, the results with the efficiency's
  numerator and denominator, the energy pathways and balance, the
  validation report and the scene by domain; a change is an undoable change
  of the project, rerun by the user. No physics in the GUI.
- **`help/src/ui/electric-bell-panel.md`** (new);
  `docs/help/DOCUMENTATION_COVERAGE.md` regenerated.

## Tests

- `tests/core/test_bell_operations.cpp`: every listed operation runs (the
  hand bell's lightly), results are the models' with their fidelity labels,
  what cannot be evaluated is refused with the reason.
- `tests/core/test_bell_services.cpp`: the catalog and the example's
  systems; an evaluation changes nothing; systems and revisions are undoable
  changes; a reader cannot change the project; a revision id is kept once.
- `tests/app/test_electric_bell_panel.cpp`: the guided setup runs the
  reference and a rerun shows a change, undo restores it; validation and the
  scene by domain.
- `python/tests/test_electric_bell_api.py`: the same through a real
  headless host, and the MCP tools at their levels.
- The contract tests (the dispatcher implements exactly the contract's
  methods, discovery, the reference up to date) pass. The t2 run is linked
  below.

## Regression impact and documentation

- Additive: one service, one proto file, one dock. The hub files gain
  entries only.
- `docs/requirements/electric_bell.md` (RES-BELL-031),
  `IMPLEMENTATION_STATUS.md`, the requirement manifest, the help.

## Limitations

- The panel lists the scene's datasets by domain; drawing them is the
  viewport's (Prompt 28 renderers).
- The hand bell's operations are evaluations; the hand bell is not stored in
  the project.
- The evaluation field is named `evaluation` (the Python client reserves
  `request`).

## Traceability

REQ-CHAT-20261128-069 -> RES-BELL-031 -> WORK-000090 -> evidence (pending)

## Transitions

- 2026-11-29T21:45:15.173336+00:00 created in active by agent-dev-20261128212938-380e63
- 2026-11-29T22:13:46.967045+00:00 active -> completed by agent-dev-20261128212938-380e63
