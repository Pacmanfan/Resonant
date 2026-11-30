# WORK-000091: ARS-1, the adaptive-resonance reference study, and Demo P

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-19-flagship-engineering-study--req-chat-20261128-132.md
**Requirements:** RES-ADS-030, RES-ADS-031, RES-ADS-032
**Decision:** ADR-000244
**Evidence:** VER-000089
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T175855-3783741

## Scope

Prompt 34, sections 19 (the flagship engineering study ARS-1) and 20 (Demo
Studio integration: Demo P, the Adaptive Resonator).

## Implementation

- **`src/core/coupling/AdaptiveReferenceStudy.cpp`** (new): the study kind
  `ars-1` - REH-1A as cases A (fixed linear), B (passive nonlinear), C
  (actively tuned) and D (adaptive coupled array) under one documented
  environment; the table and the answers to the study's seven questions built
  from the runs; at depth `full` the sensitivity to stated variations, the
  drift rate the loop follows, and the break-even drift span and control
  power.
- **`src/core/coupling/AdaptiveStudies.cpp`**, `AdaptiveStudySupport.h`,
  `AdaptiveTemplates.cpp`, `AdaptiveViews.cpp`: the kind in the catalog, its
  example and its views.
- **`src/app/AdaptivePanel.{h,cpp}`**, `src/app/DemoController.cpp`: a study
  stored in the project run for Demo Studio (`run` `adaptive.study`), and
  `show` with the panel `adaptive`, a view and a time.
- **`examples/adaptive/ars-1.resonant`** (new): the stored studies of the
  demonstration, each the catalog's example of its kind or ARS-1; no result
  is stored. The scene holds the cantilever's outline, for orientation.
- **Demo P** (`demos/sequences|profiles|presenter_notes/demo-p-adaptive-resonator`,
  `demos/manifest.json`): ten scenes from the fixed resonator to the
  engineering conclusion, every number computed in the run, every caption
  with its provenance.
- **`help/src/core-concepts/adaptive-systems.md`** (new): the in-app help page;
  the feature "Adaptive resonant systems" in `tools/help/coverage.py` and the
  regenerated `docs/help/DOCUMENTATION_COVERAGE.md`.
- `examples/README.md`, `docs/demos/DEMO_CATALOG.md`: the example and the
  demonstration listed.

## Tests

- `AdaptiveReferenceStudy.*` (4): the four cases share one environment and the
  table is the runs' own; the answers follow from the numbers; a costly loop
  turns the answer and the refusals are stated; the full depth adds
  sensitivity, drift rate and break-even.
- The demonstration runs in the existing Demo Studio and narration suites
  (every bundled demonstration is run and checked against the demonstration
  standard).
- `ReferenceResults.*`: the entry `adaptive/ars-1`.

## Regression impact and documentation

- **Regression impact.** One more study kind, one more demonstration and one
  more example project; Demo Studio's `run` and `show` actions gain the
  adaptive panel.
- **Limitations, stated in `IMPLEMENTATION_STATUS.md` and the documents.**
  Lumped models; peak stress is not computed and is given no number; the
  acoustic stage is not modelled; stability is judged from the simulated
  record, with no margin; the sensitivity, drift-rate and break-even results
  cover finite stated sets, not distributions; ARS-1 is not experimentally
  validated: no measured data exists. Demo P uses the panel's plots: the
  visualization engine's 3D views, camera paths and field animation are not
  part of it.
- **Documentation.** `docs/physics/ARS_1_REFERENCE_STUDY.md` (new);
  `adaptive_systems.md` RES-ADS-030..032; `REFERENCE_RESULTS.md`;
  `IMPLEMENTATION_STATUS.md`; `docs/README.md`; `requirements.txt`; the help
  page; the demonstration catalog; the examples index; the coverage report.

## Traceability

REQ-CHAT-20261128-132 -> RES-ADS-030, RES-ADS-031, RES-ADS-032 -> WORK-000091 -> evidence (pending)

## Transitions

- 2026-11-29T21:58:06.888485+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-29T23:23:23.777824+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
