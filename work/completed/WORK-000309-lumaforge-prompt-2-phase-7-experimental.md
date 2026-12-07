# WORK-000309: LumaForge Prompt 2 phase 7: experimental validation

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-prompt-2-phase-7-exp-req-chat-20261206-028.md
**Requirements:** RES-OFAB-009, RES-OFAB-010, RES-LUMA-032, RES-LUMA-033, RES-LUMA-036, RES-LUMA-037
**Evidence:** VER-000315

## Scope

LumaForge Prompt 2 phase 7 (REQ-CHAT-20261206-028; prompt §16, §17, §24, §25): experimental
validation. Measurements imported and analysed by the shared engine
(`optics/OpticalMeasurement`); process calibration runs with their deviation analysis
(`fabrication/ProcessCalibration` extended); LumaForge's experiment management (experiments from
a design with its prediction, revisions, comparison, reports) and the Laboratory window with the
eight-step calibration manager; "Optical Experiment" as a home-screen choice. No hardware is
driven: measurements arrive as files and values.

## Decisions

- "Experiment Workspace" keeps its name, because the shipped example notes name it; its window
  title and tooltip now say *numerical* experiments. The physical record is the **Laboratory**.
  The home screen's Optical Experiment opens the Laboratory (with or without a project open).
- Experiments are JSON objects in the project's `experiments` (no schema version: the field was
  reserved, empty, by schema 2). Every change goes through one function (`revisedExperiment`)
  that appends the whole previous state to `history`, so a revision can be read back exactly
  and nothing is edited in place; measurements, analyses, the design snapshot and the
  prediction cannot be changed by `experiment.update` (refused).
