# WORK-000228: The Architected Matter workspace, its guided workflow and the comparison of architectures

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-part-xiii-architected-matter-w-req-chat-20261128-111.md
**Requirements:** RES-FAM-055
**Evidence:** VER-000229

## Scope

REQ-CHAT-20261128-111, Prompt 32 step 18 ("PART XIII - Architected Matter workspace"): the workspace in
the existing application, the guided workflow (13.1) and the comparison of architectures (13.2).

Audit, item by item (existing = before this request, with where; added = this request):

- Workspace items 1-15: existing - the Matter panel and its editor (regions, stack, interfaces, material
  fields, functions, processes; Analyze, Manufacture, Explore, 3D View, Compare), the Laboratory dock
  (import, calibration, validation, the calibrated revision), the Optimization Studio (adapter "matter"),
  the Material Scales panel, the services (MatterService, LaboratoryService) and the evaluations (families,
  hierarchy, origins, homogenize, transfer, manufacturability, history, ...). Missing were a view that
  brings them together for one architecture, the revision history in the panel, and the step-by-step
  guide. Added - `coupling::architectureWorkspace`: the fifteen parts and the fourteen steps read from the
  project (done, attention, open, not applicable) with their evidence and where each is done; the
  evaluation `workspace`; the Matter panel's Workspace tab (opening the tab or dock of a step) and History
  tab (revision records, derived revisions).
- 13.1 guided workflow, steps 1-14: each read from the project and mapped to where it is done (the table in
  `docs/materials/ARCHITECTED_MATTER_WORKSPACE.md` and the help page).
- 13.2 comparison: existing - physical response (the analyses' metrics) and manufacturing feasibility
  (`MatterService::compare`). Added - geometry, constituent properties, effective properties, mass per area,
  uncertainty of the stated values and the laboratory's agreement (`coupling::comparisonAspects`), each value
  that cannot be formed named, no single score.

## Implementation

- `src/core/coupling/ArchitectureWorkspace.{h,cpp}` (new): architectureWorkspace, comparisonAspects.
- `src/core/services/MatterServices.cpp`: the evaluation `workspace`; the comparison's added rows.
- `src/core/coupling/MatterWorkflows.{h,cpp}` (new): the workflow actions matter.workspace,
  matter.manufacturability, matter.homogenize, matter.revise and the built-in guided review
  matter.architecture-review; registered in `WorkflowActions.cpp` and `WorkflowTemplates.cpp`.
- `src/app/MatterPanel.{h,cpp}`, `forms/MatterPanel.ui`, `MatterController.{h,cpp}`, `MainWindow.cpp`: the
  Workspace and History tabs, the generic evaluation call, the docks a step names.

## Tests

- `tests/core/test_architecture_workspace.cpp` (new): the guide's fourteen steps and fifteen items read from
  the multimaterial example, then after a lattice and a derived revision; the comparison's mass per area
  against the hand sum of density times thickness, constituent and effective modulus against the library;
  the comparison through the service; the guided review through the workflow engine (its homogenized
  value equal to the homogenization's) and a derived revision through matter.revise.
- `tests/app/test_matter_panel.cpp`: MatterPanelTest.TheWorkspaceGuidesTheFourteenStepsAndKeepsTheHistory.

**Test-Run:** 20261204T060020-1300704 (t2, PASS: core/unit 1856 cases, app/gui 262, app/gui-demos 37, audits, layering)

## Regression impact and documentation

- The comparison table gains rows; existing rows and their keys are unchanged.
- Documentation: RES-FAM-055, `docs/materials/ARCHITECTED_MATTER_WORKSPACE.md` (new), the help page
  `help/src/core-concepts/architected-matter.md`, `IMPLEMENTATION_STATUS.md` (milestone 32),
  `docs/README.md`, the manifests.
- Stated limitations: a reading of the project, which judges a step only by the findings it names; the
  laboratory steps (11-13) are not scripted by the workflow engine (a workflow does not hold the measurement
  store of a saved project); mass per area of
  the first stack only. Python and MCP reach the evaluation through the generic EvaluateArchitecture call;
  python/resonant_api/mcp.py is unchanged.

## Traceability

REQ-CHAT-20261128-111 -> RES-FAM-055 -> WORK-000228 -> evidence (pending)

## Transitions

- 2026-12-04T10:30:05.172028+00:00 created in active by agent-dev-20261204031431-68f802
- 2026-12-04T11:30:38.554094+00:00 active -> completed by agent-dev-20261204031431-68f802
