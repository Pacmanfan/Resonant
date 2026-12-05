# WORK-000261: Matter Fabricator Studio

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-30-matter-fabricator-studio-promp-req-chat-20261130-018.md
**Requirements:** RES-VMF-044, RES-VMF-050, RES-VMF-051, RES-VMF-052, RES-VMF-053, RES-VMF-054, RES-VMF-055
**Decision:** ADR-000293
**Evidence:** VER-000266, VER-000267
**Test-Suites:** core, app
**Test-Run:** 20261205T083408-3639194 (t2, all suites, PASS; core/unit from run 20261205T081252-3519996 with the same binary, app/gui and app/gui-demos from run 20261205T082718-3611018 with the styles)

## Scope

Prompt 40 stage 8: the Matter Fabricator Studio - the project extension, service, controller and panel (.ui form)
for the four experiments (Chladni plate, spouting bowl, acoustic matter sculptor, three-dimensional assembly) with
geometry, material, excitation and playback controls and the target-design view, the runs drawn by the existing
particle, glyph and field layers of the viewport with frame playback. It adds no physics: each experiment is the
run of a stage 2-7 model. Also: the automation API and MCP tools of the service, and the VMA-1 example document
that stage 5 deferred to this stage.

## Implementation

- `src/core/coupling/MatterFabricator.h/.cpp` (new): the workspace (experiments, target designs; extension
  `matterFabricator`, format `resonant.matter-fabricator-workspace` v1), the catalog, the plate modes, and
  `runMatterExperiment` for the four kinds with their datasets (`fabricator/<kind>/...`), layers, camera, bounds,
  playback span and summary; `matterAssemblySettings` (an assembly's settings without running it).
- `src/core/coupling/AcousticAssembly.h/.cpp`: `AssemblyRun::schedule` (the fields the particles were integrated
  in, shared, for the pressure and force planes); `vma1CubeSettings` factored out of `runVma1Study` (unchanged
  behaviour: its test still assembles the cube in 290 ms).
- `src/core/services/Services.h`, `ProjectServices.cpp`, `MatterFabricatorServices.cpp` (new):
  `MatterFabricatorService` (catalog, workspace, plate modes, run; undoable set/delete of experiments and targets).
- `proto/resonant/v1/fabricator/matter_fabricator_service.proto` (new), `src/automation_api/Handlers.cpp`,
  `python/resonant_api/mcp.py`: the automation API and MCP tools; `docs/reference/PROTOBUF_API.md` regenerated.
- `src/render/LayerStackRenderer.cpp`, `src/core/visualization/VisualizationScene.h`: a particle layer's
  `glyphScale` is the radius drawn (0: the default, unchanged for every existing layer).
- `src/app/MatterFabricatorController.*`, `MatterFabricatorPanel.*`, `forms/MatterFabricatorPanel.ui`,
  `TargetPreviewWidget.*` (new); `MainWindow.ui/.h/.cpp`: the dock **Matter Fabricator Studio**, tabbed with the
  Energy Harvester, in Panels; the controller draws through the visualization workspace.
- `examples/fabricator/vma-1.resonant`, `studio.resonant`, `README.md` (new; written through the automation API by
  the application's serializer), `examples/README.md`.
- `src/core/coupling/TrappingOptimization.h`, `tests/core/test_trapping_optimization.cpp`: comments corrected to
  RES-VMF-047..049.

## Tests

- `tests/core/test_matter_fabricator.cpp` (new, 6 tests): the workspace through the project; the Chladni plate
  (mode 5 at the model's frequency, the colour map equal to omega^2 |W| / g, the layers, the camera, the grains
  drawn enlarged, refusals); the bowl (the water model's wet frequency and 0.8 of the onset, the surface frames);
  the sculptor and the assembly (placed 3 of 3 and 2 of 2, the pressure and force planes equal to the radiation
  model in the scheduled field, never placed particles); the service (undo/redo, modes, run by name, refusals);
  the VMA-1 example's settings equal to the reference study's.
- `tests/app/test_matter_fabricator_panel.cpp` (new, 3 tests, main window under xvfb): a target designed, saved and
  undone; a Chladni run in the background drawn by the layer stack (every layer drawn) with its summary, quantity
  choice, the three preset styles (every layer drawn) and playback; an assembly of a designed line, its layers drawn.
- `python/tests/test_matter_fabricator_api.py` (new, 4 tests, run by `PythonApi.ThePackageTestsPassAgainstThisBuildsModule`).
- Checked by hand: screenshots of the plate (top view) and the assembly (front view) in the main window; the
  studio example's three experiments run through the API (2.3 s, 47.4 s, 5.6 s; the sculptor placed 3 of 3).

## Regression impact and documentation

- Shared code touched: `runVma1Study` (refactored, same settings; its test passes unchanged), `AssemblyRun` (one
  member added), the particle layer size (0 keeps the default), `Services` (one member), `MainWindow` (one dock),
  the automation API (one service). Help coverage gains one feature.
- Documentation: `docs/physics/MATTER_FABRICATOR_STUDIO.md` (new), `help/src/ui/matter-fabricator-studio.md` (new),
  `docs/requirements/matter_fabricator.md` (RES-VMF-050..055), `docs/requirements/requirements.txt`,
  `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` (section 7 Implemented with the deviations, status),
  `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `docs/physics/ACOUSTIC_ASSEMBLY.md` (the example document),
  `docs/help/DOCUMENTATION_COVERAGE.md` (regenerated).
- The architecture's cinematic, engineering and analytical modes: the Studio's **Style** applies the layer stack's
  presets (`visualization/Presets.h`) to the run's grids and particles (the first gate on run
  20261205T081252-3519996 found them missing; added with their test, then t2 rerun). Recorded deviations in the
  architecture: the plate is drawn flat and the bowl's wall as lines.

## Traceability

REQ-CHAT-20261130-018 -> RES-VMF-044, RES-VMF-050, RES-VMF-051, RES-VMF-052, RES-VMF-053, RES-VMF-054, RES-VMF-055 -> WORK-000261 -> evidence (pending)

## Transitions

- 2026-12-05T13:09:31.048736+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T13:34:29.909481+00:00 active -> completed by agent-dev-20261204224355-fd84e4
