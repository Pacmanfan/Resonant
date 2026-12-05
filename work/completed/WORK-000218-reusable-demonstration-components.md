# WORK-000218: Reusable demonstration components

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-9-2-reusable-components-suppor-req-chat-20261128-045.md
**Requirements:** RES-DEMO-029
**Decision:** ADR-000313
**Evidence:** VER-000218

## Scope

Prompt 29 step 13 (section 9.2): reusable camera sequences, visualization presets, presentation
sequences, annotation sets, recording profiles and scientific data displays. The component format was
agreed with the track of REQ-CHAT-20261128-046 (demonstration packages, Kestrel) before it was
defined.

Audit of the request's items against master (after REQ-CHAT-20261128-044):

- Camera sequences. Existed: camera bookmarks shared by every demonstration (views, RES-DEMO-024,
  `demos/cameras/bookmarks.json`); camera shots were written into each sequence. Added: the
  `camera-sequence` component (camera steps with parameters), e.g. `orbit-reveal`.
- Visualization presets. Existed: the visualization workspace's presets (`layers` `preset`, layers for
  given datasets) and saved states within a session. Added: the `visualization-preset` component (one
  `visualization` or `layers` step with parameters), e.g. `acoustic-pressure`, `mode-shape`.
- Presentation sequences. Existed: tours (whole demonstrations in a row). Added: the
  `presentation-sequence` component (steps of any action with narration, paces, annotations), e.g.
  `section-opening`.
- Annotation sets. Existed: annotations written per step. Added: the `annotation-set` component, used by
  an annotation of kind `set`, e.g. `field-scale-legend`.
- Recording profiles. Existed: five built-in profiles in code (RES-DEMO-020). Added: the
  `recording-profile` component, registered after the built-in ones (never replacing one) and offered
  in Demo Studio, the workspace and a profile's export default, e.g. `square-1080`.
- Scientific data displays. Existed: `show` steps and `value` annotations reading a computed number.
  Added: the `data-display` component (steps showing a result with the run's numbers as callouts), e.g.
  `computed-number`.

## Implementation

- `src/core/demo/DemoComponents.{h,cpp}` (new): the format (`resonant.demo-component` v1), kinds,
  parameters and `instantiate`, `ComponentLibrary` and `loadComponents` (bundled, user; a user's by id
  over a bundled one), `expandComponents` (use steps and set annotations, ids `<use>.<step>`, internal
  references renamed, the use step's narration, caption, notes, annotations, transition and pace
  carried over, origin map), `buildComponentTimeline`, `recordingProfileOf`, `componentFromSteps`,
  `componentFromAnnotations`.
- `src/core/demo/Demo.{h,cpp}`: the `use` action and its check; the annotation kind `set` (`set`,
  `with`).
- `src/core/demo/Recording.{h,cpp}`: `addRecordingProfiles`, `allRecordingProfiles`;
  `findRecordingProfile` finds added profiles.
- `src/core/demo/DemoValidation.{h,cpp}`: the components part (expansion first; a user's component a
  warning); `ValidationEnvironment::components`.
- `src/core/demo/DemoAuthoring.cpp`: the `use` step template.
- `src/app/DemoController.{h,cpp}`: the component library (bundled and the user's folder), its recording
  profiles registered, `start()` expands a sequence's uses (refusing one it cannot expand), the
  reproduction record's `components`, `saveComponent`, `setUserComponentFolder`.
- `src/app/PresentationEditor.{h,cpp}`, `forms/PresentationEditor.ui`: Component + Use, Save as
  Component...; the timeline of uses; a run's steps mapped to the written ones; recording profiles of
  components in the Recording tab.
- `src/app/DemoStudioPanel.{h,cpp}`: the recording profiles refreshed with the library (components'
  after the built-in ones).
- `demos/components/` (new): `orbit-reveal`, `acoustic-pressure`, `mode-shape`, `section-opening`,
  `field-scale-legend`, `square-1080`, `computed-number`.

## Tests

- `tests/core/test_demo_components.cpp` (new): `DemoComponents.AComponentIsCheckedLikeTheStepsItBecomes`,
  `ParametersAreFilledInAndAMissingOneIsNamed`, `UsesExpandIntoOrdinaryStepsOfEveryKind`,
  `TheTimelineLaysOutAUseAsTheStepsItBecomes`, `ARecordingProfileComponentIsARecordingProfile`,
  `ComponentsAreMadeFromStepsAndAnnotations`, `EveryBundledComponentIsValidAndEveryKindHasOne`.
- `tests/app/test_demo_components.cpp` (new): `DemoComponentsTest.ASequenceOfComponentsRunsAndItsRunRecordsThem`,
  `RecordingProfilesAndTheUsersComponentsAreOffered`, `TheWorkspaceUsesAndSavesComponents` (wall clock:
  order of events only).

**Test-Run:** 20261204T025302-162073

The t2 run: PASS, every group (core/unit 1808 cases in four shards with `DemoComponents.*`,
`DemoAuthoring.*` and `DemoValidation.*`; app/gui 251 with `DemoComponentsTest.*` and
`DemoAuthoringTest.*`; app/gui-demos 18; audits, layering).

## Regression impact and documentation

- Sequences without uses behave as before (expansion returns them unchanged); the engine, recorder and
  run states see only ordinary steps.
- Documentation: `docs/requirements/automation.md` (RES-DEMO-029; RES-DEMO-028's ninth part), ADR-000313,
  `docs/demos/REUSABLE_COMPONENTS.md` (new), `docs/demos/DEMONSTRATION_AUTHORING.md`,
  `docs/demos/DEMO_SEQUENCE_FORMAT.md`, `docs/demos/DEMO_SYSTEM_ARCHITECTURE.md`,
  `docs/demos/DEMO_STUDIO_GAP_REPORT.md`, `demos/README.md`, `help/src/ui/demo-studio.md`,
  `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `DECISIONS.md`, `docs/decisions/decisions.txt`,
  `docs/requirements/requirements.txt`.
- Limitations (documented): one level (components do not use components); `--recording-profile` knows
  only the built-in profiles before the library loads; a use step's failure behaviour does not pass to
  its steps.

## Traceability

REQ-CHAT-20261128-045 -> RES-DEMO-029 -> WORK-000218 -> evidence (pending)

## Transitions

- 2026-12-04T07:18:50.340221+00:00 created in active by agent-dev-20261204005840-ea6028
- 2026-12-04T08:14:06.295305+00:00 active -> completed by agent-dev-20261204005840-ea6028
