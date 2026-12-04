# ADR-000299: Demonstration L - the laboratory's own operations through its panel, synthetic data labelled, the original record checked

**Status:** ACCEPTED
**Date:** 2026-12-03
**Requirements:** `docs/requirements/laboratory.md` RES-LAB-021
**Request:** REQ-CHAT-20261128-051 (Prompt 29, step 19: Demonstration L, From Experiment to Model)
**Builds on:**
- ADR-000227 (the experimental laboratory);
- ADR-000296 (Demo Studio: other tracks add demonstrations through the
  documented action interface);
- ADR-000276 (Demo O: a workspace's operations as `run` steps, its views as
  `show` steps).

## Context

The request asks for the experimental workflow in ten steps: import a
measurement file, show its import report, visualize the data, compare with a
physical model, calibrate the supported parameters, show their
identifiability, validate on independent measurements, show the residuals,
apply the calibration as a new material revision and preserve the original
record. It asks for the laboratory's actual capabilities and data, and for
synthetic examples to be named as such.

The laboratory (RES-LAB-001..020) already does each operation: imports with a
report, transient comparisons with the coupled engine, Levenberg-Marquardt
calibration with identifiability, validation refused on the calibration's own
data, and application as a calibrated material copy. Three things were
missing:
- Demo Studio steps for the laboratory;
- a panel that shows one import's full report, the uncertainty of the data,
  the identifiability beyond a label, and a validation's numbers;
- a check that the original record is still intact after the workflow.

The repository holds no physical measurement. Every laboratory dataset in
`examples/laboratory/data` is synthetic, generated with stated parameters and
noise, and labelled so in its header.

## Decision

1. **The thermal sheet study.** The demonstration runs on
   `examples/laboratory/c-thermal-slab.resonant`. Its two heating runs are the
   calibration and the independent validation data. Its model is the coupled
   engine's time-stepped conduction, and its parameters are material
   properties. A calibration of that model is the one the laboratory applies
   as a new material revision.
2. **Operations as `run` steps, views as `show` steps.** `run` with `what`:
   - `laboratory.import`;
   - `laboratory.compare`;
   - `laboratory.calibrate` (a job, awaited with the controller's own signal);
   - `laboratory.validate`;
   - `laboratory.apply`;
   - `laboratory.preserve` (the check of the original record, and the study's
     report into the run folder).

   Each operates the Laboratory panel, and a refused or failed operation fails
   its step. `show` with `panel: laboratory` chooses a tab and a dataset and
   calculates nothing. The imported files are recorded in the run manifest
   with their SHA-256.
3. **Identifiability shown, not only labelled.** The panel lists:
   - each estimate's relative standard error and class;
   - the singular values, the condition number and the correlations;
   - the estimator's notes naming the combinations the data determine.

   The demonstration also calibrates density and specific heat together with
   the conductivity. A heating run determines only their product, and the
   panel says so. That calibration is not kept, so it can never be applied.
4. **The original record is checked by the core, never repaired.**
   `coupling::checkOriginalRecord` checks four things:
   - each kept source file still has the bytes its import report names, and
     is read-only;
   - each stored dataset equals a fresh reading of those bytes;
   - each calibration's starting values are still the project's;
   - each application made a new revision that names its calibration.

   It changes nothing. A failure fails the step. The study's report now also
   lists where each calibration was applied.
5. **Synthetic, said everywhere.** Every caption of a step that uses the data
   has the provenance `synthetic`. It says that the data are not a
   measurement. No caption or narration holds a number: the numbers are the
   panel's.

## Consequences

- The demonstration shows the laboratory's real operations. The panel's new
  displays are available to every study.
- The data are synthetic because no physical measurement exists in the
  repository. With a measured file the same steps apply unchanged, by adding
  the file to a study.
- The material revision is the laboratory's calibrated copy of the material.
  The scene keeps the original material. Assigning the revision to objects is
  a separate, explicit change, and the demonstration does not make it.
