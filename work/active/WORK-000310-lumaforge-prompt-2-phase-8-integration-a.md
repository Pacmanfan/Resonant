# WORK-000310: LumaForge Prompt 2 phase 8: integration and release

**Status:** active
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-prompt-2-phase-8-int-req-chat-20261206-029.md
**Requirements:** RES-LUMA-026, RES-LUMA-035, RES-LUMA-036, RES-LUMA-037, RES-LUMA-038, RES-LUMA-039
**Evidence:** pending

## Scope

LumaForge Prompt 2 phase 8 (REQ-CHAT-20261206-029; prompt §20, §25.2, §26, §27, §28, §30, §31
phase 8, §34): integration and release. It covers:
- the Advanced Workspace (§25.2), on model operations;
- the visualizations still missing from RES-LUMA-038: the 3D surface of the relief, and the
  feasibility overlay;
- the inverse design's iterations as a design field;
- a test that every operation is documented (§27), and a test that a project stays portable
  (§28);
- the full regression, the performance review, the demonstration verification, the packaging
  and the final acceptance audit.

## Decisions

- **One window for the Advanced Workspace.** It has nine tabs (parameters, element,
  frequencies, propagation, focal region, material, fabrication limits, optimization,
  measurements). A tab computes when it is first shown, and its button recomputes. The guided
  steps are unchanged; the window opens from Design > Advanced Workspace (Ctrl+Shift+W) and
  from the designer's Advanced button.
- **Its analyses are model operations.** `DiffractiveAnalysis`: `diffractive.element`,
  `.spectrum`, `.propagate`, `.focalRegion`, `materials.dispersion`. They run in the background
  on a copy of the design, so a script gets the same numbers and the window keeps no optics of
  its own (§27: no GUI-only optical calculation). They take `execute` access, except the
  dispersion, which is a catalogue read (`read`).
- **The element plane is the simulation's own sampling.** `diffractiveElement` reuses the
  designer's grid plan and sampling. An inverse design not yet designed is refused with what to
  do, rather than analysed with a structure it does not have. A structural colour has no single
  element field and is refused.
- **The propagation tab passes the engine's own controls through unchanged.** These are the
  method, the padding, the largest grid and acceptance of an unreliable result. The engine
  refuses a request that fails a check, with the remedy; an accepted unreliable result is
  marked.
- **The propagated pictures are cropped to the light.** They show the centred part beyond
  which the irradiance stays below 10⁻⁴ of the peak (the logarithmic picture's floor), and say
  so; "Show the whole window" shows it all. The numbers are always the whole window's. A
  power-share crop (99.5 %) was tried first: a lens's scattered higher orders spread the share
  over the whole window, so it cropped nothing.
- **The x-z map is a map.** It is drawn with z and x on their own scales, not square samples:
  the region is 40 mm long and 1 mm wide.
- **Iterations are a design field.** `target.iterations` is part of the design's fingerprint
  and written only when set, so that every earlier design and example keeps its text and its
  key. 0 keeps each design's default; a preview takes at most 40 (a hologram 30).
- **The 3D relief is the fabrication library's own solid.** It uses `reliefSolid`, the
  triangles an export writes, drawn from at most 200 samples a side, its heights multiplied so
  that the depth shows as a twelfth of the width, with the factor stated. In the Playground it
  is drawn from the relief view the result shows (`reliefFromView`, the inverse of
  `reliefView`). One graphics view is kept across results, so a context is not made for each.
- **The feasibility overlay shows where the process changes the relief.** It is as made − as
  designed, in nm, signed. Each shown cell keeps the largest change of its block with its sign,
  so that a narrow closed gap is not averaged away. The share of the samples changed by more
  than 0.1 nm is stated. Nothing is shown when the two reliefs lie on different grids.
- **Portability is tested rather than assumed.** A project saved as a package and as a folder
  is moved to another folder, reopened, and calculates the same figures. No file of it names
  the folder it was saved in.
- **Found in the performance review, fixed:**
  - The full calculation of the designer's default eight-level lens was refused: the angular
    spectrum's band limit at the focus removed 0.13 % of the light (the staircase's −7th and
    9th orders) at the axial scan's padding. The focal plane is now computed as the engine
    recommends (the angular spectrum on a larger grid), with a statement saying so. The figure
    meets its scalar-theory reference.
  - `lumaforge --run-demo` computed on one core and now uses the thread pool, as the Demo
    Studio window and `demos.run` do (all nine: 115 s → 50 s).
- **Performance is measured through the automation transport,** as a script calls it: a
  `lumaforge --serve` socket and the bundled Python client. The numbers are in the acceptance
  audit.

## Implementation

