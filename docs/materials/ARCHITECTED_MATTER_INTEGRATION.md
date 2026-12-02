# Architected Matter: Integration

**Status:** current (REQ-CHAT-20261127-001, RES-FAM-008, -013, -014, -018, ADR-000228).

## Multiscale (scale-to-scale transfer)

A region's composition can be resolved in three ways:
- through its stated method (`matter/Mixing`);
- by pointing its microstructure at a multiscale representation, whose
  derivations and lineage give the property (RES-MSC);
- by stating a value on the region, with its provenance (measured on the
  batch, computed, homogenized).

Every effective value carries its method, the rigorous bounds and its validity.
Maxwell Garnett beyond a 0.3 inclusion fraction and Gibson–Ashby above a 0.3
relative density are computed but not valid, and the analyses refuse them.
Units are SI throughout. Orientations are stated in the stack's frame, so a
rotated anisotropic set is transformed before use: the through-thickness
conductivity is `R diag(k) R^T`, and the ply angles are those of lamination
theory.

## The coupled engine

`coupling::stackToPhysicalSystem` turns a stack into a layered-slab physical
system:
- one region per layer, bound to the stack's object, on the region's library
  material (or the matrix of its composition);
- graded layers as sublayers;
- every value that is not the library's as a constant law, carrying its
  provenance (`homogenized` for compositions) and its source;
- thermal contact resistances on the thermal participant's interfaces.

The default domain is a thermal one with convective faces (h = 10 W/(m² K)),
stated in the notes. The engine runs the result like any other system.

The capability `coupled-engine` refuses:
- interfaces without a thermal model;
- electrical interface models under an electromagnetic domain;
- patterns;
- domains other than thermal and electromagnetic.

`MatterService.CreatePhysicalSystemFromStack` adds the system to the project in
one undo step.

## Inverse design

The optimizer's adapter `matter` (`coupling/MatterAdapter`) takes:

| Variable | Binding |
|---|---|
| layer thickness | `matter/layer/<stack>/<i>/thickness` |
| in-plane angle (anisotropic layers) | `matter/layer/<stack>/<i>/angle` |
| electrode coverage | `matter/layer/<stack>/<i>/coverage` |
| material of a region (categorical, among stated choices) | `matter/region/<id>/material` |
| interface parameter | `matter/interface/<id>/<model>/<key>` |

Its quantities are the configured analyses' metrics (`<analysis>.<metric>`), plus
`manufacturing.violations` and `manufacturing.feasible`. With `"manufacturing":
"reject"`, an architecture that violates its constraints is an invalid design.
With `"constrain"` (the default) it is a constraint quantity. Every evaluation
warns that an optimized architecture is a prediction, not a validated design.

The example `g-thickness-tradeoff` sets harvested power against the bending
stiffness the load-bearing function needs. These two objectives conflict. Power
against mass does not: at a fixed base acceleration and tip mass, a lighter,
softer beam harvests more. NSGA-II returns a Pareto set without collapsing it
into one score (`MatterOptimization.CompetingObjectivesGiveAParetoSet`).

## The laboratory

- An architecture is a laboratory model link of kind `matter-architecture`, at
  its revision.
- The laboratory model `matter.stack-metric` predicts a stack analysis's metric
  for each value of an axis option (a heat flux, a frequency). Its parameters
  are the layer thicknesses, the interface parameters and the values stated on
  regions. Measurements therefore calibrate them by the laboratory's rules,
  validated on independent data.
- Manufacturing records list the measured datasets of what was made.

## Characterization in the laboratory (REQ-CHAT-20261128-108)

The laboratory is where an architecture is measured (RES-FAM-052). Imports
keep the original file, comparisons give overlaid series, residuals and
uncertainty ranges, and units are checked: all of that is the laboratory's
own and unchanged.

### What each measurement is compared with

