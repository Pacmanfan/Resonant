---
id: exp.laboratory
title: The Laboratory: Measurements Against Models
category: Experiments and Hardware
order: 90
status: available
summary: Import measurements with a report of every problem, compare them with a model's prediction weighing their uncertainty, calibrate a model's physical parameters - and find out whether the data can determine them - then test the result on other data.
keywords: [laboratory, measurement, import, CSV, Touchstone, S-parameters, calibration, parameter estimation, identifiability, validation, uncertainty, error budget, comparison, ring-down, resonance]
related: [exp.correlation, exp.calibration, exp.uncertainty, concepts.accounting]
---

A simulation is a prediction, and a measurement is an observation. The
**Laboratory** (**Panels > Laboratory**) keeps them apart and puts them side by
side. Open a project in `examples/laboratory` and save it first: imported data is
kept next to the project file.

![The Laboratory panel after a calibration of a heated sheet's conductivity on a synthetic heating run: the estimate, its interval and its identifiability](../images/screenshots/laboratory-calibration.png)

## A study

A **study** is a short record of the experiment. It names:

- the objective and the hypothesis;
- the specimen;
- the models it is compared with, each at the revision it was linked;
- what was measured differently from the drawing (an actual length, a
  material batch);
- its datasets, each with a role: calibration, validation and so on.

**Import study files** reads the study's files. The Data tab shows the latest
import report: the file and its SHA-256, the rows and columns read, the
provenance, the metadata, the conversion of each column to SI units and the
number of issues. A dataset with stated uncertainties is plotted with grey
lines twice its standard uncertainty either side. Every problem is listed with
its row and column, for example:

- a missing unit;
- a declared quantity that is not a quantity (write `s-parameter` or
  `ScatteringParameter`, for example, in any letter case);
- a malformed row;
- a NaN value;
- a time that goes backwards.

Nothing is dropped silently. The original file is kept unchanged.

A network analyser's **Touchstone** file (`.s1p`, `.s2p`, ...) is imported
too, in any frequency unit and number format (RI, MA, DB). Each S-parameter
becomes a dataset of its own. The report states the file's reference impedance:
the S-parameters are normalized to it. Put `! provenance: measured` (or
`synthetic`), `! instrument:` and `! uncertainty:` comment lines at the top of
the file, because a Touchstone file has no place for them otherwise.

## Compare, calibrate, validate

- **Compare** puts the measurement and the model's prediction on one plot, with
  the residual below. The verdict weighs both uncertainties: *consistent*,
  *inconsistent*, or *not assessable* when the measurement states no
  uncertainty.
- **Calibrate** estimates the parameters you tick. These are physical
  parameters such as a mass, a stiffness, a conductivity or a yield stress,
  never a fudge factor. You get each estimate with a 95 % interval and whether
  the data actually determine it. *Not identifiable* means other values explain
  the measurement just as well.
- **Keep** saves the calibration in the project. **Validate** tests it against
  the study's *other* data. Testing on the data it was fitted to is refused.
- **Sweep** compares values over a swept quantity, such as a cell's current
  over its voltage, a generator's voltage over its load, or temperatures over
  depth. The plot's axis is that quantity. Models exist for:
  - acoustic resonators;
  - vibration;
  - thermoelectric, magnetostrictive and photovoltaic devices;
  - layered conduction;
  - the coupled engine.

  A model is never fitted to a quantity it does not predict.
- **Apply…** creates a new material, or a new material-state study, with the
  fitted values. The original is never changed, and you can undo it.

## Read the evidence

**Generate report** writes the study up:

- its configuration;
- its datasets;
- its comparisons, calibrations and validations;
- its limitations.

An **energy balance** can name each term's domain (mechanical, electrical,
thermal, magnetic, optical and so on). Its report then shows the energy by
domain and the share of the input converted into each output. Terms taken from
synthetic data are listed first.

**Explain the latest record** lists what the records establish, possible causes
(clearly marked as hypotheses), what is missing and what to measure next. It
changes nothing.

**Check the original record** checks, without changing anything, that the
study's original record is intact:
- each kept original file still holds the bytes its import report names, and is
  read-only;
- each stored dataset equals a fresh reading of those bytes;
- each calibration's starting values are still the project's;
- each applied calibration made a new revision that names it.

Demonstration L walks this whole workflow step by step: see
[Demonstration L: From Experiment to Model](../ui/experiment-to-model-demo.md).

## Limits

- **Formats:** CSV, TSV, JSON, WAV and Touchstone. NetCDF, TDMS and images are
  not imported. Touchstone files with Y, Z or noise parameters are refused, not
  converted.
- **Statistics:** fits are weighted least squares with optional Gaussian
  priors. There is no Bayesian sampling.
- **Instruments:** instruments and acquisition stay in the Experiments
  workspace.
- **Synthetic examples:** the example data are synthetic and say so. They show
  the method, not physical evidence.
