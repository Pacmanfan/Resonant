# WORK-000294: LumaForge phase 6: the example library

**Test-Run:** 20261206T191740-3126827
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-phase-6-the-example--req-chat-20261206-018.md
**Requirements:** RES-LUMA-016, RES-LUMA-008, RES-LUMA-012
**Decision:** ADR-000337
**Evidence:** VER-000299
**Test-Suites:** lumaforge, layering

## Scope

LumaForge phase 6 (the prompt's section 11 and Phase 6): the example library. At least the
first five examples complete, reproducible, openable, editable and saved as new projects, with
the gallery's thumbnails and descriptions, and the examples as versioned regression tests of
the optical engine. Delivered: examples 1 to 5 and 8; examples 6 (one object, two images) and 7
(chromatic light) need multi-condition and broadband design in LumaForge, phase 7
(REQ-CHAT-20261206-019), and stay listed as in preparation.

## Implementation

- `src/lumaforge/model/ExampleBuilder.{h,cpp}` (new): an example is made from its catalogue
  recipe through `LumaForgeService` (`project.new`, the recipe's `workflow.update` steps, a
  picture imported from the library, `workflow.confirm` 1 to 4, `design.run`, the notes with an
  appended **As calculated** section, `project.save` as a folder); the thumbnail is drawn from
  the stored validated simulation; `ExampleMetrics` and `ExampleExpectation` (versioned, with
  tolerances 0.02 NCC, 0.03 SSIM, 0.02 light); `rebuildExampleLibrary` (writes the folders, the
  thumbnails and the catalogue's folder, thumbnail, status and expectation, keeping the
  catalogue's key order; the version changes only with the metrics); `checkExample` (the stored
  project complete, current and matching; optionally rebuilt and compared, verdict included).
- `ExampleCatalog`: the `recipe` and `expected` fields, validated on load.
- `src/lumaforge/main/main.cpp`: `--build-examples <library>` and `--example <id>`.
- `examples/lumaforge`: recipes, new descriptions and six built examples
  (`light-writes-a-word`, `a-picture-made-of-light`, `the-solar-signature`,
  `laser-light-sculptor`, `the-reflective-signature`, `many-places-at-once`), each with its
  project folder and `thumbnails/<id>.png`; `sources/` (the notes of each example, `moon.png`
  drawn by `make_moon.py`, `sun-symbol.svg`, `star.svg`, a README); the README.
- `LumaAnalysis`: for a custom `points` target, the light shared between the spots (achieved
  against asked) and the light in the spots (`spotShares`); both are key measures in step 5.
- `LumaScene::configurationHash` leaves out the scene's id and name (the project's): an opened
  example (a copy with a new id) kept its design current but showed its simulation as out of
  date; copies and duplicates now keep their simulations current.
- App: `ExampleGallery` shows each finished example's calculated result on its card;
  `DesignWorkspace` opens a finished example on step 5 with the Comparison tab, scrolled to the
  result card; `DesignStagePage` adds the optic's height (**As the image** by default) and
  `CalculateStagePage` the target floor (**Least light in dark parts**) to their Advanced
  sections.

Decisions (recorded in `docs/architecture/LUMAFORGE_ARCHITECTURE.md`, "Phase 6 as delivered"):
- Examples are made, never drawn: recipes of service operations, thumbnails from the stored
  simulation, notes that end with the calculated numbers.
- Two layers of regression: the stored projects against their expectation (model group, under
  a second) and each example rebuilt from its recipe (t2 `examples` group, about a minute);
  physical tolerances instead of exact equality.
- Recipes chosen by measurement, with the measured alternatives stated in the notes: LUMA on a
  square plate (0.94; 0.86 on the default plate, LIGHT about 0.68); a flat-top square for the
  laser (0.999; a ring reached only 0.3 to 0.55 with this method); example 8 as three spots of
  powers 1 : 2 : 3 on one surface (17 / 33 / 49 % achieved) with a 0.2 % target floor (at the
  usual 2 % only 46 % of the light reached the spots).
- Example 8 is a pattern of spots on one surface, not points in space (REQ-005 is the engine's).
- The library is about 14 MB (6 MB compressed); it is rebuilt only when what it produces changes.

## Tests

- `tests/lumaforge/test_lumaforge_examples.cpp` (new): `LumaExampleLibrary` 5 (every finished
  example complete, current and matching its catalogue expectation, with notes in every
  section; thumbnails identical to those drawn from the stored simulation, 320 x 180; a check
  names a wrong expectation, a missing one and a stale design and simulation; recipes and
  expectations validated when the catalogue loads, building refused without a recipe; the spots
  example shares the light 1 : 2 : 3 within 0.03), `LumaAnalysis` 1 (`spotShares`), and
  `LumaExampleRebuild` 6 (each example rebuilt from its recipe through the optical engine and
  matching its expectation; measured: every rebuild reproduced the stored metrics exactly).
- `tests/lumaforge/test_lumaforge_examples_gui.cpp` (new, `LumaForgeExamplesGui` 2): the gallery
  with the calculated results; each of the six opened as a copy on its current result (step 5,
  the Comparison tab, the current simulation, scrolled to the result); one changed (word,
  distance, material through the widgets), recalculated at preview, saved as a new project,
  the original unchanged.
- Updated: `test_lumaforge_model.cpp` (at least seven ready examples), `test_lumaforge_optics.cpp`
  (the configuration hash ignores the project's identity).
- Registered in `scripts/test_manifest.json`: `LumaExampleLibrary/*` (model),
  `LumaForgeExamplesGui/*` (gui), and the new `examples` group (`LumaExampleRebuild/*`, t2,
  two shards).

## Regression impact and documentation

- Affects the example gallery, opening an example, the configuration hash of every simulation
  (projects saved before show their simulation as out of date once), steps 4 and 5's Advanced
  sections and the analysis of `points` targets. LumaForge's model and GUI suites pass.
- Documentation: `docs/lumaforge/EXAMPLES.md` (new), `README.md`, `GETTING_STARTED.md`,
  `GUIDED_WORKFLOW.md`, `DESIGN.md`, `CAPABILITIES.md`, `PROJECT_FORMAT.md`, `API.md`;
  `examples/lumaforge/README.md`, `examples/lumaforge/sources/README.md`;
  `docs/requirements/lumaforge.md` (RES-LUMA-016 delivered note);
  `docs/architecture/LUMAFORGE_ARCHITECTURE.md`; `IMPLEMENTATION_STATUS.md`; `docs/README.md`.

## Traceability

REQ-CHAT-20261206-018 -> RES-LUMA-016, RES-LUMA-008, RES-LUMA-012 -> WORK-000294 -> evidence (pending)

## Transitions

- 2026-12-06T23:28:21.517650+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-07T00:34:43.536773+00:00 active -> completed by agent-dev-20261206131719-ff86ad
