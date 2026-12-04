# WORK-000214: Field-programmable materials: the studio, visualization and automation (Prompt 36 stage 8)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-14-field-programmable-material-req-chat-20261128-160.md
**Requirements:** RES-FPCM-027, RES-FPCM-028, RES-FPCM-029, RES-FPCM-030, RES-FPCM-031, RES-FPCM-032
**Decision:** ADR-000312
**Evidence:** VER-000217
**Test-Suites:** core, app, audits
**Test-Run:** 20261204T025148-154261

## Scope

Stage 8 of 10 of the second Prompt 36 (REQ-CHAT-20261128-160): the Field-Programmable Materials Studio
(parts A-J), its visualization (15) and its automation (19), on the stage 1 to 7 core (the data module,
the mechanisms, the solved control field, switching, property maps, plate waves, the optimization
adapter). The MCP tool rows are an open item: `python/resonant_api/mcp.py` stays held by the completed
REQ-CHAT-20261202-007 (the lead agreed to publish with them open, as for REQ-CHAT-20261128-178).

## Implementation

- `src/core/coupling/FpcmOperations.{h,cpp}` (new): the catalog; `editFpcm` (materials, channels,
  regions, electrodes, segmentation with a gap, commanded states) under `fpcm::Workspace::validate`;
  `configurationFromJson` (stored state, uniform, cells, base with areas, graded, from the solved field);
  `evaluateFpcm` (describe, mechanism, respond, field, properties, wave, compare, sweep, simulate,
  inverseDesign, sensitivity, transition between states or a channel step, cycle, uncertainty,
  validation, scene, export) with cancellation between solves.
- `src/core/coupling/FpcmVisualization.{h,cpp}` (new): `fpcmScene` - control (electrodes, potential,
  field vectors, cell fields), state, properties (maps, change from a baseline, anisotropy tensor, the
  spread as uncertainty), mechanics (strain, stress), wave (displacement, energy density, scattered),
  transition series.
- `src/core/services/FpcmServices.cpp` (new), `Services.h`, `ProjectServices.cpp`:
  `FieldProgrammableMaterialService` with jobs; `proto/resonant/v1/fpcm/fpcm_service.proto` (6 RPCs),
  `src/automation_api/Handlers.cpp`; `docs/reference/PROTOBUF_API.md` regenerated.
- `src/app/FpcmController.*`, `FpcmPanel.*`, `src/app/forms/FpcmPanel.ui` (new), `MainWindow.{h,cpp}`,
  `forms/MainWindow.ui`: the Field-Programmable Materials dock, eight sections in a scroll area, reusing
  `PlotWidget`, `JsonTree` and `SceneDatasets`.
- `examples/fpcm/programmable-plate.resonant` (new); `help/src/core-concepts/field-programmable-materials.md`
  (new); `tools/help/coverage.py`, `docs/help/DOCUMENTATION_COVERAGE.md`.
- `src/app/NetworkView.{h,cpp}` (from REQ-CHAT-20261128-178): the map now computes what it draws when its
  system or view changes and paints those lists, so `DistributedPanelTest/TheMapDraws...` no longer depends
  on a repaint happening under load (it was FLAKY in run 20261204T020204-4043871).
- Requirements RES-FPCM-027..032, ADR-000312, `docs/fpcm/STUDIO_AND_AUTOMATION.md`,
  `docs/architecture/FPCM_ARCHITECTURE.md`, rows in `requirements.txt` (with its verification column),
  `decisions.txt`, `DECISIONS.md`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`, `examples/README.md`.

## Tests

- `tests/core/test_fpcm_studio.cpp` (7 cases): edits under the rules (in-use material, a channel past the
  hard limit, segmentation, a state by areas and back); the mechanism designer and a cell's envelope
  class; the solved field against the core's own solve and its energy check, and the coupled chain with
  the plate's power balance; the second configuration bending the wave; the cost of cycling (C V^2), the
  spread, validation and a transition between voltage states; the scene from control to wave and the
  anisotropy glyph; the report.
- `tests/app/test_fpcm_panel.cpp` (5 cases): the sections in the real main window, the undo, the viewport,
  a sweep as a job, the inverse design promoted.
- `python/tests/test_fpcm_api.py` (3 cases) against the headless host, a job included.

## Regression impact and documentation

New module files and appended hub rows; no existing function changed. Open item: the six MCP tool rows
(see Scope). Limitations stated in the requirement, the studio document and `IMPLEMENTATION_STATUS.md`:
two mechanisms implemented; separate voltage-driven and shunted chains; no structural intensity; no
anisotropy glyph for a uniaxial shunted layer; laboratory experiments are REQ-CHAT-20261128-162.

## Traceability

REQ-CHAT-20261128-160 -> RES-FPCM-027, RES-FPCM-028, RES-FPCM-029, RES-FPCM-030, RES-FPCM-031, RES-FPCM-032 -> WORK-000214 -> evidence (pending)

## Transitions

- 2026-12-04T06:17:16.880835+00:00 created in active by agent-dev-20261203215921-9d1c49
- 2026-12-04T08:12:17.906867+00:00 active -> completed by agent-dev-20261203215921-9d1c49
