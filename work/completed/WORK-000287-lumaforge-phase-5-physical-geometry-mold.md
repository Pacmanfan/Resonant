# WORK-000287: LumaForge phase 5: physical geometry, molds, validation and export

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-lumaforge-phase-5-physical-geo-req-chat-20261206-017.md
**Requirements:** RES-LUMA-015, RES-LUMA-005, RES-LUMA-018
**Decision:** ADR-000337
**Evidence:** VER-000291
**Test-Suites:** lumaforge, core, layering
**Test-Run:** 20261206T160553-2352816

## Scope

Phase 5 of LumaForge (the prompt's section 12 and Stage 6; plan in
`docs/architecture/LUMAFORGE_ARCHITECTURE.md` §6 and §9): a separate, Qt-free physical
geometry subsystem (`src/core/fabrication`) that derives solids from an optical plate, both
fabrication workflows (direct negative mold; positive master then secondary mold), mesh
validation, traceability of the optical faces to the design, export as STL, OBJ, PLY, 3MF and
STEP, and LumaForge's step 6 with its service operations.

Decisions (recorded in the architecture's "Phase 5 as delivered"):
- Phase 5 was done before phases 3 and 4: they consume REQ-CHAT-20261206-003's target
  distributions and inverse design, which are not on master yet; phase 5 needs only an
  assembly with a freeform face (phase 2). The lead was told (MSG-1c6ab1f026).
- Solids are built from height functions (reliefs and slabs), closed and outward by
  construction, and validated anyway; no mesh booleans.
- The optical faces are the engine's height fields through `HeightField::at`, in the plate's
  frame (back(x, y) = back.at(-x, y)); checked against the engine's compiled faces.
- The direct mold is open-faced with a cover plate on corner posts, pouring and venting
  channels through the rim; an optic shaped on both faces is refused there (the positive
  master makes it, with a parting plate).
- Step 6 opens with steps 1 to 4: before a design exists it makes the unshaped blank, labelled
  as such in the step, the preview and the report; only an export of a designed optic
  completes step 6. Plates only; lenses and mirrors are refused with the reason.
- STEP comes from `geometry/StepWriter` (metres); the other formats are millimetres, so the
  ASCII STL is `MeshExport`'s rather than `writeStlSolids` (metres).
- Engine finding reported to the lead (MSG-a143e2f6bc): `OpticalSurface::intersectField`
  clips rays to the node extremes, but Catmull-Rom overshoots between nodes, so rays can miss
  a height-field face where it rises above its highest node. Not changed here (the lead's
  file); the phase 5 tests check the geometry against the engine's surface definition.

## Implementation

- `src/core/fabrication/ReliefSolid.{h,cpp}` (new): `buildRelief` (a cell grid over a base:
  empty, flat or surface cells, vertical walls zipped between neighbours with no T-junctions;
  refuses crossing tops, diagonal-only contacts, tops at the base) and `buildSlab` (two faces
  sampled on their own grids, sides zipped).
- `src/core/fabrication/MeshValidation.{h,cpp}` (new): welding, degenerate, boundary,
  non-manifold and misoriented edges, shells, volume, area, edge lengths, and
  self-intersections through a uniform grid (exact strict crossings; pairs sharing a vertex
  test only the edges opposite it).
- `src/core/fabrication/MeshExport.{h,cpp}` (new): binary and ASCII STL, OBJ, ASCII PLY, 3MF
  (`archive/ZipArchive`), STEP (`geometry/StepWriter`); readers for all six; atomic files.
- `src/core/fabrication/FabricationGeometry.{h,cpp}` (new): `PlateOptic`,
  `FabricationOptions` (validated, JSON with unknown keys refused), the reference optic, the
  negative mold, the positive master with support base, keys, mold box and parting plate,
  the shrinkage allowance, the surface traces (at the design's nodes and between them), the
  geometric and optical-surface warnings and the fabrication report.
- `src/lumaforge/model/LumaFabrication.{h,cpp}` (new): the project's options, the plate
  mapping, generation, the configuration key, export with read-back and the record in the
  project (`exports`, `fabrication/<id>/report.json`).
- `src/lumaforge/model/LumaForgeService.{h,cpp}`: `fabrication.options`, `.generate`,
  `.export`, `.exports`, `.report`; stage 6 `advanced` validated; `generateGeometry` and
  `recordExport` for the window's job.
- `src/lumaforge/model/DesignWorkflow.{h,cpp}`: step 6 opens with steps 1 to 4, state `open`,
  complete only with an export of a designed optic. `CapabilityMatrix.cpp`: geometry
  generation available. `ChoiceCatalog.cpp`: the workflows described as built.
- `src/lumaforge/app/LumaProjectController.{h,cpp}`: the geometry job (`GeometryJob` on a
  copy of the project), `geometryCurrent`, `exportGeometry`.
- `src/lumaforge/app/StagePages.{h,cpp}`, `forms/FabricateStagePage.ui`: step 6 (workflow,
  design state, generate, what will be made, how to make it, geometric quality, optical
  surface quality, intended changes, formats, export, Advanced options).
- `src/lumaforge/app/DesignWorkspace.{h,cpp}`, `forms/DesignWorkspace.ui`: the Geometry tab;
  `OpticalSceneView.{h,cpp}`: `geometryDrawing` and the solids' colours.
- `tools/check_layering.py`: `archive` and `fabrication` include no physics domain, coupling,
  services or Qt.

## Tests

- `tests/core/test_fabrication.cpp` (new): `FabricationSolids` (relief volume equals its
  columns; refusals; slab), `FabricationValidation` (open, misoriented, inverted, doubled,
  crossing and separate boxes), `FabricationExport` (every format read back as the same closed
  solid; names; refusals), `FabricationWorkflows` (the mold's cavity exact at the design's
  samples against an independent probe; finer meshes closer; face-down and the refusal of two
  shaped faces; the master, keys, mold box, parting plate; shrinkage; the report; steep and
  thin features warned).
- `tests/lumaforge/test_lumaforge_fabrication.cpp` (new, `LumaFabrication`, model group):
  the blank's mold labelled; the geometry's faces against the engine's compiled faces (frame
  and height field) and its axial ray hits; the exported optic's vertices on the engine's
  surface; both workflows with options and overrides; a mirror refused; export in all six
  formats read back from disk, the report on disk and in the project, save and reopen, stale
  geometry refused; the service operations and their refusals.
- `tests/lumaforge/test_lumaforge_fabrication_gui.cpp` (new, `LumaForgeFabricationGui`, gui
  group): step 6 driven through its widgets for the blank (warning, generate, summary,
  Geometry tab, export of two formats, staleness after an Advanced change) and for a designed
  plate (positive master with keys and mold box, export completes step 6).
- Updated: `LumaWorkflow` (step 6 open) and `LumaForgeGui` (step 6 enabled in the list).
- Registered in `scripts/test_manifest.json` (lumaforge model and gui groups; the core suite
  runs every case).

## Regression impact and documentation

- Core: new directory only; no existing core file changed. LumaForge: step 6, the workflow's
  step availability and the capability matrix. The CMake build (cmake-debug) builds and runs
  the new tests too.
- Documentation: `docs/lumaforge/FABRICATION.md` (new), `README.md`, `CAPABILITIES.md`,
  `GUIDED_WORKFLOW.md`, `GETTING_STARTED.md`, `PROJECT_FORMAT.md`, `API.md`;
  `docs/requirements/lumaforge.md` (RES-LUMA-015 delivered);
  `docs/architecture/LUMAFORGE_ARCHITECTURE.md` (phase 5 as delivered, section 6 units);
  `IMPLEMENTATION_STATUS.md`; `docs/README.md`.

## Traceability

REQ-CHAT-20261206-017 -> RES-LUMA-015, RES-LUMA-005, RES-LUMA-018 -> WORK-000287 -> VER-000291

## Transitions

- 2026-12-06T20:22:27.469918+00:00 created in active by agent-dev-20261206131719-ff86ad
- 2026-12-06T21:15:56.550879+00:00 active -> completed by agent-dev-20261206131719-ff86ad
