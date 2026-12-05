# WORK-000212: Scientific animation: transient, frequency-domain and modal playback on one simulation clock

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-part-vi-scientific-animation-i-req-chat-20261128-039.md
**Requirements:** RES-DEMO-027
**Test-Run:** 20261204T235922-1360419
**Decision:** ADR-000309
**Evidence:** VER-000251

## Scope

Prompt 29 step 7, "PART VI - Scientific Animation" (REQ-CHAT-20261128-039).
The `playback` step in Demo Studio plays the results of a simulation on one
simulation clock:
- a transient, with the structure's deformation, a field, particles and a
  graph all read at the same simulated time;
- a harmonic (frequency-domain) field animated by its phase, and stated as a
  reconstruction, not a transient;
- modes one after the other, with each mode's arbitrary amplitude stated.

The audit (`docs/demos/DEMO_STUDIO_GAP_REPORT.md` section 4) listed this one
timeline as missing. RES-DEMO-027, ADR-000309.

## Implementation

- `src/core/demo/ScientificAnimation.{h,cpp}` (new, Qt-free, no physics
  domain): the plan and its clock. It reads simulated time, phase and the
  time it stands for, or mode and phase, and checks a playback step before a
  run.
- `src/app/SimulationAnimator.{h,cpp}` (new): plays a plan in the real
  window. It drives the mechanics view, the acoustic field view, the
  visualization workspace's layers and a graph from the one clock, and
  refuses layers that cannot follow it.
- `src/app/DemoController.{h,cpp}`: the `playback` action, its records
  (clock readings per frame) and its stop/cancel.
- `src/app/AcousticController.{h,cpp}`, `src/app/MechanicsController.h`:
  the readings the animator needs.
- `src/core/demo/Demo.cpp` (the action and its validation),
  `PresentationTimeline.cpp`, `RunState.cpp`.
- `src/core/demo/DemoAuthoring.cpp`: the authoring workspace's template for a
  `playback` step (a millisecond of simulated time over ten seconds). Without
  it, the new action's empty template failed its own check, and
  `DemoAuthoring.StepsAreAddedDuplicatedRemovedAndRewrittenOnlyWhileTheSequenceStaysValid`
  (a step of every action) failed in run 20261204T234921-1256943.
- Documentation:
  - `docs/demos/SCIENTIFIC_ANIMATION.md` (new);
  - `DEMO_SEQUENCE_FORMAT.md`, `DEMO_SYSTEM_ARCHITECTURE.md`,
    `PRESENTATION_SEQUENCES.md`, `VISUALIZATION_CHOREOGRAPHY.md`,
    `DEMO_STUDIO_GAP_REPORT.md`;
  - `help/src/ui/demo-studio.md`;
  - `docs/requirements/automation.md` (RES-DEMO-027);
  - ADR-000309, `IMPLEMENTATION_STATUS.md`, `DECISIONS.md`.

New sources are picked up by both builds: qmake `$$files()` and CMake
`file(GLOB ... CONFIGURE_DEPENDS)`.

## Tests

- `tests/core/test_scientific_animation.cpp` (`ScientificAnimation`):
  - `EveryDatasetSaysWhatItsTimeIs`
  - `OneClockReadsSimulatedTimeOrPhase`
  - `PlaybackStepsAreCheckedBeforeARun`
  - `TheWorkspacesLayersFollowTheClockOrAreRefused`
  - `AGraphReadsTheSameDataAsTheView`
- `tests/app/test_scientific_animation.cpp` (`ScientificAnimationTest`, the
  real main window):
  - `ATransientPlaysTheStructureAFieldParticlesAndAGraphOnOneClock`
  - `AHarmonicFieldIsAnimatedByItsPhaseAndModesOneAfterTheOther`
- `tests/core/test_demo_authoring.cpp` (unchanged) covers the template: it
  inserts a step of every action, `playback` included.
- The t2 run on the tree merged with master is linked as **Test-Run:**. The
  first run, 20261204T234921-1256943, failed the authoring case above; the
  second, after the template was added, passed every group.

## Regression impact and documentation

- The new action is additive. Existing steps and bundled demonstrations do
  not use it, and their validation is unchanged.
- The tree was merged with master before the run. Master's demo changes
  (Demonstration J's scenes, DemoValidation, the struck bell's cancellation)
  touch `DemoController.cpp` and `Demo.cpp` beside this work. The t2 run
  covers the demo suites (`app/gui-demos`, the demo regression cases).
- Documentation as listed above.

## Traceability

REQ-CHAT-20261128-039 -> RES-DEMO-027 -> WORK-000212 -> evidence (pending)

## Transitions

- 2026-12-04T05:54:21.222871+00:00 created in active by agent-dev-20261204002727-6b7467
- 2026-12-05T05:09:36.643756+00:00 active -> completed by agent-dev-20261204002727-6b7467
