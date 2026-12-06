# WORK-000284: LumaForge phase 1: the standalone foundation

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-phase-1-the-standalo-req-chat-20261206-013.md
**Requirements:** RES-LUMA-002, RES-LUMA-003, RES-LUMA-004, RES-LUMA-005, RES-LUMA-006, RES-LUMA-007, RES-LUMA-008, RES-LUMA-016, RES-LUMA-017, RES-LUMA-018, RES-LUMA-019, RES-LUMA-021, RES-LUMA-022
**Decision:** ADR-000337
**Evidence:** VER-000289
**Test-Suites:** lumaforge, core, layering
**Test-Run:** 20261206T140816-2048158

## Scope

Phase 1 of LumaForge (the prompt's section 23, Phase 1; plan in
`docs/architecture/LUMAFORGE_ARCHITECTURE.md` §9): LumaForge's own executable, which starts
without the RESONANT application; the main window, home screen, example gallery and guided
design workspace; project management and the `.lumaforge` project format; preferences; the
guide; `LumaForgeService`; the layering rules; the test suite, with a test that the executable
starts on its own.

Decisions made without asking (the owner's standing instruction not to block on questions):
- An imported target image is kept in the project unchanged (`target.importImage`); phase 3
  processes it through the engine's target distributions.
- The target preview draws the user's input with Qt and is labelled as the input, never as a
  result; phase 3 replaces it with the engine's rasterization.
- Steps 5 and 6 exist and state that this version cannot calculate a design or generate
  geometry (`designCalculationAvailable()` is false); nothing stands in for a result.
- The catalogue lists the prompt's eight examples as in preparation, plus `starter-luma`, a
  starting configuration labelled as such.
- A project opened by its path from inside the example library opens as an untitled copy.
- The display units default to millimetres; projects store metres.
- LumaForge does not install into the RESONANT Linux bundle yet (its bundle is phase 8).

## Implementation

- `src/core/archive/ZipArchive` (new, shared): a stored ZIP reader and writer with CRC-32,
  UTF-8 names, safe-name checks, deterministic output and atomic file writes. It refuses
  compressed, encrypted, ZIP64, corrupt and duplicate entries.
- `src/lumaforge/model` (new library `resonant_lumaforge_model`, no Qt):
  - `LumaProject`: the sections, their JSON and the validation of every value against the
    choice lists.
  - `LumaPackage`: the package and its folder form, with SHA-256-checked files and a migration
    through `migrateDocument`.
  - `ChoiceCatalog`: the presets; materials from `referenceOpticalMaterials()`, quality levels
    from `fidelityPreset`.
  - `DesignWorkflow`: stage states, recommendations with explanations, configuration notes.
  - `ExampleCatalog`, `LumaPreferences`, `CapabilityMatrix`, `LumaVersion`.
  - `LumaForgeService`: 21 JSON operations by name.
- `src/lumaforge/app` (new library `resonant_lumaforge_app`, Qt Widgets with Designer forms in
  `forms/`):
  - `LumaMainWindow`, `HomeScreen`, `ExampleGallery`, `DesignWorkspace`;
  - `StagePages` (six stage forms), `CollapsibleSection`, `WorkflowPreviews`;
  - `LumaPreferencesDialog` and `LumaPreferencesStore` (settings identity Resonant/LumaForge);
  - `DocumentationWindow`, `LumaAboutDialog` (the capability matrix);
  - `LumaTheme` (dark and light), `LumaMark` (the logo), `LumaApplication`, `LumaPaths`;
  - `LumaProjectController`: the GUI's one route to the service.
- `src/lumaforge/main/main.cpp`: the `lumaforge` executable (`--version`, `--smoke-test`,
  a project argument).
- Builds:
  - `project.pro` sub-projects with their order;
  - the `.pro` files;
  - `src/lumaforge/CMakeLists.txt`, `tests/lumaforge/CMakeLists.txt` and the top-level
    `CMakeLists.txt`.
- `tools/check_layering.py`: the LumaForge rules (no `src/app` or `src/hardware`; no Qt in the
  model; nothing outside `src/lumaforge` includes LumaForge) and the archive rule.
- `examples/lumaforge`: `catalog.json` (the eight planned examples, in preparation, and
  `starter-luma`), `README.md` and `starter-luma/`.
- `docs/lumaforge`: README, GETTING_STARTED, GUIDED_WORKFLOW, CAPABILITIES, PROJECT_FORMAT
  and API.

## Tests

- `tests/core/test_archive_zip.cpp` (7 cases, in the core suite):
  - the CRC-32 check value;
  - exact round trips of binary data;
  - reading an archive written by Python's `zipfile`;
  - deterministic, standard structure;
  - refusal of unsafe and repeated names;
  - refusal of compressed, corrupt and truncated archives;
  - atomic file writes.
- `tests/lumaforge` (new suite `lumaforge`, registered in `scripts/test_manifest.json`; group
  `model` t1 offscreen, group `gui` t2 under xvfb-run):
  - `test_lumaforge_model.cpp` (16 cases):
    - package and folder round trips, and the ZIP's content;
    - refusal of corrupt, missing, foreign and newer projects, and of invalid settings;
    - materials from the engine's catalogue, and quality levels from its fidelity presets;
    - the stage order, and that calculation is not pretended;
    - recommendations and configuration notes;
    - the service's operations and their errors;
    - revisions;
    - image import;
    - the example catalogue and its protected copies, including by path;
    - the installed library;
    - preferences;
    - the capability matrix.
  - `test_lumaforge_gui.cpp` (9 cases), driven through the widgets:
    - the home screen;
    - a new design walked through steps 1 to 5;
    - Advanced sections and Advanced Mode;
    - save, recent, reopen and save as a folder, and a missing recent project;
    - the unsaved-changes prompt;
    - the gallery's cards, filter and copies;
    - preferences applied to new designs and units;
    - the guide and About;
    - the target preview.
  - `test_lumaforge_launch.cpp` (3 cases): the built `lumaforge` executable runs as its own
    process:
    - `--version`;
    - `--smoke-test` reaches its main window and a new design, finds the examples and the
      guide, and prints `LUMAFORGE READY 0.1.0`;
    - its symbol table holds LumaForge's names and none of `resonant_app`.
- `tools/check_layering.py` passes. A scratch copy with a Qt include in the model, a `src/app`
  include and a core file including LumaForge produced the three expected violations.
- The CMake configuration with the new targets succeeded (`build/cmake-debug`, Ninja, Debug).
  The CMake build of those targets was stopped to give the machine to the t2 run; it is built
  and checked in phase 2 (REQ-CHAT-20261206-014). The qmake build is the one tested here.
- t2 run `20261206T140816-2048158`: PASS (20 jobs: core/unit 2087 cases, app/gui 321,
  app/gui-demos 46, lumaforge/model 16, lumaforge/gui 12, layering, audits).

## Regression impact and documentation

- RESONANT is unchanged: LumaForge's targets are new and nothing outside `src/lumaforge` uses
  them (layering rule). The core gains `src/core/archive` only.
- Documentation:
  - `docs/lumaforge/` (the user guide), linked from `docs/README.md`;
  - `BUILDING.md` (where the executable is);
  - `docs/architecture/overview.md` (the layer);
  - `docs/architecture/LUMAFORGE_ARCHITECTURE.md` (phase 1 as delivered);
  - `docs/requirements/lumaforge.md` (RES-LUMA-008 and RES-LUMA-016 extended);
  - `IMPLEMENTATION_STATUS.md` (category 2 row).

## Traceability

REQ-CHAT-20261206-013 -> RES-LUMA-002, RES-LUMA-003, RES-LUMA-004, RES-LUMA-005, RES-LUMA-006, RES-LUMA-007, RES-LUMA-008, RES-LUMA-016, RES-LUMA-017, RES-LUMA-018, RES-LUMA-019, RES-LUMA-021, RES-LUMA-022 -> WORK-000284 -> evidence (pending)

## Transitions

- 2026-12-06T19:06:28.499828+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-06T19:27:53.443728+00:00 active -> completed by agent-dev-20261206131719-ff86ad
