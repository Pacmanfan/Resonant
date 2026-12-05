# Demonstration L - From Experiment to Model: presenter notes

*How a measurement becomes a calibrated, validated model, without losing what was measured.*

Everything on screen is done by the Laboratory panel in this run, on the example
`examples/laboratory/c-thermal-slab.resonant`. **The two data files are
synthetic**: they were generated with the coupled thermal model, a conductivity
of 0.50 W/(m K) and stated noise. They are not measurements, and every caption
says so. They verify the method, not the material. The narration states no
numbers: read them from the panel.

| Step | Show | Say |
|---|---|---|
| 1. Import | The heating run's file imported for calibration; the Data tab | The file's header says it is synthetic, and the import keeps that label. |
| 2. Import report | The report: file, SHA-256, rows, columns, provenance, metadata, the conversion to SI, the issues | Nothing is dropped silently: every issue has its row and column. |
| 3. The data | The temperature history with the grey band of twice its stated uncertainty | Each reading has its own uncertainty; the band shows it. |
| 4. A physical model | The Compare tab: the coupled engine with the handbook conductivity, the overlay and the residual | Inconsistent: the residual leaves the band. The hypothesis was right to doubt the handbook value. |
| 5. Calibration | The Calibrate tab: the model's physical parameters; the conductivity estimated and kept | Only physical parameters, with physical bounds; no correction factor. |
| 6. Identifiability | The estimate table and text: relative errors, singular values, correlations; then the three-parameter fit | A heating run fixes density times specific heat, not each one: two are not identifiable, and that fit is not kept. |
| 7. Validation | The second run imported in the role validation; the validation's numbers | Data the calibration never saw. Validated inside the range the data cover, and nowhere else. |
| 8. Residuals | The Compare tab: the second run against the calibrated model, the residual with its band | The nominal model's residual drifted out of the band; the calibrated one scatters about zero, all but a few points inside it, as noise should. |
| 9. New material revision | The new material with the fitted conductivity, its uncertainty and source, beside the original | Applying is explicit, and makes a new revision; the original material is untouched. |
| 10. The original record | The Report tab: every check marked; then the study's report | Checked, never repaired: the original bytes, read-only, the stored data equal to them, the original material. |

Things to point out:
- The study's hypothesis says the handbook conductivity underestimates this
  batch. The data were generated with 0.50 W/(m K) against the handbook 0.40,
  and the calibration recovers it. The profile checks that within 3 %.
- The three-parameter fit is the identifiability lesson. The conductivity is
  still identified, with a larger error. Density and specific heat are
  correlated at -1 and have huge errors. The laboratory refuses to apply a
  calibration whose status is "not identifiable".
- The new revision is not assigned to the sheet in the scene. Doing that is a
  separate, explicit change.

Run it unattended: `resonant --run-demo demo-l-experiment-to-model` (add
`--demo-output <folder>`, and `--demo-video` to record it).