- The prediction is the design's own forward simulation run when the experiment is created
  (`simulateDiffractive` for diffractive and hologram designs, with its pictures kept as project
  files `experiments/<id>/predicted/*.f64`; a freeform design's newest current simulation). A
  Hybrid Optical Assembly's experiment has no prediction yet and says so: nothing displayed as
  predicted comes from elsewhere.
- A measurement must state its provenance (`measured` or `synthetic`; a photograph defaults to
  measured); every analysis of a synthetic file says it is not evidence of a made part. The
  tests' measurements are synthetic, computed by the engine's wave optics from the prediction.
- Measurement files are kept byte for byte in the project (`measurements/<experiment>/`), with
  their SHA-256; a file that cannot be analysed is refused at import.
- Registration estimates a translation only (phase correlation, sub-pixel); rotation and
  magnification are documented as not estimated.
- The order analysis places the axis by the predicted efficiencies when the zeroth order is not
  given (the five strongest spots each tried as each order, scored by the detected shares
  against the predicted efficiencies normalized by their total): taking the strongest spot as the
  zeroth order misplaced a blazed grating's axis by one order (found by the new test).
- Shares are of the detected orders' power: an absolute efficiency needs the incident power,
  which is stated rather than guessed.
- A calibration run is a calibration experiment (`cal-...`) of the selected device, process and
  material, keeping its own artifact: once a value is demonstrated the artifacts offered are
  recentred on it (7 steps around it instead of 6), so a run is revised (`calibration.analyze`)
  and re-loaded in the window against the artifact it was made from, never the one offered now.
- `calibration.apply` goes through `calibration.record` (the calibration's next revision, the
  earlier kept); with scope `user` it writes the revision to the user's library folder instead
  of the project (files access), as `calibration.record` does.
- The window computes the long operations on a copy of the project in the background
  (`LaboratoryContext`) and applies the result through `LumaProjectController::recordLaboratory`
  only if the project's change count has not moved; otherwise it reports that the project
  changed and nothing is recorded.
- The report is shown as Markdown in the window (the HTML report is for export: in the dark
  theme its own colours were unreadable).
- RES-LUMA-030 (characterized source profiles) is not advanced; stated in lumaforge.md and in
  the architecture's §10.1.

## Implementation

Shared libraries (Qt-free):
- `src/core/optics/OpticalMeasurement.h/.cpp` (new): image and grid import (8/16-bit PNG, PNM,
  JPEG, BMP, Radiance HDR; CSV/TSV with metadata; channel, sRGB decoding, saturation; SHA-256,
  provenance), spectra (import, summary, comparison), background correction (border, plane,
  percentile, dark), normalization, contrast statistics, phase-correlation registration with a
  sub-pixel peak, translation, spatial frequencies, peaks, order analysis, ISO 11146 beam
  profile, focus from a z-stack, reconstruction comparison with its difference map.
- `src/core/fabrication/ProcessCalibration.h/.cpp`: five more artifacts (crossed grating,
  positioning grid, repeated posts, roughness pads, zone plate; eleven in all) with step labels,
  what to measure and the unit; `CalibrationRun` and its validation; `analyzeDeviations` (errors,
  bias, RMS, worst, scale and offset, the measurements supported by the artifact's rule).

LumaForge model:
- `src/lumaforge/model/LumaLaboratory.h/.cpp` (new; not `Laboratory.h`, whose name the core's `laboratory/Laboratory.h` has and which the layering check would take for a LumaForge header): experiments, revisions, prediction, measurement
  import, analyses against the prediction, comparison, Markdown/HTML reports.
- `src/lumaforge/model/LaboratoryOperations.h/.cpp` (new): `experiment.create|list|get|update|
  compare|report`, `measurement.import|analyze`, `calibration.run|analyze|apply` on a
  `LaboratoryContext`, returning a `LaboratoryUpdate`.
- `src/lumaforge/model/LumaForgeService.h/.cpp`: the operations registered (with their modify
  and files access) and `applyLaboratory`.
- `src/lumaforge/model/FabricationOperations.h/.cpp`: `calibration.artifacts` passes the zone
  plate's wavelength and returns what to measure.

LumaForge application:
- `src/lumaforge/app/LaboratoryWindow.h/.cpp`, `forms/LaboratoryWindow.ui` (new): the
  Experiments, Measurements (import, analysis with the measured, predicted and error pictures),
  Compare and Calibration (eight steps) tabs.
- `LumaProjectController.h/.cpp`: `recordLaboratory`, `changeCount`.
- `LumaMainWindow.h/.cpp/.ui`: Design > Laboratory (Ctrl+Shift+L), the window, the job request
  routed to Fabrication Engineering. `HomeScreen.h/.cpp/.ui`: Optical Experiment.
  `DiffractiveWorkspace.h/.cpp/.ui`: step 9 and the Laboratory button.
  `FabricationWorkspace.h/.cpp`: `showArtifactJob`. `ExperimentWorkspace.ui`: the numerical
  title. `DocumentationWindow.cpp`: LABORATORY.md.

## Tests

- `tests/core/test_optical_measurement.cpp` (new, 10 tests, `OpticalMeasurement.*`): import
  (depth, channel, provenance, SHA-256), background and contrast, registration of a shifted beam
  to a tenth of a pixel, spatial frequency, the orders of a grating simulated by the wave engine
  (assignment and period), a blazed grating's zeroth order placed by the predicted efficiencies,
  a Gaussian beam's D4σ diameter, a focus from a propagated z-stack, a reconstruction compared
  after registration, spectra. All synthetic, labelled synthetic.
- `tests/core/test_process_calibration.cpp`: the second set of artifacts, the deviations' rules,
  a run with its parameters feeding the next revision.
- `tests/lumaforge/test_lumaforge_laboratory.cpp` (new):
  `LumaService.LaboratoryExperimentsArePredictedMeasuredAnalysedAndKept`,
  `LumaService.CalibrationRunsGiveDeviationsThatRevisetheCalibration` (through the service: create, import, every analysis kind, revisions, refusals,
  compare, report, save and reopen; calibration run, analyze, apply in project and user scope).
- `tests/lumaforge/test_lumaforge_laboratory_gui.cpp` (new):
  `LumaForgeDiffractiveGui.TheLaboratoryRecordsMeasuresAnalysesComparesAndCalibrates` (under
  xvfb: step 9, create, import and analysis with the error map, the record's revision, report,
  compare, the eleven artifacts, the job in Fabrication Engineering, run, apply, load and revise,
  new run, the menu action, save and reopen).
- `tests/lumaforge/test_lumaforge_diffractive_gui.cpp` (the home screen's Optical Experiment),
  `test_lumaforge_fabrication_engineering.cpp` (eleven artifacts) updated.
- t2 run 20261207T072651-2360827 (`--build`) FAILED on two counts, both fixed: `layering/rules`
  (the model's `Laboratory.h` shared its name with the core's `laboratory/Laboratory.h`, which
  the check reads as the shared libraries including a LumaForge header: renamed
  `LumaLaboratory.h`), and `LumaForgeDiffractiveGui.FabricationEngineeringJudgesReplicatesPreparesAndCalibrates`
  (it counted six artifacts: now eleven). core/unit (2168 cases) passed in that run.
- t2 run 20261207T073645-2403698 (`--build`): PASS (lumaforge model 81, diffractive 23, demos 16,
  gui 43, examples 8; layering and the audits; core/unit cached from the run before, app/gui and
  app/gui-demos unchanged since 20261207T060346-2182175). Linked as **Test-Run:**.

## Regression impact and documentation

- Affects the core optics and fabrication libraries (new file and additions only; the existing
  calibration API unchanged), the LumaForge service (eleven operations added), the home screen,
  the main window's Design menu, the diffractive designer's step 9 and Fabrication Engineering.
  Project files: `experiments` now filled; older projects open with it empty.
- Documentation: `docs/lumaforge/LABORATORY.md` (new), `API.md`, `PROJECT_FORMAT.md`,
  `FABRICATION_ENGINEERING.md`, `DIFFRACTIVE_DESIGNER.md`, `ADVANCED.md`, `README.md`,
  `CAPABILITIES.md`, `SCIENCE.md` (measurement methods, references), `GETTING_STARTED.md`;
  requirements `docs/requirements/lumaforge.md` (RES-LUMA-030 stated, -032, -033, -036, -037),
  `optical_fabrication.md` (RES-OFAB-009, -010), `requirements.txt`; architecture
  `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` §6.8, §8, §9.1, §10.1.
- Left for later (stated): characterized source profiles (RES-LUMA-030); rotation and
  magnification in registration; instrument integration.

## Traceability

REQ-CHAT-20261206-028 -> RES-OFAB-009, RES-OFAB-010, RES-LUMA-032, RES-LUMA-033, RES-LUMA-036, RES-LUMA-037 -> WORK-000309 -> evidence (pending)

## Transitions

- 2026-12-07T11:27:33.050082+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T12:40:27.058528+00:00 active -> completed by agent-dev-20261206131719-ff86ad
