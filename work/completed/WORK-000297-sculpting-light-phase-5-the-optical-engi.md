# WORK-000297: Sculpting Light phase 5: the Optical Engineering workspace and Demo Studio's Sculpting Light A-H

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-sculpting-light-phase-5-optica-req-chat-20261206-007.md
**Requirements:** RES-COPT-033, RES-COPT-008, RES-COPT-032
**Decision:** ADR-000336
**Evidence:** VER-000306
**Test-Suites:** core, app, python
**Test-Run:** 20261206T231812-436035

## Scope

Sculpting Light phase 5 (the prompt's PART V and PART VI):

- **The Optical Engineering workspace.** It has scene, target and design editors, solver controls
  (start, cancel, progress, convergence, forward validation) and six visualization modes. All of it
  goes through `OpticsService`, and no optics is computed in the GUI.
- **Demo Studio's eight optics demonstrations, Optics A–H.** Each one is described, configured,
  run, checked against stated ranges, restorable, and runnable through the GUI and the API.

## Implementation

- **Core views:** `src/core/coupling/OpticsVisualization.{h,cpp}`.
  - These build the six views of a kept run as visualization datasets, layers and a summary.
  - The summary has `shows`, saying what is shown by id.
  - The irradiance view faces its target from the side the light arrives from (`eyeDirection`,
    `screenUp`, `cameraFrom`), so a designed word is not mirrored.
  - The heat map is cell-centred (`Interpolation::Nearest`), so it is drawn.
- **Service:** `src/core/services/OpticsServices.cpp` and `Services.h`.
  - `view` and `viewJson` offer the views of a kept run.
  - An edited document kept under an existing name keeps that scene's origin, so a configuration
    can be restored.
- **Automation:**
  - `proto/resonant/v1/optics/optics_service.proto`, with `GetOpticsView` and its documented fields;
  - `src/automation_api/Handlers.cpp`;
  - `python/resonant_api/mcp.py`, with the `get_optics_view` tool (read);
  - `docs/reference/PROTOBUF_API.md`, regenerated.
- **Application:** `src/app/OpticsPanel.{h,cpp}`, `forms/OpticsPanel.ui` and
  `OpticsController.{h,cpp}`.
  - The panel has six tabs, each scrolling, and polls its jobs.
  - It keeps the current design, which analysis, sensitivity and forward validation read.
  - The convergence plot and the metrics come from the report.
  - The views are shown in the viewport, with a heat map or picture beside them.
  - Demo steps go through `runDemoStep` and are checked through `stepOutcome`.
  - The controller frames a target-facing view to fit narrow viewports.
- **Renderer:** `src/render/LayerStackRenderer.cpp`. A colour-mapped layer of line cells (the
  ray paths) is drawn as lines coloured through the scale.
- **Main window and help:**
  - `src/app/MainWindow.{h,cpp}` and `forms/MainWindow.ui`: the `opticsDock`, tabified with
    `fpcmDock`;
  - `src/app/HelpTopics.cpp`: F1 opens `ui.optical-engineering`.
- **Demo Studio:**
  - `src/app/DemoController.cpp` dispatches the run kinds `optics.*` and the panel's tabs.
  - `src/core/demo/Demo.cpp` and `DemoValidation.cpp` add the run kinds and their capabilities.
  - `src/core/demo/Coverage.cpp` and `tools/help/coverage.py` add the letter "Optics X".
- **Demonstrations:**
  - `demos/profiles`, `sequences` and `presenter_notes` for `demo-optics-{a..h}-*`;
  - `demos/assets/demo-optics-*`, the kept previews;
  - `demos/manifest.json`;
  - `demos/coverage.json`, with the capability `computational-optics`;
  - `demos/tours/standard-tour.json`, with Optics A as an optional stop;
  - `demos/README.md`;
  - `examples/optics/sculpting-light.resonant`, the empty project, and `examples/optics/README.md`.


## Tests

- `tests/core/test_optics_visualization.cpp`:
  - `OpticsVisualization.*` checks every view against the run's own numbers, including the
    target-facing camera and the cell-centred heat map;
  - `OpticsService.ASceneReplacedByAnEditedDocumentKeepsItsOrigin` is new.
- `tests/app/test_optics_panel.cpp` (`OpticsPanelTest.*`, 4 tests) covers:
  - configurations kept, edited and restored as undoable steps;
  - a design job, every view shown with a drawn heat map, forward validation and analysis;
  - multi-condition views and a cancelled design;
  - the panel's minimum size in the dock column it shares
    (`ThePanelAsksLittleOfTheDockColumnItShares`).

  The first t2 run (20261206T214706-4096320) failed three GUI cases:
  `DemoCameraTest/DemonstrationEShowsTheWholeOfItsDipolesPattern`,
  `FpcmPanelTest/TheDatasetsLieOnTheirRegionInTheSceneAndAreSeen` and two `ElectricBellDemo`
  layout cases. The new dock's 636 px minimum height, stacked under the Electric Bell group in
  the right-hand column, raised the main window's minimum height from 1681 to 1900 px, which
  narrowed the viewport's aspect. Every tab now scrolls; all of these cases pass. The same run's
  two core shards timed out at a load average of about 45. Their stuck cases pass alone in 3 s
  and 7 s (BLOCKED / ENVIRONMENTAL). A second run (20261206T222224-14584) passed every GUI and demo
  group, but two core shards timed out again. The core unit group has outgrown its three
  shards: 2172 cases, about 3500 CPU s, so each shard needs about 1200 s against the 900 s
  timeout. `scripts/test_manifest.json` now gives it six shards (expected 450 s each), a
  throughput fix for every request's t2.
- A third run (20261206T225243-218322) finished the core unit group in 596 s on six shards. That
  showed three failures the timeouts had hidden, all from this change:
  - `DemoAssets.TheBundledCatalogIsCurrent`: the catalog was regenerated before the previews.
    It is now regenerated from the final assets.
  - `PythonApi.ThePackageTestsPassAgainstThisBuildsModule`: `test_api_reference.py` counted 23
    demonstrations; it now counts 31.
  - `Examples.EveryExampleProjectLoads`: `examples/optics/sculpting-light.resonant` was an
    empty project. It now keeps the eight configurations as scenes, "Sculpting Light A" to
    "H", each with its demonstration's target. They name no folder, so `OpticsService`
    (`storedOf`) reads a scene kept from an example from this installation's
    `examples/optics` when its own folder is missing; a project kept on another machine
    benefits too. The test counts optics scenes as an example's content.
  - New and changed tests:
    - `OpticsService.ASceneKeptFromAnExampleFindsItsFilesInThisInstallation` validates a scene
      kept with another machine's folder, and one kept with none;
    - `OpticsPanelTest.AConfigurationIsKeptEditedAndRestoredInUndoableSteps` now checks the
      eight bundled scenes.
  - Demonstration B (the portrait, a picture file) was run again end to end on the new project.
- The fourth run (20261206T231812-436035) passed: core/unit 2173 cases on seven shards (422 s),
  app/gui 333, app/gui-demos 54 (Optics A-H on the new project among them), the audits and the
  layering rules (PASS).
- `python/tests/test_optics_api.py` gains
  `test_the_workspace_views_of_a_design_come_from_its_run`, which checks `GetOpticsView`. The
  MCP level of `get_optics_view` is also checked.
- `DemoStudioTest.*` (the `gui-demos` group) runs the eight new demonstrations end to end with
  their checks. Each was also run by hand (A 5 s, B 5 s, C 4 s, D 10 s, E 23 s, F 5 s, G 4 s,
  H 4 s), and its assets were regenerated and inspected.

## Regression impact and documentation

Regression impact:

- The Demo Studio catalogue and the coverage have eight more demonstrations (31) and one more
  capability (60).
- The help has two new topics, and `ui.demo-studio` has eight new rows.
- The automation contract has an eleventh optics RPC.

Documentation:

- `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md` (new);
- `docs/optics/API_AND_AUTOMATION.md` (Views, the MCP tools);
- `docs/requirements/computational_optics.md` (RES-COPT-008, -032, -033) and
  `docs/requirements/requirements.txt`;
- `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` §5 and §6;
- `IMPLEMENTATION_STATUS.md` and `docs/README.md`;
- help: `core-concepts/computational-optics.md` and `ui/optical-engineering.md` (new), plus
  `ui/demo-studio.md` and `index.md`;
- regenerated: `docs/demos/DEMO_CATALOG.md`, `DEMONSTRATION_COVERAGE.md` and
  `docs/help/DOCUMENTATION_COVERAGE.md`.

## Traceability

REQ-CHAT-20261206-007 -> RES-COPT-033, RES-COPT-008, RES-COPT-032 -> WORK-000297 -> evidence (pending)

## Transitions

- 2026-12-07T01:21:12.347842+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-07T04:33:15.998966+00:00 active -> completed by agent-dev-20261204224355-fd84e4
