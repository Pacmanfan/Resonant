# Demonstrations A-H on the presentation system

**Request:** REQ-CHAT-20261128-047 (Prompt 29 step 15, Part X). **Requirement:**
RES-DEMO-009 (extended), RES-DEMO-022. **Decision:** ADR-000296 (the existing
system extended). **Tests:** `tests/core/test_demo_catalog_upgrade.cpp`,
`tests/app/test_demo_catalog_upgrade.cpp`, and every demonstration run to
completion with its checks in `tests/app/test_demo_studio.cpp`.

The first eight demonstrations were written before the presentation system
existed. They are kept, with their scientific objectives, their projects and
the steps the tests read, and upgraded where the new system adds something to
what they show.

## The audit

What each part of the new system offers, and whether A-H use it now:

| Part of the system | What it gives | A-H before | A-H now |
|---|---|---|---|
| The demonstration definition (RES-DEMO-022) | objective, learning objectives, capabilities, simulation, geometry, materials, time budget, numerical checks, export defaults | D only | all eight; each checks a number it computes against an independent reference |
| Cinematic camera (RES-DEMO-024, `CAMERA_CHOREOGRAPHY.md`) | eased moves, orbits, paths, bookmarks, camera safety | instant cuts; D's orbit | eased moves instead of cuts; orbits round C's reflector and E's dipole; D keeps its orbit |
| Presentation sequences (RES-DEMO-025, `PRESENTATION_SEQUENCES.md`) | paces, scene transitions, annotations in the world and on screen, numbers read from the run | captions and narration | dissolves where the picture changes (a colour scale, a panel, a project, a mode shape); world labels, boxes and markers on the objects the narration names; computed numbers on screen (peak pressures, the first natural frequency, the directivity, the input resistance, the best focal pressure) |
| Visualization choreography (RES-DEMO-026, `VISUALIZATION_CHOREOGRAPHY.md`) | layers, ensembles, synchronized views, spotlights, comparisons | not used | B keeps its in-phase and focused fields as layers of their own, adds the focused field's wavefronts, and compares the two as a wipe |
| Scientific animation (RES-DEMO-027, REQ-CHAT-20261128-039) | transient, harmonic and modal data on one clock | - | not used: it is being built; D's modes and B's fields are candidates once it lands |
| Demonstration packages and versions (RES-DEMO-030) | revisions, export | - | each profile's `profileVersion` raised to 2 and each sequence's revision raised |

What was not changed, and why:

- The steps the tests read keep their ids and results (B's `uniform` and
  `focused`, F's `run` and `promote`, G's comparison steps, D's fourteen steps
  in their order).
- A camera step that repeats a profile's initial view stays a pose (D's
  `camera`): there is nothing to move.
- Shots and transitions are short (2 s moves, 3 s orbits, 0.6 s dissolves):
  an unattended run is timed on the wall clock, and every bundled
  demonstration runs in one test case.

## Each demonstration

