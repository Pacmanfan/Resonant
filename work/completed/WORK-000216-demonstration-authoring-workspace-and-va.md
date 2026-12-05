# WORK-000216: Demonstration authoring workspace and validation before a run

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-ix-demonstration-authorin-req-chat-20261128-044.md
**Requirements:** RES-DEMO-028
**Decision:** ADR-000311
**Evidence:** VER-000215

## Scope

Prompt 29 step 12 (PART IX, sections 9.1 and 9.3): an authoring workspace in Demo Studio, and a
demonstration checked before it runs. Section 9.2 (reusable components) is REQ-CHAT-20261128-045.

Audit of the request's items against master (REQ-CHAT-20261128-034..038 landed):

- 9.1 editor. Existed: the presentation editor (`src/app/PresentationEditor`, RES-DEMO-025) with the
  timeline, play/pause/stop/restart/loop/scrub/zoom, and edits of a step's duration, pace, place,
  scene transition and annotation times; Save Sequence As. Timeline events existed as those edits
  (`positionNarration` existed in `src/core/demo/PresentationTimeline` without a control). Camera
  bookmarks (Go, Save View) in Demo Studio. Added, in the same editor (the authoring workspace):
  - demonstration metadata and initial configuration (Demonstration tab: name, status,
    description, audience, domain, objective, learning objectives, limitations, duration, project,
    workspace, initial camera, initial visualization, simulation, time budget; Save Profile As);
  - sequence steps (Add Step from an action template, Duplicate, Remove, New Demonstration; the
    Content tab writes id, description, time limit, failure behaviour, caption and provenance,
    narration, parameters, expected state, annotations; renames followed);
  - camera keyframes (Camera tab: keys from the viewport's camera, set, removed, viewed);
  - visualization states (Visualization tab: a visualization step's domain, quantity and
    animation; the workspace's layers as a `layers` ensemble state);
  - timeline events (the narration's start added to the Timing tab; markers as `marker` steps);
  - presenter notes (Notes tab: text, talking points, explanation, key results, warnings,
    suggested narration duration);
  - recording configuration (Recording tab: the profile's default recording profile and package).
- 9.3 validation. Existed: the file checks (`DemoSequence::validate`, first problem only;
  `DemoProfile::validate`; `checkDefinition`; camera and visualization parameter checks) and the
  library's check of voice-over files. Nothing checked a demonstration against the machine. Added:
  `src/core/demo/DemoValidation` with eight parts (physics engines, datasets, geometry references,
  visualization references, step dependencies, camera paths, recording configuration, output
  locations), errors and warnings, every problem named with its part and step; Demo Studio's
  Check; Run, tour stops and the workspace's Play refuse errors; every run manifest records the
  report (`validation`).

## Implementation

- `src/core/demo/DemoAuthoring.{h,cpp}` (new): `stepToJson`/`stepFromJson`, `stepTemplate`,
  `insertStep`, `removeStep`, `duplicateStep`, `replaceStep` (renames followed), `setStepNotes`,
  `setStepParams`, `cameraKeys`, `cameraKey`, `setCameraKeys`, `visualizationState`,
  `editProfile`, `newDemonstration`; each returns the checked demonstration or the reason.
- `src/core/demo/DemoValidation.{h,cpp}` (new): `ValidationEnvironment`, `validateDemonstration`,
  `ValidationReport` (summary, JSON), `runKinds`, `physicsEngines`, `engineOf`.
- `src/core/demo/Demo.{h,cpp}`: the run manifest's `validation`.
- `src/app/DemoController.{h,cpp}`: `validationEnvironment` (engines, Python through
  `pythonLaunch`, workflows, project files' scene objects, the open project, bookmarks, recording,
  encoder and voice tools, output folder and free space), `validate`, `lastValidation`;
  `startProfile` and tour stops refuse errors, `start` records the report; `viewportCamera`,
  `showCamera`, `workspaceLayers` for the workspace.
- `src/app/PresentationEditor.{h,cpp}`, `forms/PresentationEditor.ui`: the authoring workspace
  (step bar; Timing, Content, Camera, Visualization, Notes, Demonstration, Recording, Validation
  tabs); Play checks first.
- `src/app/DemoStudioPanel.{h,cpp}`, `forms/DemoStudioPanel.ui`: Author... (was Timeline...),
  Check, the refusal's reason in the status line.

## Tests

- `tests/core/test_demo_authoring.cpp` (new): `DemoAuthoring.StepsAreAddedDuplicatedRemovedAndRewrittenOnlyWhileTheSequenceStaysValid`,
  `DemoAuthoring.NotesCameraKeysAndVisualizationStatesAreWrittenIntoTheSequence`,
  `DemoAuthoring.TheProfileIsEditedAndANewDemonstrationStartsValid`,
  `DemoValidation.EveryPartFindsWhatIsMissingAndNamesIt`,
  `DemoValidation.EveryBundledDemonstrationIsReadyToRun`.
- `tests/app/test_demo_authoring.cpp` (new):
  `DemoAuthoringTest.TheWorkspaceEditsStepsCameraKeysNotesVisualizationAndTheProfile`,
  `DemoAuthoringTest.ADemonstrationIsCheckedBeforeItRunsAndTheProblemsAreNamed` (wall clock: order
  of events only).

**Test-Run:** 20261204T015443-3997193

The t2 run: PASS, every group (core/unit 1785 cases in four shards with `DemoAuthoring.*` and
`DemoValidation.*`; app/gui 243 with `DemoAuthoringTest.*` and `PresentationTimelineTest.*`;
app/gui-demos 18, every bundled demonstration run through Run's check; audits, layering).

## Regression impact and documentation

- Sequences, profiles and the engine behave as before; `start()` of an own sequence still runs a
  deliberately failing sequence (failure-recovery tests). A library demonstration with errors is
  no longer started; every bundled demonstration passes the check.
- Documentation: `docs/requirements/automation.md` (RES-DEMO-028), ADR-000311,
  `docs/demos/DEMONSTRATION_AUTHORING.md` (new), `docs/demos/PRESENTATION_SEQUENCES.md`,
  `docs/demos/DEMO_SEQUENCE_FORMAT.md`, `docs/demos/DEMO_SYSTEM_ARCHITECTURE.md`,
  `docs/demos/DEMO_STUDIO_GAP_REPORT.md`, `help/src/ui/demo-studio.md`, `IMPLEMENTATION_STATUS.md`,
  `docs/README.md`, `DECISIONS.md`, `docs/decisions/decisions.txt`,
  `docs/requirements/requirements.txt`.
- Limitations (documented): camera safety is checked when a shot is planned during the run; datasets
  the run produces are not checked before it; objects created by project actions, workflows or
  Python are warnings; every engine is compiled in, so the engine check finds unknown calculations,
  Python and workflows; a step's content is edited as its JSON.

## Traceability

REQ-CHAT-20261128-044 -> RES-DEMO-028 -> WORK-000216 -> evidence (pending)

## Transitions

- 2026-12-04T06:27:55.267984+00:00 created in active by agent-dev-20261204005840-ea6028
- 2026-12-04T07:13:35.501375+00:00 active -> completed by agent-dev-20261204005840-ea6028
