# WORK-000250: Demonstration K, Architected Matter: AP-1 in ten scenes through the Matter panel

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-10-3-new-demonstration-k-archi-req-chat-20261128-050.md
**Requirements:** RES-FAM-056, RES-FAM-055
**Decision:** ADR-000329
**Evidence:** VER-000254
**Test-Suites:** core, app

## Scope

Demonstration K of Demo Studio (`demo-k-architected-matter`), the one
bundled demonstration letter without a demonstration; the coverage registry
listed architected matter as "held for the owner's decision". The owner's
instruction of 2026-12-05 is to process every ticket to completion, so it is
built. AP-1 (`examples/matter/k-architected-panel.resonant`) is an aluminium
sandwich panel: brazed skins on a printed cubic lattice core graded through
its thickness, a bonded PZT sensing skin, and two alternatives derived from it
(a uniform core of the same mass, a finer lattice the printer cannot make).
Ten scenes, each through the Matter panel, every number computed in the run;
eight `verify` checks. REQ-CHAT-20261128-112 (Part XIV) specifies the same
demonstration with more scenes: experimental correlation, a unit-cell zoom, a
resolved-against-homogenized component and an optimization are not shown
(AP-1 has no measured counterpart; the panel analyses use an effective core)
and are named in the profile's `remaining`; 112 is audited against this work
when it is processed.

## Implementation

- `src/app/DemoController.{h,cpp}`: `runMatter`, the `matter.*` run kinds
  (`matter.analyze`, `matter.view`, `matter.visualize` with `clearView`,
  `matter.manufacturability`, `matter.compare`, `matter.evaluate`), each an
  operation of the Matter panel; the `show` step's Matter tabs; the matter dock.
- `src/core/demo/Demo.cpp`, `src/core/demo/DemoValidation.cpp`: the run kinds
  in the vocabulary and the validation.
- `src/app/MatterPanel.{h,cpp}`, `src/app/MatterController.{h,cpp}`:
  - the Manufacture tab reads the full manufacturability report (violated,
    not assessed, satisfied, then the layer notes), not the layers alone;
  - `compareArchitectures` with the analyses named; `showTab`, `selectStack`,
    `clearView`, `showEvaluation` (the Explore tab writes an evaluation out),
    `lastAnalysis`, `lastView`, `lastRegistered`;
  - the Analyze tab offers `interface-response`;
  - **pre-existing crash fixed:** opening a stack's field in the
    visualization workspace ("Inside" with a stack and a field) ended the
    application: the report carries `navigation` and `manufacturing` as null,
    which `value()` returns as they are, and `.value()` on null throws.
- `src/core/services/MatterServices.cpp`: the comparison's
  `manufacturing.status` from the full report, with
  `manufacturing.violations` and `manufacturing.unassessed` (it reported an
  unbuildable lattice feasible).
- `src/core/coupling/ArchitectureWorkspace.{h,cpp}`: `meanThrough`, a graded
  region's effective properties and mass per area averaged through its
  thickness (64 midpoints), instead of read at its mid-plane (AP-1: 0.06
  instead of 0.09).
- The example and its generator `tools/demo/make_architected_panel.py`
  (alternatives derived as revisions through the automation API);
  `examples/matter/README.md`.
- Demo assets: `demos/manifest.json`, the profile, the sequence (79 steps),
  the presenter notes, `demos/tours/standard-tour.json`, `demos/coverage.json`
  (architected matter demonstrated), `demos/assets/demo-k-architected-matter/`
  (preview from a recorded run).
- Documentation: `docs/demos/ARCHITECTED_MATTER_DEMO.md` (new),
  `help/src/ui/architected-matter-demo.md` (new), `DEMO_CATALOG.md` and
  `DEMONSTRATION_COVERAGE.md` (generated), `DEMONSTRATION_READINESS.md`,
  `docs/help/DOCUMENTATION_COVERAGE.md` (`tools/help/coverage.py`),
  `docs/requirements/architected_matter.md` (RES-FAM-056 new, RES-FAM-055
  amended), `requirements.txt`, ADR-000329, `DECISIONS.md`, `decisions.txt`,
  `IMPLEMENTATION_STATUS.md`, `docs/README.md`.

The scenes were checked by eye in recorded runs (cameras, layer clears and a
fixed colour range for the graded core were added after the first run showed
the body hiding the cell and the PZT dominating the density scale).

## Tests

- `tests/core/test_architected_matter_demo.cpp` (`ArchitectedMatterDemo`, new):
  the comparison (fine lattice infeasible, equal mass, the uniform core
  stiffer and more conductive), the graded core averaged through its
  thickness, the joints' jump equal to q R, the static solution and the most
  loaded joint, the scale separation (4 cells marginal, 10 satisfied), the
  manufacturability report's feature size.
- `tests/app/test_architected_matter_demo.cpp` (`ArchitectedMatterDemo`, new):
  the demonstration from a clean state in the real main window, every step
  done and every check met; the matter steps' refusals.
- `tests/app/test_matter_panel.cpp`:
  `MatterPanelTest.AStacksFieldGoesToTheVisualizationWorkspace` (the crash).
- `tests/core/test_matter_examples.cpp`: nine examples.
- Existing: `MatterServices.*`, `ArchitectureWorkspace.*`, `MatterPanelTest.*`,
  `DemoNarration.*`, `DemoAssets.*`, `DemoStudioTest` (every bundled
  demonstration).
- t2 on the tree merged with master (all scope, 16 jobs, 625 s):

**Test-Run:** 20261205T005556-1780759 (t2, PASS)

## Regression impact and documentation

- The comparison's `manufacturing.status` can now be `infeasible` for an
  architecture whose layers alone were feasible; the mass per area of a graded
  architecture is its mean. The existing examples' tests are unchanged and
  pass.
- The new run kinds are additive; the panel's new methods are additive.
- Merged with master (039's `Demo.cpp` and `DemoController` changes) before
  the run.

## Traceability

REQ-CHAT-20261128-050 -> RES-FAM-056, RES-FAM-055 -> WORK-000250 -> evidence (pending)

## Transitions

- 2026-12-05T05:45:06.718204+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T06:07:11.547542+00:00 active -> completed by agent-dev-20261204224355-fd84e4
