# From Experiment to Model: Demonstration L

*How a measurement becomes a calibrated, validated model, without losing what was measured.*

Demonstration L of Demo Studio is `demo-l-experiment-to-model`. It runs the
experimental laboratory's workflow on the example
`examples/laboratory/c-thermal-slab.resonant`.
- **Requirement:** `docs/requirements/laboratory.md` RES-LAB-021. The workflow
  itself is RES-LAB-001..020.
- **Decision:** ADR-000299.
- **Request:** REQ-CHAT-20261128-051.
- **The laboratory:** `docs/experiments/LABORATORY_ARCHITECTURE.md`,
  `docs/experiments/DATA_IMPORT.md`, `docs/experiments/MODEL_CALIBRATION.md`.

## The data are synthetic

The repository holds no physical measurement. The demonstration therefore uses
the example's two heating runs, `examples/laboratory/data/c-thermal-run1.csv` and
`c-thermal-run2.csv`:
- they were generated with the coupled thermal model of the same sheet, a
  conductivity of 0.50 W/(m K) and 0.05 K of noise, with different seeds;
- each says so in its header (`# provenance: synthetic`), and the import keeps
  that label on every dataset;
- every caption of a step that uses them says "synthetic example data, not a
  measurement".

Such data verify the method: the calibration should recover the generator's
conductivity, and it does. They say nothing about a real material. A measured
file takes the same steps unchanged: add it to a study's files, or import it in
the Laboratory panel.

## Start it

- **In the application:** Demo Studio > *L. From Experiment to Model*.
- **From the command line:** `resonant --run-demo demo-l-experiment-to-model`
  runs it unattended. Add `--demo-output <folder>`; `--demo-video` records it
  (`DEMO_STANDARD.md`).
- **By hand:** save a copy of the example next to its `data` folder, then open
  **Panels > Laboratory**. Import the study's files, compare (Transient),
  calibrate the conductivity, keep it, validate it, apply it, and check the
  original record in the Report tab.

## The ten steps

| Step | Shown | From |
|---|---|---|
| 1. Import a measurement file | the heating run imported for calibration; the file and its SHA-256 in the run manifest | `LaboratoryService.ImportDataset` (`laboratory/LabImport`) |
| 2. Its import report | the file, format, size, SHA-256, rows, columns, kind, provenance, metadata, the conversion of each column to SI, the issues with their rows and columns | the import report |
| 3. The measured data | the temperature history, with grey lines twice its stated standard uncertainty either side; its instrument, provenance and import steps | the measurement store |
| 4. A physical model | the coupled engine's prediction with the handbook conductivity, the overlay, the residual and the verdict (inconsistent) | `thermal.evolution-probe`, `compareTransients` |
| 5. Calibration | the model's physical parameters; the conductivity estimated with its interval, kept as a calibration record | `estimateParameters` (Levenberg-Marquardt), a calibration job |
| 6. Identifiability | for each estimate the relative standard error and its class; the singular values, condition number and correlations; then density and specific heat freed too: not identifiable, correlated at -1, and that calibration not kept | the estimator's identifiability analysis |
| 7. Validation | the second run imported for validation; the kept calibration validated on it, with the residuals of the calibrated and the original values | `runValidation` (refused on the calibration's own data) |
| 8. Residuals | the second run against the calibrated model: the residual with grey lines twice the stated uncertainty either side (consistent) | a comparison with the kept estimates |
| 9. A new material revision | a new material with the fitted conductivity, its standard uncertainty and the calibration it came from, beside the original | `LaboratoryService.ApplyCalibration` |
| 10. The original record | each check marked; the study's report, which lists every record and the revision, in the run folder with its SHA-256 | `coupling::checkOriginalRecord`, the study's report |

Step 10 checks four things and changes nothing:
- **Sources.** Each kept original file in `laboratory/sources` still holds the
  bytes its import report names (SHA-256), and is read-only.
- **Datasets.** Each stored dataset equals a fresh reading of those bytes,
  value for value.
- **Originals.** Each calibration's starting values are still the project's:
  here the original material's conductivity.
- **Revisions.** Each application made a new material whose fitted properties
  name the calibration.

A failed check fails the step: the record is reported, never repaired.

A step fails when:
- an import is not accepted;
- a comparison, calibration or validation does not run, or gives another
  verdict, status or identifiability than the step names;
- an application is refused;
- the original record is not preserved.

The profile also checks two numbers. The estimated conductivity must lie within
3 % of the generator's 0.50 W/(m K). Its relative standard error must be below
5 %.

## Steps for authors

The Laboratory panel is driven by two actions.

**`show`** with `panel: laboratory` calculates nothing. It takes:
- `tab`: study, data, compare, calibrate or report;
- `study`;
- `dataset`: an id, or `{"role": "calibration"}` for the study's newest dataset
  of that role.

**`run`** with `what`:

| `what` | Parameters | Does |
|---|---|---|
| `laboratory.import` | `study`, `file` (relative to the resources), `role` | imports one file for the study and shows its report |
| `laboratory.compare` | `study`, `kind`, `measured` (an id or `{"role"}`), `model` (nominal, calibrated, or stated with `parameters` {id: value}, such as the values synthetic data were generated with), `verdict` (the verdict's expected start), `minFractionWithin` | compares with the study's model, nominal, with the kept estimates or at the stated parameters; the fraction within is a transient's `fractionWithin` or a response's `fractionWithinCombined` |
| `laboratory.calibrate` | `study`, `parameters` (ids), `status`, `identifiability` (parameter: class), `keep` | runs the calibration job and keeps it on request |
| `laboratory.validate` | `study`, `status` | validates the kept calibration on the study's validation data |
| `laboratory.apply` | `study` | applies the kept calibration as a new revision |
| `laboratory.preserve` | `study` | checks the original record |
| `laboratory.report` | `study`, `file` (a plain name) | writes the study's report into the run folder |

## Limitations

- **The data.** They are synthetic and generated with the same model they are
  compared with. A real measurement would also carry model error, which these
  data cannot show.
- **The model.** One-dimensional conduction through the sheet, with convective
  faces and a uniform internal source.
- **The revision.** The new material is not assigned to the sheet in the
  scene. That is a separate, explicit change.
