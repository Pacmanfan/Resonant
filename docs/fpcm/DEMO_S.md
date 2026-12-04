# Demo S - A Material That Changes Its Mind

**Status:** available (REQ-CHAT-20261128-162, RES-FPCM-040, ADR-000316). Prompt 36 (second), section 18.
**Sequence:** `demos/sequences/demo-s-material-that-changes-its-mind.json` (28 steps)
**Profile:** `demos/profiles/demo-s-material-that-changes-its-mind.json`
**Presenter notes:** `demos/presenter_notes/demo-s-material-that-changes-its-mind.md`
**Project:** `examples/fpcm/epewl-1.resonant`

A numerical simulation from start to end: a plate whose piezoelectric patches change how it guides a
flexural wave when their circuits change. It runs unattended in Demo Studio and in the Demo Studio test,
and writes the EPEWL-1 study and a workspace report beside its run manifest.

## The stages

| Request item | Steps | What is shown (computed in the run) |
|---|---|---|
| 1. A conventional fixed-property material | fixed, fixed-wave | every patch short-circuited (c^E); the plate's energy density |
| 2. Field-responsive regions | mechanism, mechanism-view | the shunt mechanism, its relation, its kind of change (effective) |
| 3. Electrode layout | electrodes, electrode-view | one cell's top electrode on channel `bias` and its ground |
| 4. Applied electrical control | control | the solved potential and electric field of the cell at 150 V |
| 5. Internal material-state changes | program, state, state-view | the lens configuration saved as a commanded state; each cell's capacitance |
| 6. Constitutive-property changes | property-view | the shunted modulus per cell |
| 7. Elastic-wave propagation | wave-view | the programmed plate's displacement |
| 8. The changed energy distribution | energy-view, scattered-view | the energy density; the field minus the baseline's |
| 9. A second control configuration | study, second, second-wave, second-view | EPEWL-1's shifted axis; its state and energy density |
| 10. Quantitative baseline comparison | study, study-view | the foci's gain over the baseline, the focal shift, the transverse cuts |
| 11. Energy and operating limits | limits, limits-view, validation, validation-view | the cell's supplied and stored energy, the envelope's classes; the shunts' zero holding power (in the study); calibration status |

## Synchronized views

The control field, the material state and the wave field come from one workspace and one run, and each
dataset shown is added to the visualization workspace as a layer, so they are shown in the same viewport
(each in its own frame: the region's or the plate's). Linked side-by-side views are not built (stated).

## Limitations

- Illustrative values; nothing is measured. The demonstration says it is a numerical simulation.
- A weak lens: about 4 % in the flexural wavenumber between short and open patches (`EPEWL_1_REFERENCE_APPLICATION.md`).
- The voltage-driven cell's prestress does not act on the plate's waves in the model (no geometric stiffness).
- Ideal shunts; a capacitor bank's steps, losses and switching energy are not modelled.
