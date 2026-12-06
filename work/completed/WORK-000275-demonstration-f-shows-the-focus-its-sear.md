# WORK-000275: Demonstration F shows the focus its search found

**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-06-demonstration-f-inverse-design-req-auto-20261206-002.md
**Requirements:** RES-DEMO-009
**Evidence:** VER-000280
**Test-Suites:** core, app
**Test-Run:** 20261206T064929-656916

## Scope

Found reviewing the recorded demonstration videos (REQ-CHAT-20261205-002). Demonstration F (Inverse
design) ends with "the field of the promoted design is calculated ... to look at what the search
found", but no focus was visible.

Causes:
- The field plane's colours were normalized to the field's largest value: 1027 Pa next to an element.
  The focus target's 96.45 Pa (the search's best objective, reproduced by the field) was a tenth of
  the scale, dark. The largest value beyond a wavelength from every element (315 Pa) is also next to
  the elements, so only the focus's own pressure can set a scale that shows it.
- The example's field plane had 41 x 41 samples on 70 x 100 mm: 2.5 mm against a wavelength of
  8.6 mm at 40 kHz, 3.4 samples a wavelength, and the panel warned the picture would look coarse.

## Implementation

- `src/app/DemoController.cpp`: a `show` step with `panel: acoustics` takes `scaleToPoint` (a probe or
  target id): the displayed acoustic field's colour scale becomes absolute, its top the field's
  pressure at that point. No field displayed, no such point or a zero pressure fail the step with
  the reason.
- `examples/optimization/a-acoustic-focal-array.resonant` (regenerated from its builder in
  `tests/core/test_optimization_examples.cpp`, `exampleA`): the field plane has 81 x 117 samples,
  0.875 mm, 9.8 samples a wavelength; the fixture shared with the other optimization tests is unchanged.
- `demos/sequences/demo-f-inverse-design.json` (10 to 11 steps): after the field, a step shows the
  Display tab with the field on the colour scale of the focus, narrated (the beam from the array to
  the target; next to the elements the field is stronger than the scale). Presenter notes, assets
  (preview at the final camera step), catalog regenerated.
- RES-DEMO-009 amended; `docs/demos/DEMO_SEQUENCE_FORMAT.md` documents `scaleToPoint`.

## Tests

- `AcousticsUiTest.ADemonstrationShowsTheFieldOnTheColourScaleOfItsFocus` (new): the example's field
  shown by a demonstration's steps on the scale of `ex-opt-a-focus` - absolute, its top the focus's
  pressure, under half the field's largest value, the description says ABSOLUTE, no coarse-picture
  warning; an unknown point fails the step with the reason. (In `test_acoustics_ui.cpp`:
  `test_demo_studio.cpp` is registered to REQ-CHAT-20261205-002.)
- `OptimizationExamples.*` (the example matches its builder), `OptimizationUi*`, Demo F's runner case
  and the demo studio's tests that run F's example pass.
- F's final view checked on a 1920 x 1080 frame of its own steps: the beam from the array to the
  green focus, the Display tab stating the absolute scale at 96.45 Pa.

## Regression impact and documentation

- The example's finer plane: the optimization evaluates the focus only (its run time is unchanged, about
  17 s); the field step computes 9477 samples instead of 1681. F's checks (96.45 Pa at the focus, best
  and promoted) are unchanged.
- The acoustic display's normalization is set only by a step that asks for it.
- RES-DEMO-009 amended; DEMO_SEQUENCE_FORMAT.md, F's presenter notes and the catalog updated.

## Test runs

- t2 20261206T064929-656916: PASS (core/unit 2046 cases, app/gui 318, app/gui-demos 46, audits, layering).

## Traceability

REQ-AUTO-20261206-002 -> RES-DEMO-009 -> WORK-000275 -> evidence (pending)

## Transitions

- 2026-12-06T11:48:54.462292+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T12:03:08.510975+00:00 active -> completed by agent-dev-20261204224355-fd84e4
