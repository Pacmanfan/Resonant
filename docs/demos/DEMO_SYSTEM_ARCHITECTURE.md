# Demonstration system architecture

**Requirements:** RES-DEMO-001..031. **Decisions:** ADR-000215, ADR-000240, ADR-000246, ADR-000252, ADR-000280, ADR-000296, ADR-000297, ADR-000305, ADR-000306, ADR-000308, ADR-000309, ADR-000310, ADR-000311, ADR-000313, ADR-000317, ADR-000320.
**Prompt 29 (Demo Studio evolution):** the audit and gap report is `DEMO_STUDIO_GAP_REPORT.md`; one track owns the schema, the engine and the timeline while the milestone's steps are processed (ADR-000296).

```text
demos/                     profiles, sequences, presenter notes, assets, manifest (data)
demos/tours/               tours: several demonstrations in sequence
demos/cameras/             camera bookmarks every demonstration can use (RES-DEMO-024)
demos/components/          reusable components: camera sequences, visualization presets, presentation
                           sequences, annotation sets, recording profiles, data displays (RES-DEMO-029)
src/core/demo/Demo         formats: profile (with its definition and numerical verification
                           criteria), sequence, run manifest; validation; library; SHA-256
src/core/demo/RunState     the run's states and their transitions, run modes, step operations,
                           which failed steps may let a run go on
src/core/demo/Narration    the voice of a narration: source order, voice command, WAV duration, cache names
src/core/demo/Recording    the video: frame list and encoder arguments from frames and clips;
                           the frame clock; two recordings compared; the encoder's settings
                           and progress; recording profiles; the presentation package's texts
src/core/demo/Tour         tours: format, optional stops, the introduction step
src/core/demo/Versioning   the formats' versions and histories, the migration chain, a migrated
                           file's text (DEMO_VERSIONING.md)
src/core/demo/Package      demonstration packages: plan, write, check, import, the user's imported
                           demonstrations (DEMO_PACKAGES.md)
src/core/demo/Coverage     the coverage registry (demos/coverage.json) assessed against the
                           demonstrations, and its report (DEMO_COVERAGE_SYSTEM.md)
src/core/demo/Assets       the assets of every demonstration with their provenance, the asset
                           records (demos/assets/<id>/assets.json), result summaries and the
                           generated catalog (DEMO_ASSETS.md, DEMO_CATALOG.md)
src/core/demo/CameraChoreography  camera shots: keyframes, easing, transitions, paths, operations,
                           bookmarks and camera safety; pure mathematics (CAMERA_CHOREOGRAPHY.md)
src/core/demo/PresentationTimeline  a sequence laid out in time (nine lanes, open waits) and the
                           presentation editor's checked changes (PRESENTATION_SEQUENCES.md)
src/core/demo/VisualizationChoreography  layer transitions, spotlights, the views' synchronization
                           check, the choreography's checks (VISUALIZATION_CHOREOGRAPHY.md)
src/core/demo/ScientificAnimation  what a dataset's time is (transient, reconstructed, harmonic, modal),
                           the one clock of a playback, how layers follow it, the graph
                           (SCIENTIFIC_ANIMATION.md)
src/core/demo/DemoAuthoring  the authoring workspace's checked edits: steps from templates, content,
                           notes, camera keys, visualization states, the profile (DEMONSTRATION_AUTHORING.md)
src/core/demo/DemoValidation  a demonstration checked before a run against what the installation
                           provides: engines, datasets, geometry, visualization, dependencies,
                           camera, recording, output, components
src/core/demo/DemoComponents  reusable components: the format, parameters, `use` steps and `set` annotations
                           expanded, the timeline of uses, components from steps (REUSABLE_COMPONENTS.md)
src/app/DemoController     the engine: runs steps with the application's commands, waits for events;
                           narration pacing, Back, clips, video assembly, tours
src/app/CameraDirector     plays a camera shot in the viewport, on the wall clock or frame by frame
src/app/TransitionOverlay  a step's scene transition: the picture dissolves or fades (never the data);
                           a comparison's dissolve or wipe with the states' names
src/app/LayerAnimator      plays layer transitions through the visualization workspace, frame by frame
src/app/SimulationAnimator plays a scientific animation: every view set from one clock and read back;
                           the clock's statement and graph painted over the viewport
src/app/AnnotationOverlay  a step's annotations over the window, screen or world anchored, timed
src/app/PresentationEditor the authoring workspace around the presentation timeline
                           (forms/PresentationEditor.ui, TimelineView)
src/app/NarrationOverlay   the narration over the window (forms/NarrationOverlay.ui)
src/app/NarrationVoice     runs the voice command, espeak-ng and the audio player
src/app/DemoStudioPanel    Demo Studio (forms/DemoStudioPanel.ui)
src/app/DemoAssetCapture   a demonstration's preview, thumbnail and result summary from a run
src/app/PresenterOverlay   the presenter bar (forms/PresenterOverlay.ui)
src/main/main.cpp          --run-demo, --run-tour, --demo-video, --demo-voice, --demo-frames,
                           --demo-clock, --compare-demo-runs, --recording-profile, --demo-crf,
                           --demo-bitrate, --demo-preset, --demo-antialiasing,
                           --demo-render-quality, --demo-package, --migrate-demo, --export-demo,
                           --import-demo, --demo-coverage, --capture-screenshots,
                           --run-workflow, --presenter, --window-size
                           --demo-assets, --demo-preview-step, --demo-catalog
tools/narration/           voice commands for local speech engines (none bundled)
tools/demo/                benchmarks of the demonstrations (DEMO_REGRESSION_TESTING.md)
```

