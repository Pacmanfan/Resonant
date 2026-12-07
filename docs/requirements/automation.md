# Python API, Scripting, Automation, Plugins, In-App Help and Demonstrations

**Owner of:** `RES-PY-001..011`, `RES-AUTO-001..008`, `RES-PLUG-001..008`, `RES-HELP-001..012`, `RES-DEMO-001..020`
**Source:** REQ-CHAT-20261126-010 (Prompt 14, "Python API, scripting, automation, extensibility, comprehensive HTML help and demonstrations")
**Refines:** `product.md` (scripting and automation), `optimization.md` RES-OPT-024 (JSON / CSV exchange for Python, kept)
**Decisions:** ADR-000215
**Documents:** `docs/python/`, `docs/automation/`, `docs/plugins/`, `docs/help/`, `docs/demos/`, `docs/reference/ANALYST_REFERENCE_AUDIT.md`
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

## Python API

### RES-PY-001 — A documented, versioned public Python API

The `resonant` package (`python/resonant/`) is the public API, version
major.minor (1.0), with `require(major, minor)`. It is organized by domain
(project, scene, geometry, materials, acoustics, mechanics, electromagnetics,
simulation, optimization, experiments, measurements, automation, analysis,
reporting, visualization, io, plugins, app). Python stays optional: the
application and the core build and run without it.
*Verification:* `ApiBasics.test_versions_and_requirements`; `PythonApi.ThePackageTestsPassAgainstThisBuildsModule` (skipped with the reason when not built).

### RES-PY-002 — No physics in Python

Every calculation the API offers runs in the C++ core through the native
module `_resonant` (pybind11); Python adds conveniences only.
*Verification:* `Simulations.*` compare the API's results with the core's known values.

### RES-PY-003 — Safe object lifetimes

Objects are referred to by id and looked up on every access; a removed
object raises `resonant.Error`; a reference keeps its project alive; copies
are deep. *Verification:* `ApiBasics.test_objects_have_safe_lifetimes`.

### RES-PY-004 — Construction, configuration, simulation and results

Python constructs every scene object type, configures components through
validated patches and settings, runs acoustic fields and pressures, the
full-wave solver, modal and harmonic analyses, antenna analysis, patterns,
steering and tapers, optimization (with promotion), workflows and experiment
validation, and reads results as NumPy arrays and dicts.
*Verification:* `ApiBasics.*`, `Simulations.*`, `OptimizationAndAutomation.*`, `Reporting.*`.

### RES-PY-005 — Errors, cancellation, threads

Core failures raise `resonant.Error` with the core's message; long calls
take progress and cancel callbacks and release the GIL; independent projects
run in parallel threads. *Verification:* `Simulations.test_errors_are_reported_not_hidden`, `test_long_running_simulations_can_be_cancelled`, `Threads.*`.

### RES-PY-006 — Changes to the open project are one undoable step

A script's changed copy of the project is applied as one composite of the
ordinary commands; undo restores the project exactly; what has no command is
reported. *Verification:* `ProjectChange.AChangedCopyBecomesOneUndoableStep`; `PythonUiTest.AppApplyIsOneUndoableChangeOfTheOpenProject`.

### RES-PY-007 — Interactive console

A console with the open project (a copy), the API and `app`: command
execution, multi-line input, highlighting, completion, history, error
reporting, inspection, help, script files, results.
*Verification:* `PythonUiTest.TheConsoleRunsCodeWithMultiLineInputErrorsAndInspection`.

### RES-PY-008 — Execution in a worker process; the interface never blocks

Console, editor and Python plugins run in a separate worker process; a long
script never blocks the interface; Stop interrupts it; a dead worker leaves the
application and the project intact. *Verification:* `PythonUiTest.ALongScriptIsInterruptedAndNeverBlocksTheInterface`, `AWorkerThatDiesLeavesTheApplicationAndProjectIntact`; `WorkerProtocol.*`.

### RES-PY-009 — Script editor

Highlighting, line numbers, indentation, completion, open / save, run, run
selection, stop, error navigation, templates, examples, scripts stored in the
project, user scripts outside the application's files.
*Verification:* `PythonUiTest.TheScriptEditorRunsScriptsAndSelectionsAndPointsAtErrors`.

### RES-PY-010 — Not a sandbox; no hardware

Scripts and plugins run with the user's permissions and are described as
such; the worker cannot start a physical output.
*Verification:* review of `docs/python/PYTHON_EXECUTION_ARCHITECTURE.md`; the worker has no device interface (`python/resonant/worker.py`).

### RES-PY-011 — Example scripts that run

At least seven example scripts with real results; every one runs to the end.
*Verification:* `ExampleScripts.test_every_example_runs`.

## Automation

### RES-AUTO-001 — One automation framework, domain independent

Workflows and actions live in `src/core/automation` (no physics domain);
actions are registered in `src/core/coupling`.
*Verification:* `tools/check_layering.py`.

### RES-AUTO-002 — Workflow definitions

`resonant.workflow` v1: identity, version, requirements, typed parameters
with units, steps (action, parameters, condition, repetition, dependencies,
failure behaviour), outputs, expected duration, help topics.
*Verification:* `Automation.WorkflowsRoundTripAndInvalidOnesAreRefused`.

### RES-AUTO-003 — Execution semantics

Parameter and output substitution with types, conditions, repetition,
dependencies, stop or continue on failure, cancellation between steps.
*Verification:* `Automation.ParametersAndReferencesResolveWithTheirTypes`, `ConditionsDependenciesRepetitionAndFailuresAreHonoured`, `CancellationStopsBetweenSteps`.

### RES-AUTO-004 — Background runs on a snapshot, recorded

Workflows run as jobs on a copy of the project; the result is applied as one
undoable change; every run is recorded in the project (last 50).
*Verification:* `Automation.AJobWorksOnItsOwnSnapshotAndHistoryIsKept`; `PluginsUiTest.AWorkflowFromAPluginRunsAsOneUndoableRecordedChange`.

### RES-AUTO-005 — Reusable engineering templates

Acoustic, mechanical, electromagnetic and optimization templates that run
with real actions. *Verification:* `Automation.TheAcousticTemplate...`, `TheMechanicalTemplate...`, `TheElectromagneticTemplates...`, `TheReflectorTemplate...`.

### RES-AUTO-006 — Front ends

Workflows run from Python, the Workflows dialog, the command line
(`--run-workflow`) and Demo Studio. *Verification:* `OptimizationAndAutomation.test_workflows_run_with_real_actions`; the GUI tests above.

### RES-AUTO-007 — Every scene object type from automation

Actions add and change every scene object type with validated component
patches. *Verification:* `Automation.SceneObjectsOfEveryTypeCanBeAddedAndChanged`.

### RES-AUTO-008 — No hardware from automation

No action drives hardware; experiments with outputs run only from the
Experiments panel with authorization. *Verification:* review of `WorkflowActions.cpp`; `DemoController` never authorizes.

## Plugins

### RES-PLUG-001 — Plugin model and manifest

Plugins are folders with `plugin.json` (id, name, version, author,
description, license, supported Resonant versions, plugin API version, kind,
entry, dependencies, requirements, extension points, declared permissions).
*Verification:* `Plugins.ManifestsAreChecked`.

### RES-PLUG-002 — Discovery and validation

Search paths; validation of manifests, versions, API version, Resonant range,
requirements, entries, duplicate ids and dependencies, with a state and a
reason per plugin. *Verification:* `Plugins.DiscoveryValidatesEveryPluginAndLoadsNothingUnasked`.

### RES-PLUG-003 — Explicit enabling

Nothing loads unless the user enabled it (persisted configuration; effective
on reload). *Verification:* `Plugins.DiscoveryValidatesEveryPluginAndLoadsNothingUnasked`; `PluginsUiTest.TheDialogShowsEveryPluginAndLoadsOnlyWhatIsEnabled`.

### RES-PLUG-004 — Extension points

Workflow templates (workflow packs, native plugins), geometry generators,
analyses and measurement importers (Python plugins).
*Verification:* `Plugins.AnEnabledWorkflowPluginAddsWorkflowsThatRunWithRealActions`; `PythonPlugins.*`.

### RES-PLUG-005 — Failures are reported and contained

A failing plugin (broken manifest, wrong API, missing dependency, bad
library, raising `register`) is reported with its reason and leaves the
project and the other plugins untouched; deliberately failing test plugins
exist. *Verification:* `Plugins.AFailingNativePluginIsReportedAndOthersStillLoad`; `PluginsUiTest.*`; `PythonPlugins.test_a_failing_plugin_raises_with_its_reason`.

### RES-PLUG-006 — Stable interfaces

Plugin API version 1; a C ABI host table versioned by size; versioning rules
documented. *Verification:* `docs/plugins/PLUGIN_API_REFERENCE.md`; `Plugins.DiscoveryValidates...` (wrong API refused).

### RES-PLUG-007 — Example plugins

A Python geometry generator, an analysis, a measurement importer and a
workflow pack. *Verification:* `PythonPlugins.*`; `Plugins.AnEnabledWorkflowPlugin...`.

### RES-PLUG-008 — Security stated, hardware excluded

Plugins are not sandboxed and the UI says so; no plugin interface starts a
physical output. *Verification:* the Plugins dialog's warning (`forms/PluginsDialog.ui`); review.

## In-app help

### RES-HELP-001 — An integrated, offline HTML help

A help window built into the application, working without a network.
*Verification:* `HelpUiTest.*`.

### RES-HELP-002 — One source, generated output

Markdown sources in `help/src` with stable topic ids; HTML, navigation and
search are generated by the build (both build systems); generated output is
never edited or committed. *Verification:* `Help.TheStrictBuildOfTheHelpSourcesPasses`.

### RES-HELP-003 — Navigation

Contents, breadcrumbs, back / forward, previous / next, sections, related
topics, cross-references. *Verification:* `HelpUiTest.NavigationBreadcrumbsHistoryAndReadingOrder`; `Help.TheIndexAnswersLookupsNavigationAndSearch`.

### RES-HELP-004 — Search

Full-text, offline, ranked, with highlighted terms and prefix matching.
*Verification:* `HelpUiTest.SearchRanksAndHighlightsOffline`; `Help.TheIndexAnswersLookupsNavigationAndSearch`.

### RES-HELP-005 — Images, mathematics, code

Screenshots load from the help's files and open full size; equations are
readable; code examples are shown verbatim. *Verification:* `HelpUiTest.ImagesMathematicsAndAMissingTopic`.

