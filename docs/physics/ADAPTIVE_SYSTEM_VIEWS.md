# Adaptive systems: views and workspace

**Requirements:** RES-ADS-028, RES-ADS-029 (`docs/requirements/adaptive_systems.md`).
**Decision:** ADR-000244.
**Code:** `src/core/coupling/AdaptiveViews.{h,cpp}`, `AdaptiveTemplates.cpp`,
`src/core/services/AdaptiveServices.cpp`, `src/app/AdaptivePanel.{h,cpp}`,
`src/app/AdaptiveController.{h,cpp}`, `src/app/forms/AdaptivePanel.ui`.

## What this is, and what it is not

Every adaptive study returns numbers. A *view* is a named set of curves taken
from one result: the same numbers, arranged for a plot. The Adaptive Systems
panel draws views with the application's existing line plot. No renderer is
added.

The integration with the scientific visualization engine asked for by the
request is **not** done: there is no 3D geometry in step with the plots, no
field animation, no stress or strain map, no mode-shape animation and no
deformation display for these studies. The models are lumped: they have
displacements and velocities of coordinates, not fields. What is provided is
the plot data, one shared time for the time-based plots, and the workspace.

## Views by study kind

| Study kind | Views |
|---|---|
| `nonlinear-transient` | displacement, velocity, phase portrait (with the Poincaré section when asked for), energy, excitation |
| `nonlinear-frequency-sweep`, `nonlinear-amplitude-sweep` | response (linear prediction, sweep up, sweep down, the continued branch split by computed stability, bifurcations as markers), phase |
| `stability` | equilibria (stable and not stable, against stored energy) |
| `coupled-resonators` | energy exchange (each resonator, the coupling, total, external work, dissipation), displacement |
| `resonance-tracking` | frequency (valid estimates only, the model's truth when the signal was simulated), signal quality |
| `closed-loop` | tracking (setpoint, true output, measured output), control (controller output, actuator state), error (tracking error and saturation) |
| `linear-analysis` | poles of the linearized plant |
| `adaptive-resonator` | frequencies (excitation, estimate, resonance; adjustments as markers), tuning (command, actuator state), power, energy (useful, control, net) |
| `tunable-bandgap` | the band gap over the resonator stiffness, the transmission of the finite chain at the probe frequency |
| `adaptive-harvester` | net energy by mode, excitation and resonances by mode, gross, control and net energy by mode |

A view exists only when the result holds its numbers. A tracking result
without a valid estimate has no frequency view; a sweep without a continued
branch has no branch curve.

### Rules of drawing

- A branch is split where its Floquet multipliers change the verdict; the
  unstable part has the style `dashed`. The line plot of the panel has lines
  and points, so the panel draws `dashed` curves as points and says so under
  the plot.
- Markers are bifurcations, jumps or adjustments that the result lists. No
  attractor, basin or stability boundary is drawn that was not computed.
- Invalid estimates carry no number and draw none.
- Stability regions are not a view: the studies compute stability along a
  branch, not over a parameter plane.

### The Poincaré section

`"poincare": true` in a `nonlinear-transient` study adds the state at whole
drive periods, the first half of the run left out as transient. It needs one
carrier of constant frequency; a schedule, further tones or a broadband
component are refused, because the section would have no period. One point
is a response periodic with the drive, *k* points a subharmonic of order *k*,
a closed curve a quasi-periodic response. A scatter says only that the run
did not settle on a periodic response; it is not a test for chaos.

## One time for every time-based view

Views with a time axis share it. `valuesAt(views, t)` returns every
time-based curve's value at one time, interpolated linearly between the
result's samples and never extrapolated. The panel's time slider sets that
time; the table under the plot lists every signal at it, and the plotted
view shows the time as a marker. Views over frequency or force take no part.

## The workspace

The Adaptive Systems panel (Panels menu):

1. choose a study kind; **Example** fills in the kind's runnable example
   (the same example the catalog returns; each is run in the tests);
2. edit the study as JSON: the plant, the excitation, the sensor, the
   tracker, the actuator and the loop are its fields, described in the
   catalog and in the documents of each kind;
3. **Run**; the status line states that the result is computed, not measured;
4. choose a view; move the time;
5. **Save** keeps the study in the project (extension `adaptive`), one
   undoable step; **Delete** removes it.

The summary shows the result's metrics, verdict or answers, warnings, and
its notes and limitations (what the result covers and what it does not) as
the result states them. A study that cannot run shows the
model's message and clears the views of the run before.

Through the automation interface: `DescribeAdaptiveSystems` (with the
examples), `RunAdaptiveStudy`, `ListAdaptiveStudies`, `SetAdaptiveStudy`,
`DeleteAdaptiveStudy`, `GetAdaptiveViews`.

## Limits

- The study is edited as JSON; there is no form per plant, sensor or
  controller, and no block-diagram editor.
- The panel runs a study in the calling thread. The lumped studies take
  from milliseconds to a few seconds; the reference study at full depth
  takes about a minute, during which the window does not respond. Long
  studies are better run through the automation interface.
- Results are not stored in the project; a stored study is run again.
- No export of the plot data from the panel (the automation interface
  returns it as JSON).
- No acceleration curve, no stress, strain or mode-shape view, no
  bifurcation diagram over a parameter other than the swept one, no
  estimated-state view (the `closed-loop` kind runs PID on the measurement).