- `src/lumaforge/model/DiffractiveAnalysis.{h,cpp}` (new): the five operations.
- `src/lumaforge/model/DiffractiveDesign.{h,cpp}`:
  - `DiffractiveElement` and `diffractiveElement`;
  - `directionSpectrumView`;
  - `reliefChangeView` and `FabricationAssessment::madeChange` (in its JSON views when
    present);
  - `reliefFromView`;
  - `DiffractiveDesign::iterations` (JSON, validation 5..2000, the beam shaper's and the
    hologram's keys and settings);
  - the focal plane as the engine recommends when refused.
- `src/lumaforge/model/ConditionDesign.cpp`: the two-images key and iterations, and the
  overlay.
- `src/lumaforge/model/DemoStudio.{h,cpp}`: `demoViewFromJson`.
- `src/lumaforge/model/LumaForgeService.cpp`: the operations listed, dispatched and given their
  access.
- `src/lumaforge/app/AdvancedWorkspace.{h,cpp}` and `forms/AdvancedWorkspace.ui` (new).
- `src/lumaforge/app/LumaMainWindow.{h,cpp}` and `forms/LumaMainWindow.ui`: Design > Advanced
  Workspace, and the window's Fabrication and Laboratory buttons.
- `src/lumaforge/app/DiffractiveWorkspace.{h,cpp}` and `forms/DiffractiveWorkspace.ui`: the
  Advanced button and the overlay in step 7.
- `src/lumaforge/app/FabricationWorkspace.{h,cpp}`: the overlay as the sixth picture.
- `src/lumaforge/app/OpticalSceneView.{h,cpp}`: `reliefDrawing`.
- `src/lumaforge/app/PlaygroundWindow.{h,cpp}`: the surface in 3D.
- `src/lumaforge/app/DocumentationWindow.cpp`: the new page in the guide's order.
- `src/lumaforge/main/main.cpp`: `--run-demo` on the thread pool.

## Tests

- `tests/lumaforge/test_lumaforge_advanced_workspace.cpp` (new, 11 cases):
  - `LumaDiffractiveService` (9 cases): the element plane, the spectrum, the propagation and
    its refusals, the focal region, the material, the refusals, the iterations, the overlay,
    and the service with every operation documented in `docs/lumaforge/API.md`;
  - `LumaProjectPackage.AProjectMovedElsewhereCalculatesTheSame`;
  - `LumaDiffractive.TheEightLevelLensIsCalculatedInFull`.
- `tests/lumaforge/test_lumaforge_advanced_workspace_gui.cpp` (new): two
  `LumaForgeDiffractiveGui` cases, the Advanced Workspace driven tab by tab, and an inverse
  design designed again.
- `tests/lumaforge/test_lumaforge_diffractive_gui.cpp`: the Playground's surface in 3D.
- `tests/lumaforge/test_lumaforge_fabrication_engineering_gui.cpp`: six pictures (the overlay).
- `tests/lumaforge/test_lumaforge_fabrication_engineering.cpp`: `fabrication.feasibility` returns
  three views, the third the overlay.
- Run locally before t2: every new case passed; the whole LumaForge binary under xvfb
  (`tmp/full29.log`): 184 cases, 183 passed and 1 failed. The failure was
  `LumaFabrication.TheServiceSelectsAssessesReplicatesPreparesAndRecords`, which expected two
  feasibility views; the overlay is the third. The test now checks the overlay, and it passed
  when run alone.

## Regression impact and documentation

- A design without `target.iterations` keeps its JSON and its key, so the examples, demos and
  saved projects are unchanged. The only new key in an assessment's JSON is a third view when
  the process changes the relief. The Fabrication workspace shows a sixth picture.
- The eight-level lens's full calculation now succeeds where it was refused. The four-level
  lens and the preview take the same path as before.
- Documentation:
  - `docs/lumaforge/ADVANCED_WORKSPACE.md` (new);
  - `API.md` (the five operations);
  - `PROJECT_FORMAT.md` (`target.iterations`);
  - `DIFFRACTIVE_DESIGNER.md` (the overlay, the Advanced Workspace, the operations);
  - `PLAYGROUND.md` (the surface in 3D);
  - `README.md` (the page);
  - `docs/requirements/lumaforge.md` (phase 8 notes on RES-LUMA-026, -035 to -039);
  - `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (§7.2 as built, §9.1 phase 8);
  - `docs/audits/lumaforge-optical-engineering-acceptance.md` (new: the final audit).

## Traceability

REQ-CHAT-20261206-029 -> RES-LUMA-026, RES-LUMA-035, RES-LUMA-036, RES-LUMA-037, RES-LUMA-038, RES-LUMA-039 -> WORK-000310 -> evidence (pending)

## Transitions

- 2026-12-07T12:42:02.416326+00:00 created in active by agent-dev-20261206131719-ff86ad
