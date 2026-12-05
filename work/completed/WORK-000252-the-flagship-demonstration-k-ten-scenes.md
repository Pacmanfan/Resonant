# WORK-000252: The flagship Demonstration K: ten scenes, a witness coupon on synthetic runs, the grading as a design variable

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xiv-flagship-demonstratio-req-chat-20261128-112.md
**Requirements:** RES-FAM-056
**Decision:** ADR-000330
**Evidence:** VER-000256
**Test-Run:** 20261205T015958-2070165
**Test-Suites:** core/unit, app/gui-demos, app/gui

## Scope

REQ-CHAT-20261128-112 (Part XIV, step 19 of Prompt 32) specifies Demonstration K
(REQ-CHAT-20261128-050, published) in ten scenes and with four things it did not
show: a unit cell examined with its parameters, the resolved architecture
against the homogenized material, an optimization presenting a trade-off, and
experimental correlation with calibration and independent validation as
separate operations, ending on an engineering conclusion. RES-FAM-056 is
amended; ADR-000330 records the decisions (one demonstration reordered; a
witness coupon with two synthetic runs; the grading exponent as a design
variable; the voxel resolution).

## Implementation

- `src/core/coupling/MatterAdapter.{h,cpp}`: `matter/field/<id>/exponent` also
  names a power-law field of the architecture over a region (a graded
  composition, such as the core's solid fraction), offered as a design
  variable with the bounds rule of the material property fields.
- `src/core/coupling/ArchitectureWorkspace.cpp`: the workspace counted only a
  validation record saying "validated"; the laboratory writes "validated
  within uncertainty" (passed) and "not validated" (failed). Found by the
  conclusion scene.
- `src/app/MatterPanel.cpp`: the Explore tab writes out a finite-cell study
  (the periodic value, each block's two bounds and their gap) and an explicit
  microstructure (voxels, nominal feature, phases, interfaces, limitations,
  fidelity).
- `tools/demo/make_architected_panel.py` and
  `examples/matter/k-architected-panel.resonant`: two more stacks, the witness
  coupon `st-coupon` and the structural sandwich `st-sandwich` (lamination
  theory does not represent the sensing skin's bond line); the laboratory
  study `st-joint` and its two synthetic runs
  `examples/matter/data/k-joint-run{1,2}.csv`, computed by the model with a
  contact resistance of 1.7e-4 m^2 K/W and labelled synthetic; the
  optimization problem `ap-tradeoff`.
- `demos/sequences/demo-k-architected-matter.json`: 113 steps in the ten
  scenes, twelve numerical checks; the project opened as a copy in the run
  folder (the laboratory and the optimization store records beside it).
  Profile, manifest entry, presenter notes, assets, catalog, coverage
  registry and report regenerated.
- Documentation: `docs/demos/ARCHITECTED_MATTER_DEMO.md`,
  `help/src/ui/architected-matter-demo.md`, RES-FAM-056 amended, ADR-000330,
  `IMPLEMENTATION_STATUS.md`, `examples/matter/README.md`.

## Tests

- `tests/core/test_architected_matter_demo.cpp`:
  - `TheUnitCellIsResolvedAndHoldsTheMidPlanesFraction`
  - `ResolvedBlocksOfCellsBracketTheHomogenizedValue`
  - `TheOptimizationTradesMassForStiffnessOverTheSkinsAndTheGrading`
  - `TheWitnessCouponCalibratesTheLowerJointAndAnIndependentRunValidatesIt`
    (also the workspace's validation step)
- `tests/app/test_architected_matter_demo.cpp`: the ten scenes, twelve
  checks, the screenshots, the workspace's validation step.
- The demonstration run in the application (`--run-demo`): completed, every
  check met. Calibration 1.7065e-4 +/- 0.0135e-4 m^2 K/W, identified (the
  runs were generated with 1.7e-4); validation on run 2: 4 of 4 points within
  uncertainty; periodic conductivity 3.77 W/(m K), blocks of one and two
  cells with gaps 1.92 and 1.42; the nominal strut 4.05 voxels across, solid
  fraction 0.056; 160 candidates, every Pareto candidate printable.
- t2 run 20261205T015958-2070165 (all scope): PASS - core/unit 1967 cases,
  app/gui 301, app/gui-demos 43 (three shards), scripts and audits.
- Contact sheets of the 23 screenshots checked against the narration. Two
  claims were corrected: the cell's fields are not resolved (the solid's mean
  thickness is 2.65 voxels), and the panel's effective core is the open-cell
  material, not a transfer from the resolved cell (the workspace's multiscale
  step stays open).

## Regression impact and documentation

- The adapter offers one more variable for architectures with a power-law
  field over a region (existing problems name their variables explicitly).
- The workspace's validation item can now be done for architectures validated
  in the laboratory.
- Demo K takes about 22 s in the application (was about 11 s).
- Documentation listed under Implementation.

## Traceability

REQ-CHAT-20261128-112 -> RES-FAM-056 -> WORK-000252 -> evidence (pending)

## Transitions

- 2026-12-05T06:35:46.443651+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T07:09:59.824009+00:00 active -> completed by agent-dev-20261204224355-fd84e4
