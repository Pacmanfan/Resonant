# Scientific animation

**Requirement:** RES-DEMO-027. **Decision:** ADR-000309. **Request:**
REQ-CHAT-20261128-039 (Prompt 29 step 7).
**Sources:** `src/core/demo/ScientificAnimation`. It holds what a dataset's
time is, the plan and its clock, how layers follow the clock, and the graph.
The application side is `src/app/SimulationAnimator`, which plays the plan,
reads every view back, and paints the statement and the graph, together with
`DemoController` (the `playback` step).
**Tests:** `tests/core/test_scientific_animation.cpp`,
`tests/app/test_scientific_animation.cpp`.

A demonstration animates simulation data with the `playback` step. One clock
drives every view, and the clock is simulated time or the phase of a
solution. A wall-clock effect never drives a view. Each view is set from the
clock and then read back. A view that shows another time or phase fails the
step.

## What the data are

Each dataset states its own time dependence, and that statement decides how
the dataset may be animated.

| The dataset | Its nature | What is said with it |
|---|---|---|
| frames at instants the solver computed (or a recording made) in time | transient | a transient simulation |
| frames made from phasors, Re{X e^{j omega t}} at instants (its time origin or derivation names phasors or the steady field) | reconstructed | reconstructed from a time-harmonic solution: not a transient simulation |
| complex phasors at one frequency | harmonic | a steady-state solution: its motion is a reconstruction |
| phasors whose quantity or meaning names a mode | modal | a mode shape: arbitrary amplitude, not a transient response |
| one state | static | nothing changes with time |

## `kind: transient`: time-dependent animation

`{"action": "playback", "params": {"kind": "transient", "seconds": 4, "graph": {"dataset": "full-wave/snapshots", "point": [0.1, 0, 0]}}}`

Simulated time plays from `from` to `to` at `rate` simulated seconds per
second of playback, or over `seconds` of playback. The default range is the
one that every driven view covers.

- **Visualization workspace layers.** Every layer that follows the scene's
  time on transient data shows the frame at or before the clock. This covers
  each kind of data the request lists:
  - a transient field;
  - a wave in propagation (`full-wave/snapshots`, the wave experiment);
  - a volume (`volume` or `isosurface` of 3D snapshots);
  - a vector field (`glyphs`, `streamlines`);
  - particles (`particles`).
- **Structural deformation.** The structure in the mechanics view (`result`,
  or the one shown) shows the transient snapshot at or before the clock. One
  magnification applies to the whole animation, taken from its largest
  displacement, so a larger displacement looks larger.
- **A reconstructed series is refused.** It would present a harmonic solution
  as a transient.
- **Other data are held and reported.** Harmonic, modal and static data, and
  layers fixed at their own time, do not move.

Thermal diffusion, energy transfer, resonance (ring-up and decay) and coupled
dynamics play the same way when their results are transient series in the
workspace. Examples are the bell's ringing from the clapper's first contact,
or a programmed transition. The application has no thermal-diffusion series
yet (see Limitations).

## `kind: harmonic`: frequency-domain animation

`{"kind": "harmonic", "frequency": 1000, "phase": 0, "cyclesPerSecond": 0.5, "cycles": 3, "phaseReference": {"point": [0, 0, 0.2]}, "amplitudeScale": 1}`

| Parameter | Meaning |
|---|---|
| `frequency` | the frequency selected. For a structural harmonic result, the computed frequency nearest to it is used and recorded. Default: the data's own |
| `phase` | the phase selection: omega t at the start (degrees) |
| `cyclesPerSecond` | the animation speed: periods per second of playback (0.5) |
| `cycles` | the cycle count (1) |
| `phaseReference` | an angle (degrees). Alternatively `{point, dataset}`: the phase of the data at that point becomes the reference, so that the point peaks at omega t = 0 |
| `amplitudeScale` | the drawn amplitude relative to the computed one: a fixed colour range of +-\|X\|max / scale over the period, and the deformation's magnification |

What is drawn is Re{X e^{j(omega t - reference)}}. The clock drives these
views:

- the workspace's layers showing the `instantaneous` value of the phasors;
- a reconstructed series, at the time within the period that the phase
  stands for;
- the structure's harmonic response;
- the acoustic field view.

The clock refuses data at another frequency and mode shapes. If the scene's
time stands for the phase (a reconstructed series is shown), a transient
series on the scene's time is refused too. The headline on the screen reads
"Time-harmonic solution at ... (reconstructed)". The record says that the
motion is a reconstruction of a steady-state solution, not a transient
simulation.

## `kind: modal`: modal animation

`{"kind": "modal", "modes": [1, 2, 3], "cycles": 2, "cyclesPerSecond": 1, "amplitudeScale": 1.5}`

The modes (`mode` or `modes`) come from the structural modal result shown, or
from `result`. They can instead come from a mode dataset of the workspace
(`dataset`, such as a Bloch mode).

- **One after the other.** Each mode plays `cycles` periods at its natural
  frequency. The frequency is displayed and recorded with its ratio to the
  first mode's.
- **Deformation.** The mode shape is the deformation. `amplitudeScale` scales
  it, and its phase is controlled by `phase` and `phaseReference`.
- **Reference geometry.** The undeformed reference geometry is outlined.
- **What is said.** The shape is stated as arbitrary in amplitude and not a
  transient response.
- **Refused.** A steady-state solution is refused as a mode. So is a mode the
  result does not have; the message gives the count it has.

## One timeline reference

One clock reading per tick drives every participant. Each participant is
then read back and checked:

| Participant | Set from the clock | Read back and checked |
|---|---|---|
| workspace layers on the scene's time (fields, volumes, vectors, particles) | the scene's time | the frame at or before it, within the series |
| workspace layers on phasors or modes | the applied phase | the layer's phase |
| the structure (mechanics view) | a snapshot, or a mode or frequency and its phase | the item shown and its phase |
| the acoustic field view | the applied phase | its phase |
| `graph` {`dataset`, `point`, `component`} | the cursor | the cursor; for a series, its value against the field's at the same point and time |

A participant that disagrees fails the step with the reason ("a view left the
simulation clock: ..."). While the step plays, the mechanics and acoustic
views' own animation timers are stopped; the record says which. The step's
statement and graph are painted over the viewport while the run lasts. A
`{"op": "close"}` step removes them.

## Timing and records

On the frame clock (RES-DEMO-019), the animation moves by one frame's
playback time per frame, so a recording is the same on any machine. The
step's result holds:

- the plan: kind, range and rate, or frequency, phase, reference, speed,
  cycles, amplitude scale and modes;
- every layer, with its nature and how it is driven;
- the participants;
- what was stopped;
- every frame's clock reading with each participant's reading (up to 600,
  then every tenth, and always the last);
- whether every participant agreed at every frame.

Back shows where the animation ended, without moving. The presentation
timeline (RES-DEMO-025) lays out the step's playback length in the
simulation lane. A graph appears in the graphs lane.

## Limitations

- The analysis, accounting and laboratory panels' plots do not follow the
  clock. The graph is the step's own, painted over the viewport, from a
  workspace dataset at a point.
- The wave experiment, the Electric Bell and the Resonant Pendulum keep their
  own playback steps (`animate`, `bell`, `pendulum`). The electromagnetic
  view is not driven.
- Several modes are compared one after the other, not side by side.
- The application produces no thermal-diffusion or energy-transfer time
  series yet. Such a series registered in the workspace plays like any other
  transient.
- A reconstructed series' frames must cover one period evenly from omega t =
  0. One that does not is refused, because the phase it shows cannot be
  known.