The demonstration infrastructure is separate from the physics: `src/core/demo`
includes no physics module (layering rule), and the controller calls the same
panel and controller functions a user's clicks call.

## Engine

`DemoController` runs one step at a time from the event loop. Immediate steps
(open, workspace, select, camera, visualization, show, help, capture,
project-action, experiment-data, promote, expect, presenter) finish at once.
Waiting steps:

| Step | Waits for |
|---|---|
| `run` | the jobs the step started (seen in the job manager before and after the call) to finish, and the controller's completion signal (`resultsChanged`, `runFinished`), connected before the call; a failed or cancelled job fails the step at once |
| `workflow` | its `WorkflowJob`; the result is applied as one undoable change |
| `python` | the worker's `done` for the request |
| `playback` | the scientific animation's end (its playback length on the run's clock); a view that left the clock fails it |
| `pause` | the presenter's **Next** (unattended runs pass it and record that) |
| any narrated step | after its action: the presenter's **Next** (step by step), or the end of its narration (following the narration); nothing when the run has no pacing |
| the end of a recorded run | `ffmpeg` assembling the video, before the run is reported finished |

Each step has a time limit (`timeoutSeconds`): it bounds failure only; on
expiry the step fails and what it started is cancelled. A step's `expect`
checks are evaluated after it. A failure stops the run; the steps not reached
are recorded as skipped. Only a step that is neither a calculation nor a check
may continue after it failed. **Stop** cancels the running step's jobs (or
interrupts Python) and records the run as cancelled. **Restart** runs the same
sequence again. An unattended run of a profile with a time budget is stopped
when it exceeds it and recorded as failed.

**Run state (RES-DEMO-023, ADR-000297).** The engine does not store its state:
`derivedState()` reads it from what it is doing (preparing, the step index, a
pause, the presenter wait, whether frames are taken, the run's status).
`publishState()` is called wherever that changes. It records each change in
the manifest's `states`, checks it against `canTransition()` and emits
`stateChanged`. Demo Studio shows the state and the run mode. Every step's
`operations` (`stepOperations()`) are recorded with it.

**Definition and verification (RES-DEMO-022).** The profile's initial
`camera` and `visualization` are applied after the first `open-project` step
(or before the first step when none opens a project). Its verification
criteria are evaluated after the last step against the results the steps
recorded and the files the `export` steps wrote. A failing criterion makes the
run `failed`. The manifest's `definition` and `verification` record both.

**Failure recovery.** A failed run writes `failure.json` into its run folder
(`preserveFailure()`). It then restores a safe state (`restoreSafeState()`):
field animations, the wave experiment and the bell presentation are stopped,
and presenter mode is left when a step of the run switched it on.

## Recording and scenarios (REQ-CHAT-20261128-011)

- **Captions.** Steps carry captions with a provenance (computed, idealized,
  synthetic, measured, explanatory), shown in the status bar and recorded in
  the manifest.
- **Exports.** `export` steps write read-only automation calls into the run
  folder, through the same dispatcher every client uses.
- **Frames.** `--demo-frames` captures the window at a fixed rate, each frame
  tied to its time and step.
- **Application output.** The manifest states that the run folder holds only
  application output.
- **Scenarios.** The flagship scenarios (`demos/scenarios/*.json`,
  `demo/Scenario`) name the capability each stage would use. The tests check
  every name against the application's catalogs (`DEMO_SCENARIOS.md`).

## Determinism

Fixed, versioned example projects (their SHA-256 is recorded), stable object
ids, explicit camera and visualization steps, fixed solver settings in the
projects, seeds recorded in optimization problems, event-based waiting, a
default layout (automated runs and tours do not restore the user's layout). Two runs
from a clean start give identical calculated values (tested;
`tests/app/test_demo_studio.cpp`).

**The frame clock** (RES-DEMO-019). On the wall clock a timer takes the frames.
On the frame clock the scheduler in `DemoController` takes them, one at a time
from the event loop. It takes a frame while a step is shown for a duration (a
narration's hold, an animation segment playing, the one frame every finished
step owes), and stands still while a calculation runs or the presenter is
awaited. Before each frame it advances the wave experiment and the field
animations by `1 / fps`; `FrameClock` (`src/core/demo/Recording`) counts whole
frames. The run's time (`runSeconds()`) is that clock, so narration and sound
times, holds, subtitles and the video's frame list all follow it. The
manifest's `reproduction` entry records what a run depends on, and
`compareRecordings` checks two runs against each other (`--compare-demo-runs`).

**Recording quality** (RES-DEMO-020). A `RecordingProfile` (`src/core/demo/Recording`)
names the picture's size, rate, encoder settings, antialiasing, rendering
quality, clock and composition. `DemoController` applies it, sizes the window
for the run and records what was used (`recording`). The encoder runs with
`-progress pipe:1`; `readEncoderProgress` turns its lines into the progress
that Demo Studio and the command line show. The video is written under a
temporary name and checked by `ffprobe`. `writePackage` copies what a
presentation needs into `package/`; its texts (`presentationManifest`,
`resultSummary`, `reproductionInstructions`) are core functions over the run
manifest. The viewport's antialiasing is a property of its OpenGL format:
`render::setViewportSamples` sets it before the window opens.

## Data safety

A demonstration opens its own project (the user is asked about unsaved
changes first). An imported demonstration lives in the user's demonstrations
folder, never among the resources; its paths resolve there first. A
demonstration package leaves out the user's own files unless the user
authorizes them, and never records where they lie (`DEMO_PACKAGES.md`). Steps that store data next to the project use
`copyToRunDirectory`, so nothing is written among the bundled examples. No
step can authorize a physical output.