### RES-HELP-006 — A missing topic and a missing build are handled

*Verification:* `HelpUiTest.ImagesMathematicsAndAMissingTopic`, `TheHelpWorksFromAnInstalledLayout`; `Help.AMissingBuildIsReportedClearly`.

### RES-HELP-007 — Content

Pages for every category of the request (getting started, core concepts,
acoustics, mechanics, electromagnetics, simulation, experiments, optimization,
Python and automation, UI reference, troubleshooting, technical reference),
each with an implementation status; feature pages explain use, parameters,
results, mistakes, limitations and related topics.
*Verification:* the strict build (status required); `docs/help/DOCUMENTATION_COVERAGE.md`.

### RES-HELP-008 — Context-sensitive help from a central registry

F1 opens the topic of the panel, tab, editor or dialog in use; topics come
from one registry (`src/app/HelpTopics.cpp`), never from file paths in UI
code; failure messages lead to troubleshooting topics.
*Verification:* `HelpUiTest.ContextHelpOpensTheTopicOfThePanelInUse`.

### RES-HELP-009 — Real screenshots, captured reproducibly

Screenshots are captured from the running application by a manifest of
Demo Studio steps, with stable names, page associations, annotated copies
beside the originals, and no private data.
*Verification:* `DemoStudioTest.ACaptureWritesTheImageAndItsAnnotatedCopy`; `resonant --capture-screenshots` (evidence).

### RES-HELP-010 — Validation of links and screenshots

Broken links, missing anchors, unknown related topics, missing images,
screenshots outside the manifest, manifest entries for missing pages and
screenshots on unavailable features are build errors.
*Verification:* `Help.BrokenLinksMissingImagesAndScreenshotsAreDetected`.

### RES-HELP-011 — Generated API reference

The Python API reference page is generated from the package and kept current.
*Verification:* `ApiReference.test_the_generated_reference_is_current`.

### RES-HELP-012 — Measured documentation coverage; packaged with the application

A coverage report per major feature (topic, status, screenshots, examples,
demonstrations, Python API), kept current; the help is installed with the
application and works from the installation.
*Verification:* `ApiReference.test_the_documentation_coverage_report_is_current`; `HelpUiTest.TheHelpWorksFromAnInstalledLayout`; `resonant --check-help` from an installation (evidence).

*Amended 2026-12-06 (REQ-CHAT-20261205-001):* the report covers the features
added since the first release too, and states its gaps from the data (features
without a screenshot or a demonstration) instead of a fixed list. The help's
start page and its introduction lead to every area the help documents, and the
Demo Studio topic lists every bundled demonstration with the topic that explains
what it shows. `tools/help/coverage.py --check` fails when a demonstration is
missing from that list or its topic does not exist, and when a capability of the
demonstration coverage registry names no help topic although one documents it.
*Verification:* `ApiReference.test_the_documentation_coverage_report_is_current`
(it runs the check); `DemoCoverage.TheBundledCoverageHasNoProblemAndItsReportIsCurrent`.

## Demonstrations

### RES-DEMO-001 — Demo Studio

A demonstration environment in the application, separate from the physics.
*Verification:* `tools/check_layering.py`; `DemoStudioTest.*`.

### RES-DEMO-002 — Profiles

Profiles with id, story (problem, configuration, calculation, meaning,
inspection, value, assumptions), audience, domain, status, project, workspace,
requirements, data, sequence, expected results, camera and visualization,
screenshots, notes, duration, completion criteria, limitations.
*Verification:* `Demo.EveryBundledDemonstrationLoadsAndTellsItsStory`.

### RES-DEMO-003 — Sequences of application-level steps

Explicit steps with stable ids, description, action, parameters, expected
state, time limit, failure behaviour, notes and screenshot; no screen
coordinates. *Verification:* `Demo.BrokenSequencesAndProfilesAreRefusedWithTheReason`.

### RES-DEMO-004 — Event-based waiting; failures never hidden

Steps wait for jobs, controller signals, the worker or the presenter, never a
fixed delay; a failed simulation fails its step; a time limit fails a step.
*Verification:* `DemoStudioTest.AFailingSimulationFailsItsStepAndATimeLimitIsEnforced`, `StopCancelsTheRunningSimulation`.

### RES-DEMO-005 — Reproducible

The same demonstration from a clean state calculates the same values.
*Verification:* `DemoStudioTest.ARunIsReproducibleAndRecordedInItsManifest`.

*Amended 2026-12-04 (REQ-CHAT-20261128-056): what a difference between two
recordings means.* Every difference `compareRecordings` (and
`--compare-demo-runs`) finds is classed: scientific (the configuration,
versions, solvers, datasets, seeds; the steps' outcomes, results, captions,
narration and sounds; the simulated instant a frame shows), presentation (the
clock, the camera, the visualization settings, the frames' times, steps, views
and callouts, their number, the video's properties) or rendering (a frame's
pixels only). Two recordings whose only differences are rendering ones are
scientifically reproduced with an acceptable rendering variation; a scientific
difference never is. The comparison states its verdict and the count of each
class. A bundled demonstration recorded twice on the frame clock from identical
configurations is reproduced frame by frame.
*Verification:* `DemoRecordingChecks.*` (`tests/core/test_demo_recording_checks.cpp`), `DemoRegressionTest.ABundledDemonstrationRecordedTwiceIsReproducedFrameByFrame`; `docs/demos/DEMO_REGRESSION_TESTING.md`.

### RES-DEMO-006 — Real capabilities only

Every result is calculated in the run; synthetic data is labelled; partial
demonstrations say what remains. *Verification:* `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`; `Demo.EveryBundledDemonstration...` (G partial).

### RES-DEMO-007 — Presenter mode

A clean layout with step instructions, notes, progress, pause / resume, next,
restart and exit that keeps the project.
*Verification:* `DemoStudioTest.PresenterModeHidesAndRestoresTheLayoutAndKeepsTheProject`, `NarrationPausesWaitForThePresenterAndRestartRunsAgain`.

### RES-DEMO-008 — Run manifests

Profile, sequence version, application version, project and its SHA-256,
solver settings, screenshots, notes, status, timestamps, per-step outcomes.
*Verification:* `Demo.RunManifestsCarryWhatARecordingNeeds`; `DemoStudioTest.ARunIsReproducibleAndRecordedInItsManifest`.

### RES-DEMO-009 — The initial demonstrations A–H

Overview, acoustic focusing, passive focusing, mechanical resonance, RF
antennas, inverse design, experimental correlation (partial), Python
automation.

Upgraded to the presentation system without changing their scientific
objectives (REQ-CHAT-20261128-047; `docs/demos/DEMOS_A_TO_H_UPGRADE.md`):
- **Definition.** Each gives its whole definition (RES-DEMO-022) and checks
  numbers it computes against independent references: the pressure at the
  targets of A, B, F and H against the coherent sum of the elements'
  pressures (the sum of A_i / r_i from the array's geometry, within 1 %); C's
  field maximum on the paraboloid's axis; D's first mode against the Euler-Bernoulli cantilever; E's
  directivity against the half-wave dipole's 1.643 and its input resistance
  against 73.1 ohm; F's best focal pressure against the analytical optimum
  (the coherent sum of A_i / r_i); G's calibrated permittivity and loss
  tangent against the values its synthetic data were generated with. An
  acoustic field step records its maximum and where it lies, the same beyond
  one wavelength from every source, the pressure at every probe and target,
  the grid spacing and the frequency; an antenna analysis its input impedance, directivity and
  frequency.
- **Presentation.** Camera cuts become eased shots (a pose stays only where
  it repeats the initial view), with orbits round C's reflector and E's
  dipole; scene dissolves where the picture changes; world annotations on the
  objects the narration names; computed numbers on screen. Shots and
  dissolves are short, because an unattended run is timed on the wall clock.
- **Visualization choreography.** B keeps its in-phase and focused fields as
  layers of their own (a `layers` import may name the results it keeps,
  `as`), adds the focused field's wavefronts, and compares the two as a wipe.
- **Demonstration G.** After the Touchstone comparison, G calibrates the
  laboratory's dielectric sheet on its first synthetic run and validates the
  calibration on the repeat run, never on the calibration's own data. The
  first run is imported as a network analyser writes it, a Touchstone file;
  before the calibration its S11 is compared with the layered-reflection
  model at the data sheet's values (inconsistent) and at the parameters the
  synthetic data were generated with, which must be consistent within the
  combined uncertainty (REQ-CHAT-20261204-007, ADR-000334). G stays partial:
  the laboratory has no antenna model, so the dipole's own data are compared,
  not calibrated.
- **Kept.** The steps the tests read keep their ids and results.
*Verification:* `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` (every check of A–H passes in the run); `DemoCatalogUpgrade.*` (`tests/core/test_demo_catalog_upgrade.cpp`); `DemoCatalogUpgradeTest.*` (`tests/app/test_demo_catalog_upgrade.cpp`).

*Amended 2026-12-04 (REQ-CHAT-20261204-002):* every bundled demonstration of
the catalog (`demos/profiles`, A-H and those added since) is verified by a test
case of its own, made from the catalog when the test program starts, so a new
demonstration is covered with no change to the test, each case stays well
inside the runner's per-case watchdog, and a failure names its demonstration:
`DemoStudioTest/EveryDemonstrationRunsFromACleanStateWithRealResults/<id>`
(the id with `-` written `_`, e.g. `.../demo_b_acoustic_focusing`). Each case
starts from a clean application and checks what the single case checked for
every demonstration in turn: the run completes, every step is done, the run
manifest is written and the project's SHA-256 is recorded (demonstration H is
skipped when Python is not available). `DemoStudioTest.EveryBundledDemonstrationHasItsOwnCase`
checks the whole catalog quickly: at least A-H, and one case for each
demonstration the application lists, none missing and none left over.

*Amended 2026-12-04 (REQ-CHAT-20261128-056): each demonstration's case checks
its progression.* Besides completing, each step of each bundled demonstration
begins only after the one before it finished, in order; every calculating step
has recorded its result when it finishes; every `capture` step's image is in
the run folder at the size the manifest records; the manifest lists every step
of the sequence in order and every verification criterion passed. Every
bundled demonstration is also stopped in its first steps in presenter mode
(cancelled, nothing after the stop run, no calculation left running, the
manifest says so), restarted from its first step, stopped again, and presenter
mode gives the layout back.
*Verification:* `DemoStudioTest/EveryDemonstrationRunsFromACleanStateWithRealResults/<id>`, `DemoRegressionTest/EveryDemonstrationStopsRestartsAndGivesTheLayoutBack/<id>`.

