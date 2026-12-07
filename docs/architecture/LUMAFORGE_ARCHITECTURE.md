# LumaForge — audit, architecture and plan

**Status:** current (the plan before the application; each phase corrects this document when it finds it wrong)
**Request:** REQ-CHAT-20261206-012 (the LumaForge prompt, section 23 Phase 0); its phases 1–8 are REQ-CHAT-20261206-013..020 (§9)
**Decision:** ADR-000337
**Requirements:** `docs/requirements/lumaforge.md` (RES-LUMA-001..023)
**Builds on:** ADR-000336 and `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` (the shared optical engine)

LumaForge — *Computational Optical Design by RESONANT* — is a standalone application of the
RESONANT ecosystem. A user describes a desired optical result (an image, a word, a pattern),
chooses the light and where it should go, and LumaForge calculates the optical object that
produces it, simulates it, compares the predicted projection with the intent and generates
the geometry to make it. Its tagline is *Shape Light. Create Form.*

It is simple on the surface and sophisticated underneath. The surface is LumaForge's own
application layer. Underneath is the shared computational optics engine of RESONANT
(`src/core/optics`, ADR-000336), which LumaForge consumes and never duplicates.

## 1. Scope

In scope (the prompt's sections 1–22, delivered by phases 1–8):
- its own executable, main window, identity, preferences, projects, guided workflow, example
  library and documentation;
- targets as desired optical distributions (binary and grayscale images, text, patterns,
  geometric targets) with a non-destructive processing pipeline;
- sources, materials and projections chosen through presets, with every engine parameter
  reachable in advanced sections;
- the optical assembly as the central design object, compiled into the engine's scene;
- forward simulation, inverse design, forward validation and quantitative analysis by the
  shared engine;
- physical geometry derived from the optical design: the positive optic, a direct negative
  mold, a positive master with its secondary-mold references, mesh validation and export;
- at least five complete example projects that are also regression tests;
- an experiment workspace, automation, documentation and the release bundle.

Out of scope, stated as in ADR-000336:
- **Wave optics.** Diffraction, interference, coherence and polarization transport are not
  modelled. LumaForge shows the physics capability matrix (§5.4) and never presents a
  geometric result as a wave-optics one.
- **Manufacturing process engineering.** Procurement, process parameters, laboratory
  procedures and tooling design are excluded. LumaForge generates geometry and reports its
  geometric and optical-surface caveats; it does not plan production.

## 2. The audit

Read from the code and its tests on 2026-12-06: master at 07245cc2, and the shared optical
engine of REQ-CHAT-20261206-002 as it reached master in 127b7a0f ("Sculpting Light phase 1:
the optical engine", documented in `docs/optics/OPTICAL_ENGINE.md`).

### 2.1 Reusable capabilities

| Need (prompt §2.3) | What exists | Category | LumaForge's use |
|---|---|---|---|
| Optical simulation | `src/core/optics` (REQ-CHAT-20261206-002): `OpticalScene` (media, elements: plate, mirror, lens, surface, absorber; sources; targets; `TraceSettings`), `compile`, the non-sequential `Tracer` (Fresnel split averaged over polarization, total internal reflection, metals by complex index, Beer–Lambert absorption, deterministic for any thread count), `IrradianceMap` with per-cell sampling error, `EnergyLedger`, recorded `PathSegment`s, `OpticsTraceJob` | existing, reusable | the only tracer LumaForge uses: every displayed projection and every validation |
| Surfaces | `optics/OpticalSurface`: plane, spherical cap, `HeightField` (bicubic freeform), triangle mesh under a bounding-volume hierarchy; `tessellate` | existing, reusable | the assembly's surfaces; the freeform face of a designed optic |
| Sources | `optics/OpticalSource`: directional, sun (angular disc 4.65 mrad), point, extended (Lambertian area), spotlight (cos^m), LED (emitting disc, cos^m, phosphor-white spectrum), laser (Gaussian waist, M², divergence); `optics/OpticalSpectrum` | existing, reusable | the five presets of Stage 2 are parameter sets of these kinds (§5.2) |
| Materials | `optics/OpticalMaterialData`: a cited catalogue (air, water, fused silica, BOROFLOAT 33, N-BK7, PMMA, polycarbonate, sapphire, aluminium, stainless steel, gold) with source, dataset, conditions and wavelength range; `PhysicsDomain::Optical` property sets in `materials` with provenance | existing, reusable | the material picker and its provenance labels; custom materials are library materials |
| Fidelity | `optics/OpticsFidelity`: Preview, Standard, High (rays, target and design resolution, iterations) | existing, reusable | LumaForge's Preview, Design and Validation quality levels |
| Inverse design | planned in `src/core/optics` by REQ-CHAT-20261206-003: target distributions (text through a vendored TrueType reader, PNG/JPEG, SVG, geometric generators), the transport map, refractive and reflective surface construction, forward validation, the design report; multi-condition and spectral design (REQ-004); point and region targets, beam-shaping and uniformity metrics, sensitivity (REQ-005) | planned (the lead's requests) | consumed by Stages 4–5; LumaForge adds no caustic solver |
| Geometry and mesh | `geometry/TriangleMesh` (float, display), `geometry/MeshChecks` (`checkMesh`: welding, boundary and non-manifold edges, degenerate triangles, volume; printability; ASCII STL and OBJ of a display mesh), `geometry/StepWriter` (`NamedSolid` in double precision, `isClosedSurface`, `enclosedVolume`, faceted STEP AP214, ASCII STL) | existing, needs extension | the solids of §6 are `NamedSolid`s; their STEP and ASCII STL come from `StepWriter` |
| Physical geometry | nothing derives a solid or a mold from an optical surface; no self-intersection test, no binary STL, PLY or 3MF | missing, required | a new shared subsystem `src/core/fabrication` (§6) |
| Rendering | `src/render`: `Renderer` (OpenGL 4.5 Core), `Camera`, `MeshLayer`, `LineLayer`, `ScalarMeshLayer`, `GridLayer`, `requiredSurfaceFormat` | existing, reusable | LumaForge's 3D views host a `render::Renderer` in their own `QOpenGLWidget` |
| Colour maps | `visualization/ColorMap` | existing, reusable | irradiance heatmaps, error maps, curvature views |
| Background work | `simulation/Job`, `JobManager` (Qt-free, progress, cancellation, ordered notifications); `compute/ThreadPool` | existing, reusable | every trace and design runs as a job; the GUI never blocks |
| Optimization | `optimization` (problems, L-BFGS-B, Nelder–Mead, differential evolution, NSGA-II, sensitivity, runs) | existing, reusable | the design goals' refinement and the experiment workspace's sweeps (phases 4, 7) |
| Serialization | `project/ProjectSerializer`: JSON with `schemaVersion`, `migrateDocument` and `MigrationSteps`, atomic save; `materialFromJson`/`toJson(Material)` | existing, reusable | the LumaForge project document uses the same migration mechanism |
| Project packaging | a Resonant project is one JSON file; demonstration packages are folders with a SHA-256 manifest (`demo/Package`); release ZIPs are made by Python (`tools/release`); nothing in C++ reads or writes a ZIP | missing, required | a new shared ZIP container `src/core/archive` (stored entries, CRC-32, no new dependency) |
| Automation | `services` (one implementation per operation, JSON by name, `Session`), `automation_api` (protobuf adapter keyed by method, `Struct` payloads, a local endpoint, `JsonCall`), `automation_host`, Python client, MCP tools | existing, reusable in parts | the dispatcher is bound to a Resonant `Session`; LumaForge exposes its own `LumaForgeService` (§7) through the same conventions |
| Logging and diagnostics | `foundation/Log` (levels, categories, sinks), `compute::detectCompute()` | existing, reusable | LumaForge's log and its diagnostics page |
| Help | `help/` (built by `tools/help/build_help.py`), `help/HelpIndex` in core, `app/HelpWindow` | existing; the window belongs to the Resonant application | LumaForge renders its own Markdown documentation (`docs/lumaforge/`) in its own viewer |
| GUI components | `src/app` widgets (`ViewportWidget` needs `DocumentController`; `FieldImageWidget`, `ColorLegendWidget`, `PlotWidget`) | existing, bound to the Resonant application | not linked: LumaForge does not depend on `src/app` (§3.2); a shared widget library is a later extraction if both applications need the same widget |
| Settings isolation in tests | `tests/app/main.cpp`: a private `QSettings` path per test process (RES-APP-019) | existing pattern | copied by the LumaForge test runner |
| Demo Studio | `demo`, `app/DemoController`, the recorder | existing, reusable | not needed for the examples (they are projects); a LumaForge demonstration is possible later |
| Release | `tools/release/build_linux_zip.sh`, `bundle_policy.json`, `validate_bundle.py`, clean-machine containers | existing, needs extension | phase 8 adds the `lumaforge` executable and its launcher to the bundle |

### 2.2 Names that suggest more than they do

- `manipulators/ReflectorSurface` traces sound, `electromagnetics/OpticalResonator` is a
  paraxial mode model: neither is an optics engine (as ADR-000336 records).
- `geometry/MeshChecks` "printability" checks a closed display mesh in single precision. It
  does not detect self-intersections and does not know an optical surface.
- `services::OpticsService` (REQ-CHAT-20261206-006) will serve the Resonant application's
  project through a Resonant `Session`. It is not a general optics API for other
  applications; the engine's own functions are (§3.3).

## 3. Architecture

### 3.1 Targets and directories

```text
src/lumaforge/model/   resonant_lumaforge_model  static library, no Qt: the LumaForge application model
src/lumaforge/app/     resonant_lumaforge_app    static library, Qt Widgets: windows, pages, controllers (.ui forms)
src/lumaforge/main/    lumaforge                 the executable
src/core/archive/      (in resonant_core)        the ZIP container, shared
src/core/fabrication/  (in resonant_core)        solids and molds from optical surfaces, mesh validation, writers, shared
src/core/optics/OpticalAssembly.*                the assembly model, a new shared file in the engine's domain
tests/lumaforge/       resonant_lumaforge_tests  model, GUI and launch tests (suite `lumaforge`)
examples/lumaforge/    the example projects and their catalogue
docs/lumaforge/        user and developer documentation
```

qmake builds them as sub-projects of `project.pro`, CMake as subdirectories, with the same
source globbing as the other targets.

### 3.2 Dependencies, in one direction

```text
lumaforge ─▶ resonant_lumaforge_app ─▶ resonant_lumaforge_model ─▶ resonant_core
                       │                                              ▲
                       └──────────────▶ resonant_render ──────────────┘
```

- Nothing in RESONANT includes LumaForge: `src/core`, `src/render`, `src/app`,
  `src/hardware`, `src/automation_api`, `src/automation_host` and `src/python` never name
  `src/lumaforge`.
- `src/lumaforge/model` includes no Qt, no OpenGL and nothing of `src/render`, `src/app` or
  `src/hardware`.
- `src/lumaforge/app` includes nothing of `src/app` (the RESONANT application) or
  `src/hardware`.
- `tools/check_layering.py` checks these rules from phase 1.

LumaForge therefore launches without the RESONANT application and without its libraries'
application layer. It shares the scientific core and the renderer.

### 3.3 Consuming the optical engine

LumaForge calls the engine's public functions:
- `optics::compile` and `optics::trace` (or `OpticsTraceJob`) for every forward result;
- the design functions of REQ-CHAT-20261206-003..005 for inverse design;
- the analysis functions for metrics;
- the engine's file readers (REQ-003: `stb_image`, `nanosvg`, `stb_truetype`) for every
  imported image, SVG and text target, so the GUI and automation read a file the same way
  (ADR-000336 decision 6). Qt only displays. LumaForge's own processing pipeline (crop,
  resize, rotate, invert, brightness, contrast, gamma, threshold) is Qt-free code in the
  model library, applied to the decoded grid.

It adds no tracer, material catalogue, source model, target rasterizer or caustic solver
(ADR-000336's single-tracer rule, the prompt's §2.3).

It does not go through `services::OpticsService`, because that service operates on a
Resonant project in a Resonant `Session`, while LumaForge has projects of its own. Both
are adapters of the same engine functions, so there is still one engine. ADR-000337
records this boundary; the owner of RES-COPT-002 is asked to word that requirement as
"the RESONANT application".

What LumaForge needs and the engine lacks is added to shared libraries, never as a private
copy:
- the assembly model, `optics/OpticalAssembly`: components with surfaces, materials and
  poses, compiled into an `OpticalScene`;
- the ZIP container, `archive/ZipArchive`;
- the physical geometry of §6, `fabrication/*`;
- image-similarity metrics, if the engine's analysis lacks them: `optics/ImageMetrics`;
  the measures it lacked (edge sharpness and width, coverage, uniformity, displacement,
  spread, regional errors) are `optics/IrradianceQuality` (phase 4).

When an existing engine file must change, its owner is asked (a path request); LumaForge
works on what does not depend on it meanwhile.

### 3.4 The data model

The prompt's abstractions (§6), where each lives:

| Prompt | Where | What it holds |
|---|---|---|
| OpticalAssembly | `optics/OpticalAssembly` (new, shared) | id, revision, components; compiles into `OpticalScene.elements` |
| OpticalComponent | `optics/OpticalAssembly` | id, name, kind (plate with one or two freeform faces, mirror, lens, aperture stop), material, pose (position, orientation), surfaces, thickness, aperture |
| OpticalSurface | `optics/OpticalSurface` (engine) | plane, sphere, height field, mesh |
| OpticalMaterial | `optics/OpticalMaterialData`, `optics/OpticalMedium`, `materials` (engine and core) | catalogue entries with provenance; custom materials as library materials |
| OpticalSource | `optics/OpticalSource` (engine) + `lumaforge/model/SourcePresets` | the engine's kinds; LumaForge's presets and the user's saved custom sources |
| OpticalScene | `optics/OpticalScene` (engine) | built from a project: assembly, sources, projection target, trace settings |
| ProjectionTarget | `optics/OpticalTarget` (engine) + `lumaforge/model/Projection` | the receiving surface and grid; LumaForge's preset, distance, size, orientation, position |
| TargetDistribution | the engine's target distribution (REQ-003) + `lumaforge/model/TargetDefinition` | what the user gave (file, text, pattern), the processing pipeline, the processed grid, binary or grayscale, physical size |
| RayBundle | `optics::Ray`, `optics::PathSegment` (engine) | rays and recorded paths for drawing |
| OpticalSimulation | `optics::trace`, `OpticsTraceJob` (engine) + `lumaforge/model/SimulationRecord` | the run's settings, seed, fidelity, summary, ledger and maps, kept in the project |
| InverseDesignProblem | the engine's design input (REQ-003) + `lumaforge/model/DesignSettings` | built from the project: target, source, projection, material, design goal and weights |
| OptimizationResult | the engine's design report (REQ-003) | kept in the project's optimization history |
| AnalysisResult | the engine's analysis (REQ-005) + `optics/ImageMetrics` if needed | metrics with plain-language explanations |
| GeometryExport | `fabrication/*` (new, shared) | solids, validation reports, files |
| FabricationWorkflow | `lumaforge/model/FabricationPlan` | the chosen workflow (direct negative mold, positive master), its settings and results |

Every design object has an id, and the assembly a revision. The project, not the GUI
session, holds the design (§4).

## 4. Projects

A LumaForge project is a self-contained package, `<name>.lumaforge`: a ZIP container with
stored (uncompressed) entries, written atomically (temporary file, then rename).

```text
lumaforge.json            the project document (JSON)
notes.md                  the user's notes and observations
target/original.<ext>     the file the user imported, as given
target/processed.f64      the processed target grid (little-endian doubles)
results/<run>/...         simulation and design results (irradiance maps, ledgers, reports)
geometry/<revision>/...   designed surfaces (height grids), the assembly at each revision
exports/...               generated physical geometry (STL, 3MF, ...)
```

The project document:
- `format: "lumaforge-project"` and `schemaVersion`, migrated by
  `project/ProjectSerializer`'s `migrateDocument` with LumaForge's own steps;
- `application` (name, version), `engine` (the optics engine, the design algorithm and the
  material catalogue versions), `project` (id, name, created, modified);
- `workflow` (the stage reached and each stage's settings), `target`, `sources`,
  `projection`, `materials`, `assembly`, `design` (goal, weights, solver settings);
- `history` (simulations and optimizations), `revisions` (id, parent, time, summary, the
  assembly's hash and the metrics' summary) and `exports`.

Blobs are referenced by their path in the package and their SHA-256.

The same layout as a folder is accepted too. The examples ship that way, so their changes
are reviewable, and they open as untitled copies, so the originals are protected.

Operations: New, Open, Save, Save As, Duplicate, Import (a package or a folder), Export (a
package, a report), Revert to a revision, Compare revisions, and Rerun a stored design to
compare its new result with the stored one.

## 5. The application

### 5.1 Windows and pages

- **Main window** (`LumaMainWindow`): a page stack with Home, Workspace and (hidden until
  asked for) Experiment. The window title names the project; the status bar shows the
  quality level, the job in progress and the physics statement.
- **Home** (`HomeScreen`):
  - the identity: the LumaForge mark, *Shape Light. Create Form.*, a two-sentence
    introduction;
  - three primary actions: **Create a design**, **Explore examples**, **Open a project**;
  - recent projects, the example gallery strip, the version, settings and documentation.

  It is a product's start page, not a control panel.
- **Example gallery** (`ExampleGallery`): a card per example with its thumbnail, name,
  description, difficulty, light source, optical type and what it teaches. Opening one
  makes an untitled copy.
- **Workspace** (`DesignWorkspace`): the guided workflow.
  - On the left, the six stages, each marked not started, current or complete.
  - In the middle, the large preview: the target, the 3D assembly and rays, or the
    projection.
  - On the right, a short panel of plain choices, with labelled expandable **Advanced**
    sections, closed by default.
  - At the bottom, Back / Next and the explanation strip ("Why?" opens the technical
    detail).
- **Preferences** (`PreferencesDialog`), the prompt's §19: theme, recent projects, default
  units, source, material, projection and quality, CPU/GPU, advanced-mode visibility, the
  example library, project storage, logging and diagnostics.
- **Documentation** (`DocumentationWindow`): `docs/lumaforge/` rendered from Markdown.

All forms are Qt Designer `.ui` files (`src/lumaforge/app/forms`), as in the RESONANT
application.

### 5.2 The guided workflow

| Stage | The user's choice | What LumaForge decides and explains |
|---|---|---|
| 1 Create your target | upload PNG, JPEG or SVG; enter text; a pattern; a geometric target; adjust (crop, resize, rotate, invert, brightness, contrast, gamma, threshold, grayscale, aspect ratio, size) | binary or grayscale; the achievable-target assessment |
| 2 Choose your light | Sunlight, Laser, Flashlight, White LED, Ambient light, Custom | each preset is an engine source with stated parameters (sun: the solar disc; laser: wavelength, beam diameter, divergence; flashlight and LED: emitting disc and cos^m beam; ambient: a broad Lambertian area); multiple sources in the data model |
| 3 Choose the projection | a preset (flat screen, curved surface, custom 3D surface, beam shapes, multiple regions, reflective) and a distance and size | the target surface and grid; the same target reused with other projections |
| 4 Choose the optical design | usually nothing: LumaForge recommends | the architecture (single freeform refractive, two-sided, compound, reflective, multi-component) and why |
| 5 Calculate and preview | a design goal: best image quality, best brightness, simplest object, balanced | progress by real stage, the predicted projection, the target–result comparison, metrics, limitations and suggestions |
| 6 Prepare your physical object | direct negative mold, or positive master then mold | derived geometry, validation, warnings, export |

A stage's state comes from the project (`DesignWorkflow` in the model), so the GUI and
automation agree on what is complete.

### 5.3 Progressive disclosure

- Advanced sections exist for source, material, solver, geometry, simulation and
  fabrication (the prompt's §10), with defaults. They are closed unless the user opens
  them or turns on Advanced Mode in the preferences (off by default).
- Technical terms appear with a one-line explanation.
- Automatic decisions carry an explanation record: a sentence, an optional technical
  detail, and the data it rests on. The workflow shows it. For example, "Your selected
  material has no measured dispersion data. Published or estimated values are used."

### 5.4 Physics capability matrix

Shown in the application (About and the Simulation settings) and in the documentation:

| Capability | Status |
|---|---|
| Geometric ray tracing, refraction, reflection, Fresnel effects, total internal reflection, absorption and transmission, extended sources, wavelength-dependent materials | modelled by the shared engine (geometric optics of incoherent light) |
| Polarization | Fresnel averaged over s and p; polarization metadata recorded, not transported |
| Diffraction, interference, coherence effects | not modelled (future wave-optics capability) |
| Thermal effects | not modelled (future coupled-physics capability) |

### 5.5 Identity and theme

LumaForge has its own name, mark, colours and settings identity:
- `QCoreApplication` organization "Resonant", application "LumaForge", so the settings file
  is LumaForge's own.
- A dark optical theme: a deep blue-black ground, cyan and warm-white light accents, and
  generous preview space. A light theme is a preference.

The RESONANT design language is kept where it helps: Fusion style, the scientific colour
maps and the units display. Decorative effects never replace a scientific view. The mark
on the home screen is a logo, not a simulation, and is never presented as one.

### 5.6 Visualization

Seven views of the prompt's §9:
- optical assembly;
- ray paths (recorded `PathSegment`s);
- projection (the simulated irradiance as an image);
- irradiance heatmap with its colour scale;
- surface curvature;
- error comparison (target, result and difference on one scale);
- energy distribution (the ledger).

3D views draw through `src/render`. 2D views are images from the result grids through
`visualization/ColorMap`. Each draws only what a result holds. The target is never
composited onto the projection surface as a result.

### 5.7 Computation

- **Quality levels.** Preview, Design and Validation map onto the engine's Preview,
  Standard and High fidelity. Validation also samples the extended source and the
  spectrum and runs the independent forward validation.
- **Jobs.** Every trace and design is a `Job` on a `JobManager`, with progress by real
  stage and cancellation; the GUI is never blocked. A design's rounds are handed to the window
  thread as they finish (queued), so the preliminary result is shown while it runs.
- **Compute.** The CPU is the baseline. A GPU backend is an interface for later; the
  preferences show what `compute::detectCompute()` finds and use the CPU.

## 6. Physical geometry (`src/core/fabrication`)

A shared, Qt-free subsystem. It takes a validated optical description and derives solids;
the optical design stays authoritative. It includes no physics domain: LumaForge maps an
assembly's component onto its input (a plate with a freeform face given as a height grid
in metres, a thickness, an aperture), so any application can use it.

- **Positive optic:** the closed solid of the component in double precision
  (`geometry::NamedSolid`). The freeform face is sampled on the design grid, unchanged.
- **Workflow A, direct negative mold:**
  - the cavity, the optic's negative, with the optical surface at its floor;
  - a base and optional walls;
  - alignment and registration features;
  - a pouring opening and vents.
- **Workflow B, positive master:**
  - the master (the optic, optionally on a support base);
  - reference geometry for a secondary mold (the parting plane and a mold box);
  - optional registration features.
- **Traceability:** a report compares the optical surface of each derived solid with the
  design's height grid (maximum deviation, the sampling). Any intended change (an offset,
  a draft, a shrinkage allowance) is listed. Nothing changes the optical surface
  unreported.
- **Validation:**
  - open edges, non-manifold edges, degenerate triangles, orientation, enclosed volume;
  - self-intersections, through a grid of triangle bounds;
  - excessive density, and resolution insufficient for the surface's curvature;
  - unsupported geometry (slopes beyond the mold's release) and mold features below a
    minimum wall.

  A valid mesh is not an optically adequate surface, and the report says both.
- **Export:**
  - STL, binary and ASCII;
  - OBJ, PLY and 3MF (the 3MF core model in a stored ZIP through `archive/ZipArchive`);
  - STEP as faceted solids through `geometry/StepWriter`.

  Millimetres in the mesh files (3MF and STL conventions); STEP declares its unit (metres, as
  `StepWriter` writes it); metres in the model.

## 7. Services and automation

- **`LumaForgeService`** (`src/lumaforge/model`) is the one implementation of each
  operation. It takes and returns JSON by operation name, as the RESONANT services do:
  - create, load and save a project;
  - import and process a target;
  - configure the source, material and projection;
  - create the assembly;
  - run the forward simulation and the inverse optimization;
  - retrieve and analyse results;
  - export geometry;
  - compare revisions;
  - run the examples.

  The GUI's controllers call it. There is no GUI-only path.
- **Versioning.** The service states its API version, and every operation is documented in
  `docs/lumaforge/API.md`.
- **Transport (phase 8).** `proto/resonant/v1/lumaforge/lumaforge_service.proto` with
  `google.protobuf.Struct` payloads, the RESONANT convention. It is served by the
  LumaForge process (the window with `lumaforge --automation`, or `lumaforge --serve` without
  one) through the automation API's server, sessions, permissions and audit, with the Python
  client beside it (as delivered: below, phase 8).

## 8. Testing

- **Shared additions.** Their tests sit with the core tests (`tests/core/test_archive_*.cpp`,
  `test_fabrication_*.cpp`, `test_optical_assembly.cpp`) and use analytic expectations:
  - the volume of a known solid;
  - closedness of every generated solid;
  - the traceability deviation of 0;
  - writers that read back.
- **LumaForge** (`tests/lumaforge`, suite `lumaforge` in `scripts/test_manifest.json`):
  - model cases: project round trip, migration, workflow state, presets mapping onto engine
    sources, the service's operations;
  - GUI cases under `xvfb-run`: the home screen, the gallery, the workflow pages, advanced
    sections hidden by default, preferences;
  - the launch test: the built `lumaforge` executable started as its own process reaches
    its main window and exits cleanly.

  The test runner keeps its settings private (RES-APP-019's pattern).
- **Inverse design.** For each supported problem class:
  1. define the target;
  2. design;
  3. trace independently;
  4. compute the metrics;
  5. assert the improvement over the initial state.
- **Examples.** Every example is a regression test, with versioned expected metrics and
  physically meaningful tolerances, never exact image equality.

## 9. Plan

| Request | Phase | Delivers | Depends on | Its own acceptance |
|---|---|---|---|---|
| REQ-CHAT-20261206-012 | 0 | this audit and architecture, ADR-000337, RES-LUMA-001..023, the phase requests | — | review |
| REQ-CHAT-20261206-013 | 1 | the `lumaforge` executable, main window, identity and theme, home screen, preferences, project management and the basic package (`archive/ZipArchive`), example gallery framework, guided workflow framework, documentation viewer, layering rules, the test suite | master | it launches on its own (launch test); project round trip; GUI tests |
| REQ-CHAT-20261206-014 | 2 | `optics/OpticalAssembly`, source and projection presets, materials from the catalogue, scene building, forward simulation as a job, the 3D assembly and ray view, the irradiance view | REQ-CHAT-20261206-002 on master | presets match their stated physics; an assembly compiles and traces; a flat plate's transmission against Fresnel |
| REQ-CHAT-20261206-015 | 3 | target import (PNG, JPEG, SVG), text and pattern targets through the engine, the processing pipeline, binary and grayscale, the achievable-target assessment, Stages 1–3 complete without advanced controls | phase 2; REQ-003's target distributions for text and SVG | processing tests; a guided configuration end to end |
| REQ-CHAT-20261206-016 | 4 | the design run (single freeform refractive first), feasibility, design goals, progress, forward validation, metrics and comparison views, refinement | REQ-CHAT-20261206-003 | each problem class improves over its initial state by independent forward simulation |
| REQ-CHAT-20261206-017 | 5 | `src/core/fabrication`: positive optic, both mold workflows, traceability, validation, STL/OBJ/PLY/3MF/STEP; Stage 6 | phase 2 (an assembly with a freeform face) | closed solids, zero optical-surface deviation, writers read back, both workflows from the GUI |
| REQ-CHAT-20261206-018 | 6 | the example library (at least 1–5 of the prompt's 8; 6–8 as the engine allows) as protected projects, the gallery, example regression tests | phase 4; REQ-004/005 for 6–8 | each example reproduces its stored metrics within tolerance |
| REQ-CHAT-20261206-019 | 7 | custom sources and materials, reflective designs, curved projection surfaces, multi-condition design, the experiment workspace, robustness analysis, wave-optics extension points | phases 4–6; REQ-004/005 | per feature |
| REQ-CHAT-20261206-020 | 8 | the automation transport, API documentation, full documentation, the usability, performance and architecture audits, example verification, the Linux bundle with `lumaforge`, independent launch in the package lane | all | the prompt's §25 criteria, each with its evidence or its stated limitation |

Each phase keeps the earlier ones working; its tests stay in the suite.

**Phase 1 as delivered (REQ-CHAT-20261206-013).** The executable, the three pages (home,
gallery, workspace), the six stage pages, preferences, the guide window and About, the package
and its folder form, revisions and `LumaForgeService` exist as planned. Decisions taken while
building it:
- An imported target image is kept in the project unchanged (`target.importImage`,
  `target/original.<ext>`); its processing is phase 3.
- The workspace's target preview draws the user's input (text, pattern or image) with Qt and is
  labelled as the input, never as a result. Phase 3 replaces it with the engine's target
  distribution (REQ-003), so the preview and the design use one rasterization.
- Steps 5 and 6 are present and say that this version cannot calculate or fabricate; nothing
  stands in for a result. (Step 6 fabricates since phase 5.)
- The catalogue lists the prompt's eight examples as in preparation, plus `starter-luma`, a
  starting configuration (steps 1–4 set) that is labelled as such.
- A project opened by its path from inside the example library opens as an untitled copy, so
  no route writes into the library.

**Phase 2 as delivered (REQ-CHAT-20261206-014).** `optics/OpticalAssembly` (new in the shared
engine's directory; the engine's existing files are unchanged), `lumaforge/model/SourcePresets`,
`LumaScene` (the project's scene) and `SimulationRecord` (runs in the project), the
controller's simulation job, the Simulation tab (`IrradianceView`) and the 3D setup window
(`SceneWindow`, `OpticalSceneView` on `src/render`). Decisions taken while building it:
- Each light preset is one engine source; LumaForge traces nothing itself. Sunlight, the laser
  and ambient light are limited to the optic's aperture, as if the optic sat in an opaque
  holder; the flashlight's and the LED's light that misses the optic is traced too.
- Ambient light is a Lambertian emitter over the aperture: on the optic this is the same light
  as a uniform sky of the stated irradiance, without tracing rays that never reach it.
- Distances are measured from the optic's centre; the image's height and the optic's follow
  the target's proportions. The screen records 1.5 times the intended image in each direction,
  so light that misses the image is seen.
- Until a design exists the optic is a blank (flat faces), so a forward simulation shows the
  starting point a design improves on, and says so.
- A reflective projection needs a metal and a refractive one a transparent material; a custom
  3D projection surface is refused with its reason until mesh import (phase 7).
- A run records the engine's summary and ledger and a SHA-256 of the scene (without the thread
  count); a different hash marks the run as from an earlier setup. Only the newest run keeps
  its irradiance and ray files, so projects stay small; older runs keep their records.
- The engine's `OpticalSource::emit` collides with Qt's `emit` macro; LumaForge includes the
  engine through `lumaforge/model/OpticsEngine.h`, which sets the macro aside.
- The 3D view uses `src/render` and shows its reason instead when OpenGL is unavailable.

**Phase 3 as delivered (REQ-CHAT-20261206-015).** `lumaforge/model/TargetProcessing` (the
recorded steps and the window's canonical adjustments), `TargetPipeline` (the project's target
through the engine to its `TargetDistribution`), `TargetAssessment` (the achievable-target
assessment); the target page's assessment, "Adjust the picture" and Advanced definition; the
preview of the processed target; the light's simple settings. Decisions taken while building it:
- One rasterization: the preview, the assessment, the service and (phase 4) the design all use
  `processTarget`. The Qt drawing of the input (phase 1) is gone.
- Text, patterns and custom definitions are drawn by the engine over the target's rectangle and
  then processed; an imported picture is decoded (or an SVG drawn over its own view box) by the
  engine, processed on its own pixels and then fitted, keeping its shape unless told to stretch.
  The fitted grid goes to the engine as a `values` distribution, which sets the peak and the mask.
- The target's width is the projected image's width: the service keeps `target.width` equal to
  `projection.size` (changing either changes both, keeping the proportions), and an import sets
  the proportions from the picture and clears the steps of the previous picture.
- An import is decoded when it is made, so a file the engine cannot read is refused at once.
- The window offers one control per step in a fixed order (`PictureAdjustments`); a pipeline
  recorded through the service in another order is shown as such and replaced only when a
  control changes.
- The assessment is two geometric-optics bounds (energy, the blur of the light's angular size),
  never a design; it says so and points to step 5.
- Patterns of shades (soft glow, gradient) select a grey target; a grey target records no
  threshold.

**Phase 5 as delivered (REQ-CHAT-20261206-017).** `src/core/fabrication` (`ReliefSolid`,
`MeshValidation`, `MeshExport`, `FabricationGeometry`) as in section 6;
`lumaforge/model/LumaFabrication` maps the project's plate onto it, writes and records exports;
the controller's geometry job, step 6 (`FabricateStagePage`) and the workspace's Geometry tab
(`OpticalSceneView::geometryDrawing`). Decisions taken while building it:
- Phase 5 came before phases 3 and 4: those consume the engine's target distributions and
  inverse design (REQ-CHAT-20261206-003), which were not on master yet, while phase 5 needs
  only an assembly with a freeform face (phase 2).
- Solids are built from height functions, not by booleans: a relief (cells over a rectilinear
  grid, each empty, flat or following the surface, with vertical walls zipped between
  neighbours) for molds, masters, mold boxes and plates; a slab between two sampled faces for
  an optic shaped on both faces. Both are closed and outward by construction; the validator
  checks them anyway, and reliefs whose cells meet only diagonally are refused.
- The optical faces are the engine's height fields evaluated with `HeightField::at` (the
  surface the forward simulation traces), in the plate's frame: x along the front face's u,
  y along up, z along the front's normal; the back face's frame is turned half a turn about y,
  so back(x, y) = back.at(-x, y). The test checks this against the engine's compiled faces.
- The mesh's vertices at the design's samples are on the surface exactly; between them the
  facets' deviation is measured (5 points per mesh cell) and reported against the surface
  tolerance (2 µm by default), so a coarse mesh is reported as insufficient resolution.
- The direct mold is open-faced: the shaped face is the cavity floor, the flat face is cast
  against a cover plate held on the fill level by corner posts; pouring and venting are two
  channels through the rim. An optic shaped on both faces cannot be cast in an open mold and is
  refused there with the reason (the positive master, with a parting plate, makes it).
- The shrinkage allowance scales the mold and the master by 1/(1 - s), never the reference
  optic, and is listed as an intended change.
- Generated geometry is not stored in the project (it is a function of the design and the
  settings); an export is: its files' names, sizes and SHA-256, and the report as
  `fabrication/<id>/report.json`. Geometry generated from an earlier design is not exported.
- Step 6 opens with steps 1 to 4, so the workflow can be tried on the unshaped blank before
  design calculation exists; the blank is labelled everywhere and its exports do not complete
  step 6. Only plates are made; lenses and mirrors are refused with the reason.
- `fabrication/MeshValidation` checks `NamedSolid`s in double precision, with orientation and
  self-intersections, which `geometry/MeshChecks` (a float display mesh) does not; STEP comes
  from `geometry/StepWriter`, but the ASCII STL is `MeshExport`'s, in millimetres
  (`writeStlSolids` writes metres, which slicers would read as millimetres).
- Self-intersection is tested exactly per triangle pair (strict segment–triangle crossings)
  through a uniform grid; pairs sharing a vertex test only the edges opposite it, so rounding
  at a shared vertex is not reported as a crossing.

**Phase 4 as delivered (REQ-CHAT-20261206-016).** `lumaforge/model/DesignFeasibility` (the
check before a design), `LumaDesign` (the problem, the `DesignMethod` interface and its
transport method, the calculation, the record), `LumaAnalysis` (measures, verdict, tolerance
traces, suggestions), the shared `optics/IrradianceQuality`, the controller's design job, step 5's
design section and the workspace's Comparison tab (`ComparisonView`). Decisions taken while
building it:
- Four steps, each separate: the problem (stated from the project: its processed target, its
  light as `buildSource` makes it, its blank, its screen); the inverse solver (a
  `DesignMethod`); the independent validation (the project's own scene through
  `prepareSimulation`, with the designed face, other rays and the whole recorded screen); the
  analysis. The solver never traces anything itself, the validation never sees the solver's
  numbers, and every displayed result is the validation's.
- The method is optimal-transport caustic design on the engine's round API (REQ-004:
  `prepareDesign`, `designRound`, `correctDistribution`, `designScore`), not `runDesign`, so
  that each round's surface and its trace reach the window as it happens (the preliminary
  geometry). The loop is the engine's own sequence; LumaForge adds no physics. Gradient-based,
  evolutionary, adjoint or hybrid methods are further `DesignMethod`s; the validation and the
  analysis judge them all.
- The engine designs the face its plate normal points to. LumaForge's plate faces the light
  (its axis points back to the light), so the design plate is stated with the opposite normal
  and the designed face is the plate's **back** (exit) face, in the same frame (u along +x, v
  along up, heights along the light). A mirror's designed face is its front. A test traces the
  recorded project afresh and finds the image, so the mapping is checked end to end.
- Refractive designs need parallel light (the engine's refractive design assumes it); a mirror
  accepts a lamp. Feasibility refuses the rest with the reason before anything runs, using two
  closed forms: the largest bend light can take leaving a material of index n is 90° − asin(1/n)
  (beyond it, total internal reflection), and the slope for a bend b is sin b / (n − cos b)
  (a mirror: tan(b/2)); a test checks the slope against the engine's `refractDirection`.
- The goal of step 4 sets the weights that choose the best round and the surface's
  regularization (best image: similarity, SSIM and irradiance error; best brightness: light in
  the image; simplest: smoothing and a slope limit; balanced). Advanced values replace the
  goal's one by one. The smoothing and slope values were calibrated by tracing; a test checks
  that the simplest goal's surface stays within its slope limit, is gentler than the balanced
  goal's, and keeps its similarity within 0.03 of it.
- No single measure decides: the verdict needs the similarity, the structure (SSIM for a binary
  target; the regional errors for a grey one, where SSIM is dominated by sampling noise on
  smooth gradients) and the light to agree.
- The validation records the screen at 1.5 times the image's cells, so the image region is
  sampled on the target's grid; the run's resolution is recorded, so the simulation's
  currentness check rebuilds the same scene.
- A design is recorded only if the project's design input hash (the target and its file, the
  light, the projection, the design settings except the quality) is the one it was calculated
  from; a design is current while it matches. Only the newest design keeps its grids, as with
  simulations. The design's validation is also recorded as a forward simulation, so the
  Simulation tab and step 6 see the designed optic.
- Tolerance is three more preview traces of the designed optic: the light turned by 0.5° (a
  lamp moved 2 mm) and the surface 5 % nearer and further, reporting the similarity, the image's
  displacement and size. They state, rather than hide, that an ideal result is not a robust
  prediction; robustness to material, geometry and surface errors is phase 7.
- Multi-condition and broadband design (REQ-004's `MultiConditionDesign`,
  `ChromaticAnalysis`, `SpectralColour`) is phase 7, with the advanced sources. Curved
  surfaces and two-surface optics need the engine's solver for them.

**Phase 6 as delivered (REQ-CHAT-20261206-018).** `lumaforge/model/ExampleBuilder` (recipes,
the builder, thumbnails, the versioned expectations and the regression check), the recipe and
expectation fields of `ExampleCatalog`, `lumaforge --build-examples`, six finished examples in
`examples/lumaforge` (1 to 5 and 8 of the prompt) with their sources, the gallery's calculated
result on each card, and finished examples opening on their result. Decisions taken while
building it:
- An example is made, never drawn: its catalogue recipe is a list of `LumaForgeService`
  operations (the workflow steps, `design.run`, the notes), run by the builder exactly as a
  user or a script would. The thumbnail is drawn from the stored validated simulation, and the
  notes end with the calculated numbers, so neither can disagree with the design.
- Examples are regression tests in two layers: the stored projects are checked against their
  catalogue expectation on every model-test run (fast), and each is rebuilt from its recipe
  through the optical engine in the t2 `examples` group (about a minute). Expectations carry
  physical tolerances (0.02 similarity, 0.03 SSIM, 0.02 of the light), not exact equality; a
  rebuild that changes the metrics bumps the expectation's version.
- Recipes were chosen by measurement, and the notes say so. The word is LUMA on a square
  100 mm plate (similarity 0.94; on the default plate of the image's proportions LUMA gave
  0.86 and LIGHT about 0.68). The laser example is a flat-top square (0.999): a ring from a
  Gaussian beam reached only 0.3 to 0.55 with this design method, and the notes say the ring
  is the harder problem. Example 8 is
  three Gaussian spots with powers 1 : 2 : 3 through the engine's `points` target, achieved
  17 / 33 / 49 %; it is a pattern on one surface, not points in space (REQ-005).
- A target of separate spots needs a lower target floor: at the usual 2 % the floor alone took
  about half of the light (46 % on the spots); at 0.2 % the spots hold 86 %. The floor is now
  in step 5's Advanced objectives (**Least light in dark parts**), and the optic's height in
  step 4's Advanced section (**As the image** by default).
- The analysis reports, for a custom `points` target, the light shared between the spots
  (normalized among the spots) and the light in the spots (each cell within three radii of a
  spot counts for the nearest one).
- The scene's configuration hash leaves out the scene's id and name, which are the project's:
  an opened example (a copy with a new id) and a duplicate keep their simulations current.
  Earlier projects' simulations are shown as out of date once and are current again after one
  simulation.
- Examples 6 (two images under two light directions) and 7 (chromatic light) need the engine's
  multi-condition design and chromatic analysis in LumaForge's workflow (phase 7) and stay in
  preparation. The library takes about 14 MB (6 MB compressed): each project keeps its grids,
  its validation and a sample of ray paths.

**Phase 7 as delivered (REQ-CHAT-20261206-019).** The advanced functions, each on the shared
engine (no tracer, catalogue or solver of LumaForge's own):

- **Multi-condition design** (`lumaforge/model/LumaConditions`, the `multi-condition` method of
  `LumaDesign`): further illumination conditions live in `design.advanced.conditions` (so they
  are part of the design input, its hash and its revisions). Each is the project with its light
  parameters merged and its own target; `designTask` states one engine `DesignSpec` per
  condition and the method calls `optics::runMultiConditionDesign`. The outcome is checked by a
  forward simulation of the one designed optic under each condition's light in LumaForge's own
  scene (`ConditionCheck`), recorded per condition with its pictures; the analysis adds each
  picture's similarity and the pictures' separation; the Comparison tab chooses the light.
  Step 4's Advanced section offers a second sun angle with a word.
- **Several sources** in one scene (`light.sources`), and a **material of your own** (material
  `custom`, a constant engine medium declared in the scene's and the design's `media`).
- **Studies** (`lumaforge/model/LumaStudies`): sweeps, robustness and colour (the engine's
  `analyseChromatic` on a `DesignResult` rebuilt from the project's design problem and its
  designed face). The **experiment workspace** (`lumaforge/app/ExperimentWorkspace`, Design >
  Experiment Workspace) runs them as background jobs of the project controller (`StudyJob`),
  shows the tables and pictures, and keeps a study's numbers in the project's history
  (`kind: "study"`). The service has `conditions.*`, `study.*` and `propagation.models`.
- **Wave-optics extension point** (`lumaforge/model/PropagationModels`): the propagation models
  (geometric available; scalar wave and partially coherent declared unavailable with the
  reason) and a diffraction-scale estimate. A wave model belongs to the shared engine.
- **Examples 6 and 7**: *One Object, Two Images* (SUN and MOON under the sun at +12° and -12°,
  a multi-condition design) and *Chromatic Light* (a polycarbonate ring with its colour
  analysis kept by the recipe's `studies`). All eight finished examples rebuild from recipes.
- Curved projection surfaces stay forward-simulated only: the engine's transport solver
  designs for a flat target, and step 5 says so. A saved source library and characterized
  resins (which need the engine catalogue's resin entries) remain.

**Phase 8 as delivered (REQ-CHAT-20261206-020).** Integration and release readiness:

- **The automation transport** (`src/lumaforge/automation`, a static library without Qt):
  `LumaForgeAutomation` serves `LumaForgeService` through RESONANT's automation server
  (`automation_api::Server`, the token, the discovery file) with a `Dispatcher` of its own
  bound to a `services::Session` (sessions, permissions, the audit trail). The dispatcher
  gained two small public extensions for it: registration groups (LumaForge serves only the
  application group: ApplicationService, SessionService, AuditService) and `addUnary` /
  `addBlocking` for a host's own methods. `LumaForgeService` (the contract's five RPCs:
  `DescribeLumaForge` and `Read`/`Modify`/`Execute`/`FilesLumaForge`) routes each operation by
  the permission it needs (`operationAccess`, `requiredAccess`: a `path` or `directory` makes
  any operation a files operation), confines files to the folder the host allows, maps the
  service's error codes onto the API's and audits every change as `lumaforge.<operation>`.
  The host supplies the call and the executor: `lumaforge --serve` takes a lock around a
  headless `LumaForgeService`; the window (`lumaforge --automation`) marshals each call to its
  GUI thread through `LumaProjectController::reply`, so the window shows what a client changes
  and both use the same controller. Resonant's own dispatcher and its tests ignore the new
  service (it is served by LumaForge only). `tools/check_layering.py` keeps the services and
  the automation API out of every other LumaForge directory and Qt out of the transport.
- **Examples through the API:** `examples.check` checks an example against its versioned
  expectation, optionally rebuilt from its recipe in a scratch folder.
- **The Linux bundle:** `bin/lumaforge` with `share/lumaforge/{examples,docs}` is installed in
  the bundle layout too, `./lumaforge` (`tools/release/launcher/lumaforge`) starts it with the
  bundle's Qt and libraries, `package.py` requires it, and `validate_bundle.py` checks
  `--version`, `--smoke-test` under a virtual display and the automation server with the
  bundled Python client (an example opened and checked).
- **Documentation:** the source, projection and material guides (`LIGHTS.md`, `PROJECTION.md`,
  `MATERIALS.md`), how LumaForge calculates with the four classes of statement and the
  references (`SCIENCE.md`), the transport in `API.md`; the guide window reads them in order.
- **Audits and acceptance:** `docs/audits/lumaforge-release-readiness.md` (usability,
  performance, architecture, example verification, and the prompt's §25 criteria one by one).

## 10. Risks stated in advance

- **The shared engine's schedule.** Phases 2–4 and 6–7 need the lead's requests 002–005.
  LumaForge's phases that do not (1, 5) go first where the order allows, and a blocked
  phase says what it waits for.
- **Extended sources.** Sunlight's 9.3 mrad disc blurs a caustic image in proportion to the
  projection distance. Example 3 shows it; it is not hidden.
- **Grayscale fidelity.** A passive optic redistributes energy; it cannot create contrast
  beyond the source's. The achievable-target assessment states the limit before a design
  starts.
- **Mold validity.** Steep freeform slopes can trap a cast part. The validation reports
  slopes beyond the release angle; the optical surface is never altered to hide them.
- **OpenGL.** The 3D views need OpenGL 4.5 Core (the renderer's requirement). The 2D views
  and the whole workflow work without the 3D view.
- **Package size.** Stored entries keep the container simple and dependency-free. Large
  ray-path records are not stored, only their summaries; the maps and surfaces are.
