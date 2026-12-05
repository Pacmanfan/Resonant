# WORK-000265: Touchstone import for the laboratory and an S11 comparison step for Demo G

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-04-touchstone-import-for-the-labo-req-chat-20261204-007.md
**Requirements:** RES-LAB-003, RES-DEMO-009
**Decision:** ADR-000334
**Evidence:** VER-000271
**Test-Suites:** core
**Test-Run:** 20261205T111539-4183528

## Scope

The laboratory could not import Touchstone files (.s1p, .s2p), the usual format of vector network analyser
measurements, so Demo G stayed partial and had no comparison step for its S11 data. Expected: Touchstone 1.x
files (frequency units, RI/MA/DB formats, reference impedance) import as s-parameter datasets with their
provenance, and Demo G compares its S11 data with the layered-reflection model, consistent within uncertainty
for the generating parameters.

## Findings

- A Touchstone reader existed (`electromagnetics/Touchstone`, versions 1.1 and 2.0, N ports), used by the RF
  experiments and the EM controller. The laboratory may not include a physics domain (ADR-000227), so it could
  not use it; a second reader was rejected. Reading the format needs no electromagnetics: the reader moves to
  the experiment framework, unchanged (ADR-000334).
- The laboratory's response comparison already accepted model parameters, so a comparison at stated values
  needed only the demo step's `model: stated`.
- Found while building the step: a response comparison states `fractionWithinCombined` and its metrics under
  `base`, while the demo step read only a transient's `fractionWithin`, so `minFractionWithin` could never be
  met on a response. The step now reads both and reports the response's metrics.

## Implementation

- `src/core/experiments/Touchstone.{h,cpp}` (moved from `electromagnetics`, namespace `experiments`, the body
  unchanged apart from its include and pi); `electromagnetics/Touchstone.h` keeps the `em::` names as
  using-declarations, so no caller changed.
- `laboratory/LabImport`: the `touchstone` format (from an `.sNp` name in any case, or named `touchstone` /
  the extension). One s-parameter [1] dataset per S_ij over frequency in Hz; `acquisition.touchstone` holds
  the version, number format, frequency unit, the ports' reference impedances; the import step states the
  conversion; `! key: value` comments are metadata (provenance, instrument, uncertainty); the report states the
  reference impedance; a declared quantity other than an s-parameter is a warning; a refused file is an error
  with the reader's reason and creates no dataset.
- `services/ApplicationServices`: the import capability names Touchstone.
- `app/LaboratoryPanel::compareStudy` takes stated parameters; `app/DemoController` `laboratory.compare`:
  `model` nominal, calibrated or stated (`parameters`, numbers only), the fraction within from a transient or a
  response, the response's metrics in the step result.
- `examples/laboratory/data/d-s11.s1p`: example d's first run written as a network analyser writes it
  (Touchstone 1.1, GHz, dB and angle; the CSV's values, largest round-trip difference 8.7e-8).
- Demo G (profile version 3, sequence version 4): the calibration run imported from the Touchstone file; two
  new steps before the calibration, `lab-compare-data-sheet` (nominal: inconsistent) and `lab-compare` (stated
  4.2 / 0.02: consistent, at least 0.91 within); a fourth check `generating-parameters`; limitations and
  remaining narrowed to the missing antenna model; presenter notes for all 17 steps; assets re-recorded; the
  catalog and the coverage report regenerated.

## Tests

- `LaboratoryImport.TouchstoneFilesInEveryUnitAndNumberFormatGiveTheSameSParameter`,
  `LaboratoryImport.ATwoPortTouchstoneFileGivesItsFourSParametersInTheFilesOrder`,
  `LaboratoryImport.AVersionTwoTouchstoneFileWithPortsOfDifferentReferencesIsRead`,
  `LaboratoryImport.ATouchstoneFileThatCannotBeReadIsReportedAndCreatesNoDataset`.
- `LaboratoryExamples.TheDielectricReflectionImportedFromTouchstoneAgreesWithTheModelAtItsGeneratingParameters`:
  the Touchstone run equals the CSV run (5e-8 dB), consistent at 4.2 / 0.02, inconsistent at the data sheet's.
- `DemoCatalogUpgradeTest.DemonstrationGValidatesItsCalibrationOnTheRepeatRunNotOnItsOwnData` (the Touchstone
  import, both comparison verdicts, four checks), `DemoStudioTest...demo_g_experimental_correlation`.
- `DemoCatalogUpgrade.TheFirstEight...`: the profile version of the first eight is at least 2 (G is now 3).
- The moved reader: `EmScene.TouchstoneRoundTripSettingsAndPersistence`, `ExperimentDomains.TouchstoneFilesOfAnyPortCount`.
- Demo G's unattended run (2026-12-05): generating-parameters 0.995 (>= 0.91), data sheet 0.284 within
  (inconsistent), calibrated permittivity 4.2091 and loss tangent 0.019877 (as with the CSV), validation 0.985.
  The previews after both comparison steps were looked at: the overlay and the residual show the verdicts.

## Regression impact and documentation

- The EM module's Touchstone names are unchanged; the RF experiments read files as before.
- Documentation: ADR-000334, `decisions.txt`; RES-LAB-003, RES-DEMO-009, `requirements.txt`, `fpcm.md`;
  `DATA_IMPORT.md` (a Touchstone section), `LABORATORY_ARCHITECTURE.md`, `LABORATORY_AUDIT.md`,
  `EXPERIMENT_ARCHITECTURE.md`, `docs/experiments/README.md`, `EXPERIMENT_TO_MODEL_DEMO.md` (the step's
  parameters), `DEMOS_A_TO_H_UPGRADE.md`, `DEMO_STUDIO_GAP_REPORT.md`, `DEMO_CATALOG.md`,
  `DEMONSTRATION_COVERAGE.md`, `EXPERIMENTAL_VALIDATION.md` (fpcm), `roadmap.md`, the help page, the example
  README, `IMPLEMENTATION_STATUS.md`.

## Traceability

REQ-CHAT-20261204-007 -> RES-LAB-003, RES-DEMO-009 -> WORK-000265 -> evidence (pending)

## Transitions

- 2026-12-05T16:15:13.576049+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T16:27:54.512218+00:00 active -> completed by agent-dev-20261204224355-fd84e4
