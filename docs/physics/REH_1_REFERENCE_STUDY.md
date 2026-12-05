# REH-1: Resonant Acoustic Energy Harvester - Baseline and Optimization Study

**Status:** current (REQ-CHAT-20261128-121, RES-REH-043..045). **Code:**
`src/core/coupling/HarvesterStudy.{h,cpp}`. **Tests:**
`tests/core/test_harvester_study.cpp`. **Run it:** the operation
`reference-study` of `EnergyHarvesterService` (automation, Python, MCP), or
Demo O's last scene, which writes the report into the run folder.

The study is a calculation of an **illustrative design**: REH-1's constants
are handbook values and its incident wave is stated, not measured. **Nothing
here is an experimental observation.** REH-1 is **unvalidated against
experiment**; part 11 says what measurement would change that.

## What it does

| Part | Calculated by |
|---|---|
| 1-4: the environment, the resonator, the transducer, the load | `describeHarvester`: what follows from the definition, every value with its basis |
| 5: the ledger and the diagnostics | `solveHarvesterHarmonic` at the power resonance, `harvesterLedger`, `harvesterDiagnostics` |
| 6: the sweep | `harvesterFrequencyResponse` |
| 7: material architecture | `compareHarvesterDesigns`: the brass substrate against a graded aluminium-to-brass one (20 sublayers, Hill) and a brass octet-truss lattice at 30 % |
| 8: engineered propagation | `compareHarvesterDesigns`: the cantilever flush in the wall, closing a quarter-wave channel, behind a resonator duct of three cells, and REH-1 |
| 9: optimization | the template `harvester.load-and-tuning` with three more variables: the neck's radius, the beam's length and the transducer's thickness, each within half to one and a half times its value. Nelder-Mead in the optimization engine; the optimum verified by a direct load sweep and placed against the validity limit |
| 10: sensitivity and uncertainty | the engine's local sensitivities at the baseline and at the optimum; `assessRobustness` over Latin-hypercube samples of the damping ratio (+/- 50 %, assumed) and PZT-5A's modulus (+/- 10 %) |
| 11: the measurement | the laboratory model `acoustic.energy-harvester`, six sensors and their outputs, a stepped sine over the peaks, the parameters to calibrate, the data roles |
| 12: the report | markdown or HTML, with CSV and JSON exports naming the device revision and the run |

## A run with the default options

These numbers were calculated by run `reh-study-af59abcb975ed7a0` (the
default options, REH-1 revision 1). The same inputs give the same numbers.

- **Environment.**
  - Incident wave: 2 Pa rms (100 dB) at 224 Hz, a plane wave in air at
    20 C, 9.68 mW/m^2.
  - Available power of the compact aperture: 3.62 mW.
- **Sweep.** Power peaks at 212.1 and 239.3 Hz, the coupled modes at 210.3
  and 238.8 Hz (shorted). The largest load power is 0.140 mW at 212.1 Hz.
- **Ledger at 212.1 Hz.**
  - The work at the aperture is 0.554 mW: re-radiated 0.019 mW, the neck's
    viscous loss 0.281 mW, into the cantilever 0.254 mW (structural damping
    0.114 mW, to the load 0.140 mW).
  - Capture 6.3 %, conversion 55 %, overall 3.5 % of the available power.
  - The residual is 2e-16 of the input.
- **Material architecture.**
  - The graded substrate: 0.108 mW at 215.1 Hz (lighter, less stiff).
  - The 30 % lattice: 0.28 uW at 227.4 Hz. Its substrate is far more
    compliant than the ceramic (the lattice family's stiffness law): the
    coupling factor falls to 0.027 and the conversion factor to 0.043.
- **Engineered propagation.**
  - The bare face: 7.8 uW at 226.8 Hz.
  - The resonator duct: 16 uW.
  - The quarter-wave channel: 1.20 mW at 206.9 Hz, 8.6 times REH-1. Most of
    that is collection (x 3.85) and coupling (x 2.11), and its useful band is
    narrower (3.7 Hz against 10.3 Hz).
- **Optimization.**
  - 80 candidates (67 feasible, 13 rejected by the validity constraint):
    0.258 mW at 223.7 Hz, x 1.85 over the baseline.
  - The neck widens to 5.3 mm (less viscous loss, collection x 1.77), the
    cavity lengthens to 0.122 m, the beam shortens to 28.6 mm.
  - The direct load sweep finds 34.3 kOhm for the same power within 0.1 %;
    the engine found 35.8 kOhm, on a flat optimum.
  - The cavity ends at the lumped model's validity limit (k max(2R, L) = 0.5):
    a longer cavity is outside the model, not a worse design.
- **Sensitivity and uncertainty.**
  - At the baseline the neck's radius and the transducer's thickness have
    reliable derivatives. At the optimum the first derivatives nearly vanish,
    and the engine marks them unreliable.
  - Over 16 samples of the tolerances the optimum's power is 0.261 +/- 0.032
    mW (0.218 to 0.316 mW).

## Limitations

The limitations are those of the models it runs:
- the incident wave is prescribed;
- the Helmholtz collector is lumped;
- the cantilever has one bending mode;
- piezoelectricity is linear;
- the structures are plane-wave channels;
- the architected layers are homogenized;
- the optimization and the robustness use the same reduced-order model.

No thermal, nonlinear or fatigue behaviour is modelled. The study is a
reference for the application's own consistency and for planning a
measurement, not a prediction of a built device.