| Measurement | Compared with | Status |
|---|---|---|
| stress-strain curve | the initial slope against `matter.cell-property` E1, or `laminate.Ex` | partial: no plateau, densification or failure of a cell |
| force-displacement | `layered-solid.compliance` | partial: linear only |
| dynamic mechanical response | `interface-response.lossFactor` over frequency | partial: the interfaces' share of the damping |
| frequency response | `harvester.tipDisplacement` over frequency; `resonator.lumped` | supported |
| modal frequencies | `modes.f1`, `layered-solid.f1` | supported |
| thermal conductivity | `thermal.effectiveConductivity`; `matter.cell-property` k11..k33 | supported |
| temperature-dependent data | `thermal.layered-conduction`, `thermal.evolution-probe` | partial: properties are read at one state |
| acoustic transmission | `interfaces.minAcousticTransmission` | partial: normal incidence, no frequency dependence |
| acoustic absorption | nothing | not modeled |
| electrical response | `electrical.seriesResistance`, capacitance, leakage | supported |
| piezoelectric response | `harvester.voltage` over frequency | supported |
| microscopy-derived geometry | deviations, then an as-built revision | partial: images are not analyzed |

### The specimen

A study's `specimenRecord` holds the specimen's identifier, the revision it
was made to, process, build orientation, method, instrument, calibration
status, environment, temperature, frequency, loading and uncertainty. The
`characterization` evaluation holds it against the architecture:

- **Revision.** If the model changed after the specimen was made, the
  prediction is of a different material. That is reported.
- **Process.** A process the architecture does not describe was not assessed
  for its constraints or induced state.
- **Calibration.** Agreement with an uncalibrated instrument's data does not
  validate a model.
- **Uncertainty.** Without one, a comparison's verdict is "not assessable".
- **Not stated** is listed, never filled in.

### Measured geometry

Deviations named `feature.<id>.<dimension>` or
`layer.<stack>.<layer>.thickness` give an as-built plan
(`characterization` with `asBuilt`): the measured dimensions with provenance
`measured`, source and uncertainty. Everything not measured stays nominal. A
value in another unit is not converted and not applied. Deriving the revision
accepts it; the nominal architecture stays.

## Calibration and the calibrated revision (REQ-CHAT-20261128-109)

Calibration, identifiability, held-out data and validation are the
laboratory's (RES-LAB-008..010). For an architecture (RES-FAM-053):

| Step | Call | Result |
|---|---|---|
| fit | `Calibrate` with `matter.stack-metric` or `matter.cell-property` | estimates, standard errors, identifiability per parameter |
| keep | `AcceptCalibration` | the calibration record |
| validate | `Validate` with other datasets | a validation record; the calibration's own datasets are refused |
| preview | `characterization` evaluation with `calibration` | what would be revised and what would not |
| apply | `ApplyCalibration` | a derived architecture revision; the source stays |

- **What can be calibrated:** layer thicknesses, interface parameters, values
  stated on regions, a feature's dimensions. A library material's own
  property is calibrated as a material (`thermal.evolution-probe`), not here.
- **Identifiability.** Two contact resistances in series cannot be told apart
  from the total temperature drop. The estimator reports that, and such a
  calibration is not applied. Within a kept calibration, a parameter that is
  not identified keeps the source's value.
- **The revision** holds each applied value with provenance `calibrated`, its
  standard error and the calibration as source. Its history names the
  calibration data and the validation records separately.
- **Calibrated is not validated.** Without an independent validation the
  preview and the result say so.
- **Repeatability** of repeated measurements: mean, sample standard deviation,
  standard uncertainty of the mean (`characterization` with `repeatability`).

## Accounting

Each evaluated stage of a transformation pathway has a ledger checked by the
accounting framework. For the cantilever, the base's work goes into the load
and the damping. For absorption, the incident wave splits into heat and the
reflected and transmitted waves. A chain efficiency is given only when every
stage is modeled, and a stage reporting more output than input is rejected.
