# G. Experimental correlation: presenter notes

This demonstration shows data import and comparison. It does not start acquisitions: outputs are only ever started by an operator who authorizes them in the Experiments panel.

## Steps

1. **Open the RF experiments example (a copy in the run folder)** (`open-project`)
2. **The Experiments panel** (`workspace`)
3. **Add the antenna whose model the measurement is compared with** (`project-action`)
4. **Import the reflection data (synthetic example file)** (`experiment-data`): Say it plainly: this file is synthetic example data, labelled as such in its header.
5. **The imported S11 is stored as a measurement record of the experiment.** (`pause`)
6. **Compare it with the simulated reflection of the dipole** (`experiment-data`)
7. **The metrics show how far the model is from the data, frequency by frequency.** (`pause`)
8. **Open the laboratory's dielectric reflection example (a copy in the run folder)** (`open-project`): two synthetic runs of a 5 mm sheet on a metal plate.
9. **The Laboratory panel** (`workspace`)
10. **The study: a dielectric sheet on a metal plate** (`show`): its hypothesis is that the data sheet's permittivity (4.0) and loss tangent (0.01) describe the sheet.
11. **Import the first run for the calibration: the network analyser's Touchstone file, with its report** (`run`, `laboratory.import`): `d-s11.s1p`, Touchstone 1.1 in GHz, dB and angle. Point at the report: the format, the reference impedance (50 ohm), the stated uncertainty and the provenance, synthetic.
12. **Compare the S11 with the layered model at the data sheet's values** (`run`, `laboratory.compare`, nominal): inconsistent - about 28 % of the points lie within the combined uncertainty, and the predicted dip is too shallow.
13. **Compare the S11 with the layered model at the parameters the synthetic data were generated with** (`run`, `laboratory.compare`, stated: permittivity 4.2, loss tangent 0.02): consistent, about 99.5 % within. Say plainly that this is possible only because the data are synthetic: it checks the method, not a material.
14. **Calibrate the sheet's permittivity and loss tangent on the first run** (`run`, `laboratory.calibrate`): both identified, near 4.21 and 0.0199.
15. **Import the repeat run for the validation** (`run`, `laboratory.import`): a CSV file - two formats feed one study.
16. **Validate the calibration on the repeat run, never on its own data** (`run`, `laboratory.validate`): validated within uncertainty.
17. **Calibrate on one run, validate on another: never on the same data.** (`pause`)

## The story

- **problem**: Check a design against measurements: how far is the model from what the instrument recorded?
- **configure**: An RF experiment, an antenna in the scene to compare with, and a measurement file to import.
- **calculate**: The antenna's simulated input reflection over the measured frequencies and the difference to the measured S11.
- **meaning**: Where the curves agree the model explains the measurement; the error metrics say by how much they differ.
- **inspect**: The measurement in the Experiments panel and the comparison's metrics (in the run manifest and the panel's report).
- **value**: Measured and simulated data are compared in one project, with the data's origin recorded.
- **assumptions**: The imported file is SYNTHETIC example data generated from a series RLC model, not a measurement; the dipole is the analytical model.
