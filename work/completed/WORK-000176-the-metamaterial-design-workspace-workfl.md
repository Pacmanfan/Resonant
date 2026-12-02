# WORK-000176: The metamaterial design workspace: workflow actions, a guided workflow and help

**Test-Run:** 20261202T123058-42631
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-ix-metamaterial-design-wo-req-chat-20261128-089.md
**Requirements:** RES-META-031
**Decision:** ADR-000241
**Evidence:** VER-000182
**Test-Suites:** core, gui, cmake, audits

## Scope

Prompt 31, Part IX (the metamaterial design workspace) and section 9.1 (the guided workflow), step 16 of its implementation order, integrated into the existing application with its project and revision model.

## Implementation

- `src/core/coupling/EngineeredStructureWorkflows.{h,cpp}` (new): the workflow actions `functional.define` and `functional.analyze` (refusing a missing document, an unknown or non-string structure id and a parameter that is not free), and the built-in workflow `acoustic.metamaterial-design` (cell and band gap, finite slab with its energy balance, graded lens, each guarded by a check on computed numbers, a report).
- `src/core/coupling/WorkflowActions.cpp`, `WorkflowTemplates.cpp`: the two registrations.
- `src/core/coupling/EngineeredStructureAnalyses.cpp`: the metric `gap.directional.centre`, which the workflow uses as the frequency of the slab's check.
- `help/src/optimization/engineered-wave-structures.md` (new): the workspace page with the twelve guided steps.
- `docs/requirements/metamaterials.md` RES-META-031; `docs/materials/ENGINEERED_WAVE_STRUCTURES.md` (The design workspace); status rows.

## Tests

- `tests/core/test_metamaterial_workflow.cpp` (new, 2 tests): `MetamaterialWorkflow.TheGuidedDesignRunsFromTheCellToTheLensOnComputedNumbers` (gap centre, a slab that stops the wave with a verified balance, a lens that concentrates, the structures stored in the project; rods too thin fail the workflow with the reason), `.ActionsDefineAndAnalyzeStructuresAndRefuseWhatIsMissing`.
- The help build validates the new page's links and front matter.

## Regression impact and documentation

- Two more workflow actions and one more built-in workflow; the panel, the services and the Demo Studio list them through the existing registries.
- Stated as missing: a graphical unit-cell editor, periodic-assembly controls, a dedicated dock.

## Traceability

REQ-CHAT-20261128-089 -> RES-META-031 -> WORK-000176 -> evidence (pending)

## Transitions

- 2026-12-01T00:17:11.163939+00:00 created in active by agent-dev-20261128212929-b0ddb3
- 2026-12-02T17:43:23.476675+00:00 active -> completed by agent-dev-20261128212929-b0ddb3