*Amended 2026-12-06 (REQ-AUTO-20261206-002): F shows the focus it designed.*
F's final field is shown on an absolute colour scale whose top is the field's
pressure at the focus target (the search's best objective, the coherent
optimum): a `show` step with `panel: acoustics` and `scaleToPoint` (a probe or
target id) sets it, the Display tab states it, and the field next to the
elements, stronger than the focus, saturates. Normalized to the field's own
largest value (next to an element, about ten times the focus) the focus was
dark. A point the displayed field does not have fails the step with the
reason. F's field plane samples about ten points per wavelength at 40 kHz (it
had 3.4, and the panel warned that the picture would look coarse).
*Verification:* `AcousticsUiTest.ADemonstrationShowsTheFieldOnTheColourScaleOfItsFocus`;
`DemoStudioTest/EveryDemonstrationRunsFromACleanStateWithRealResults/demo_f_inverse_design`.

*Amended 2026-12-06 (REQ-AUTO-20261206-003): E shows the whole of its dipole's pattern.*
E's camera frames the extent of the dipole's 3D pattern (a region of
0.24 x 0.24 x 0.12 m around the wire) before the pattern is drawn, so the
pattern appears whole while it is narrated, and the orbit keeps it whole.
It framed the 0.15 m wire, and the pattern, drawn larger (its radius is
three quarters of the wire's length), filled the view as a wall, the
doughnut's shape never seen.
*Verification:* `DemoCameraTest.DemonstrationEShowsTheWholeOfItsDipolesPattern`;
`DemoStudioTest/EveryDemonstrationRunsFromACleanStateWithRealResults/demo_e_rf_antennas`.

### RES-DEMO-010 — Asset library and recording preparation

`demos/` (profiles, sequences, presenter notes, assets, screenshots, reports,
manifest); fixed window sizes and unattended runs for recording.
*Verification:* `Demo.EveryBundledDemonstration...`; `docs/demos/VIDEO_PRODUCTION_GUIDE.md`.

*Amended 2026-12-04 (REQ-CHAT-20261128-055, ADR-000320): demonstration assets
and the catalog.*
- **Eight kinds of asset, each with its provenance.** Every demonstration's
  thumbnail, preview image, screenshots, camera sequences, narration, captions,
  exported videos and scientific result summary are listed with where each is
  and where it comes from (captured, derived, computed, authored, supplied).
  Only what cannot be made from the demonstration's own files is kept in
  `demos/assets/<id>/`: the preview (the main window after a named step of a
  recorded run, at most 960 pixels wide), its thumbnail (320 pixels) and the
  run's scientific result summary (`results.json`: identity, verification
  results, the numbers of its calculating steps, exports; no machine path).
  Videos are never kept in the repository.
- **Asset records.** `demos/assets/<id>/assets.json` (`resonant.demo-assets`,
  version 1) lists each kept file with its kind, provenance, how it was made,
  size and SHA-256, the recorded run and the command that makes it again; a
  wrong record is refused with the reason, and a file missing, changed or not
  listed is reported. `resonant --run-demo <id> --demo-assets <folder>
  [--demo-preview-step <step>]` writes them only when the run completes.
- **The catalog.** `resonant --demo-catalog <file>` generates
  `docs/demos/DEMO_CATALOG.md`: for every demonstration its name, status,
  scientific objective, duration, required capabilities (the calculations its
  sequence runs, declared physics, requirements, project, workspace), preview
  image, visualization techniques, execution instructions, limitations, story,
  checks, recorded run and assets. The committed catalog is the one generated
  from the repository; every runnable bundled demonstration has its kept
  assets. Demo Studio shows the thumbnail and where it comes from.
*Verification:* `DemoAssets.*` (`tests/core/test_demo_assets.cpp`), `DemoAssetsTest.*` (`tests/app/test_demo_assets.cpp`); `docs/demos/DEMO_ASSETS.md`.

### RES-DEMO-011 — Flagship scenarios with checked readiness

The flagship demonstrations planned for the next phase are scenario files
(`demos/scenarios/*.json`): the electric bell, the energy-focusing metamaterial
and the resonant pendulum. Each file names:
- each stage, with its status (available, partial, missing) and the
  capabilities it would use; a stage that is not available says what is
  needed and where it is planned;
- every support the milestone lists, with its status and how it is met;
- the rules on measured and synthetic data.

Each capability is checked against the application's catalogs. A missing stage
naming something that exists fails. No scenario is ready while a stage is not
available. (REQ-CHAT-20261128-011, ADR-000240)
*Verification:* `DemoScenarios.*`; `docs/demos/DEMO_SCENARIOS.md`.

### RES-DEMO-012 — Recording: captions, exports and frames

- **Captions.** A step's caption states its provenance (computed, idealized,
  synthetic, measured, explanatory), is shown in the status bar and is
  recorded in the manifest.
- **Exports.** `export` steps write read-only automation calls into the run
  folder, with their SHA-256 in the manifest; mutating methods are refused.
- **Frames.** `--demo-frames` captures the window at a fixed rate, at the size
  it had at the start, each frame tied to its time and step.
- **Application output.** The manifest states that the run folder holds only
  application output.
*Verification:* `DemoStudioTest.CaptionsExportsAndFramesAreRecordedWithTheRun`, `Demo.CaptionsStateTheirProvenanceAndExportsStayInTheRunFolder`;
`docs/demos/VIDEO_PRODUCTION_GUIDE.md`.

### RES-DEMO-013 — The demonstration standard: a live narrated walk-through

Every demonstration can be walked step by step in the running application:
- **Narration.** A step's `narration` is one text. It is the single source of
  what is shown on screen and of what is spoken.
- **On screen.** The narration is shown in an overlay over the main window
  (not only in the status bar), with the demonstration, the step, the
  provenance of the statement and which voice is in use.
- **Placement.** The overlay lies along the bottom of the central view, between
  the panels, on top of the window's other parts: no panel covers it, and it
  covers no panel a step shows. Only a central view too narrow to read it in
  leaves it over the whole window. Its lines (the demonstration, step and
  voice; the provenance and caption; the text) wrap and never run into one
  another. In recordings laid out over the whole window, a panel beside the
  view covered the end of every line (REQ-CHAT-20261205-002).
- **Control.** Next, Back and Pause. Step by step, every narrated step waits
  for Next; following the narration, every narrated step holds for the
  narration's duration. Back shows an earlier step again: its view actions
  run again, a calculation is not repeated and nothing is un-computed; the
  manifest records the navigation.
- **Honesty.** The provenance caption stays visible. A narrated step without
  a caption is explanatory, and explanatory narration holds no number.
- **Not required.** A demonstration without narration, or run without
  pacing, behaves as before. (REQ-CHAT-20261128-183, ADR-000246)
*Verification:* `DemoNarration.*`; `DemoWalkthroughTest.TheNarrationIsShownOnScreenAndEveryNarratedStepWaitsForNext`, `NoPanelCoversTheNarrationNorDoesTheNarrationCoverAPanel`, `BackShowsAnEarlierStepAgainWithoutRepeatingACalculation`, `FollowingTheNarrationHoldsEachStepForItsDuration`, `ABundledDemonstrationIsWalkedStepByStepFromDemoStudio`; `docs/demos/DEMO_STANDARD.md`.

### RES-DEMO-014 — Voice: a pluggable narration source, stated plainly

The voice of a narration comes from the first source that applies:
1. a recorded audio file supplied with the step (a human voice-over, WAV);
2. the configured voice command: any local speech engine the user has set up
   (`RESONANT_NARRATION_COMMAND`, named by `RESONANT_NARRATION_ENGINE`);
3. speech synthesized by `espeak-ng` when it is installed;
4. no audio: the narration is shown on screen only.

- **Voice command.** A command line with `{text}` and `{out}`, or `{batch}`
  for a list of lines, run without a shell. The list is written in the run's
  own folder, so runs at the same time never share one; it is removed once
  spoken (REQ-CHAT-20261206-011). The engine, its model and what it speaks
  stay outside the repository.
- **Cache.** A line a configured engine has spoken is kept by engine and text
  in the user's cache folder and is not synthesized again.
- **Manifest.** Each step states the source, the engine's name (never a path),
  the file, the duration, whether it came from the cache and, for "none" or a
  fallback, the reason. The run states which sources and engines were used,
  that synthesized speech is generated narration, not a measurement and not a
  live recording, and that a recorded file is supplied material.
- **Failure.** A missing or failing tool is reported with the step and the
  next source is used; it is never silently skipped.
- **Not required.** No voice is required for a demonstration to run.
  (REQ-CHAT-20261128-183, ADR-000246)
*Verification:* `DemoNarration.TheVoiceComesFromARecordingThenTheSynthesizerThenNone`, `TheVoiceCommandIsATemplateRunWithoutAShell`, `ARecordedNarrationIsAReadableWavInsideTheResources`, `TheRunStatesWhichVoiceWasUsedAndWhatItIs`; `DemoWalkthroughTest.ARecordedVoiceOverIsUsedBeforeTheSynthesizer`, `AConfiguredVoiceCommandSpeaksEachLineOnceAndIsNamedInTheManifest`, `WithoutASynthesizerTheNarrationIsShownOnlyAndTheManifestSaysSo`.

### RES-DEMO-015 — A voiced, narrated video from one command

`--run-demo <id> --demo-video` writes a video of the demonstration into its
run folder:
- **Picture.** The application's own window, frame by frame, with the
  narration overlay and the provenance caption in it.
- **Sound.** Each step's narration clip at the time its step began.
- **Pacing.** A narrated step holds for the duration of its narration, so
  voice and picture stay in step.
- **Assembly.** The application runs `ffmpeg`. When it is not installed or
  fails, the manifest and the command say so, the command fails, and the
  frames and clips stay in the run folder.
- **Manifest.** The video's file, duration, size, SHA-256 and the command that
  assembled it. (REQ-CHAT-20261128-183, ADR-000246)
*Verification:* `DemoRecording.*`; `DemoWalkthroughTest.OneRunWritesAVideoWithTheNarrationSpokenAndOnScreen`, `AMissingEncoderIsReportedAndTheFramesAreKept`; `docs/demos/VIDEO_PRODUCTION_GUIDE.md`.

