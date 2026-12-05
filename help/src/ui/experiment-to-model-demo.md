---
id: ui.experiment-to-model-demo
title: Demonstration L: From Experiment to Model
category: User Interface Reference
order: 131
status: available
summary: The experimental laboratory's workflow in ten steps on a heated polymer sheet - a file imported with its report, the data with their uncertainty, a comparison with the coupled thermal model, a calibration, its identifiability, validation on an independent run, the residuals, a new material revision and the original record checked. The data files are synthetic examples.
keywords: [demonstration, laboratory, Demo Studio, import report, calibration, identifiability, validation, residuals, material revision, synthetic data, provenance]
related: [exp.laboratory, ui.demo-studio]
---

**Demo Studio > L. From Experiment to Model** runs the demonstration on the
example `examples/laboratory/c-thermal-slab.resonant`. From the command line,
run `resonant --run-demo demo-l-experiment-to-model`; add `--demo-video` to
record it.

**The data files are synthetic.** They were generated with the coupled thermal
model and stated noise, and their headers say so. Every caption that uses them
says "synthetic example data, not a measurement". They verify the method, not
the material. A measured file goes through the same steps.

Every operation is the Laboratory panel's own. The narration states no number:
read the numbers from the panel.

The steps:
1. **Import a measurement file:** the heating run, for calibration.
2. **Its import report:** the file and its SHA-256, the rows and columns, the
   provenance, the conversion to SI units and every issue.
3. **The measured data:** the temperature history, with grey lines twice each
   reading's stated uncertainty either side.
4. **A physical model:** the coupled engine with the handbook conductivity; the
   overlay, the residual and the verdict.
5. **Calibration:** the conductivity estimated with its interval and kept.
6. **Identifiability:** the relative errors, singular values and correlations;
   with density and specific heat freed too, those two are not identifiable,
   and that fit is not kept.
7. **Validation:** a second run, never seen by the calibration, imported and
   used to validate it.
8. **Residuals:** the second run against the calibrated model: all but a few
   points inside the band, as noise of that size should be.
9. **A new material revision:** the fitted conductivity in a new material,
   beside the unchanged original.
10. **The original record:** checked without changing anything; then the
    study's report.

Step 10 checks four things:
- the kept original files still hold their bytes and are read-only;
- the stored data equal a fresh reading of those bytes;
- the original material keeps its values;
- the new revision names its calibration.

The **Check the original record** button of the panel's Report tab does the
same for any study.

The run folder holds the run's manifest, the screenshots and the study's
report. The manifest lists both data files with their SHA-256.
