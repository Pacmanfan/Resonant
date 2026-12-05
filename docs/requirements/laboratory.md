# Experimental Energy–Matter Laboratory and Physics-Based Validation

**Owner of:** `RES-LAB-001..021`
**Source:** REQ-CHAT-20261126-023 (Prompt 26, "Experimental Energy–Matter Laboratory and Physics-Based Validation"); REQ-CHAT-20261128-009 (Prompt 27, Part VII: RES-LAB-019, -020); REQ-CHAT-20261128-051 (Prompt 29, step 19, Demonstration L: RES-LAB-021); REQ-CHAT-20261204-003 (declared quantities recognised by name, an unknown one refused: RES-LAB-003); REQ-CHAT-20261204-007 (Touchstone import: RES-LAB-003)
**Refines:** `experiments.md` RES-EXP-001..027 (the experiment framework it builds on), `accounting.md` RES-ACC-010, `resonance.md` RES-RSN-001, `material_state.md` RES-DMS-005, `metamaterials.md`, `multiscale.md` RES-MSC-003, `optimization.md`
**Decisions:** ADR-000227 (builds on ADR-000213, ADR-000226); ADR-000334 (Touchstone through the experiment framework's reader); ADR-000238 (measurement domains, sweeps, energy by domain); ADR-000299 (Demonstration L)
**Documents:** `docs/experiments/LABORATORY_AUDIT.md`, `docs/experiments/LABORATORY_ARCHITECTURE.md`, `docs/experiments/DATA_IMPORT.md`, `docs/experiments/MODEL_CALIBRATION.md`, `docs/experiments/LABORATORY_VALIDATION.md`, `docs/experiments/MEASUREMENT_DOMAINS.md`
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

### RES-LAB-001 — Audit and reuse

The laboratory builds on the experiment framework (experiments, measurement
records and store, processing, instrument calibration, hardware, comparison,
uncertainty, reports) and adds what links experiments to physical models; it
creates no second experiment, measurement, material, geometry or solver
infrastructure.
*Verification:* `docs/experiments/LABORATORY_AUDIT.md`; `Laboratory*` tests use the experiment framework's types.

### RES-LAB-002 — Laboratory studies

A study names its objective and hypothesis, domain, specimen, operator, the
experiment it runs (if any), the models it is compared with - physical
systems, functional structures, materials, material-state studies, design
revisions of optimization candidates, multiscale representations, scene
objects - each with the revision (content fingerprint) it was linked at, the
nominal and measured configuration (deviations with uncertainty), the
conditions, its datasets with their roles (raw, calibration, validation,
holdout, reference) and its status; a linked model whose content changed is
reported stale.
*Verification:* `LaboratoryModel.*`.

### RES-LAB-003 — Import with a report

CSV, TSV, JSON, WAV and Touchstone datasets are imported into measurement
records with units from the header (`name [unit]`),
metadata from comment lines, conversions recorded in the history, and an
import report listing every issue - missing or unknown units, malformed rows,
missing values, NaN and infinities, non-monotonic or duplicate timestamps,
inconsistent sampling, missing channels, missing frames or instrument
metadata - with its row and column; nothing is discarded silently and an
import with errors creates no dataset unless partial acceptance is asked
for, which records what was left out. A quantity the file declares (the
`quantity` and `axis quantity` metadata, a JSON scalar's `quantity`) is
recognised for every quantity by its canonical name (`s-parameter`) or its
identifier (`ScatteringParameter`), in any letter case, or as `<quantity> per
<quantity>`; it wins when the column's unit fits it. An unknown declared
quantity is an error that names it and lists the known ones, never a silent
fallback to the unit's quantity; a declared quantity the unit does not fit is a
warning that says what was taken instead.

A Touchstone file (`.s1p` ... `.sNp`, versions 1.1 and 2.0, the format of vector
network analyser measurements) gives one s-parameter [1] dataset per S-parameter
over frequency in hertz, whatever its frequency unit (Hz, kHz, MHz, GHz) and
number format (RI, MA, DB). Each record keeps the file's version, number format,
frequency unit and every port's reference impedance, and its import step states
the conversion; the report states the reference impedance the S-parameters are
normalized to. `! key: value` comments are its metadata (provenance, instrument,
uncertainty). Y, Z, H and G parameters, mixed-mode and noise data are refused
with the reason, not converted (REQ-CHAT-20261204-007, ADR-000334).
*Verification:* `LaboratoryImport.*` (among them `LaboratoryImport.TouchstoneFilesInEveryUnitAndNumberFormatGiveTheSameSParameter`, `LaboratoryImport.ATwoPortTouchstoneFileGivesItsFourSParametersInTheFilesOrder`, `LaboratoryImport.AVersionTwoTouchstoneFileWithPortsOfDifferentReferencesIsRead`, `LaboratoryImport.ATouchstoneFileThatCannotBeReadIsReportedAndCreatesNoDataset`), `LaboratoryExamples.TheDielectricReflectionIsComparedWithTheLayeredModel` (example d's S11 data against the layered model), `LaboratoryExamples.TheDielectricReflectionImportedFromTouchstoneAgreesWithTheModelAtItsGeneratingParameters`.

### RES-LAB-004 — Raw data and provenance

The original file is kept unchanged with its SHA-256; raw records are written
once to the measurement store; every derived dataset names its sources and
history; synthetic datasets are labelled synthetic and never presented as
measurements.
*Verification:* `LaboratoryImport.*`, `LaboratoryServices.*`.

### RES-LAB-005 — Uncertainty-aware comparison

Scalar comparisons give the difference, the relative difference and the
normalized error E_n = |m − p| / sqrt(U_m² + U_p²) (consistent when E_n ≤ 1,
not assessable without uncertainties); frequency responses reuse the
framework's comparison and add frequency and amplitude offsets of the peaks,
spectral similarity and the fraction within the combined uncertainty;
transient responses are compared on their overlap with RMS, normalized RMS,
maximum deviation, correlation and the time shift; spatial fields after a
frame transform and interpolation, with per-point residuals.
*Verification:* `LaboratoryComparison.*`.

### RES-LAB-006 — Compatibility before comparison

Quantities, units, frames, frequency ranges and time intervals are checked
before any comparison; conversions and alignments are recorded; incompatible
datasets are refused with the reason.
*Verification:* `LaboratoryComparison.IncompatibleDataIsRefused`.

### RES-LAB-007 — Error budgets and propagation

Error budgets of components by source (instrument, sensor, calibration,
resolution, repeatability, reproducibility, sampling, timing, position,
environment, manufacturing, material, numerical, model form) with
distribution, sensitivity, degrees of freedom and stated correlations, their
contributions, the Welch–Satterthwaite degrees of freedom and coverage;
first-order and Monte Carlo propagation through a function with correlated
inputs. Resolution, accuracy, repeatability and reproducibility stay distinct
components.
*Verification:* `LaboratoryUncertainty.*`.

### RES-LAB-008 — Parameter estimation

Weighted nonlinear least squares (Levenberg–Marquardt) with bounds, optional
Gaussian priors (maximum a posteriori), joint fits over several datasets; the
covariance, standard errors, confidence intervals, the correlation matrix and
the reduced chi-square.
*Verification:* `ParameterEstimation.*`.

### RES-LAB-009 — Identifiability

The singular values of the weighted, scaled Jacobian, its condition number,
the parameter correlations and the relative standard errors classify each
parameter as identified, poorly identified or not identifiable, and name the
combinations that the data determine; a parameter is never reported as
determined when other values explain the data equally well.
*Verification:* `ParameterEstimation.IdentifiabilityIsAssessed`, `LaboratoryCalibration.*`.

### RES-LAB-010 — Calibration records, separate from validation

A calibration of a model's physical parameters records the model and its
revision, the original and estimated values, the datasets used, the method,
residuals, uncertainty, identifiability and date; validation uses datasets
not used for calibration (overlap is refused as "not independent") and
reports calibration and validation performance separately with the operating
range the data cover; applying a calibration is an explicit action that
creates a new material revision (provenance fitted) and never overwrites the
original.
*Verification:* `LaboratoryCalibration.*`.

### RES-LAB-011 — Physical models for prediction and calibration

Predictions come from the existing solvers: a lumped resonator's driven
response (receptance, mobility, accelerance), a time-stepped evolution of a
physical system (temperature at a sensor), a layered electromagnetic
reflection, a J2 material point's stress-strain curve, and a functional
structure's analysis metrics.
*Verification:* `LaboratoryModels.*`.

### RES-LAB-012 — Experimental resonance

Resonances identified from measured frequency responses (Lorentzian fits) and
ring-downs (matrix pencil) with frequency, Q, damping ratio, bandwidth and
uncertainty; each peak classified with its evidence (natural mode, driven
peak, excitation or instrument peak, possible interference, artifact,
unclassified) rather than every peak taken as a resonance; frequency
stability across the record; stored-energy decay labelled model-derived.
*Verification:* `ExperimentalResonance.*`.

### RES-LAB-013 — Experimental energy accounting

Measured energies and powers with their uncertainties and derivations enter
an accounting ledger marked measured; the balance is judged against the
expanded measurement uncertainty, unmeasured pathways are declared missing
(insufficient data), and inconsistency is distinguished from model
disagreement.
*Verification:* `LaboratoryEnergy.*`.

### RES-LAB-014 — Integration across the architecture

Thermal measurements are compared with time-stepped coupled runs of a
physical system; measured resonances with functional-structure analyses;
measured S-parameters with effective-property retrieval and its
homogenization regime; measured properties with multiscale derivations;
stress-strain data with material-state models; a design revision of an
optimization candidate with its measured performance, without modifying it.
*Verification:* `LaboratoryIntegration.*`.

### RES-LAB-015 — Evidence summaries

An explanation of a comparison or calibration lists established findings
(with the records they come from), hypotheses (marked as such), missing
information and suggested measurements; it never invents data, changes a
model or declares validation without evidence.
*Verification:* `LaboratoryServices.EvidenceSummaries`.

### RES-LAB-016 — Instruments and acquisition

The experiment framework's instruments, capabilities, acquisition, status
and calibration are the laboratory's: an experiment's runs are its datasets;
acquisition stays off the user-interface thread.
*Verification:* `test_experiments*` (existing), `LaboratoryServices.*`.

### RES-LAB-017 — Services, panel, clients and reports

`LaboratoryService` (studies, imports, datasets, processing, resonance
extraction, comparisons, budgets, calibration jobs, validation, explicit
application, explanations, reports and exports), Python and MCP; the
Laboratory panel (studies, data with import reports and plots, comparisons
with overlays and residuals, calibration with estimates, intervals,
correlations and identifiability, reports).
*Verification:* `LaboratoryServices.*`, `python/tests/test_laboratory_api.py`, `LaboratoryPanelTest.*`.

### RES-LAB-018 — Benchmarks with known ground truth

Synthetic benchmarks (labelled synthetic) for resonator identification,
frequency-response alignment, parameter recovery and identifiability,
spatial comparison, thermal comparison through the coupled engine, an
experimental energy balance with a missing pathway, invalid datasets, and
calibration against one dataset validated against another.
*Verification:* `LaboratoryExamples.*`, `docs/experiments/LABORATORY_VALIDATION.md`.

### RES-LAB-019 — Measurements in every physical domain

The laboratory compares and calibrates measurements of acoustic response,
mechanical vibration, electrical output, temperature, thermal gradients,
magnetic response and optical response:

- **Quantities.** The vocabulary names current, charge, energy, magnetic flux
  density, temperature gradient, heat flux and irradiance, and each quantity's
  domain. A W/m² column is an irradiance only when named so.
- **Sweeps.** Values over a swept quantity (voltage, load, temperature, depth,
  frequency) are imported with the axis's quantity and SI unit. A
  non-increasing axis is refused, not sorted.
- **Sweep comparisons.** These compare on the overlap of the axes.
- **Models.** At least one model per domain, from the existing solvers:
  - the Helmholtz gain;
  - the lumped resonator;
  - the magnetostrictive harvester;
  - the thermoelectric generator;
  - the photovoltaic I–V curve;
  - layered conduction;
  - the coupled engine.

  Each exposes only physical parameters.
- **Quantity checks.** A model that states its quantity and axis is refused
  against a dataset of another dimension or axis, in comparisons,
  calibrations and validations.

Originals stay read-only (RES-LAB-004), validation needs independent data
(RES-LAB-010), and synthetic data stays labelled (RES-LAB-018).
*Verification:* `LaboratoryDomains.*` (each model against its solver or a
closed form, sweep imports, the refusals); `LaboratoryExamples.ThermoelectricBenchAcrossDomains`
(calibration from a load sweep, validation on a repeat, the refusal of a mismatched
quantity, the sweep comparison of a temperature profile); `LaboratoryPanelTest.ASweepIsComparedOverItsSweptQuantity`;
`python/tests/test_laboratory_api.py`; `docs/experiments/MEASUREMENT_DOMAINS.md`.

### RES-LAB-020 — Energy balances across domains

A measured term may name its domain (acoustic, mechanical, electrical, thermal,
magnetic, optical, chemical); an unknown domain is refused. The energy-balance
result carries a cross-domain report:

- **Domain totals.** The terms grouped by domain, with standard uncertainties.
- **Fractions of the input.** The fraction of the input leaving as each
  domain's output, with its uncertainty, marked as a conversion or a
  transmission.
- **Notes.** Terms sharing a dataset (correlated); terms naming no dataset;
  datasets the project does not hold.
- **Closure.** The accounting module's own verdict on the same ledger, never
  a second one.
- **Synthetic data.** The terms from synthetic datasets are listed first.

The report is returned as data and as Markdown.
*Verification:* `LaboratoryDomains.TheCrossDomainReportGroupsTermsByDomain`, `LaboratoryExamples.ThermoelectricBenchAcrossDomains`,
`python/tests/test_laboratory_api.py`.

### RES-LAB-021 — Demonstration L: From Experiment to Model

Demo Studio's demonstration `demo-l-experiment-to-model` walks the laboratory
workflow on the example `examples/laboratory/c-thermal-slab.resonant`, with
the laboratory's own operations through the Laboratory panel, in ten steps:

1. **Import a measurement file.** One file of the study, for one role, by the
   panel; the file and its SHA-256 are recorded in the run manifest.
2. **Its import report.** The file, format, kind, rows, columns, provenance,
   metadata, unit conversions, digest and every issue with its row and column.
3. **The measured data.** The dataset plotted with its stated standard
   uncertainty (a band of twice it) and its metadata.
4. **A physical model.** The measurement against the study's model with its
   nominal parameters: overlay, residual and verdict.
5. **Calibration.** The physical parameters the model supports, estimated as a
   job; the estimate kept as a calibration record.
6. **Identifiability.** For each estimate its relative standard error,
   interval and class, the singular values, condition number and correlations;
   and a calibration that frees parameters the data cannot separate, which
   names the combination the data determine and is not kept.
7. **Independent validation.** A second file imported in the role validation
   and the kept calibration validated on it (never on its own data).
8. **Residuals.** The independent data against the calibrated model, with the
   residual and its band of twice the measurement's standard uncertainty.
9. **A new material revision.** The kept calibration applied: a new material
   with fitted properties naming the calibration, beside the original.
10. **The original record.** Checked, never changed: the kept original files
    still hold the bytes their import reports name and are read-only, the
    stored datasets equal a fresh reading of those bytes, the original material
    keeps its values, and the study's report lists every record and the
    revision. The report goes into the run folder with its SHA-256.

Rules:
- Every dataset of the example is synthetic (generated with stated parameters
  and noise); every caption of a step that uses it says so and that it is not
  a measurement; the narration states no number.
- A step fails when its operation fails: an import that is not accepted, a
  comparison or calibration that does not run, a validation of no independent
  data, an application refused, or a check of the original record that fails.
- The demonstration's operations are `run` steps with `what: laboratory.*`;
  `show` with `panel: laboratory` chooses the tab and dataset (calculating
  nothing).
*Verification:* `ExperimentToModelDemo.*`, `LaboratoryIntegration.TheOriginalRecordIsCheckedWithoutChangingIt`,
`LaboratoryPanelTest.*`, `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`,
`DemoNarration.EveryBundledDemonstrationIsNarratedHonestly`; `docs/demos/EXPERIMENT_TO_MODEL_DEMO.md`.