### RES-DEMO-016 — Tours, and narration for every bundled demonstration

- **Tours.** A tour (`demos/tours/*.json`) names demonstrations in order. It
  is walked live from Demo Studio or run with `--run-tour <id>`; with
  `--demo-video` it also writes one video of the whole tour. Each stop is a
  normal run with its own manifest; the tour's manifest lists them.
- **Optional stops.** A stop marked optional whose demonstration does not
  exist yet, or is planned, is skipped and the manifest says why. A missing
  stop that is not optional is an error.
- **Bundled demonstrations.** Each of the demonstrations A–H narrates its
  steps and is a stop of the standard tour. (REQ-CHAT-20261128-183, ADR-000246)
*Verification:* `DemoTours.*`; `DemoNarration.EveryBundledDemonstrationIsNarratedHonestly`; `DemoWalkthroughTest.ATourWalksSeveralDemonstrationsAndRecordsEachStop`.

### RES-DEMO-017 — Audio placement, notes in parts and subtitles

- **Narration tracks.** A narration is spoken live by the presenter (no
  voice), from a recorded or imported audio file of the step, or by a locally
  configured generating engine (RES-DEMO-014). No cloud service is needed.
- **Placement.** A narration begins `delay` seconds after its step, is
  followed by `pauseAfter` seconds, and has a `volume` and a `fadeIn` and
  `fadeOut`. Volume and fades shape the recording's sound track; a live voice
  is played as it is.
- **Other sounds.** A step may carry supplied WAV files (`sounds`), each with a
  label saying what it is, an offset from the step, a volume and fades. They
  are in the recording's sound track and are named as supplied in the manifest.
  A step's sound may instead be **computed**: a WAV file the demonstration's
  own calculation wrote into the run folder earlier in the run (`output`),
  labelled with what computed it, named `computed` in the manifest, in the
  recording's sound track and played in a live walk-through; a computed sound
  the run did not write fails its step (REQ-CHAT-20261128-048).
- **Notes.** Presenter notes stay a free text and may come in parts: talking
  points, a scientific explanation, key results, warnings and a suggested
  narration duration. They are for the presenter and are never shown to the
  audience or spoken. The manifest records the suggested duration beside the
  real one.
- **Subtitles.** A run paced by its narration writes the narration as a SubRip
  file on the video's clock; a recorded tour writes one for the whole tour.
  The file is `narration.srt`, never named after the video: a player loads
  `<id>.srt` beside `<id>.mp4` by itself and would draw the narration a
  second time over the picture that already shows it
  (REQ-CHAT-20261129-003).
- **Not required.** A demonstration without narration runs and writes no
  subtitle file. (REQ-CHAT-20261128-043, ADR-000246)
*Verification:* `DemoNarration.ANarrationHasAPlaceAndALevelAndAStepMayCarryOtherSounds`, `AStepMayPlayASoundItsDemonstrationComputed`, `PresenterNotesKeepTheirTextAndMayComeInParts`; `DemoRecording.AClipsLevelAndFadesShapeItBeforeItIsPlaced`, `TheNarrationIsExportedAsSubRipSubtitles`; `DemoWalkthroughTest.NarrationIsPlacedLevelledAndExportedAsSubtitles`.

### RES-DEMO-018 — The recording engine: what a recording shows

A recording is frames of the application's own window, as drawn at the moment
of capture.
- **Content.** The 3D viewport, plots, tables and numerical panels, the
  narration overlay and a step's callouts are in the frame when they are on
  screen. Several views beside one another are captured together. The frame
  index lists the views visible in each frame.
- **Compositions.** `workspace`: the whole window as it is. `presentation`:
  the clean layout for the run (the viewport, the narration, callouts and only
  the panels a step shows; no menus, toolbars or presenter bar), with the
  user's layout restored afterwards. The manifest states which was used.
- **Presentation annotations.** A step may show numbered callouts with labels,
  anchored to the window or to the viewport, drawn by the application over its
  window for the duration of the step.
- **Camera movement and visualization transitions** are captured as the
  viewport draws them; this requirement adds no animation of its own.
  (REQ-CHAT-20261128-040, ADR-000246)
*Verification:* `DemoNarration.AStepMayPointAtThingsWithCallouts`; `DemoWalkthroughTest.ARecordingShowsTheWholeWorkspaceOrACleanPresentationWithCallouts`, `OneRunWritesAVideoWithTheNarrationSpokenAndOnScreen`.

### RES-DEMO-019 — Deterministic recording: the frame clock and the reproduction record

A recording can be made again from the same configuration and checked frame by
frame.
- **Two clocks.** `wall` (the default, as before): a timer captures the window
  at the rate and each frame is stamped with the time it was taken. `frames`
  (`--demo-clock frames`): the frame scheduler. Frame k is at k / fps on the
  run's clock; the next frame is taken only when the previous one is saved.
- **On the frame clock**, time is counted in frames, never read from the wall
  clock:
  - a calculation takes no time on it (the picture waits for the result);
  - a narration's hold, its delay and pause, and an animation's playback last
    a whole number of frames;
  - every step is in at least one frame;
  - the narration is not played aloud: it is in the video's sound track, at
    its time on that clock;
  - rendering a frame takes no time from a step's limit, nor from the run's
    time budget (RES-DEMO-022; REQ-CHAT-20261205-002).
  A machine slower than real time renders the same frames later (offline);
  no frame and no simulated state is dropped.
- **Deterministic playback.** The Living Wave Engine's playback, the Electric
  Bell's presentation and the phase animation of acoustic and mechanical
  fields move by exactly one frame's playback time per frame, from phase zero
  at the start of the run (the bell's since REQ-CHAT-20261128-042).
- **Reproduction record.** The manifest's `reproduction` states what the run
  depends on: the clock and rate; the configuration (the sequence's and the
  profile's SHA-256, the project file and its SHA-256, composition, pacing,
  voice, frame size); the application (version, Qt, compiler, build); the
  solver and version of every result the run calculated, with the backend
  where one is recorded; the datasets read (project, experiment data,
  supplied narration and sounds, with SHA-256) and the datasets the profile
  names; every seed in the project; the camera after each step that moved it;
  the visualization settings each step made; the frame count, the picture's
  duration and the wall time it took.
- **Per frame.** On the frame clock `frames/frames.json` gives each frame its
  camera, the SHA-256 of its pixels and, while the wave experiment is shown,
  the simulated time.
- **Nondeterminism is stated.** The record lists where another run can still
  differ: the wall clock when it was used; dates, durations and the machine's
  speed; a panel that shows a calculation's time; Python steps; live
  experiment runs; GPU against CPU rounding of full-wave calculations; a
  configured voice engine (a cached line is the same clip).
- **Comparison.** `--compare-demo-runs <first> <second>` compares two run
  folders: the same frames at the same times, each with the same step,
  caption, views, camera, simulated time and picture, and the same
  configuration, versions, datasets, seeds, keyframes, results and narration.
  It prints what differs (dates, durations and speed measurements are not
  compared) and exits 0 when the second reproduces the first. Frames without
  the SHA-256 of their pixels are not shown to be the same.
- **Not required.** The wall clock stays the default; a recording without
  `--demo-clock` behaves as before. Automated runs and tours start from the
  default layout. (REQ-CHAT-20261128-041, ADR-000252)
*Verification:* `DemoRecording.TheFrameClockCountsWholeFramesNotTheWallClock`, `TwoRecordingsAreComparedFrameByFrameAndResultByResult`, `WhatCannotBeComparedIsSaid`; `DemoWalkthroughTest.OnTheFrameClockTheSameConfigurationGivesTheSameFramesHoweverSlowlyTheyAreRendered`; `docs/demos/VIDEO_PRODUCTION_GUIDE.md`.

### RES-DEMO-020 — Video export: recording profiles, a checked video, diagnostics and the presentation package

- **Video.** MP4 with H.264 picture and AAC sound, encoded by `ffmpeg` (found
  on the PATH or named by `RESONANT_FFMPEG`; not bundled). The quality factor
  (`--demo-crf`, 0..51) or a target bitrate (`--demo-bitrate`), the effort
  (`--demo-preset`), the frame rate (`--demo-frames`, 1..60) and the picture's
  size (`--window-size`: the window is rendered at that size, never scaled up)
  are configurable. Sound is included where narration or sounds exist.
- **Recording profiles.** `preview`, `standard`, `high-quality`,
  `presentation` and `high-resolution` (`--recording-profile`, and in Demo
  Studio). Each sets the size, rate, encoder, the 3D viewport's antialiasing
  (MSAA samples, `--demo-antialiasing`, fixed when the window opens), the
  rendering quality (`--demo-render-quality`: the volume's samples along a
  ray), the clock and the composition. Single options change single
  settings. 1080p is the size of every profile meant for an audience.
  `high-resolution` is 4K.
- **Checked, not claimed.** A written video is checked by `ffprobe` against
  what was asked for: codec, size, rate, duration and sound. The manifest
  records the check, or why there was none. A size or rate is documented as
  supported only where such a check passed on the machine named.
- **Diagnostics.** While recording, the current frame, the estimated frame
  count, the picture's time, the wall-clock time, the simulated time shown,
  the time to draw and save the last frame, the encoding's progress, the
  output's size and any error are reported. They go to Demo Studio and, every
  two seconds, to the command line. The manifest's `recording` entry keeps
  them, with what the recording was made with. On the frame clock, Demo Studio
  shows only values of that clock while frames are taken, because it can be
  in the picture.
- **Cancellation.** The video is encoded under a temporary name and renamed
  when complete. Stopping or a failure removes the temporary file, so no file
  under the video's name is ever incomplete. The frames and clips stay.
- **Manifest.** The run manifest carries the demonstration, version,
  application and solver versions, simulation configuration, datasets,
  visualization settings, camera keyframes, the video's size, rate and
  duration, the date, the provenance of what is shown and the limitations
  (RES-DEMO-008, RES-DEMO-019, and `recording`).
- **Presentation package.** `--demo-package` (and Demo Studio) writes
  `<run folder>/package/`:
  - the video, the subtitles and a thumbnail (a frame that shows a computed
    result);
  - the run manifest and `presentation.json`, the manifest of the
    presentation;
  - `results.md` (each step's caption, provenance and computed values, and
    the exports);
  - the screenshots and exported data;
  - the presenter notes;
  - `REPRODUCE.md` (the command line, the versions and SHA-256s, and how to
    compare).

  Every file is a copy, so the package needs neither the run folder nor the
  application. (REQ-CHAT-20261128-042, ADR-000280)
*Verification:* `DemoRecording.TheEncoderSettingsReachFfmpegAndAreChecked`, `TheEncodersProgressIsReadFromItsOwnLines`, `TheRecordingProfilesAreValidAndSayWhatTheyAreFor`, `APresentationPackageSaysWhatTheRecordingIsWithoutTheApplication`; `DemoWalkthroughTest.ARecordingProfileMakesTheVideoItIsCheckedAndThePackageStandsAlone`, `DemoStudioRecordsWithAProfileAndSaysHowItWent`; the validation table in `docs/demos/VIDEO_PRODUCTION_GUIDE.md`.

*Amended 2026-12-04 (REQ-CHAT-20261128-056): every frame once, the sound in
step.* A recording's frame index is checked when the frames end: every frame
named once, numbered from 0 without a gap, after the frame before it, and on
the frame clock frame k at k / fps; the result is in the manifest
(`frames.check`) and a finding is a recording error. The video's check also
compares the frame count of its picture stream with the plan's (a frame
missing or repeated) and the sound track's length with the picture's (within a
frame and 0.1 s). No frame of a recording is of one colour.
*Verification:* `DemoRecordingChecks.*`, `DemoWalkthroughTest.OneRunWritesAVideoWithTheNarrationSpokenAndOnScreen`, `DemoRegressionTest.ABundledDemonstrationRecordedTwiceIsReproducedFrameByFrame`.

