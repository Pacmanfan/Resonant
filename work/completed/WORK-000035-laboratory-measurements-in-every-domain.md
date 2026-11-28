# WORK-000035: Laboratory measurements in every domain and energy by domain

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vii-experimental-laborato-req-chat-20261128-009.md
**Requirements:** RES-LAB-019, RES-LAB-020
**Decision:** ADR-000238
**Evidence:** VER-000037
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261128T175758-324331 20261128T180452-376973 20261128T180738-401373

## Scope

Prompt 27, Part VII:
- extend the laboratory's comparisons and calibration to acoustic,
  mechanical, electrical, temperature, thermal-gradient, magnetic and optical
  measurements;
- keep originals read-only, validation on independent data, and synthetic
  data labelled;
- add cross-domain experimental energy-balance reports.

## Implementation

- `src/core/experiments/ExperimentTypes.{h,cpp}`: the quantities current,
  charge, energy, magnetic flux density, temperature gradient, heat flux and
  irradiance; `measurementDomain()`.
- `src/core/experiments/MeasurementRecord.{h,cpp}`: the `Sweep` kind.
- `src/core/laboratory/LabImport.cpp`:
  - sweeps over any quantity, with the axis's quantity and SI unit in
    `acquisition.axis`;
  - a non-increasing axis refused;
  - plain amplitudes over frequency read as a sweep;
  - the new quantities inferred from units and names (W/m² is a heat flux
    unless named irradiance).
- `src/core/coupling/LaboratoryModels.{h,cpp}`: the models
  - `acoustic.helmholtz-gain`;
  - `magnetic.magnetostrictive-harvester`;
  - `electrical.thermoelectric-generator`;
  - `optical.photovoltaic-iv`;
  - `thermal.layered-conduction`.

  `Prediction` gains `axisQuantity`, `axisUnit` and `statesQuantity`.
- `src/core/coupling/LaboratoryStudies.{h,cpp}`:
  - the `sweep` comparison kind;
  - `checkPrediction` (dimension and axis) in sweep comparisons, at a
    calibration's start, and in validations.
- `src/core/laboratory/ExperimentalEnergy.{h,cpp}`:
  - `MeasuredTerm::domain`, validated;
  - `energyDomains()`;
  - `crossDomainReport` (domain totals, fractions of the input, correlated
    and untraceable terms, the accounting closure, synthetic terms) with
    Markdown.
- `src/core/services/LaboratoryServices.cpp`: `energyBalance` returns
  `crossDomain`, with the named datasets' provenance read from the project.
- `src/app/LaboratoryPanel.{h,cpp}`, `src/app/PlotWidget.h`: the Sweep kind,
  the overlay drawn over the swept quantity, and test accessors.
- `examples/laboratory/h-thermoelectric-bench.resonant` with three synthetic
  data files, generated from closed forms stated in the headers:
  - a load sweep and a repeat: V = Voc R / (R + R_int);
  - a temperature profile: Fourier conduction through three layers.

## Tests

- `tests/core/test_laboratory_domains.cpp` (new, 7 tests):
  - the quantities and domains, and a model per domain;
  - Helmholtz and the magnetostrictive harvester against their solvers;
  - the thermoelectric generator against the closed form, to 1e-9;
  - the photovoltaic I–V against `cellCurrent`;
  - layered conduction (contact jumps, gradients, both boundary forms,
    refusals);
  - sweep imports (I–V in mA, depth in mm with degC, amplitudes over
    frequency, heat flux against irradiance, a decreasing axis refused);
  - the cross-domain report.
- `tests/core/test_laboratory_examples.cpp`:
  - example h loads;
  - `ThermoelectricBenchAcrossDomains`:
    - calibration from the load sweep, the generator's values within three
      standard errors. An independent Python least-squares fit of the same
      file gives seebeckP 2.081e-4 ± 0.009e-4 against 2.1e-4, a 2.2 standard
      error deviation from this noise realization;
    - validation on the calibration data refused, and passed on the repeat;
    - a current model refused against the voltage data;
    - the temperature profile consistent with layered conduction, and the
      gradient output refused;
    - energy by domain, with the synthetic term named and an unknown
      dataset noted.
- `tests/core/test_laboratory_energy.cpp`: the existing terms name their
  domains.
- `tests/core/test_laboratory_services.cpp`: 13 models.
- `tests/app/test_laboratory_panel.cpp`: `ASweepIsComparedOverItsSweptQuantity`.
- `python/tests/test_laboratory_api.py`: `test_the_other_domains_and_the_cross_domain_report`.

## Regression impact and documentation

- **Regression impact.**
  - The existing models do not state their quantity, so their comparisons
    and calibrations are unchanged.
  - A file whose first column is neither time, frequency nor x, y, z used to
    be refused. It is now a sweep when its unit names a quantity.
  - A frequency column followed by plain amplitudes is now a sweep instead of
    a refusal.
- **Documentation.**
  - ADR-000238;
  - `docs/requirements/laboratory.md` RES-LAB-019, -020;
  - `docs/experiments/MEASUREMENT_DOMAINS.md` (new), `DATA_IMPORT.md`,
    `MODEL_CALIBRATION.md`, `LABORATORY_ARCHITECTURE.md`, and the
    experiments README;
  - the help page;
  - the examples' READMEs;
  - `IMPLEMENTATION_STATUS.md`;
  - the gap analysis (section 5b);
  - `docs/README.md`, `requirements.txt`, `decisions.txt` and `DECISIONS.md`.

## Traceability

REQ-CHAT-20261128-009 -> RES-LAB-019, RES-LAB-020 -> WORK-000035 -> evidence (pending)

## Transitions

- 2026-11-28T22:55:19.688045+00:00 created in active by agent-dev-20261126151713-76f632
- 2026-11-28T23:12:47.546926+00:00 active -> completed by agent-dev-20261126151713-76f632
