# Field-responsive materials in the laboratory

**Status:** current (REQ-CHAT-20261128-162, RES-FPCM-037..039, ADR-000316). Prompt 36 (second), section 16.
Code: `src/core/coupling/FpcmLaboratory.h`; the laboratory's own code in `src/core/laboratory`,
`src/core/coupling/LaboratoryModels.h`, `src/core/coupling/LaboratoryStudies.h`,
`src/core/services/LaboratoryServices.cpp`.

A field-responsive material is measured, compared with its model, calibrated and validated with the
Experimental Laboratory's own records - imports, processing, comparisons, calibrations and validations
(`docs/experiments/LABORATORY_ARCHITECTURE.md`). There is no second laboratory: this stage adds the
models, the synthetic files, the characterizations and the calibrated material copies.

## What can be measured, and against what

| Request item | How | Model or analysis |
|---|---|---|
| Material characterization | a calibration of the material's constants from a measured response | the three models below |
| Voltage-dependent response | a strain (or stress) sweep over voltage | `fpcm.induced-strain`: S1 = d31 V / t, S3 = d33 V / t, T = -d31 E / (s11 + s12) |
| Frequency-dependent response | a stress (at a stated strain) or loss-factor sweep over frequency, the layer shunted | `fpcm.shunt-response`: Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s)) |
| Switching time | a channel's voltage after a step, a time series | `fpcm.switching`: the first-order law; `characterize` switching: 10-90 % rise, settling, fitted tau |
| Hysteresis | a strain-voltage loop | `characterize` hysteresis: slope against d31 / t, relative loop area, branch separation; the mechanism is linear |
| Repeated cycling | the response amplitude per cycle | `characterize` cycling: drift per cycle against none, the cycles in the envelope |
| Temperature | the response at several temperatures | `characterize` temperature: the coefficient, the model's error, each temperature in the envelope |
| Calibration | the laboratory's calibration of a model's parameters | a calibrated copy of the material, applied on request |
| Independent validation | the laboratory's validation on other datasets | refused on the calibration's own data |
| Measurement uncertainty | the file's stated uncertainty, the calibration's standard errors | the laboratory's budgets and propagation |
| Imported files | CSV, TSV, JSON, WAV, Touchstone | the original bytes kept under their SHA-256, read-only |
| Predicted against measured | the laboratory's comparison (`sweep`, `transient`) with an fpcm model | its verdict against the combined uncertainty |

The models' parameters are the material's constants (`material:<id>.d31`, `.d33`, `.youngsModulus`,
`.eps33T` relative, `.tau`), never the stiffness a shunt state determines. A model link of kind
`field-responsive-material` makes a study stale when the material's definition changes.

## Synthetic files (no samples, no test equipment)

`synthetic` (an evaluation of the studio; `fpcmSyntheticMeasurement`) writes a file from a stated
"built" material (`truth`, e.g. `{"material:pzt5a-actuator.d31": -1.881e-10}`), a relative noise and a
seed, for each model and for a loop (a linear response with a stated phase lag), a drifting cycling
record and a temperature series. Its header says `provenance: synthetic` and "not a physical
measurement", names the generator, the noise, the seed and the material's revision; the laboratory
imports it like any file (`LaboratoryService.ImportDataset` with the content) and labels every dataset
from it **synthetic**. Synthetic data come from the same models that are then calibrated: they verify the
method, they are not physical evidence.

## Calibration makes a new material revision

Applying a kept calibration of an fpcm model (`LaboratoryService.ApplyCalibration`) creates a
calibrated copy `<material>-cal-<id>` of each material it estimated: the estimates as its parameters
(provenance fitted, the standard errors as their uncertainties, the calibration as their source), its
calibration profile (the calibration, the datasets, the revision it produced). The original material,
its regions and its states are unchanged; the user points a region at the copy explicitly. The copy's
status is **validated** only when a validation of that calibration passed on datasets the calibration
did not use and no dataset of either is synthetic; otherwise **calibrated**, with a note saying why. The
studio cannot write a calibration profile (`setMaterial` refuses a change to it). The result's `from`
gives each original's revision as it was before the copies were added: every original is read before
the copies are appended, so applying never reads a material through storage the append has freed
(`FpcmLaboratory.ApplyingACalibrationNeverReadsAMaterialThroughStorageItGrew`, REQ-CRASH-20261204-001).

## Labels

As the laboratory's (`docs/computing/EXPERIMENTAL_VALIDATION.md`): synthetic, simulated,
imported-experimental, live-experimental; a calibrated model and an independently validated one. A
validated material copy needs measured data.

## Data in this repository

No sample of a field-responsive material and no electrical test equipment exist here, and the
repository holds no physical measurement of one. Every file in the tests and the examples is synthetic
and labelled so; no field-responsive material is experimentally validated.

## Example

`FpcmLaboratory.AMaterialIsCalibratedIntoACopyAndValidatedOnHeldOutSyntheticData`:
`examples/fpcm/epewl-1.resonant`'s actuator layer "built" with a d31 10 % larger in magnitude; two
synthetic strain sweeps from -100 to 150 V with 1 % noise; the comparison with the nominal model is
inconsistent; the calibration on run 1 recovers d31 within 1 %; the validation is refused on run 1 and
passes on run 2; the calibrated copy sits beside the unchanged original with the status `calibrated`
and a note that the data are synthetic.