*Amended 2026-12-06 (REQ-CHAT-20261205-002): every demonstration recorded.*
`tools/demo/record_videos.py` records the catalog (or the demonstrations
named) with a recording profile and the presentation package, several at a
time, each under its own virtual display on a display number no X server
holds. A demonstration counts as recorded only when its log has the
application's own check of the video; the frames are then removed (the video,
the package and the run manifest are kept). It writes `index.json` and
`INDEX.md` into the output folder: every demonstration of the catalog with its
status (recorded, failed with the log's reason, not recorded), length, size,
SHA-256 and folder; a demonstration not named keeps its earlier row. The
recorded set is listed in `docs/demos/DEMO_VIDEOS.md`.
*Verification:* `python/tests/test_record_videos.py`; `docs/demos/DEMO_VIDEOS.md`.

*Amended 2026-12-07 (REQ-CHAT-20261206-011): the gallery and the published copies.*
`tools/demo/video_gallery.py` writes a page from `index.json` that plays every
recorded video with its description, thumbnail and subtitles (SubRip and
WebVTT); a demonstration not recorded is shown as such. The local page plays
the run folders' files. The published page plays the videos from a release of
the repository (the MP4 files and their SHA-256 sums as its assets, never in
the history) and is served by GitHub Pages from the branch `gh-pages`, which
holds only the page, the thumbnails and the subtitles. `README.md` links the
gallery and the release.
*Verification:* `scripts/tests/test_video_gallery.py`; `docs/demos/DEMO_VIDEOS.md` ("Published copies").

*Amended 2026-12-07 (REQ-CHAT-20261207-003): LumaForge's demonstrations.*
The catalog `record_videos.py` records includes the nine demonstrations of
LumaForge's Demo Studio (`lumaforge-a-rainbow-signature` to
`lumaforge-i-structural-color`), which LumaForge records itself
(`--lumaforge <program>`, RES-LUMA-040): they have rows in the same index and
cards in the same gallery, written from their definitions
(`examples/lumaforge-demos/<id>/demo.json`), and are published with the
others. A run needs only the applications whose demonstrations it records.
*Verification:* `python/tests/test_record_videos.py`, `scripts/tests/test_video_gallery.py` (the LumaForge cases); `docs/demos/DEMO_VIDEOS.md` ("LumaForge").

### RES-DEMO-021 — Demo Studio evolution: the audit, one owner of the engine

Before Demo Studio is extended into a presentation and video-production system
(Prompt 29), the existing system is audited and the result kept in
`docs/demos/DEMO_STUDIO_GAP_REPORT.md`: what works, what needs modification,
what is reused, what is missing, the visualization capabilities available, the
demonstration concepts that depend on physics not implemented, and the external
tools. The existing system is extended, never replaced: every bundled
demonstration keeps running and its tests are never weakened. The
demonstration schema, the execution engine (`DemoController`) and the timeline
are changed by one track at a time, in the order of the milestone's steps;
other demonstrations use the documented step actions and their own
controllers. A demonstration concept is implemented only to the extent the
physics behind it exists, with the boundary stated. (REQ-CHAT-20261128-033,
ADR-000296)
*Verification:* the gap report against the sources and tests it names
(documentation review), `scripts/doc_integrity.py`.

### RES-DEMO-022 — The demonstration definition: objectives, configuration and numerical checks

