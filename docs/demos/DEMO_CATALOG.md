# Demonstration catalog

**Requirements:** RES-DEMO-009, RES-DEMO-010. Generated from `demos/profiles` and
`demos/sequences` at the time of writing; the profiles are the source.

Every demonstration was run unattended from a clean application state by
`tests/app/test_demo_studio.cpp` (and `resonant --run-demo <id>`): all complete,
with the results listed below calculated by Resonant in the run.

Which capabilities of the application each demonstration shows, with the steps
that show them and how they are checked, is in the coverage report
`DEMONSTRATION_COVERAGE.md` (generated from `demos/coverage.json`).

Every demonstration is narrated and follows `DEMO_STANDARD.md`: it is walked
live step by step, recorded with `--run-demo <id> --demo-video`, and is a stop
of the tour `standard-tour` (`--run-tour standard-tour`).

| Demonstration | Status | Domain | Project | Steps | Minutes |
|---|---|---|---|---|---|
| A. Resonant overview (`demo-a-overview`) | available | cross-domain | `examples/acoustics/c-focused-planar-array.resonant` | 13 | 5 |
| B. Acoustic focusing (`demo-b-acoustic-focusing`) | available | acoustic | `examples/acoustics/b-linear-array.resonant` | 19 | 6 |
| C. Passive acoustic focusing (`demo-c-passive-focusing`) | available | acoustic | `examples/manipulators/a-parabolic-reflector.resonant` | 9 | 5 |
| D. Mechanical resonance (`demo-d-mechanical-resonance`) | available | mechanical | `examples/mechanics/a-vibrating-beam.resonant` | 14 | 6 |
| E. RF antenna engineering (`demo-e-rf-antennas`) | available | electromagnetic | `examples/electromagnetics/a-half-wave-dipole.resonant` | 13 | 6 |
| F. Inverse design (`demo-f-inverse-design`) | available | optimization | `examples/optimization/a-acoustic-focal-array.resonant` | 10 | 7 |
| G. Experimental correlation (`demo-g-experimental-correlation`) | partial | experimental | `examples/experiments/rf_experiments.resonant` | 15 | 5 |
| L. From Experiment to Model (`demo-l-experiment-to-model`) | available | experimental | `examples/laboratory/c-thermal-slab.resonant` | 29 | 5 |
| M. The Energy Ledger (`demo-m-energy-ledger`) | available | cross-domain | `examples/accounting/e-microwave-absorption.resonant` | 26 | 5 |
| H. Python automation (`demo-h-python-automation`) | available | automation | `examples/acoustics/b-linear-array.resonant` | 8 | 5 |
| V. The Living Wave Engine (`demo-v-living-wave-engine`) | available | acoustic | `examples/living_wave_engine/lwe-1.resonant` | 37 | 3 |
| I. The Electric Bell (`demo-i-electric-bell`) | available | cross-domain | `examples/conversion/electric-bell.resonant` | 49 | 4.0 |
| P. The Adaptive Resonator (`demo-p-adaptive-resonator`) | available | mechanical | `examples/adaptive/ars-1.resonant` | 22 | 8 |
| R. Computing With Waves (`demo-r-computing-with-waves`) | available | acoustic | `examples/computing/rapn-1.resonant` | 34 | 9 |
| T. The Programmable Physical Computer (`demo-t-programmable-physical-computer`) | available | acoustic | `examples/computing/programmable-cavities.resonant` | 34 | 8 |
| S. A Material That Changes Its Mind (`demo-s-material-that-changes-its-mind`) | available | mechanical | `examples/fpcm/epewl-1.resonant` | 28 | 7 |
| U. A Cooperative Physical Network (`demo-u-cooperative-physical-network`) | available | acoustic | `examples/distributed/can-1.resonant` | 20 | 6 |
| Q. Matter That Reconfigures (`demo-q-matter-that-reconfigures`) | available | cross-domain | `examples/programmable/pws-1.resonant` | 28 | 7 |
| O. The Resonant Energy Harvester (`demo-o-energy-harvester`) | available | cross-domain | `examples/conversion/energy-harvester.resonant` | 33 | 5.0 |
| J. The Energy-Focusing Metamaterial (`demo-j-energy-focusing-metamaterial`) | available | acoustic | `examples/metamaterials/f-energy-focusing-lens.resonant` | 79 | 8.0 |
| N. The Resonant Pendulum (`demo-n-resonant-pendulum`) | available | mechanical | `examples/mechanics/i-resonant-pendulum.resonant` | 22 | 4.0 |