| | Objective (unchanged) | Added | Checked against |
|---|---|---|---|
| A. Resonant overview | the scene, a calculated field, where the domains and the help are | eased views; the array boxed and the target labelled; the peak pressure on screen; dissolves between panels | the pressure at the target against the coherent sum of the 64 elements, the sum of A_i / r_i = 607.2 Pa (within 1 %) |
| B. Acoustic focusing | the same array makes a beam or a focus by its phases | an eased view; both fields kept as layers; wavefront contours of the focused field; a wipe from the in-phase to the focused field; both peaks and the target on screen | after focusing, the pressure at the target against the coherent sum of the 16 elements, 299.1 Pa (within 1 %) |
| C. Passive acoustic focusing | a reflector focuses by its geometry | an eased view and an orbit round the reflector; the geometric focus labelled and marked; the peak pressure on screen | the field maximum on the paraboloid's axis, within half a wavelength (4.3 mm), where its symmetry puts the focus |
| D. Mechanical resonance | natural frequencies, mode shapes and resonance | the first natural frequency on screen beside the beam; dissolves between modes and projects | the first mode against the Euler-Bernoulli cantilever (unchanged) |
| E. RF antenna engineering | a dipole's impedance and pattern, an array steered | an eased view and an orbit round the dipole and its pattern; the directivity and input resistance on screen | the directivity integrated from the pattern against the half-wave dipole's 1.643 (within 1 %); the input resistance against 73.1 ohm (within 2 %) |
| F. Inverse design | the optimizer finds the strongest focus | the best focal pressure on screen; the focus marked; an eased view | the best focal pressure against the analytical optimum, the coherent sum of A_i / r_i = 96.45 Pa (within 1 %), and the promoted design's pressure at the focus against the same |
| G. Experimental correlation | a model compared with data | the laboratory: a calibration on one run and a validation on another (below) | the calibrated permittivity and loss tangent against the values the synthetic data were generated with; the fraction of the repeat run within the combined uncertainty |
| H. Python automation | a script drives the same models | the script's target marked; an eased view | the pressure at the target the script focused on against the coherent sum, 299.1 Pa (within 1 %) |

The acoustic and antenna steps now record the numbers they show: a field step
its maximum pressure and where it lies, the same beyond one wavelength from
every source (`farPeakPa`, `farPeakPointM`), the grid spacing and the
frequency; an antenna analysis its input impedance, directivity and frequency.
Where a focused field's maximum lies is not where its target is. Right beside
an element of B's array the pressure of that one element is higher than the
focus of all sixteen (the maximum of the whole plane lies 5 mm in front of an
element), and beyond the near field the maximum still lies before the target
(B: 41 mm for a target at 50 mm; A: 83.5 mm for 100 mm): a focused aperture's
focal shift. The checks therefore read the pressure at the target, which the
array's geometry predicts exactly (the coherent sum), and the profiles' expected
results now say where the maximum lies. C's reflector puts its maximum on its
axis, 56 mm from its vertex for a 50 mm focal length: the reflected and the
incident waves interfere there.

### Demonstration G: calibration and an independent validation

G's own data (a synthetic Touchstone file of an RLC antenna and a line) are
compared with the dipole's model in the Experiments panel, as before. The
laboratory cannot calibrate that model: its model catalogue has no antenna or
RLC model. G therefore continues in the laboratory's own RF example, a
dielectric sheet on a metal plate, which has two synthetic runs of the same
specimen:

1. the first run is imported for calibration, with its report, as a network
   analyser writes it: a Touchstone file in GHz, dB and angle
   (`data/d-s11.s1p`, REQ-CHAT-20261204-007);
2. its S11 is compared with the layered-reflection model at the data sheet's
   permittivity and loss tangent (4.0, 0.01): 28 % of the points lie within the
   combined uncertainty, inconsistent;
3. and at the parameters the synthetic data were generated with (4.2, 0.02):
   99.5 % within, consistent, against the 0.91 a valid model reaches at least
   (a check of the method, possible because the data are synthetic; the step's
   `model` is `stated`, ADR-000334);
4. the sheet's permittivity and loss tangent are calibrated on the first run,
   both identified, and the calibration is kept;
5. the repeat run is imported for validation;
6. the calibration is validated on the repeat run only (the laboratory refuses
   a validation on the calibration's own dataset, and the test checks that the
   two datasets differ).

The data were generated with permittivity 4.2 and loss tangent 0.02 (stated in
the files); the run's estimates are checked against those values, and the
comparison at those values is checked too. G stays partial: the dipole's
Touchstone file is compared, not calibrated, and a live acquisition is never run
by a demonstration.

## Limitations

- The comparison of the laboratory's S-parameter data with a model, which once
  failed on a wrongly labelled quantity, works since REQ-CHAT-20261204-003; G's
  comparison steps use it (REQ-CHAT-20261204-007).
- Scientific animation (039) is not used yet.
- The visualization choreography is used by B only; the field views of A, C, F
  and H stay the domain panels' own.