A demonstration profile describes the whole demonstration
(`docs/demos/DEMO_PROFILE_FORMAT.md`). The fields that already existed keep
their meaning: identity (`id`), `name`, `description`, the required datasets
(`data`), the visualization and camera configuration, the sequence of steps,
presentation text (the steps' narration and captions), presenter notes,
`durationMinutes` and the expected observations (`expected`). These optional
fields are added to version 1 of the format:

- **Objectives.** `objective` (the scientific objective) and
  `learningObjectives`.
- **Physics.** `capabilities`: the physics the demonstration needs, from a
  fixed vocabulary (the `run` kinds and the calculating step actions). When a
  profile declares them, every calculation of its sequence must be declared.
- **Configuration.** `simulation` (the initial simulation configuration, as
  described), `geometry` and `materials`.
- **Initial view.** `camera` and `visualization` are checked like the `camera`
  and `visualization` steps. They are applied after the first `open-project`
  step, or before the first step of a sequence that opens no project.
- **Timing.** `timing.budgetSeconds` is the time limit of an unattended run.
  A run that exceeds it is stopped and recorded as failed. On the frame clock
  (RES-DEMO-019) drawing and saving a frame takes no time from it, as from a
  step's limit: the budget bounds the run's calculations and waits, not the
  cost of recording them, so a recording slower than real time is not failed
  for being recorded (REQ-CHAT-20261205-002: demonstrations L and W, 600 s and
  900 s, failed in their standard-profile recordings after 600 s and 900 s of
  drawing frames).
- **Numerical verification.** `verification` holds criteria. Each one reads a
  number at a JSON pointer from the result an earlier step recorded (`step`)
  or from a JSON file an `export` step wrote into the run folder (`file`), and
  checks it against `min` and/or `max`, with a `unit` and a `description`.
  The criteria are evaluated when the sequence has completed. A failing
  criterion fails the demonstration: a presentation never covers a wrong
  number. A `verify` step checks one criterion at its place in the sequence.
- **Export.** `export.recordingProfile` (a recording profile id,
  RES-DEMO-020) and `export.package` are the defaults Demo Studio preselects
  for a recording. Choices made in Demo Studio afterwards, and command-line
  options, are what a run uses.
- **Checked on load.** Unknown capabilities, camera or visualization
  parameters, recording profiles, criteria without exactly one source, a JSON
  pointer, a range or a unique id, a criterion reading a step the sequence does
  not have, a file no `export` step writes, a time budget outside 0..86400 s,
  and empty list entries are refused with the reason. A profile without the
  new fields is read as before.
- **Recorded.** The run manifest carries the definition as it ran
  (`definition`, with the initial view that was applied) and every
  criterion's result (`verification`: value, passed, message).
- **Shown.** Demo Studio shows the objective, learning objectives,
  capabilities, geometry, materials, the checked numbers with their ranges
  and the time limit.
- **Bundled.** Demonstration D (mechanical resonance) gives the whole
  definition. It checks its first natural frequency against the
  Euler-Bernoulli cantilever (16.33 Hz, within 3 %). Since
  REQ-CHAT-20261128-047 demonstrations A–H all give theirs, each with checks
  against independent references (RES-DEMO-009). (REQ-CHAT-20261128-034,
  ADR-000297)
*Verification:* `DemoDefinition.AProfileDescribesItsObjectivesConfigurationAndChecksAndKeepsThemThroughJson`, `AWrongDefinitionIsRefusedWithTheReason`, `AProfileMatchesItsSequenceCapabilitiesStepsAndExports`, `ACriterionChecksTheComputedNumberAndSaysWhy`, `MarkersWaitsAndVerificationStepsAreCheckedBeforeARun`, `DemonstrationDDescribesEveryPartOfItsDefinitionAndChecksItsFirstModeAgainstTheory`; `DemoStudioTest.AProfilesInitialViewNumericalChecksAndTimeBudgetApplyToItsRun`, `EveryDemonstrationRunsFromACleanStateWithRealResults` (demonstration D's check against its computed modes).

### RES-DEMO-023 — Demonstration execution: explicit states, step operations and failure recovery

- **Modes.** A run is executed interactively (step by step, the presenter at
  the controls), in presenter mode, unattended, as a recording on the wall
  clock, or as a deterministic replay (a recording on the frame clock,
  RES-DEMO-019). The run manifest names the mode (`mode`). Start, Stop,
  Restart, Back, the step time limits, narration pauses, failure handling,
  manifests and screenshots work as before.
- **Explicit states.** A run is in one of ten states: not started,
  initializing, ready, running, paused, waiting for presenter, recording,
  completed, failed, cancelled (`src/core/demo/RunState`). The engine derives
  its state at defined points from what it is doing. A table states the only
  transitions allowed. Every change is recorded in the manifest (`states`:
  state, previous state, seconds since the run began, UTC). A transition the
  table refuses is an engine error: logged and flagged in the manifest, never
  accepted silently. The same sequence run the same way goes through the same
  states in the same order. Demo Studio shows the state and the mode.
- **Step operations.** Every step is classified by what it does: scientific,
  visualization, camera, data, annotation, text, wait, verification,
  screenshot, recording marker. Its primary kind comes from its action (and
  for the wave experiment and the bell, its operation). Annotation, text,
  verification, screenshot and wait are added where the step has them. The
  manifest lists each step's `operations`. Three actions are added, each
  runnable as a sequence of its own: `marker` (a recording marker with the
  step, the run's time and, when frames are taken, the frame), `wait` (until
  `idle`: every calculation running has finished; event-based, bounded by the
  step's time limit) and `verify` (one numerical criterion, RES-DEMO-022).
  Every action, with its parameters, is checked before a run.
- **Failure recovery.** When a step fails:
  - the operations depending on it stop: its jobs are cancelled and the steps
    after it are recorded as skipped;
  - the failed step is recorded, and `failure.json` in the run folder keeps
    the context: the message, the step, its index, action, parameters,
    operations and time limit, the state, the verification results, the
    project and its SHA-256, and the run's log entries (the last 200);
  - a safe application state is restored: animations the run started are
    stopped, the wave experiment and the bell presentation are cancelled, and
    presenter mode switched on by the run is left. The project and its results
    stay;
  - Restart runs the sequence again from the start.
- **No silent continuation.** `onFailure: continue` is refused on a
  scientific step and on a step with checks. Such a run is not started. When
  another step (view, camera, screenshot, data, marker) fails and continues,
  the run completes and its message names the steps that failed.
  (REQ-CHAT-20261128-035, ADR-000297)
*Verification:* `DemoRunState.TheStatesHaveStableNamesAndTheTransitionsAreTheOnlyOnesAllowed`, `TheRunModeFollowsHowTheRunIsExecuted`, `EveryStepSaysWhichOperationsItPerforms`, `AScientificStepNeverLetsARunGoOnAfterItFailed`; `DemoStudioTest.ARunGoesThroughExplicitStatesTheSameWayEveryTime`, `MarkersWaitsAndVerificationsAreStepsOfTheirOwn`, `AFailureKeepsItsContextLeavesTheApplicationSafeAndAllowsARestart`, `CaptionsExportsAndFramesAreRecordedWithTheRun` (mode and states of a recording).

### RES-DEMO-024 — Cinematic camera: shots, keyframes, paths, bookmarks and camera safety

A demonstration's camera moves are planned and played by one choreography
(`src/core/demo/CameraChoreography`, played by `CameraDirector`;
`docs/demos/CAMERA_CHOREOGRAPHY.md`). The scientific scene is never changed by
it: only the viewport's camera moves.
- **Shots.** A `camera` step with any parameter beyond the classic pose
  (preset, yaw, pitch, distance, zoom, target, grid, axes) is a shot. Its
  operation (`op`) is move, orbit, pan, zoom (the field of view), dolly (the
  distance), focus (on an object, a region or a field feature: the peak of
  the field shown, or where it is above a level of its peak), bookmark,
  keyframes, path, fly (a fly-through), or track (the target follows points
  or an object). A shot lasts `seconds` (default 2 s for moves) and ends its
  step when it has played. A step that sets only the classic pose is applied
  at once, as before: it is a cut.
- **Keyframes.** Each key has a time and a pose: position (the eye) or yaw
  and pitch, focal target, field of view, distance, near clipping plane, a
  bookmark or a focus. It also has the transition by which the camera
  arrives (cut, blend about the targets, or fly in straight lines) and an
  easing (linear, ease-in, ease-out, ease-in-out, smooth). The camera is
  interpolated between keys, the yaw the short way and the distance
  geometrically.
- **Paths.** Circular, elliptical, linear, spline (centripetal Catmull-Rom
  through every point), waypoints (user-defined straight stretches at an
  even speed) and follow (a moving target with the eye at a fixed offset).
  Any path can be relative to an object, the scene or the selection, with
  positions about its centre and lengths in its bounding radius. A path
  keeps its focal target (a point, an object or region) or looks ahead.
- **Never abrupt unless asked.** A shot starts where the camera is. A
  different start needs a lead-in (`lead`, seconds) or an explicit cut
  (`transition: cut`). A cut within a keyframe track is a key's transition.
- **Bookmarks.** `demos/cameras/bookmarks.json` holds the views every
  demonstration can use: initial overview, front, side, top, isometric,
  close-up (the selection) and field-focused. Each frames a subject from a
  direction, so it works in any project; a step may frame another subject
  from the same direction (`object`), through its own lens (`fov`) or
  tighter (`fill`). A sequence may define its own bookmarks; Demo Studio
  moves the viewport to a bookmark and saves the user's own views (a camera
  as it was) in the user's data folder. A bundled sequence naming an
  unknown bookmark fails to load.
- **Safety.** Before a shot plays it is sampled at least 60 times a second.
  The eye never enters a solid (a parity test against the object's drawn
  surface) or comes within the clearance or the near plane's reach of one.
  The distance stays within 0.5 % and 50 times the scene's radius, and the
  field of view within 5 to 120 degrees. The view turns at most 90
  degrees/s, the framing changes at most 8 times in a second, and the
  subject (the shot's focus, or the one named) stays in view and is not
  shrunk below 2 % of it. All of these are configurable (`safety`). In the
  default mode `correct`, the zoom is held at the limits and the eye is
  pulled back out of a solid along its line of sight. A shot that still
  breaks a rule is refused with the reason, as is any break in mode
  `check`; `off` must be asked for. Limits never pull the camera away from
  where the shot starts.
- **Always a number.** A camera with a NaN or an infinity in any of its
  numbers is never played, applied or recorded. Such a shot is refused in
  every safety mode, `off` included. The director, and the presentation
  controllers' eases (`render::CameraPose`), keep the viewport's camera
  rather than apply one. A recorded frame or keyframe has no pose for it,
  and the recording reports the error. A bookmark cannot save one.
  (REQ-CHAT-20261204-001)
- **Deterministic.** A shot is a function of its time. On the frame clock
  (RES-DEMO-019) it moves by one frame's time per frame. The step's result
  records the plan, the end camera and the safety report. The reproduction
  record keeps the camera after each step, with its field of view; Back
  shows a shot's end again without moving.
- **Not required.** Sequences without shots behave as before. Demonstrations
  A–H move by eased shots since REQ-CHAT-20261128-047 (D orbits its beam, C
  its reflector, E its dipole); the later demonstrations keep the camera their
  own controllers or steps give them.
  (REQ-CHAT-20261128-036, ADR-000305)
*Verification:* `DemoCamera.*` (`tests/core/test_demo_camera.cpp`); `DemoCameraTest.*` (`tests/app/test_demo_camera.cpp`); `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` (demonstration D's orbit).

### RES-DEMO-025 — Scientific presentation sequences: the timeline, pacing, transitions and annotations

A demonstration is authored as a scientific presentation, not edited as a
video (`src/core/demo/PresentationTimeline`, the presentation editor;
`docs/demos/PRESENTATION_SEQUENCES.md`). Every result shown is still
calculated by the run.
- **Timeline.** A sequence is laid out in time in nine lanes: steps, camera
  movements, simulation events, visualization changes, annotations, graphs
  (panels shown), numerical callouts, narration and recording markers. Each
  item has its planned start and length. A wait whose length only the run
  decides (a calculation, the presenter, a condition) is marked open.
- **Editor.** Demo Studio's **Timeline...** opens it for the selected
  demonstration. It offers play, pause, stop, restart, looping, scrubbing,
  step selection and zoom. It edits a step's duration (a fixed pace), pace,
  place in the sequence, scene transition, and when each annotation shows.
  Each edit is checked like a sequence file and refused with the reason. A
  step never moves before a result it shows, and the project opens first.
  The edited sequence is saved as a sequence file and played by the engine
  like any other. During a run the playhead follows the run. Scrubbing back
  shows an earlier step again, as Back does (`seekStep`): nothing is
  calculated again.
- **Pacing** (`pace`):
  - `auto` (the default): as before.
  - `fixed`: the step is shown for at least `seconds`.
  - `presenter`: in an attended run the presenter advances it.
  - `condition`: the run goes on when `until` holds. `until` uses the checks
    of `expect`, re-evaluated as calculations, the scene or the document
    change.
  - `calculation`: the run goes on when every running calculation has
    finished.

  The step's time limit bounds every wait, and a condition that never holds
  fails its step with what it waited for. The order is: the condition or the
  calculations, then the least time the step is shown (its fixed pace, its
  transition, its timed annotations, its narration when the narration sets
  the pace), then the presenter. Automatic advancement and user-triggered
  pauses (`pause`) work as before.
- **Transitions.** A step's scene `transition` is a `dissolve` (the picture
  as it was fades into the step's) or a `fade` (through a colour), over
  `seconds` with an easing. Only the picture is blended, so no dataset,
  layer, colour map, visibility or camera is interpolated and the step's own
  state is exactly what shows at the end. This covers changes of layers,
  colour maps, geometry, graphs and scenes. Camera transitions are the
  camera's (RES-DEMO-024). Annotations fade in and out.
- **Annotations.** Kinds:
  - callout (numbered), label, arrow, leader line, highlight region (a screen
    rectangle, or a sphere in the world), an object's bounding box,
    coordinate marker (with its coordinates);
  - numerical callout (`value`: a number an earlier step of the run recorded,
    at a JSON pointer, with its unit and significant digits, never typed in);
  - physical quantity (its name and unit, with its computed value when it
    has one), equation, legend (colour swatches and labels);
  - title (a title card: the title, large and spaced, and its `subtitle`
    beneath, on a translucent band across the window or the viewport, each
    line fitted to its width; never in the world, and only a title has a
    subtitle). It is text over the live picture: nothing under it is drawn
    or changed (REQ-CHAT-20261206-009).

  Each is placed on the screen (a fraction of the window or of the viewport)
  or in the world (a coordinate, or a scientific object of the scene). A
  world annotation is drawn where the camera shows it, frame after frame.
  It shows from `at` for `seconds` within its step, with `fadeIn` and
  `fadeOut`. On the frame clock its time is counted in frames. A number
  that is not there, or an object the scene does not show, fails the step.
- **Not required.** Sequences without these fields behave as before.
  (REQ-CHAT-20261128-037, ADR-000306)
*Verification:* `DemoTimeline.*`, `DemoAnnotations.*`, `DemoPace.*` (`tests/core/test_demo_timeline.cpp`); `PresentationTimelineTest.*` (`tests/app/test_presentation_timeline.cpp`); `DemoWalkthroughTest.*` (narration pacing unchanged).

### RES-DEMO-026 — Visualization choreography: layer transitions, ensembles, synchronized views, spotlights and comparisons

A demonstration changes what the visualization workspace (Milestone 28,
RES-VIS-084..086) shows while it runs. Five operations of the `layers` step
do this (`src/core/demo/VisualizationChoreography`, played by
`LayerAnimator`; `docs/demos/VISUALIZATION_CHOREOGRAPHY.md`). They change
only how data are shown, never the data.
- **Layer sequencing** (`animate`). A layer's settings (`set`) change over
  `seconds` with an easing:
  - continuous settings are interpolated: opacity, the colour range,
    thresholds, the scale's opacity, glyph size, vector and particle density
    (the sampling stride, a whole number), contour and isosurface levels, the
    phase of a harmonic field and a fixed time;
  - a layer being hidden fades out and is then hidden; a layer being shown
    fades in;
  - what cannot be interpolated (a colour map, a technique, the rendering
    quality, a range that becomes automatic) switches at the end, or is
    carried by the step's scene dissolve (RES-DEMO-025);
  - an animation that would change the dataset or the quantity a layer
    shows is refused, because that is another layer.

  The workspace's own operations still add, remove, hide and change layers
  at once, and every intermediate state is checked by the layer stack.
- **Multitechnique demonstrations** (`ensemble`). Several layers (volumes,
  density maps, particles, vector glyphs, streamlines, LIC, isosurfaces,
  cross-sections, tensor glyphs, wavefronts as zero-level contours,
  deformation, energy flow) are added together, or none is added. Each layer
  is checked against its data first; `replace` clears the stack.
- **Synchronized views** (`sync`). One simulation time is set for every
  view, then checked. Each visible layer shows the frame at or before that
  time from its dataset, which must state the same data source (or the one
  named). A time outside a series, a different source, or (with `allShared`)
  a layer fixed at its own time fails the step with the reason. Readouts
  (probes at points) are recorded with their values, units, sources and
  times.
- **Scientific focus** (`spotlight`). The layers that show one phenomenon
  are kept and shown, and every other visible layer is dimmed (`dim` times
  its opacity) or, at 0, faded out and hidden, over `seconds`. `off`
  restores what the first spotlight found.
- **Visual comparison** (`compare`). The window goes from one saved state to
  another (before and after, uniform and optimized, simulation and
  measurement, and so on) as a dissolve, a wipe (the new state revealed
  behind a moving edge) or a cut, with the two names shown over their
  pictures. Only the pictures are blended; at the end the second state is
  exactly what is shown.
- **Deterministic.** On the frame clock (RES-DEMO-019) every transition
  moves by one frame's time per frame. The step's result records what was
  interpolated, what switched, the views and the readouts. Back shows where
  an operation ended. A step that takes time waits for it.
- **Not required.** The workspace's existing operations and every
  demonstration without these operations behave as before.
  (REQ-CHAT-20261128-038, ADR-000308)
*Verification:* `VisualizationChoreography.*` (`tests/core/test_visualization_choreography.cpp`); `VisualizationChoreographyTest.*` (`tests/app/test_visualization_choreography.cpp`).

### RES-DEMO-027 — Scientific animation: transient, frequency-domain and modal playback on one simulation clock

A demonstration animates simulation data with the `playback` step
(`src/core/demo/ScientificAnimation`, played by `SimulationAnimator`;
`docs/demos/SCIENTIFIC_ANIMATION.md`). Every animation is driven by
simulation time or phase and data, never by a wall-clock effect.
- **What the data are decides what may be played.** Each dataset's time
  dependence is read from its own statements: a series computed (or recorded)
  in time is a transient; a series made from phasors (Re{X e^{j omega t}} at
  instants) is a reconstruction; complex phasors at one frequency are a
  steady-state solution; phasors that name a mode are a mode shape; anything
  else is a single state.
- **Time-dependent animation** (`kind: transient`). Simulated time plays from
  `from` to `to` (default: the range every driven view covers) at `rate`
  simulated seconds per second of playback, or over `seconds` of playback.
  Every layer of the visualization workspace that follows the scene's time
  shows the frame at or before the clock's time: transient fields, waves,
  volumes, vector fields and particle populations. The structure's
  deformation shows the transient snapshot at or before that time, with one
  magnification for the whole animation. A reconstructed series is refused,
  because it would present a harmonic solution as a transient. So is a time
  outside a driven series.
- **Frequency-domain animation** (`kind: harmonic`). The phase advances
  `cyclesPerSecond` periods per second of playback (the speed), for `cycles`
  periods (the cycle count), from `phase` (the phase selection). What is drawn
  is Re{X e^{j(omega t - reference)}}. The `phaseReference` is an angle, or a
  point whose phase becomes the reference, so that the point peaks at
  omega t = 0. The frequency is selected by `frequency`; for a structural
  harmonic result, the computed frequency nearest to it is used and recorded.
  Otherwise the frequency is the data's own. The phasors' layers, a
  reconstructed series (at the time within the period that the phase stands
  for), the structure's harmonic response and the acoustic field view take
  the phase. Data at another frequency, or a mode shape, are refused.
  `amplitudeScale` scales the drawn amplitude: one fixed colour range of
  +-|X|max / scale over the period, and the deformation's magnification. The
  clock, the statement shown and the record say that this is a reconstruction
  of a steady-state solution, not a transient simulation.
- **Modal animation** (`kind: modal`). Modes are selected with `mode` or
  `modes`, from the structural result shown (or `result`) or a mode dataset
  of the workspace (`dataset`). They are shown one after the other, `cycles`
  periods each, at their natural frequencies, which are displayed and
  recorded with their ratios to the first. The mode shape is the
  deformation, with its amplitude scaled and its phase controlled. The
  undeformed reference geometry is outlined. The shape is stated as arbitrary
  in amplitude and not a transient response. A steady-state solution is
  refused as a mode.
- **One timeline reference.** One clock reading sets every participant at
  every tick: the workspace's scene time and harmonic phases (fields,
  particles, volumes, vectors), the structure's deformation, the acoustic
  field view's phase, and a graph (`graph`: a dataset at a point, drawn with
  a cursor). Each participant is then read back: a series' frame, a phase, a
  snapshot, the cursor, and the graph's value against the field's at the same
  point and time. A participant that disagrees fails the step with the
  reason. Animations with their own timers are stopped while the step plays,
  and the step says which.
- **Deterministic and recorded.** On the frame clock (RES-DEMO-019), the
  animation moves by one frame's time per frame. The step's result records
  the plan, the participants and what was stopped, and every frame's clock
  reading with each participant's reading (up to a bound, then every tenth,
  and always the last). The statement and the graph are painted over the
  viewport while the run lasts, and `op: close` removes them. Back shows
  where the animation ended. The presentation timeline lays out the step's
  playback length.
- **Not required.** Every demonstration without a `playback` step behaves as
  before; the `visualization` step's animate and the wave experiment's,
  bell's and pendulum's own playbacks are unchanged.
  (REQ-CHAT-20261128-039, ADR-000309)
*Verification:* `ScientificAnimation.*` (`tests/core/test_scientific_animation.cpp`); `ScientificAnimationTest.*` (`tests/app/test_scientific_animation.cpp`).
### RES-DEMO-028 — Demonstration authoring: the authoring workspace and validation before a run

Demo Studio's **Author...** opens the authoring workspace of the selected
demonstration (`docs/demos/DEMONSTRATION_AUTHORING.md`). It is the
presentation editor of RES-DEMO-025, extended to the whole demonstration
(`src/core/demo/DemoAuthoring`, `src/app/PresentationEditor` with
`forms/PresentationEditor.ui`). There is still one representation of a
demonstration: its profile and its sequence. Every edit is checked like a file
and refused with the reason.
- **Metadata.** The profile's name, status, description, audience, domain,
  objective, learning objectives, limitations and duration.
- **Initial configuration.** The project, the first workspace, the initial
  camera and visualization, the simulation configuration and the time budget
  (RES-DEMO-022).
- **Sequence steps.** A step is added after the selected one from a template
  of its action: the parameters it needs, with placeholders where only the
  author knows (an object's name). A step is duplicated (new id, its own
  screenshot or export file) or removed. Removing a step that another step
  reads is refused. Its whole content is written: id, description,
  parameters, expected state, time limit, failure behaviour, caption with its
  provenance, narration and annotations. A renamed step takes what reads it
  along (verification steps, numbers shown, the profile's checks).
- **Camera keyframes.** A camera step takes keys from the viewport's camera
  as it is (target, yaw, pitch, distance, field of view, at a time). A key is
  set again from the view, removed, or shown in the viewport. The step
  becomes a keyframe track of RES-DEMO-024.
- **Visualization states.** A visualization step's domain, quantity and
  animation. The visualization workspace's layers, as they are, become a
  `layers` state (an ensemble that replaces the stack, RES-DEMO-026).
- **Timeline events.** The timeline edits of RES-DEMO-025 (duration, pace,
  place, transition, annotation times), plus when the narration begins.
  Recording markers are `marker` steps.
- **Presenter notes.** Free text, talking points, explanation, key results,
  warnings and the suggested narration duration (RES-DEMO-017).
- **Recording configuration.** The profile's default recording profile and
  presentation package (RES-DEMO-020, RES-DEMO-022).
- **Files.** The sequence and the profile are saved as files. A new
  demonstration starts as a profile and a sequence of one step.

**Validation before a run** (`src/core/demo/DemoValidation`). A
demonstration is checked against what the installation and the machine
provide. The check has eight parts (a ninth, **components**, checks the
reusable components it uses first, RES-DEMO-029), and each problem names the
part, the step and what is missing:
- **Physics engines.** Every calculation of the sequence (a `run`'s kind, a
  workflow, Python, measured data, the wave experiment, the bell, the
  pendulum) and every capability and requirement of the profile is provided.
  Python runs, the workflows exist, the run kinds are known.
- **Datasets.** The profile's data files and the data files its steps import
  exist.
- **Geometry references.** Every project it opens exists and can be read.
  The objects its steps select, expect, calculate on, annotate or frame are in
  that project's scene. An object that an earlier step may create (a project
  action, a workflow, Python) is a warning.
- **Visualization references.** Domains and quantities, the `layers`
  operations, the layers they name (known after a `clear`) and the saved
  states compared or restored.
- **Step dependencies.** A number shown, a verification, a computed sound
  and a presentation's later operations (after `prepare`) come after the step
  that makes what they read. The profile's checks read existing steps and
  written files.
- **Camera paths.** Shots, keyframes and paths are valid, the bookmarks
  exist (bundled, the user's or the sequence's own) and the objects they
  frame are in the scene.
- **Recording configuration.** Recording profiles exist, the frame rate,
  an encoder (ffmpeg) for a video, and supplied sounds and voice-overs. A
  voice without a synthesizer is a warning.
- **Output locations.** The output folder is (or can be) a writable folder.
  Writable means this process, as the user it runs as, may create files in
  the folder (or in the nearest existing folder above it): the operating
  system is asked, not the permission bits. Root writes into a folder with
  no write bit (Fedora's `/root` is mode 0550), an access list can grant or
  deny what the bits do not say, and a read-only file system refuses what
  they allow (REQ-AUTO-20261207-001). Low free space for a recording is a
  warning, and so is a file written twice.

An error means the run would fail or could not record. A warning means it
may not show what was meant. Demo Studio's **Check** shows the report for the
recording options chosen. Run and a tour do not start a demonstration with
errors, and say why. The workspace's **Play** refuses one too and lists the
problems under **Validation**. Every run records its report in the manifest
(`validation`). The engine's `start()` of a sequence of its own (automation,
tests) records the report and leaves refusing to its caller. Every bundled
demonstration passes with no error. (REQ-CHAT-20261128-044, ADR-000311)
*Verification:* `DemoAuthoring.*`, `DemoValidation.*` (`tests/core/test_demo_authoring.cpp`; the output folder: `DemoValidation.TheOutputFolderIsJudgedByWhatThisUserMayWriteThere`); `DemoAuthoringTest.*` (`tests/app/test_demo_authoring.cpp`); `PresentationTimelineTest.*` (the timeline editor unchanged).

### RES-DEMO-029 — Reusable demonstration components

Parts of a demonstration are written once and used by many
(`docs/demos/REUSABLE_COMPONENTS.md`, `src/core/demo/DemoComponents`). A
component is a file (`resonant.demo-component`, version 1) with an id, a
kind, a name, a description, declared parameters (`${name}` in its body, with
or without a default) and a body of its kind:
- **Camera sequences** (`camera-sequence`): camera steps (RES-DEMO-024).
- **Visualization presets** (`visualization-preset`): the parameters of one
  `visualization` or `layers` step (RES-DEMO-026).
- **Presentation sequences** (`presentation-sequence`): steps of any action,
  with their narration, paces and annotations (RES-DEMO-025).
- **Annotation sets** (`annotation-set`): annotations.
- **Recording profiles** (`recording-profile`): a recording profile's
  settings (RES-DEMO-020). It is offered after the built-in profiles and never
  replaces one.
- **Scientific data displays** (`data-display`): steps that show a result,
  with the numbers an earlier step computed as `value` annotations (never
  typed in).

**Where they are.** Bundled components are in `demos/components/`, one of each
kind at least. The user's are in `components/` of the user's data folder, and
a user's component replaces a bundled one with the same id. Every component is
checked when it is read, like the steps, annotations or recording profile it
describes. A broken file is reported.

**Use.** A sequence names a component with a `use` step (`component`, `with`)
or, for an annotation set, with an annotation of kind `set` (`set`, `with`).
Before a demonstration is checked (RES-DEMO-028), laid out on the timeline
(RES-DEMO-025) or run, every use is expanded:
- the component's steps take the use step's place, with ids
  `<use>.<step>`;
- the use step's narration, caption, description, notes, annotations and
  transition go with the first of them, its pace with the last;
- the set's annotations take the set annotation's place.

The expanded sequence is checked like any other. A missing component or
parameter, an undeclared parameter, a component of a kind that does not fit,
or a number read before it is calculated refuses the run and names the use.
Components do not use other components.

**Records.** A run's reproduction record lists every use
(`reproduction.components`): the step, the component, its kind, origin,
version, SHA-256, parameters and the steps it became.

**Authoring.** The authoring workspace inserts a component (**Use**) and lays
a use out on the timeline as the steps it becomes. **Save as Component...**
saves the selected step as a camera sequence, visualization preset,
presentation sequence or data display, or its annotations as an annotation
set, among the user's components. Demo Studio and the workspace offer the
components' recording profiles. The validation gains a ninth part,
**components**. A component of this user's is a warning there: another
installation needs it too. (REQ-CHAT-20261128-045, ADR-000313)

**Versions and packages.** A component file is read through the versioning
migrations of RES-DEMO-030: an older version is read as the current one; a
file without a version, older than the oldest supported or written by a newer
Resonant is refused with the reason. An imported demonstration package's own
components (`demos/components/` in its folder) are loaded with it, after the
bundled and the user's, and its uses resolve to them; a package's component
replaces a bundled or user one of the same id for that demonstration only,
and its runs record the origin `package`. The import refuses a package whose
component does not read. (REQ-CHAT-20261204-005)
*Verification:* `DemoComponents.*` (`tests/core/test_demo_components.cpp`); `DemoComponentsTest.*` (`tests/app/test_demo_components.cpp`); `DemoValidation.*`, `DemoAuthoringTest.*`; `DemoPackage.AnImportedPackagesOwnComponentsLoadWithItAndItsUsesResolveToThem`, `DemoPackagesTest.AnImportedDemonstrationRunsWithTheComponentItsPackageBrought`.
### RES-DEMO-030 — Demonstration versioning, migration, and demonstration packages

- **Versioned formats.** Every demonstration file format (profile,
  sequence, tour, camera bookmarks, package, run manifest) has a version, the
  oldest version this application reads and a history (when, by which
  request, what changed), in one registry (`src/core/demo/Versioning`). A
  profile also has its own revision, `profileVersion`, beside the sequence's
  `sequenceVersion`; the run manifest's `definition` records both, the
  format the profile was written in, and its origin (bundled or imported).
- **Profile format version 2.** `profileVersion` is required, and the texts
  of `data` become `datasets`: each with its file (or a description), its
  origin (measured, synthetic, computed, supplied, unstated), source, licence
  and whether it may be passed on.
- **Compatibility.** An older file is read through a chain of migrations,
  one per version step, in memory; the file itself is not changed. What the
  migration changed, and what the author should check (a dataset whose origin
  the old text did not state), is kept with the profile and shown in Demo
  Studio. A file older than the oldest supported version, or newer than the
  current one (written by a newer Resonant), is refused with the reason.
- **Migration procedure.** `resonant --migrate-demo <file>
  [--migrate-demo-output <file>]` prints the changes and writes the migrated
  file, keeping its key order, indentation and escaping, so it differs only
  where the migration changed it. When a format changes: its version is
  raised, a migration step is added, the history entry is written, a file of
  the old version is kept as a test fixture, and the bundled files are
  migrated with the tool (`docs/demos/DEMO_VERSIONING.md`).
- **Export.** A demonstration is exported as a package (a folder; Demo
  Studio's Export Package..., or `--export-demo <id> --demo-package-output
  <folder>`): its definition (profile and sequence, in the current format),
  configuration (the projects it opens, with their geometry and material
  references), datasets (the profile's, and the files its steps and projects
  name), visualization and camera settings (in the definition, and the camera
  bookmarks its camera steps name), narration recordings and sounds,
  documentation (presenter notes, the help's screenshots it names, a
  README.md), and the asset manifest `package.json`: every file with its
  role, origin, provenance, licence, size and SHA-256, and what the package
  holds by part.
- **Licensing and provenance.** Files from Resonant's resources are passed on
  under Resonant's licence. A dataset keeps the origin its profile states;
  synthetic data is never a measurement. The user's own files (outside the
  resources) and datasets marked not redistributable are left out unless the
  user explicitly authorizes them; the authorization (who, on which terms) is
  recorded. A file left out is listed by its name, role and reason, never by
  where it lies on the user's machine, and the definition names it where the
  package would hold it.
- **Import.** A package is checked before anything is copied (Import
  Package..., or `--import-demo <folder>`): its manifest's format and version;
  every listed file inside the package, not a link, with its size and
  SHA-256; the demonstration loading from it through the migrations, alone.
  Only the listed files are copied, into the user's demonstrations folder,
  where Demo Studio loads it marked as imported. An imported demonstration's
  paths resolve in its own folder first, and its own reusable components load
  with it (RES-DEMO-029); a component it carries must read through the
  migrations (REQ-CHAT-20261204-005). A package cannot take the id of one
  of the application's own demonstrations; an earlier import is replaced only
  when asked. (REQ-CHAT-20261128-046, ADR-000310)
*Verification:* `DemoVersioning.*` (`tests/core/test_demo_versioning.cpp`, with the version 1 profile of Demonstration G in `tests/data/demos/`); `DemoPackage.*` (`tests/core/test_demo_package.cpp`); `DemoPackagesTest.*` (`tests/app/test_demo_packages.cpp`); `docs/demos/DEMO_VERSIONING.md`, `docs/demos/DEMO_PACKAGES.md`.

### RES-DEMO-031 — Demonstration coverage: a registry, its assessment and the report

- **Registry.** The application's major capabilities are listed in
  `demos/coverage.json` (`resonant.demo-coverage`, version 1): each with its
  domain, whether it was in the earlier documentation coverage report or is
  new, whether the application supports it (and what is missing when not), its
  help topic, its documentation, the evidence a demonstration step must hold to
  show it, the demonstrations meant to show it (a partial one with the part it
  shows), what prepares a demonstration of it, screenshots and notes. Wrong
  entries are refused with the reason.
- **Categories.** Each capability is demonstrated, partially demonstrated,
  demonstration prepared, not demonstrated or not currently supported, worked
  out from the demonstrations as they are: a capability is demonstrated only
  when an available demonstration it lists runs a step matching its evidence.
  A listed demonstration without such a step does not count and is reported. A
  screenshot or a panel on screen is never evidence.
- **Model.** For each capability the report gives the demonstrations with the
  steps that show it and their status, the demonstrations' scientific
  objectives, the visualization techniques read from their sequences, the
  verification status (numerically checked when a verification criterion reads
  a step that shows it, checked by expected states, or shown and not checked),
  the help topic and its status, the documentation, and the screenshots with
  whether each is captured from the application.
- **Report.** `resonant --demo-coverage <file>` writes
  `docs/demos/DEMONSTRATION_COVERAGE.md`: the counts, every capability (existing
  and new), what each demonstration shows, and the capabilities prepared, not
  demonstrated and not supported. The committed report is the one generated
  from the repository, and has no problem.
- **Screenshots.** New genuine screenshots, captured from the running
  application by the screenshot manifest, illustrate major capabilities that
  had none, in their help topics. (REQ-CHAT-20261128-054, ADR-000317)
*Verification:* `DemoCoverage.*` (`tests/core/test_demo_coverage.cpp`); the screenshots by `resonant --capture-screenshots help/screenshots/manifest.json` (evidence) and the help build; `docs/demos/DEMO_COVERAGE_SYSTEM.md`.
