# WORK-000198: Demo L: From Experiment to Model, the laboratory workflow in ten steps

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-10-4-new-demonstration-l-from--req-chat-20261128-051.md
**Requirements:** RES-LAB-021
**Decision:** ADR-000299
**Evidence:** VER-000202
**Test-Suites:** core, app

## Scope

Demo L: From Experiment to Model, the laboratory workflow in ten steps (REQ-CHAT-20261128-051, Prompt 29 step 19):
import a measurement file, its import report, the measured data, a comparison with a physical model, calibration of
the supported parameters, their identifiability, validation on independent measurements, the residuals, the
calibration applied as a new material revision, the original record preserved. On the laboratory example
`examples/laboratory/c-thermal-slab.resonant` with its two data files, which are synthetic (the repository holds no
physical measurement); every caption that uses them says so.

## Implementation

- `src/core/coupling/LaboratoryStudies.{h,cpp}`: `checkOriginalRecord` - the kept originals against their import
  reports' SHA-256 and read-only, each stored dataset against a fresh reading of those bytes, each calibration's
  starting values against the project, each applied material revision; changes nothing. The study's report lists
  where each calibration was applied.
- `src/core/services/LaboratoryServices.cpp`: a dataset read at one point divided by zero (`decimated` with one
  point): now the first point.
- `src/app/LaboratoryController.{h,cpp}`: `checkOriginalRecord`, `material`.
- `src/app/LaboratoryPanel.{h,cpp}`, `src/app/forms/LaboratoryPanel.ui`: the operations one at a time (one file
  with its full import report, a comparison with the nominal or the kept calibration's estimates, chosen parameters
  calibrated, keep, validate, apply, check the original record, the report); the data and the residual with twice
  their stated uncertainty either side; identifiability in numbers (relative errors, singular values,
  correlations, the estimator's notes); a validation's numbers and the kept calibration; the new material beside
  the original; the Report tab's "Check the original record" button.
- `src/app/DemoController.{h,cpp}`: `run` with `what: laboratory.import | compare | calibrate | validate | apply |
  preserve | report` (the calibration a job awaited with the controller's signal; a verdict, status,
  identifiability or fraction other than the step names fails it); `show` with `panel: laboratory` (tab, study,
  dataset by id or role); the docks `laboratory` and `accounting`; the imported files in the run's datasets.
- Demo L: `demos/profiles|sequences|presenter_notes/demo-l-experiment-to-model.*` (29 steps; two numerical checks:
  the conductivity recovered within 3 % of its generator's value, its relative error below 5 %),
  `demos/manifest.json`, the standard tour (an optional stop after H).
- Docs: `docs/requirements/laboratory.md` RES-LAB-021, ADR-000299, `docs/demos/EXPERIMENT_TO_MODEL_DEMO.md`,
  help `ui.experiment-to-model-demo` and `exp.laboratory`, `DEMO_CATALOG.md`, `DEMO_STUDIO_GAP_REPORT.md`,
  `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `tools/help/coverage.py` and `DOCUMENTATION_COVERAGE.md`.

## Tests

- `tests/core/test_laboratory_integration.cpp` `LaboratoryIntegration.TheOriginalRecordIsCheckedWithoutChangingIt`:
  the whole workflow, then every check preserved and the project unchanged by checking; a writable, then an altered
  original, and a changed original material reported; an unknown study and an unsaved project refused; a dataset
  read at one point.
- `tests/app/test_laboratory_panel.cpp` `LaboratoryPanelTest.OneFileAtATimeFromImportToANewRevisionAndTheOriginalRecord`.
- `tests/app/test_experiment_to_model_demo.cpp` `ExperimentToModelDemo.*`: Demo L from a clean state, every step done,
  captions with provenance and no number, every synthetic caption says "not a measurement", both data files in the
  run's datasets with their SHA-256, the verdicts, the identifiability, the validation, the new revision beside the
  unchanged original, the record preserved, the report in the run folder, both numerical checks passed; failing
  steps (a missing file, a wrong verdict, nothing kept, an overclaimed identifiability, an unknown operation or tab).
- Existing: `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`, `DemoNarration.*`, `Demo.*`,
  `DemoTours.*` cover the new profile, sequence and tour stop.

**Test-Run:** 20261203T211605-2098847

The t2 run after merging master (Demo J and the inverse design of physical computation): PASS, every group (core
1729 cases in four shards, app/gui 217, app/gui-demos 18 with DemoStudioTest running Demo L, audits, layering; the
scripts groups reused from the run 20261203T205717-1936247 on the same inputs, which passed before the merge).

## Regression impact and documentation

- The Laboratory panel's buttons call the same operations as before (refactored into methods); its estimate table
  gains a column and shows a parameter's short name with the full id behind it; `estimate()` accepts either.
- DemoController: new branches only; Demo J (REQ-CHAT-20261128-049) edits the same file concurrently in other
  hunks.
- Documentation listed under Implementation; the coverage report regenerated.

## Traceability

REQ-CHAT-20261128-051 -> RES-LAB-021 -> WORK-000198 -> evidence (pending)

## Transitions

- 2026-12-04T01:22:15.547345+00:00 created in active by agent-dev-20261203201215-e173db
- 2026-12-04T02:31:11.809146+00:00 active -> completed by agent-dev-20261203201215-e173db