## A. Resonant overview

A tour of one real project: the scene, the 3D viewport, a calculated field, and where mechanics and electromagnetics live.

- **Problem:** Engineers who shape waves need one place to build a design, calculate what it does and see it.
- **Calculated:** The free-field pressure of the 64 elements on the field plane (analytical superposition of point sources).
- **Assumptions:** Free field (no walls), linear acoustics, ideal point-source elements at 40 kHz in air.
- **Measured in a run:** 64-element field on the focal plane; a saved copy of the project in the run folder.
- **Checked in every run:** the pressure at the target against the coherent sum of the elements' pressures, every element's 1 Pa at 1 m arriving in phase: the sum of A_i / r_i = 607.2 Pa (from the array's geometry), within 1 %
- **Steps:** open → layout → camera → select → explain-scene → field → decibels → view-field → explain-field → mechanics → em → save → help

## B. Acoustic focusing

A 16-element linear array, first with all elements in phase, then focused by phase on a target: the same hardware, a different field.

- **Problem:** Concentrate ultrasound at a chosen point (haptics, levitation, sensing) with a fixed array.
- **Calculated:** The element phases that make the waves arrive in phase at the target, and the pressure field before and after.
- **Assumptions:** Free field, omnidirectional point-source elements, phase control at one frequency (40 kHz).
- **Measured in a run:** the field of the 16-element array uniform, then focused on a target 5 cm away (the maximum moves to the target).
- **Checked in every run:** after focusing, the pressure at the target against the coherent sum of the elements' pressures, every element's 1 Pa at 1 m arriving in phase: the sum of A_i / r_i = 299.1 Pa (from the array's geometry), within 1 %
- **Steps:** open → layout → camera → uniform → decibels → in-phase-import → in-phase-layer → in-phase-state → explain-uniform → target → focus → focused → focused-import → focused-layer → wavefronts → focused-state → compare → inspect → explain-focus

## C. Passive acoustic focusing

A parabolic reflector gathers the sound of a distant source into its focus: focusing by geometry and material, no array needed.

- **Problem:** Concentrate sound without an array: with a shaped, reflecting surface.
- **Calculated:** The field scattered by the reflector with the Kirchhoff (physical-optics) reflector model plus the incident field.
- **Assumptions:** Kirchhoff approximation: the surface is large compared to the wavelength, no multiple reflections, rigid reflector.
- **Measured in a run:** the Kirchhoff reflector model's field: a maximum at the paraboloid's focus.
- **Checked in every run:** the field maximum across the axis against the paraboloid's axis, where its symmetry puts the focus: within half a wavelength (4.3 mm at 40 kHz) of 0 mm (the maximum beyond one wavelength from every source)
- **Steps:** open → layout → select → camera → orbit-reflector → explain-setup → field → decibels → explain-field

## D. Mechanical resonance

An aluminium cantilever: its natural frequencies and mode shapes, then its forced response near the first resonance.

- **Problem:** Know at which frequencies a part resonates, and how it moves there, before it is built.
- **Calculated:** The natural frequencies and mode shapes (finite-element modal analysis), then the steady forced response to a tip force.
- **Assumptions:** Linear elasticity, small displacements, the beam idealization and mesh of the project, light damping.
- **Measured in a run:** natural frequencies 16.33, 98.0, 102.4, 286.6, 482.1, 561.6 Hz; the forced response of the shaker-driven beam.
- **Checked in every run:** first natural frequency against the Euler-Bernoulli cantilever, (1.8751^2 / 2 pi L^2) sqrt(EI / rho A) = 16.33 Hz, within 3 %
- **Steps:** open → layout → camera → modal → mode1 → orbit-mode1 → explain-mode1 → mode2 → mode3 → explain-modes → open-forced → harmonic-tab → harmonic → explain-resonance

## E. RF antenna engineering

A half-wave dipole's impedance and 3D radiation pattern, then an 8 x 8 phased array steered to another direction.

- **Problem:** Know how an antenna is matched and where it radiates, and point an array's beam without moving it.
- **Calculated:** The dipole's induced-EMF impedance and directivity and its pattern; the array factor pattern before and after steering.
- **Assumptions:** Thin-wire sinusoidal-current dipole; array factor of identical elements without mutual coupling; far field.
- **Measured in a run:** dipole directivity 1.641 (2.15 dBi); the 8 x 8 array 22.67 dBi steered to (30°, 45°), 23.21 dBi at broadside.
- **Checked in every run:** the dipole's directivity, integrated from its pattern, against the half-wave dipole's 1.643 (2.16 dBi, Balanis 4-91), within 1 %; the dipole's input resistance against the half-wave dipole's 73.1 ohm (Balanis 8-60a), within 2 %
- **Steps:** open → layout → analyse → pattern → camera → orbit-pattern → explain-dipole → open-array → array-pattern → steer → broadside → camera-array → explain-steering

## F. Inverse design

The Optimization Studio searches the phases of an array for the strongest focus, compares the candidates and promotes the best one into the design.

- **Problem:** Find a design that meets a goal without trying every variant by hand.
- **Calculated:** Candidate designs, each evaluated with the acoustic model, searched by the problem's algorithm.
- **Assumptions:** The objective is evaluated with the analytical free-field model; the algorithm and its seed are those of the saved problem.
- **Measured in a run:** 433 candidates evaluated; the best promoted as a design revision; the promoted design's field.
- **Checked in every run:** the best focal pressure against the analytical optimum, every element at full amplitude and in phase at the focus: the coherent sum of A_i / r_i = 96.45 Pa, within 1 %; the promoted design's pressure at the focus against the coherent sum of the elements' pressures, every element's 1 Pa at 1 m arriving in phase: the sum of A_i / r_i = 96.5 Pa (from the array's geometry), within 1 %
- **Steps:** open → layout → explain-problem → run → candidates → explain-candidates → promote → layout-field → field → camera

## G. Experimental correlation

A reflection measurement (Touchstone S-parameters, clearly labelled synthetic) is imported and compared with a dipole's simulated reflection.

- **Problem:** Check a design against measurements: how far is the model from what the instrument recorded?
- **Calculated:** The antenna's simulated input reflection over the measured frequencies and the difference to the measured S11.
- **Assumptions:** The imported file is SYNTHETIC example data generated from a series RLC model, not a measurement; the dipole is the analytical model.
- **Measured in a run:** an S11 comparison record (normalized mean-square error 0.184, magnitude correlation 0.871, largest error 12.1 dB) between the synthetic file and the dipole model.
- **Not yet part of it:** applying a calibration record to the data before the comparison; a live acquisition: every bundled experiment drives outputs, which a demonstration never authorizes
- **Data:** examples/experiments/rlc_antenna_and_line.s2p (SYNTHETIC)
- **Checked in every run:** the sheet's permittivity, calibrated on the first run, against the 4.2 the synthetic data were generated with (stated in the file), within 0.05; the sheet's loss tangent, calibrated on the first run, against the 0.02 the synthetic data were generated with, within 10 %; the fraction of the repeat run's 201 points within twice the combined uncertainty, against the least a valid model reaches: the normal coverage 0.954 less three binomial standard deviations, 0.91
- **Steps:** open → layout → antenna → import → explain-import → compare → explain-compare → lab-open → lab-layout → lab-study → lab-import → lab-calibrate → lab-import-validation → lab-validate → lab-conclusion

## L. From Experiment to Model

The experimental laboratory's workflow in ten steps on a heated polymer sheet: a measurement file imported with its report, the data with their uncertainty band, a comparison with the coupled thermal model, a calibration of the material's conductivity, its identifiability (with density and specific heat freed too, the data cannot separate them), validation on an independent run, the residuals, the calibration applied as a new material revision, and the original record checked without changing it. Every operation is the Laboratory panel's own; no caption or narration states a number. The two data files are SYNTHETIC examples, and every caption that uses them says so. Details and limitations: `docs/demos/EXPERIMENT_TO_MODEL_DEMO.md`.

- **Problem:** A model is only as good as its parameters: how does a measurement correct them without losing what was measured?
- **Calculated:** The import reports, the coupled engine's temperature history, the comparisons with their residuals, the calibration and its identifiability, the validation, the new material revision and the check of the original record.
- **Assumptions:** The data files are SYNTHETIC examples generated with the coupled thermal model and noise, not measurements; one-dimensional conduction with convective faces; the material's properties are the only calibrated parameters.
- **Measured in a run:** nothing is measured; the conductivity recovered from the synthetic calibration run and checked against its generator's value, the validation on the second run, the new material revision, the preserved original record, and the study's report in the run folder with its SHA-256.
- **Data:** examples/laboratory/data/c-thermal-run1.csv, examples/laboratory/data/c-thermal-run2.csv (SYNTHETIC)

## M. The Energy Ledger

Energy transformations made understandable on a microwave-heated food layer: the system, its only input, the energy stored in the wave's fields and as heat, the wave's energy flowing (the Poynting vector as arrows, tracers at the energy's own speed, slowed down), where the wave becomes heat, the heat conducted to both faces and lost to the air, the ledger as a flow diagram, input against output plus storage over time, and every conservation residual and junction within its tolerance. Every number is computed in the run; each qualitative claim of the narration is checked by its step. Details and limitations: `docs/demos/ENERGY_LEDGER_DEMO.md`.

- **Problem:** Where does a microwave beam's energy go when it heats food, and how do we know every joule is accounted for?
- **Calculated:** The exact layered wave solution, the coupled heating step by step and at the steady state, the accounting ledger with its checks and junctions, and the energy in space with the local checks of its junctions.
- **Assumptions:** Illustrative material values, a plane wave at normal incidence, one-way coupling, the non-dispersive energy density; simulation-based, nothing measured.
- **Measured in a run:** nothing is measured; the heating's ledger and its residual, the energy in space with its local checks, the junctions of the steady state, the playback's slow-down.

## H. Python automation

The Python console changes the open project, runs a simulation with the API, exports the result and applies the change as one undoable step.

- **Problem:** Repeat a study, sweep a parameter or connect Resonant to other tools without clicking.
- **Calculated:** In Python: the focusing phases and the field on the plane (the same C++ models as the application).
- **Assumptions:** Python 3 with NumPy and the resonant package; scripts are not sandboxed (they run with your permissions).
- **Measured in a run:** the console adds a target, focuses, calculates and exports `python-field.csv`, and applies the change (undoable).
- **Checked in every run:** the pressure at the target the script focused on against the coherent sum of the elements' pressures, every element's 1 Pa at 1 m arriving in phase: the sum of A_i / r_i = 299.1 Pa (from the array's geometry), within 1 %
- **Steps:** open → layout → explain-console → script → field-panel → field → camera → explain-undo

## V. The Living Wave Engine

The flagship: a computed ultrasonic burst crosses a graded sphere and a uniform one of the same mass, animated in three dimensions from the solver's recorded time steps, compared side by side and measured. Started from Tools, *THE LIVING WAVE ENGINE*, as well as from Demo Studio. Details, numbers and limitations: `docs/demos/LIVING_WAVE_ENGINE.md`.

- **Problem:** Show, not tell, that a material's internal structure decides where a wave's energy goes.
- **Calculated:** Two transient three-dimensional full-wave (FDTD) runs on one grid of about ten million cells, with every cell's peak pressure and exposure, the probes' recordings and the energy trace.
- **Assumptions:** Linear acoustics; the layers are idealized lossless effective fluids (no microstructure, nothing measured); the sphere in steps of one cell; the design target is the paraxial geometric image.
- **Measured in a run:** the peak pressure and where it is, the target region's pressure and exposure, the spot's width, sidelobes and the energy's residual for both configurations, with their ratios, in `lwe-1-report.json`; four captured views.
- **Steps:** open → layout → prepare → stage → material → establish → open-up → inside → close-up → source → generation → approach → cut-for-entry → penetration → close-again → focusing → shot-focus → wide → peak-map → peak-orbit → compare → comparison → compare-peak → comparison-peak → shot-compare → engineering → engineering-hold → shot-engineering → analytical → analytical-hold → shot-analytical → check → export → final → panel

## I. The Electric Bell

The multiphysics energy-conversion flagship: a hand bell is struck by its clapper; its modes, the strike, its ringing (heard, as calculated), its sound leaving its surface, a Helmholtz resonator tuned to its prime, a piezoelectric cantilever in the resonator's cavity, the energy in a resistor, the ledger from the clapper to the load, other designs fed the same strike and the conclusion are calculated in the run, and every number the narration states is checked against the calculation. Started from Tools, *THE ELECTRIC BELL*, as well as from Demo Studio. Details, numbers and limitations: `docs/demos/ELECTRIC_BELL_DEMO.md`.

- **Problem:** Show that the application can follow energy from a struck bell through the air, a resonator, a structure, a piezoelectric material and a circuit - and account for every part of it.
- **Calculated:** The bell's shell modes and the clapper's Hertz contact, its free ringing, each partial's sound by a full-wave run (and on a coarser grid for the uncertainty), the resonator, the cantilever, transducer and circuit driven by it, the ledger of the strike, and three other designs fed the same strike.
- **Assumptions:** An illustrative bell with assumed damping, one-way air coupling, a lumped resonator, a reduced-order cantilever, handbook constants; nothing measured.
- **Measured in a run:** the strike (45.1 µs, 454 N, 68 % of the clapper's 3.53 mJ into the bell), the partials and their decay, the sound at the resonator's mouth with its grid uncertainty, the resonator's gain, the cantilever's deflection and voltage, the energy in the 36 kΩ load and the ledger, in `electric-bell-report.json`; the bell's sound in `hand-bell-listener.wav`.

## P. The Adaptive Resonator

From a fixed resonator to one that follows its environment, in ten scenes on the Adaptive Systems panel: the fixed resonator's response, the hardening response as the drive grows, hysteresis between sweeps up and down, a drifting excitation, resonance tracking with its uncertainty, the retuning loop and its control output, the tuning spring changing the resonance, the energy account and the engineering conclusion from ARS-1. Every number is computed in the run from the studies stored in the example project. Details and limitations: `docs/physics/ARS_1_REFERENCE_STUDY.md`.

- **Problem:** Show when adapting a resonator to a changing excitation pays, and when it does not, on net energy.
- **Calculated:** Frequency and amplitude sweeps of the nonlinear resonator, REH-1A under a drift, the tracker's estimates, the retuning loop with its control energy, and ARS-1's four cases (fixed, passive nonlinear, actively tuned, adaptive coupled array) with the answers built from their numbers.
- **Assumptions:** Lumped models of the existing cantilever harvester; the acoustic stage is not modelled (the base acceleration is given); an idealized stiffness actuator unless a mechanism is named; peak stress is not computed; nothing measured, not experimentally validated.
- **Measured in a run:** nothing is measured; the ARS-1 result with its configuration and seed is written into the run folder.

## R. Computing With Waves

Physical information processing in RAPN-1, a network of four Helmholtz resonators, in the twelve
stages of a computation: the problem, the network in the 3D view, the encoded inputs, the
full-wave field of the network's own geometry played in the viewport in step with the lumped
network's cavity pressures, a configuration change that moves the band, measurement through
modelled microphones, decoding, the digital reference, accuracy and uncertainty, and the
interpretation. Details and limitations: `docs/computing/DEMO_R.md`.

- **Problem:** Can a resonant acoustic network perform a band filter and a cancellation, and how well?
- **Calculated:** The encoding, the lumped network's response, the FDTD field of the network's geometry, the readout's measurement and the decoding, the digital references, the RAPN-1 study.
- **Assumptions:** Lumped acoustics for the computation; linear inviscid full-wave acoustics, staircased walls, for the field; modelled microphones; illustrative dimensions.
- **Measured in a run:** nothing is measured; RAPN-1 has not been built. Without a CUDA device the full-wave runs are the recorded runs of the same configurations, labelled so.

## T. The Programmable Physical Computer

A material state programs what an acoustic network computes: an open Helmholtz resonator and a
closed cavity joined by a rigid piston whose suspension is two shunted piezoelectric strips. The
task, the network, the encoded input, the excitation, each strip's material state and constitutive
response, the network's transfer, the band-pass filter against its digital reference, test tones
read from the closed cavity's pressure, a change of the strips' shunts that moves the band, three
material states compared, and the benchmark. Details and limitations: `docs/computing/DEMO_T.md`.

- **Problem:** Can an electrically controlled material state change the operation an acoustic network performs?
- **Calculated:** The encoding, the material state and constitutive response of each strip, the suspension's stiffness, the network's transfer, the filter and its signal test, the digital reference, the benchmark and the integrity checks.
- **Assumptions:** Lumped acoustics, a rigid piston, quasi-static strips, the PZT-5A handbook constants with an illustrative spread, modelled microphones; illustrative dimensions.
- **Measured in a run:** nothing is measured; the network has not been built. It is not PAPN-1 (REQ-CHAT-20261128-171), a separate design that does not exist yet.

## S. A Material That Changes Its Mind

A plate whose piezoelectric patches change how it guides a flexural wave when their circuits change:
a fixed-property material and its wave field, the field-responsive regions and their mechanism, one
cell's electrodes with its solved potential and field, a commanded state cell by cell and the stiffness
map it gives, the programmed wave field, its energy and the field it scatters, EPEWL-1's second
configuration and comparison with the baseline, and the energy and operating limits. Details and
limitations: `docs/fpcm/DEMO_S.md`.

- **Problem:** Can an electrical control change how a solid guides a wave, without changing what the solid is made of?
- **Calculated:** The solved control field, the commanded states, the property maps, the plate's harmonic wave field and energy, EPEWL-1's comparison of two configurations with the baseline, the control energy and the envelope.
- **Assumptions:** Linear piezoelectricity, ideal passive shunts, Kirchhoff plate elements with laminated patch cells, illustrative PZT-5A and aluminium.
- **Measured in a run:** nothing is measured; it is a numerical simulation and says so.

## U. A Cooperative Physical Network

From isolated acoustic nodes to coordinated behaviour on CAN-1's own runs: the network, a node in its
context, independent and coordinated fields, CAN-1's experiments (centralized and decentralized
coordination, latency, synchronization, material states, a failing node and its recovery), the energy and
the network-level analysis. Details and limitations: `docs/distributed/DEMO_U.md`.

- **Problem:** Is a network of separate acoustic nodes more capable together than alone?
- **Calculated:** CAN-1's experiments A-F, the fields of independent and coordinated operation, a node's inspection, the energy statement.
- **Assumptions:** Free-field acoustics, lumped membranes on shunted strips, modelled clocks, channels, sensors and faults; illustrative values.
- **Measured in a run:** nothing is measured; CAN-1 has not been built.

## Q. Matter That Reconfigures

From a static duct to a structure that reconfigures, in ten scenes on the Programmable Structures panel: a fixed duct's wave response, a periodic resonator cell and its stop band, Demo P's adaptive resonator, PWS-1's components, joints and connections, configuration A, the covers' transition to B with its time and energy, B against A, the gates' simulated motion to C and C's redirected response, the comparison of transmission, reflection, resonance, structural response and energy, and the conclusion. Every number is computed in the run from the example project. Details and limitations: `docs/programmable/PWS_1_REFERENCE_STUDY.md`.

- **Problem:** Show one physical structure doing different acoustic jobs by reconfiguring itself, with the cost and time of each change counted.
- **Calculated:** The plane-wave network of each configuration, a periodic cell's Bloch dispersion, the transitions (rigid-body motion of the gates with the drives' limits; the covers' stated switching), their energy ledgers, the closed gate plates' frame model and the frame's mount transient, PWS-1's reference study.
- **Assumptions:** Plane waves below the first cross mode, lumped resonators, a gate's opening as an orifice of equal area; the covers are switch characteristics (their motion is not simulated); illustrative dimensions and actuators; nothing measured, not experimentally validated.
- **Measured in a run:** nothing is measured; the reference study is written into the run folder.

## O. The Resonant Energy Harvester

From incident sound to useful electrical power in ten scenes on the Energy Harvester workspace: the energy source and its available power, the Helmholtz resonator coupled with its cantilever, a quarter-wave channel and the bare face compared under one wave, a graded substrate, the coupled modes, the piezoelectric conversion at a chosen instant, the load, the energy followed with its conservation checks, an optimization of the load, the collector and the cantilever against the kept baseline, and the reference study's engineering report. Every number is computed in the run; no caption or narration states one. Simulation-based: nothing measured, and the device is reported as unvalidated against experiment. Details and limitations: `docs/demos/ENERGY_HARVESTER_DEMO.md`, `docs/physics/REH_1_REFERENCE_STUDY.md`.

- **Problem:** Show how much of a loud sound a small resonant device can turn into electrical power, where the rest goes, and how design changes the answer.
- **Calculated:** The incident field and the available power, the coupled steady states and frequency responses, the scenes of every domain from one solution, the comparisons with their gain factors, the load sweep, the conservation diagnostics, an optimization and the reference study.
- **Assumptions:** An illustrative design with handbook constants, a prescribed incident wave, reduced-order models (the lumped collector, the cantilever's first mode, linear piezoelectricity); nothing measured.
- **Measured in a run:** nothing is measured; the reference study's report (markdown and HTML), its CSV exports and its JSON are written into the run folder, each naming the device revision and the study run.

## J. The Energy-Focusing Metamaterial

A flat slab of aluminium rods in air whose radius is graded from the axis to the edges gathers a sound wave into a focus by its inner structure: the structure, its graded rods from above, the axis cell's band structure, the design index and the solver's material map; a burst crossing it in three dimensions, its wavefronts curving into a focal line; the plane's steady field with its wavefronts, energy-flow streamlines and tracers; the wavefronts in three dimensions as surfaces of equal pressure; the uniform slab of the same rods as the reference geometry; the exposure of both slabs in three dimensions, the gain over the empty run and the power balance; a frequency sweep; the comparison in the run folder. Every number is computed in the run; no caption or narration states one. Details, numbers and limitations: `docs/demos/ENERGY_FOCUSING_METAMATERIAL_DEMO.md`.

- **Problem:** Gather a sound wave's energy into a focus with a structure whose faces are flat, and tell metamaterial behaviour apart from ordinary focusing.
- **Calculated:** The cell's band structure (plane-wave Bloch analysis), the steady fields of the lens and the uniform slab in the plane with and without them (full-wave, every rod resolved), the power through a box around each, a frequency sweep, and a burst through both slabs in three dimensions on one grid.
- **Assumptions:** Rigid rods, lossless air; the plane experiments treat the rods as infinitely long, the three-dimensional runs are transient with rods 130 mm tall; an illustrative design, nothing measured.
- **Measured in a run:** nothing is measured; computed at full resolution: the lens raises the energy density at its focus 3.19 times over the empty run, the uniform slab 1.34 times; the power around both balances to 10^-6; in three dimensions the lens's target exposure is 1.64 times the uniform slab's; `efm-1-comparison.json` and `efm-1-wave-experiment.json` are written into the run folder.

## N. The Resonant Pendulum

Two steel pendulums clamped on one thin steel rod whose twist is their only coupling, in the owner's ten steps: the apparatus, the initial state, the release, the motion with markers along the spheres' paths, the two modes and the release as both, the energy passing through the rod, resonance under a torque on one pivot (the sweep, then the build-up at each peak), phase-space trajectories, damping and the dissipation ledger - animated in the viewport from the calculated motion, with plots and tables of the computed numbers. No caption or narration states a number. Simulation-based: nothing measured. Details and limitations: `docs/demos/RESONANT_PENDULUM_DEMO.md`.

- **Problem:** Show what coupling does to two oscillators - how they move, exchange energy, resonate and lose energy - without claiming more than the model represents.
- **Calculated:** The modes and their closed forms; the lossless release and each mode on its own; a damped release; a stepped-sine resonance sweep with the steady states at its peaks; the build-up at each peak; every motion's energy ledger.
- **Assumptions:** Point-mass pendulums with their full gravity torque on massless arms, an elastic torsion rod without inertia, viscous pivot dampers, the air's quadratic drag with a constant coefficient, library constants; nothing measured.
- **Measured in a run:** nothing is measured; the report (the apparatus, the model with its sources, every quantity shown, each motion's ledger) is written into the run folder, and the profile's checks (the modes, the transfer, the steady power balance, the ledgers) are recorded in the manifest.
