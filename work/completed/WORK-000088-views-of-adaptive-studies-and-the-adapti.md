# WORK-000088: Views of adaptive studies and the Adaptive Systems panel

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-14-scientific-visualization-in-req-chat-20261128-131.md
**Requirements:** RES-ADS-028, RES-ADS-029
**Decision:** ADR-000244
**Evidence:** VER-000086
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T163949-3046489

## Scope

Prompt 34, sections 14 (scientific visualization) and 15 (the adaptive
systems workspace). The coordinator owns the visualization engine and the
renderer; this request provides the plot data of the adaptive studies for
the existing line plot and the panel, and states what is not integrated.

## Implementation

- **`src/core/coupling/AdaptiveViews.{h,cpp}`** (new): the views of a result
  (curves, markers, notes), the shared time range and the values at one time.
- **`src/core/coupling/AdaptiveTemplates.cpp`** (new): a runnable example of
  every study kind, returned with the catalog.
- **`src/core/coupling/AdaptiveStudies.{h,cpp}`**, `AdaptiveStudySupport.h`: the
  Poincaré section of a transient; the examples in the catalog.
- **`src/core/services/AdaptiveServices.cpp`**, `Services.h`: stored studies in
  the project extension `adaptive`, the views of a result.
- **`proto/resonant/v1/adaptive/adaptive_service.proto`**,
  `src/automation_api/Handlers.cpp`, `python/resonant_api/mcp.py`:
  `ListAdaptiveStudies`, `SetAdaptiveStudy`, `DeleteAdaptiveStudy`,
  `GetAdaptiveViews`.
- **`src/app/AdaptivePanel.{h,cpp}`**, `AdaptiveController.{h,cpp}`,
  `forms/AdaptivePanel.ui` (new), `MainWindow`: the Adaptive Systems dock.

## Tests

- `AdaptiveViews.*` (5): every kind's example runs and offers views from its
  own numbers; the branch by computed stability; the phase portrait and the
  Poincaré section; one time for every time-based view; nothing invented for
  invalid estimates.
- `AdaptiveServices.StudiesAreKeptInTheProjectAndViewsComeFromAResult`.
- `AdaptivePanelTest.*` (3), in the real main window.
- `python/tests/test_adaptive_api.py`: the stored studies and the views.

## Regression impact and documentation

- **Regression impact.** The catalog's study kinds gain an `example`; the
  `nonlinear-transient` kind gains the optional `poincare`. One more dock in
  the main window, tabbed with the existing ones.
- **Found while verifying.** `AdaptiveSystemsService::runStored` iterated over a member
  of a temporary (a dangling range-for; now a named local); the proto needed
  the import of `ChangeSummary` and a comment on `DeleteAdaptiveStudy`; the
  Python test stores studies through a second session with the modify
  permission and checks that a reading session cannot; the panel's summary
  shows the result's notes (its scope and limits), which every result has.
- **Limitations, stated in `IMPLEMENTATION_STATUS.md` and the document.** The
  visualization engine is not integrated: no 3D geometry, field animation,
  stress, strain or mode-shape display in step with the plots; no stability
  regions; dashed curves are drawn as points; the study is edited as JSON;
  the panel runs in the calling thread; results are not stored.
- **Documentation.** `docs/physics/ADAPTIVE_SYSTEM_VIEWS.md` (new);
  `adaptive_systems.md` RES-ADS-028, -029; `IMPLEMENTATION_STATUS.md`;
  `docs/README.md`; `requirements.txt`; `docs/reference/PROTOBUF_API.md`.

## Traceability

REQ-CHAT-20261128-131 -> RES-ADS-028, RES-ADS-029 -> WORK-000088 -> evidence (pending)

## Transitions

- 2026-11-29T21:15:06.679296+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-29T21:56:43.674193+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
