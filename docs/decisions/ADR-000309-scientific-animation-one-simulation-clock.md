# ADR-000309: Scientific animation on one simulation clock

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-039 (Prompt 29 step 7, "PART VI - Scientific
Animation")
**Requirement:** RES-DEMO-027 (`docs/requirements/automation.md`)
**Builds on:** ADR-000252 (the frame clock), ADR-000273 (the visualization
workspace), ADR-000296 (one owner of the engine), ADR-000306 (presentation
sequences), ADR-000308 (visualization choreography)

## Context

The audit (`docs/demos/DEMO_STUDIO_GAP_REPORT.md`, section 4) listed as
missing: "One timeline for transient, frequency-domain (phase) and modal
animation, with the reconstruction of a time-harmonic field stated as such".
The animations that existed each ran on their own clock:

- The acoustic field view and the mechanics view advanced a phase on their
  own timers (frame-locked during recordings).
- The mechanics view showed one transient snapshot at a time. Nothing played
  through them.
- The visualization workspace had one scene time, set at once by the
  `layers` step, and a phase per layer.
- The wave experiment, the bell and the pendulum played their own segments.

Nothing tied a structure's deformation, a field, a particle population and a
graph to one reading of time. Nothing stopped a reconstruction from a
harmonic solution being shown as if it were a transient. A mode's arbitrary
amplitude was stated only in the mechanics panel.

## Decision

1. **One clock, three kinds.** A `playback` step plays a plan from
   `src/core/demo/ScientificAnimation`, a Qt-free module of pure functions
   that includes no physics domain. At every moment of playback the plan
   gives one reading:
   - transient: the simulated time;
   - harmonic: the phase, and the time within the period that it stands for;
   - modal: the mode and its phase.

   `SimulationAnimator` (app) applies the reading to every participant at
   every tick. It runs on the wall clock, or frame by frame on the frame
   clock like the camera director and the layer animator.
2. **What the data are decides what may be played.** `temporalNature`
   reads only the dataset's own statements:
   - its time kind;
   - how its times count, and its derivation (a series made from phasors);
   - its quantity and meaning (a mode).

   A transient animation refuses a reconstructed series. A frequency-domain
   animation refuses a mode shape and data at another frequency. A modal
   animation refuses a steady-state solution. Static and other data are held
   and reported. The statement shown and recorded says what the motion is:
   a transient simulation, a reconstruction of a steady-state solution, or a
   mode shape of arbitrary amplitude.
3. **Every participant is set and then read back.** The participants are:
   - the workspace's scene time and its instantaneous layers' phase;
   - the structure's transient snapshot or phase;
   - the acoustic field view's phase;
   - a graph's cursor.

   After each tick the animator reads them back and checks them against the
   clock. This covers a series' frame at or before the time, a phase equal to
   the applied phase, and the graph's value equal to the field's at the same
   point and time. A participant that disagrees fails the step. Animations
   with their own timers are stopped while the step plays, so nothing runs on
   another clock, and the record names them.
4. **Amplitude is stated, never renormalized per frame.** A transient's
   deformation uses one magnification, taken from its largest displacement. A
   harmonic or modal colour range is fixed at +-|X|max / amplitudeScale over
   the period. A larger amplitude therefore always looks larger.
5. **The phase reference can come from the data.** A point's phase becomes
   the reference, so that point peaks at omega t = 0. The reference is
   recorded in words.
6. **The engine owns the step.** `DemoController` dispatches `playback`, waits
   for it (Wait::Animation), advances it in the frame scheduler, stops it on
   Stop, failure and timeout, shows its end on Back, and removes its painted
   statement and graph when the run ends. The sequence check, the run state's
   operations and the presentation timeline know the step.

## Consequences

- A demonstration can play a transient structural result, a field series, a
  particle population and a graph in step, or animate a steady-state field or
  modes by their phase. What each shows is checked at every frame and
  recorded.
- The mechanics view gains a phase getter. The acoustic field view gains a
  phase setter, so one clock can drive both. Their own animations are
  unchanged outside a playback.
- Limitations, stated in `docs/demos/SCIENTIFIC_ANIMATION.md`:
  - The analysis, accounting and laboratory panels' plots are not driven by
    the clock. The graph is the step's own, painted over the viewport.
  - The wave experiment, the bell and the pendulum keep their own playback
    steps.
  - Several mode shapes are compared one after the other, not side by side.
  - The electromagnetic view is not driven.
  - There is no thermal-diffusion or energy-transfer series in the
    application's adapters yet. Such a series registered in the workspace
    plays like any other transient.
