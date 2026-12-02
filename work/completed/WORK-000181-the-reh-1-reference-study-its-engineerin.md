# WORK-000181: The REH-1 reference study, its engineering report and Demo O

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-16-reference-engineering-study-req-chat-20261128-121.md
**Requirements:** RES-REH-043, RES-REH-044, RES-REH-045
**Decision:** ADR-000276
**Evidence:** VER-000195
**Test-Suites:** core, app
**Test-Run:** 20261202T144038-1038552

## Scope

Prompt 33 stage 8 (sections 16, 17, 18):
- the reference study *REH-1: Resonant Acoustic Energy Harvester - Baseline
  and Optimization Study*;
- Demo O in Demo Studio;
- the reproducible engineering report with numerical exports that preserve
  provenance.

## Implementation

- **`src/core/coupling/HarvesterStudy.{h,cpp}`** (new): `runHarvesterStudy`
  from the device's definition alone, with no project. Its parts:
  - the environment, the resonator, the transducer and the load;
  - the ledger and diagnostics at the power resonance;
  - the sweep;
  - a material architecture comparison (homogeneous, graded, lattice);
  - an engineered-propagation comparison (the bare face, a quarter-wave
    channel, a resonator duct, REH-1);
  - an optimization of the load, the cavity, the neck, the beam's length and
    the transducer's thickness by the engine, verified by a direct load sweep
    and placed against the lumped model's validity;
  - local sensitivities at the baseline and the optimum, and robustness over
    Latin-hypercube samples of stated tolerances;
  - a validation-ready measurement (the laboratory model, six sensors and
    their outputs, the excitation, the range, the data roles), with the
    status unvalidated.

  The run's id is a fingerprint of the inputs. `harvesterStudyReport` writes
  markdown or HTML; `harvesterStudyExport` gives CSV of the sweep, the
  comparisons and the ledger, and the study as JSON. Each names the device
  revision and the run.
- **`coupling/HarvesterOperations`**: the operation `reference-study` (the
  study, both reports, the exports).
- **Demo O** (`demos/profiles|sequences|presenter_notes/demo-o-energy-harvester`):
  ten scenes on the workspace. It is not one of the Prompt 30 flagship
  scenarios (`demos/scenarios/`, one-minute films with a fixed set of three),
  so it adds no scenario file.
  - The demo controller's `run` steps `harvester.analysis`, `.scene`,
    `.compare`, `.check` and `.study`, and its `show` step with
    `panel: energy-harvester`, operate the panel. Keeping a revision and
    adding the optimization problem calculate nothing, so they are `show`
    parameters (`keepRevision`, `optimizationTemplate`), not `run` steps:
    every `run` step is narrated with a computed provenance.
  - A result that is not verified, a failed check or a missing device fails
    the step.
  - The study's files go into the run folder with their SHA-256 in the
    manifest.
  - No caption or narration states a number, and the captions say
    simulation-based.
  - The panel gains `selectDevice`, `showSection` by title and `designRow`.
- **The example** `examples/conversion/energy-harvester.resonant` now holds
  four devices: REH-1, its bare face, the quarter-wave channel and the graded
  substrate.
- **Documentation:** `docs/physics/REH_1_REFERENCE_STUDY.md` (with a default
  run's numbers and its id), `docs/demos/ENERGY_HARVESTER_DEMO.md`, the help
  topic `ui.energy-harvester-demo`, `DEMO_CATALOG.md`, `demos/manifest.json`,
  the standard tour.

## Tests

- `tests/core/test_harvester_study.cpp` (2 cases):
  - every part present;
  - reproducible: the same inputs give the same id and numbers; other inputs,
    or another device, another id;
  - the ledger presentable, every design verified, the channel above the
    resonator above the bare face, the architected substrates moving the
    resonance;
  - the optimum's power within 1 % of a direct sweep's and not below the
    baseline;
  - sensitivities of every variable, at the baseline the beam's length
    mattering;
  - robustness around the nominal;
  - the measurement's outputs predicted by the laboratory model;
  - the report's sections, run id, revision and status; the exports'
    headers and rows.
- `test_harvester_operations.cpp`: `reference-study` names its configuration.
- `tests/app/test_energy_harvester_demo.cpp` (2 cases):
  - Demo O from a clean state: every step done, the captions with provenance
    and no digits, the report and exports in the run folder with their
    digests;
  - a missing device, an unknown operation or section fails its step.
- `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults` runs
  it too; `Demo.EveryBundledDemonstrationLoadsAndTellsItsStory`,
  `DemoNarration.EveryBundledDemonstrationIsNarratedHonestly` and
  `DemoTours.TheBundledTourWalksEveryBundledDemonstration` load and check its
  sequence (every `run` step narrated with a computed provenance).
- The numbers in `docs/physics/REH_1_REFERENCE_STUDY.md` were re-derived by
  a default run of the study on the merged tree (run id
  `reh-study-af59abcb975ed7a0`, the same numbers).
- t2 run `20261202T144038-1038552`: PASS (core 1717 cases, gui 212, gui-demos 18), on the tree merged with master; no FLAKY case.

## Regression impact and documentation

- **The demo controller:** new actions only (the `harvester.*` runs and the
  workspace's `show` with `keepRevision` and `optimizationTemplate`); no new
  step action and no schema change.
- **The standard tour:** gains Demo O as an optional stop.
- **The panel's validation test:** now selects REH-1 among the example's
  four devices.

## Limitations

- The study and the demonstration are calculations of an illustrative design.
- No measurement exists, and the device is unvalidated against experiment.
- The optimization and the robustness use the reduced-order model.

## Traceability

REQ-CHAT-20261128-121 -> RES-REH-043, RES-REH-044, RES-REH-045 -> WORK-000181 -> evidence (pending)

## Transitions

- 2026-12-01T00:45:12.207751+00:00 created in active by agent-dev-20261128230417-d19bcd
- 2026-12-02T19:47:02.552462+00:00 active -> completed by agent-dev-20261128230417-d19bcd
