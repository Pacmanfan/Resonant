# LumaForge — standalone computational optical design

**Owner of:** `RES-LUMA-001..039`
**Source:** REQ-CHAT-20261206-012 (the LumaForge prompt: "LumaForge — Computational Optical Design by RESONANT. Shape Light. Create Form."). Its phases 1–8 are REQ-CHAT-20261206-013..020; each extends this document. RES-LUMA-024..039: REQ-CHAT-20261206-021 (Prompt 2, "Computational Optical Design, Diffractive Engineering & Microfabrication"), phases REQ-CHAT-20261206-022..029.
**Decisions:** ADR-000337 (builds on ADR-000336); ADR-000338 (Prompt 2)
**Documents:** `docs/architecture/LUMAFORGE_ARCHITECTURE.md` (audit, architecture, plan); `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` (Prompt 2)
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

LumaForge is a standalone application of the RESONANT ecosystem. A user describes a desired
optical result, chooses the light and where it should go, and LumaForge calculates,
simulates, validates and prepares for fabrication the optical object that produces it. It
is simple on the surface and backed by the shared computational optics engine underneath.

### RES-LUMA-001 — The audit before the application

Before LumaForge is implemented, a report states from the code:
- the reusable capabilities;
- the missing capabilities;
- the dependency boundaries;
- the application entry point;
- the data model;
- the API, GUI and testing strategies;
- the plan by phase.

A later phase that finds it wrong corrects it.
*Verification:* review of `docs/architecture/LUMAFORGE_ARCHITECTURE.md`.

### RES-LUMA-002 — A standalone application

LumaForge has:
- its own executable (`lumaforge`), main window and application lifecycle;
- its own preferences, under its own settings identity;
- its own project management, guided workflow, example library, documentation and
  branding.

It launches without the RESONANT application and without RESONANT's application library
(`src/app`).
*Verification:* a test starts the built `lumaforge` executable as its own process and sees
it reach its main window and exit cleanly (from phase 1); `tools/check_layering.py`.
*Delivered (phase 8, REQ-CHAT-20261206-020):* it also runs without a window as an automation
server (`lumaforge --serve`, its own process and endpoint, never Resonant's), and the Linux
bundle starts it through its own launcher (`./lumaforge`, RES-LUMA-023).

### RES-LUMA-003 — Shared libraries, in one direction

LumaForge uses the shared RESONANT libraries: the core (optical engine, geometry,
materials, jobs, optimization, visualization data) and the renderer. Nothing in RESONANT
depends on LumaForge, and LumaForge's model library has no Qt.

LumaForge implements no competing tracer, material catalogue, source model, target reader
or inverse caustic solver (ADR-000336). What it needs and the shared libraries lack is
added to them as reusable interfaces.
*Verification:* `tools/check_layering.py` rules (from phase 1); review.

### RES-LUMA-004 — Progressive disclosure

The default experience uses:
- plain language and sensible defaults;
- visual previews;
- minimal controls and clear next steps.

Advanced controls (source, material, solver, geometry, simulation and fabrication
settings) are in labelled expandable sections that are closed by default. Advanced Mode is
a preference that is off by default. An implemented advanced feature is not visible by
default.
*Verification:* GUI tests that the advanced sections are hidden on a new design and shown
on request (from phase 1).

### RES-LUMA-005 — The guided workflow

The primary workflow has six stages:
1. create your target;
2. choose your light;
3. choose the projection;
4. choose the optical design (recommended automatically);
5. calculate and preview;
6. prepare your physical object.

Each stage shows whether it is complete and what comes next. A stage's state is derived
from the project, not from the GUI. A user can complete the configuration without opening
an advanced control.
*Verification:* model tests of the stage states; GUI tests of navigation (phase 1) and of a
complete guided configuration (phase 3).
*Delivered (phase 3, REQ-CHAT-20261206-015):* steps 1 to 4 complete with every Advanced section
and "Adjust the picture" closed (`LumaForgeTargetGui.AGuidedConfigurationCompletesWithoutAnAdvancedControl`):
the target's kind, tone, inversion and assessment, the light's simple settings (strength, colour,
direction, distance, beam size or spread, `PresetParameter::simple`) and the projection's
distance and size are in the steps themselves.

### RES-LUMA-006 — Decisions explained, limitations stated

Every automatic decision carries a short explanation, with optional technical detail and
the data it rests on. Every result carries the statement of its physical model.
Approximations, missing data and estimated values are stated where they are used. An
approximate model is never substituted silently.
*Verification:* model tests that recommendations carry explanations (phases 2–4); review.
*Delivered (phase 4, REQ-CHAT-20261206-016):* a design's feasibility issues carry their reason
and fixes; its result carries the statement of the problem (notes), every measure's meaning,
the limitations (geometric optics, one design wavelength, an exactly made and placed optic,
the solver's own), and the suggestions with the reason for each.

### RES-LUMA-007 — The home screen

The home screen communicates what LumaForge does. It offers three primary actions: Create
a design, Explore examples, Open a project.

It also shows:
- recent projects;
- the example gallery;
- a short introduction;
- the version;
- access to settings and documentation.

It does not look like an engineering control panel.
*Verification:* GUI tests (phase 1).

### RES-LUMA-008 — Projects

A project is a self-contained, versioned package (`.lumaforge`, a ZIP container; a folder of
the same layout is accepted). It preserves:
- the original and processed target;
- sources, materials and the optical assembly;
- the projection configuration and the solver settings;
- the optimization history, simulation results and quality metrics;
- geometry exports, design revisions and notes.

It records the software, algorithm, solver and material-data versions. Older schemas are
migrated; a newer schema than the program reads is refused with the reason. Every file the
document lists carries its size and SHA-256, and a project whose listed file is missing or
changed is refused, never read half or silently different. Save, Save As, Duplicate, Import,
Export, Revert to a revision and Compare revisions are provided. A stored design can be rerun
and its new result compared with the stored one. The GUI session is never the only place a
design exists. Closing or replacing a project with unsaved changes asks first.
*Verification:* round-trip and migration tests (phase 1, extended by each phase that adds
content).

### RES-LUMA-009 — Targets as desired distributions

A target is a desired optical distribution, binary or grayscale, from:
- an image (PNG, JPEG, SVG);
- text;
- a predefined pattern;
- a geometric target;
- multiple regions and masks.

Files are read by the engine's readers. Processing is a recorded, non-destructive
pipeline, applied by Qt-free code: crop, resize, rotate, invert, brightness, contrast,
gamma, threshold, grayscale conversion, aspect ratio and dimensions. An achievable-target
assessment states what a passive optic cannot reproduce, and offers adjustments.
*Verification:* target-processing unit tests and a guided target import (phase 3).
*Delivered (phase 3, REQ-CHAT-20261206-015):* `lumaforge/model/TargetPipeline` makes every
target through the engine: text, patterns and custom definitions (shapes, points, values: several
regions) by `makeTargetDistribution`, PNG/JPEG/BMP by `decodeImage` (linear light), SVG by the
engine's SVG reader over its view box; then `TargetProcessing`'s recorded steps (crop, rotate,
mirror, aspect, resize, invert, brightness, contrast, gamma, threshold, grey conversion; binary
targets cut at one half unless a threshold is recorded); then the picture fitted to the target's
rectangle (contain or stretch) and handed to the engine as its `TargetDistribution` (peak 1, the
lit mask). The preview, the assessment and the service (`target.preview`, `target.distribution`,
`target.assess`, `target.operations`) use that one rasterization. `TargetAssessment` states the
energy bound (aperture over image area, concentrated by peak over mean), the blur of the light's
angular size (from the engine source of the project's light), the share of strokes and gaps
narrower than it, dark and uniform targets and grey levels as relative irradiance, each with
adjustments that are workflow updates. An import the engine cannot read is refused with the
reason; the target takes the picture's proportions; the target's width is the projected image's
width. Tests: `LumaTarget` (model), `LumaForgeTargetGui` (windows).

### RES-LUMA-010 — Sources and materials

Source presets are engine sources with stated parameters:
- sunlight: the extended solar disc;
- laser: wavelength, beam diameter, divergence;
- flashlight and white LED: a finite emitter and beam distribution;
- ambient light: a broad angular distribution;
- custom sources, saved to a source library.

Multiple sources exist in the data model.

Materials come from the engine's catalogue with their provenance (measured,
manufacturer-published or estimated). Generic resin and characterized optical resin are
distinguished. Custom materials can be created.
*Verification:* tests that each preset produces the engine source its documentation states
(phase 2); material provenance shown (phase 3).
*Delivered (phase 2, REQ-CHAT-20261206-014):* `lumaforge/model/SourcePresets` turns each preset
into one engine `OpticalSource` with documented parameters (SI units, ranges, help) and stated
assumptions: sunlight the engine's sun over the optic's aperture (E·A·cos θ, 5778 K
blackbody, 400–700 nm); laser a Gaussian beam (waist = beam diameter / 2, M²); flashlight a
cos^m emitting disc (m from the beam half-angle) with the white-LED spectrum; white LED a
Lambertian disc; ambient light a Lambertian emitter over the aperture (equivalent, on the
optic, to a uniform sky of the stated irradiance); custom any engine source in the engine's
own JSON. The source library and several sources per project are phase 7.
*Delivered (phase 7, REQ-CHAT-20261206-019):* several sources per project: the light's
`sources` (further lights, each a preset with its parameters) are built into the same scene and
shine together with the first in every forward simulation (the design is made for the first).
A material of the user's own: design material `custom` with `design.advanced.customMaterial`
(`name`, refractive `index` 1.2 to 2.6, `absorption` per metre at 550 nm) becomes the engine's
constant medium (one index at every wavelength; k = α·550 nm/4π), declared in the forward
scene and in the design problem (`LumaScene` `CustomMaterial`, `projectMedium`). Remaining: a
saved source library, and distinguishing generic from characterized resins, which needs resin
entries with provenance in the engine's material catalogue (requested from the engine's owner).

### RES-LUMA-011 — The optical assembly

The central design object is an optical assembly of components. Each component has:
- surfaces;
- a material;
- a relative pose;
- an aperture.

Reflective and refractive surfaces and stops are allowed. The assembly has a persistent
identity and a revision history, is independent of the GUI, can be edited and inspected,
and compiles into the engine's optical scene. Generated and manually edited geometry are
both supported.
*Verification:* assembly unit tests and a compile-and-trace test (phase 2).
*Delivered (phase 2, REQ-CHAT-20261206-014):* `src/core/optics/OpticalAssembly` (new, shared
with the RESONANT application): components (plate, lens, mirror, absorber) with a material
from the catalogue, a pose (position, front-face normal, up), an outline and faces that are
flat or height fields; validation with reasons, JSON, and compilation into the engine's scene
elements. The project's `assembly` holds it; until a design exists LumaForge uses an unshaped
blank (a flat plate, or a flat mirror at 45° for a reflective projection). Revision history is
the project's (RES-LUMA-008).
*Delivered (phase 4, REQ-CHAT-20261206-016):* a design writes the designed face (a plate's exit
face, a mirror's face) into the project's assembly as a height field, generated geometry
traceable to its design record; `assembly.set` still replaces it by hand.

### RES-LUMA-012 — Calculated, never drawn

Every displayed projection, irradiance map and metric comes from the engine's forward
simulation of the assembly. An inverse design ends with an independent forward validation.
The target is never composited onto the projection surface as a result. Progress shows the
calculation's real stages, and a decorative animation never claims a completed calculation.
*Verification:* tests that the projection view's data are the trace's irradiance (phase 2)
and that designs are validated by a separate trace (phase 4).
*Delivered (phase 2, REQ-CHAT-20261206-014):* the workspace's Simulation tab and
`simulation.irradiance` show the engine's irradiance grid, saved with the run in the project
(`results/<id>/irradiance.f64`); a run whose configuration hash differs from the current
setup is marked as from an earlier setup; the 3D view draws the rays the trace recorded.
*Delivered (phase 4, REQ-CHAT-20261206-016):* a design ends with an independent forward
simulation of the designed optic in the project's own scene (other rays, the whole recorded
screen), recorded as a simulation; every measure, the Comparison tab's simulated image and its
difference come from that trace. While a design runs, each round's surface and the solver's
own forward trace of it are shown, marked preliminary; the progress and the stage are the
calculation's (`lumaforge/model/LumaDesign`).
*Delivered (phase 7, REQ-CHAT-20261206-019):* a multi-condition design (one optic for up to four
lights, each with its own picture: `design.advanced.conditions`, `lumaforge/model/LumaConditions`)
is solved by the engine's `MultiConditionDesign` and then checked by an independent forward
simulation of the one designed optic under each light; every condition's picture, its
similarity and the separation between pictures come from those traces. Every study of the
experiment workspace (sweeps, robustness, colour) traces the designed optic.

### RES-LUMA-013 — Quantitative analysis

LumaForge reports, with a plain-language explanation of each:
- image similarity, PSNR and SSIM;
- contrast and edge sharpness;
- target coverage and irradiance error;
- energy efficiency, energy conservation and uniformity;
- projection distortion and geometric displacement;
- sensitivity to source position and projection distance.

No single metric is the only indicator of quality.
- Grayscale targets get global and regional errors.
- Binary targets get contrast separation and edge transition quality.

*Verification:* metric unit tests against closed forms (phase 4; sensitivities phase 7).
*Delivered (phase 4, REQ-CHAT-20261206-016):* `lumaforge/model/LumaAnalysis` on the engine's
`ImageMetrics` and the shared `optics/IrradianceQuality` (new: edge sharpness and width,
coverage, uniformity, centroid displacement, spread, regional errors): similarity, SSIM, PSNR,
irradiance error, light in the image, the energy ledger's closure, placement and size, and for
binary targets contrast and edge sharpness, for grey ones the dark, middle and bright regions'
errors; each with its rating and a plain meaning; a verdict that needs the similarity, the
structure and the light to agree. Sensitivity to the light's direction or position and to the
projection distance by three tolerance traces (robustness beyond them is phase 7).
*Delivered (phase 7, REQ-CHAT-20261206-019):* the robustness analysis (`LumaStudies`,
`study.robustness`, the experiment workspace) traces the designed optic with the light turned
0.5° three ways (or a lamp moved 2 mm), the projection surface 5 % nearer and further, the
optic tilted 0.5° and moved 1 mm, its relief 3 % shallower and deeper, a 2 µm ripple of 5 mm
period on the shaped face and the refractive index 0.01 higher; each case's similarity drop is
against the unchanged optic traced at the same quality. A multi-condition design adds each
light's similarity and the pictures' separation to the analysis. The colour analysis (the
engine's `ChromaticAnalysis`): the picture at 630, 532 and 450 nm, the lateral colour, the
centroids' spread, the Abbe number and the picture under white light.

### RES-LUMA-014 — Feasibility before optimization

Before an expensive design, LumaForge assesses whether the target is plausible given:
- the source's power and angular extent;
- the aperture;
- the projection distance and target size;
- the material and configuration.

It identifies impossible or poorly conditioned designs and recommends changes.
*Verification:* tests of the assessment on plausible and implausible configurations
(phase 4).
*Delivered (phase 4, REQ-CHAT-20261206-016):* `lumaforge/model/DesignFeasibility` before every
design: blockers (no or dark target, light from every direction, a lamp with a refractive
optic, curved surfaces, compound optics, the material, a bend beyond the exit face's limit of
90° minus the critical angle or a mirror's 45°), each with its reason and the changes that
help; warnings (bends near the limit, steep surfaces, the target assessment's limits); the
bends and the steepest slope stated. A blocked design is not started.

### RES-LUMA-015 — Physical geometry, derived and traceable

A separate subsystem derives physical geometry from a validated optical design:
- the positive optic;
- a direct negative mold: cavity, base, optional walls, alignment and registration
  features, pouring and venting;
- a positive master, with optional support and reference geometry for a secondary mold.

It reports the deviation of each derived optical surface from the design: nothing changes
it unreported.

It warns of:
- open, non-manifold or self-intersecting meshes;
- excessive density and insufficient resolution;
- unsupported surfaces and problematic mold features.

Geometric validity is reported apart from expected optical surface quality.

It exports STL, OBJ, PLY, 3MF and STEP.
*Verification:* tests of closed solids, zero optical-surface deviation, validation findings
on faulty meshes, writers read back, both workflows from the GUI (phase 5).

*Delivered (phase 5, REQ-CHAT-20261206-017):* the subsystem is `src/core/fabrication`
(no Qt, no physics domains): `ReliefSolid` (closed reliefs and slabs from height functions),
`MeshValidation` (closed, manifold, oriented, degenerate, self-intersection, volume),
`MeshExport` (binary and ASCII STL, OBJ, ASCII PLY, 3MF in mm, faceted STEP in m; every format
read back) and `FabricationGeometry` (the reference optic, the direct negative mold with floor,
rim, pouring and venting channels and cover alignment posts; the positive master on a support
base with optional registration keys, the mold box, and a parting plate for an optic shaped on
both faces; the shrinkage allowance as a listed change; each optical face traced against the
design at its samples and between them; geometric warnings kept apart from optical surface
warnings; the fabrication report). LumaForge maps the project's plate onto it through the
engine's height fields (`lumaforge/model/LumaFabrication`), exports and records each export
with its report in the project, offers `fabrication.*` operations, and step 6 generates in a
background job, previews the solids in 3D and exports. Step 6 opens with steps 1 to 4; before a
design exists it makes the unshaped blank, labelled as such everywhere, and only an export of a
designed optic completes it. Lenses and mirrors are refused with the reason. Verified by
`tests/core/test_fabrication.cpp`, `tests/lumaforge/test_lumaforge_fabrication.cpp` (the
geometry's faces against the engine's surfaces) and
`tests/lumaforge/test_lumaforge_fabrication_gui.cpp`.

### RES-LUMA-016 — The example library

LumaForge ships at least five complete examples (the prompt's eight where feasible). Each
example holds:
- a saved project, the target, source and materials;
- the assembly and projection;
- simulation results and quality metrics;
- an explanation and instructions.

The gallery shows each example's thumbnail, name, description, difficulty, light source,
optical type and what it teaches. An example opens as a protected copy, can be inspected,
simulated, modified and saved as a new project; a project opened by its path from inside the
example library is such a copy too. An example that cannot yet be made complete is listed as
in preparation and cannot be opened. Every example is a regression test with versioned
expected metrics and tolerances.
*Verification:* the gallery and copy tests (phase 1); example regression tests (phase 6).
*Delivered (phase 6, REQ-CHAT-20261206-018):* six finished examples (1 to 5 and 8: Light
Writes a Word, A Picture Made of Light, The Solar Signature, Laser Light Sculptor, The
Reflective Signature, Many Places at Once), each made by `lumaforge/model/ExampleBuilder` from
its catalogue recipe through `LumaForgeService` (`lumaforge --build-examples`), with its
validated design, forward simulation, metrics, notes and a thumbnail drawn from the
simulation. Each opens as a copy on its result. The catalogue holds versioned expected metrics
with tolerances; `LumaExampleLibrary` checks the stored projects and `LumaExampleRebuild` (t2)
rebuilds each from its recipe. Examples 6 and 7 are in preparation until multi-condition and
broadband design (phase 7).
*Delivered (phase 8, REQ-CHAT-20261206-020):* all eight examples finished (6 and 7 in phase 7);
`examples.check` checks one against its expectation through the service and the API, rebuilt
from its recipe on request; the release audit rebuilt all eight.

### RES-LUMA-017 — Quality levels and responsiveness

Preview, Design and Validation correspond to the engine's fidelity presets and state their
numbers. Calculations run in the background, with progress and cancellation, so the GUI
never freezes. The CPU is the baseline; a GPU backend is an extension point.
*Verification:* tests of the mapping and of cancellation (phases 2, 4).
*Delivered (phase 2, REQ-CHAT-20261206-014):* the forward simulation runs as the engine's
`OpticsTraceJob` on a `JobManager` thread with progress and Cancel; a cancelled run is not
recorded.
*Delivered (phase 4, REQ-CHAT-20261206-016):* the design runs as a job too, with progress, the
stage, the time to go and Cancel; a cancelled or out-of-date design is not recorded. Each
quality states its rays, grids and design rounds.

### RES-LUMA-018 — Automation

Every meaningful operation is an operation of one service, `LumaForgeService`, which the
GUI uses as well:
- create and load a project;
- import and process a target;
- configure the source, material and projection;
- create the assembly;
- run the forward simulation and the inverse optimization;
- retrieve and analyse results;
- export geometry;
- save;
- compare revisions;
- run examples.

The service is versioned, documented and exposed through the RESONANT automation
conventions.
*Verification:* service tests (from phase 1); the automation transport's tests (phase 8).
*Delivered (phase 2, REQ-CHAT-20261206-014):* `light.presets`, `scene.get`, `assembly.get`,
`assembly.set`, `assembly.reset`, `simulation.run`, `simulation.list`, `simulation.get` and
`simulation.irradiance` (`docs/lumaforge/API.md`).
*Delivered (phase 4, REQ-CHAT-20261206-016):* `design.feasibility`, `design.methods`,
`design.run`, `design.list`, `design.get`, `design.images` and `design.report`.
*Delivered (phase 8, REQ-CHAT-20261206-020):* the transport. `LumaForgeService` in
`proto/resonant/v1/lumaforge/lumaforge_service.proto` (`DescribeLumaForge`, `ReadLumaForge`,
`ModifyLumaForge`, `ExecuteLumaForge`, `FilesLumaForge`, Struct payloads), served by the
LumaForge process (`lumaforge --serve`, or the window with `--automation`) through RESONANT's
automation server: its token, sessions, permissions and audit trail. Each operation needs the
permission of its class (read, modify, execute, files); file operations are confined to the
folder the host allows; changes are audited. `service.describe` states each operation's access;
`examples.check` runs an example's check. Tested in process, through the executable and with
the Python client (`LumaAutomation`); documented in `docs/lumaforge/API.md`.

### RES-LUMA-019 — Preferences

A preferences interface holds:
- theme and recent projects;
- default units, source, material, projection and simulation quality;
- CPU/GPU preference and advanced-mode visibility;
- example library management, project storage, logging and diagnostics.

The default experience stays simple regardless of the number of settings.
*Verification:* GUI tests (phase 1).

### RES-LUMA-020 — The experiment workspace

An optional, initially hidden workspace offers:
- design variants and branches, preserving the original;
- parameter sweeps, source, material and projection-distance studies;
- side-by-side comparison and optimization history;
- sensitivity analysis;
- notes and observations.

*Verification:* tests (phase 7).
*Delivered (phase 7, REQ-CHAT-20261206-019):* Design > Experiment Workspace (a secondary
window, `lumaforge/app/ExperimentWorkspace`): parameter sweeps of the designed optic (the
projection distance, the sun's angle, the laser's wavelength, the material) with a table and
the pictures side by side; the robustness analysis; the colour analysis; the light models; and
the studies kept in the project's history (`study.*`). Variants and branches are the project's
revisions and Duplicate; the optimization history is each design's recorded rounds; notes are
the project's notes. Studies run in the background and never change the design.

### RES-LUMA-021 — Documentation

`docs/lumaforge/` covers:
- getting started and the guided workflow;
- the source, projection and material guides;
- optical design concepts and simulation limitations;
- the inverse-design methodology and physical geometry export;
- the project format, the API and the examples.

It cites the scientific references of the implemented methods. It distinguishes
established physics, numerical approximations, engineering assumptions and unimplemented
capabilities. The application shows it.
*Verification:* `scripts/doc_integrity.py`; review (phases 1 and 8).
*Delivered (phase 8, REQ-CHAT-20261206-020):* the source, projection and material guides
(`LIGHTS.md`, `PROJECTION.md`, `MATERIALS.md`) and `SCIENCE.md` (the optical design concepts,
how each result is calculated, the simulation limitations, the four classes of statement and
the references); the guide window lists every page in reading order (a GUI test checks the new
pages and the four classes).

### RES-LUMA-022 — The physics capability matrix

The application and its documentation state:
- what is modelled: geometric ray tracing, refraction, reflection, Fresnel effects, total
  internal reflection, absorption and transmission, extended sources, wavelength-dependent
  materials;
- what is metadata only: polarization;
- what is not modelled: diffraction, interference, coherence and thermal effects.

Nothing claims diffraction, interference or laser coherence when only ray optics is used.
*Verification:* a GUI test that the matrix is shown (phase 1); review.
*Delivered (phase 7, REQ-CHAT-20261206-019):* the extension point for wave optics:
`lumaforge/model/PropagationModels` lists the propagation models (geometric ray tracing,
available; scalar wave and partially coherent propagation, declared unavailable with the
reason) for the API (`propagation.models`) and the experiment workspace, and estimates from the
project's numbers how far diffraction would blur the picture's details (λL over the optic's
patch per detail), labelled as an estimate. A wave model is added in the shared engine and
listed there; the matrix adds multi-condition design, custom materials, several sources,
chromatic and robustness analysis.

### RES-LUMA-023 — Release and independent launch

The Linux bundle carries `lumaforge` with its own launcher, documentation and examples.
Its package validation starts LumaForge on its own.
*Verification:* the `package` lane (phase 8).
*Delivered (phase 8, REQ-CHAT-20261206-020):* `bin/lumaforge` and `share/lumaforge/{examples,
docs}` in the bundle layout, the `./lumaforge` launcher, `package.py` requiring them and
`validate_bundle.py` starting LumaForge on its own (`--version`, `--smoke-test`) and serving its
API to the bundled Python client (`docs/audits/lumaforge-release-readiness.md` records what ran).

## Prompt 2: computational optical engineering (REQ-CHAT-20261206-021)

The owner's second prompt ("LumaForge — Prompt 2: Computational Optical Design, Diffractive
Engineering & Microfabrication") extends LumaForge to the whole engineering cycle: design,
simulate, optimize, validate manufacturability, fabricate, measure, refine. The physics is in
the shared engine (`docs/requirements/wave_optics.md`, RES-WOPT-001..014) and the fabrication
and characterization libraries (`docs/requirements/optical_fabrication.md`,
RES-OFAB-001..010). The requirements below are LumaForge's own. Phase 0 is
REQ-CHAT-20261206-021 (ADR-000338, `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md`); phases
1–8 are REQ-CHAT-20261206-022..029.

### RES-LUMA-024 — The audit before the second milestone

Before Prompt 2 is implemented, a report states from the code:
- what exists, what is reused and what is missing;
- what is extended and what stays isolated;
- which changes need decisions, and which features are too large for one increment;
- where the prompt and the repository disagree, and which is followed;
- the plan by phase.

A later phase that finds it wrong corrects it.
*Verification:* review of `docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md`.

### RES-LUMA-025 — Four engineering domains, kept apart

Optical design, optical simulation, fabrication engineering and experimental validation are
separate subsystems with one-way dependencies:
- design and simulation are in the shared optical engine;
- fabrication is in the domain-free fabrication library;
- LumaForge's model composes them;
- the application presents them.

An optical design never depends on a fabrication device. Fabrication and measurement never
change a design silently.
*Verification:* `tools/check_layering.py`; review (every phase).

### RES-LUMA-026 — Creation choices, the guided diffractive workflow and the advanced windows

The home screen offers six choices:
1. Refractive / Reflective Optic (the existing workflow, unchanged);
2. Diffractive Surface;
3. Computer-Generated Hologram;
4. Hybrid Optical Assembly;
5. Optical Experiment;
6. Explore Optical Playground.

The diffractive kinds follow nine guided steps:
1. the goal;
2. the light source;
3. the optical conditions, with advanced controls folded;
4. the recommended structure, with the reason it was chosen;
5. calculate and simulate;
6. the fabrication process;
7. the feasibility;
8. the fabrication geometry;
9. the experiment.

Separate windows give the advanced user:
- the propagation controls, phase and frequency views, materials, constraints, optimization and
  measurement analysis (Advanced workspace);
- processes, devices, feasibility, geometry and jobs (Fabrication workspace);
- experiments and calibration (Laboratory).

The default workflow shows none of their detail.
*Verification:* GUI tests of the choices and of each step (phases 2–7).

*Delivered (phase 2, REQ-CHAT-20261206-023):* the home screen offers the six choices (the hologram
and the hybrid assembly shown with the phase that brings them, the experiment enabled when a
design is open); a Diffractive Surface follows steps 1 to 8 in its own workspace
(`lumaforge/app/DiffractiveWorkspace`), step 9 listed with phase 7. The Advanced, Fabrication and
Laboratory windows follow in phases 3, 6 and 7.

*Delivered (phase 5, REQ-CHAT-20261206-026):* the Hybrid Optical Assembly choice opens its own
workspace (`lumaforge/app/HybridWorkspace`, a project of kind `hybrid`; also **File > New Hybrid
Optical Assembly**).

*Delivered (phase 8, REQ-CHAT-20261206-029):* the Advanced Workspace
(`lumaforge/app/AdvancedWorkspace`, `forms/AdvancedWorkspace.ui`), from **Design > Advanced
Workspace...** (Ctrl+Shift+W) and the designer's **Advanced...** button. It has nine tabs:
- every parameter of the design, applied through `diffractive.set`;
- the element plane with its relief in 3D;
- the frequency domain;
- a propagation with your own method, padding, largest grid and acceptance of an unreliable
  result, with the engine's checks;
- the focal region;
- the material's dispersion;
- the fabrication limits;
- the inverse design's algorithm, iterations, cells, start and seed, designed again and
  validated;
- the measured figures of the design's experiments.

Each analysis is a model operation (`lumaforge/model/DiffractiveAnalysis`) run in the
background. The default workflow is unchanged. The Fabrication workspace and the Laboratory
were delivered in phases 6 and 7 (`docs/lumaforge/ADVANCED_WORKSPACE.md`).

### RES-LUMA-027 — The diffractive designer

The user creates, inspects, modifies, simulates and exports the engine's diffractive structures:
- linear, radial, concentric, crossed and two-dimensional gratings;
- variable-period and variable-orientation gratings;
- blazed gratings;
- binary, multilevel and continuous phase reliefs;
- zone plates;
- spatially varying phase maps;
- composites and holograms.

Each structure shows its parameters with their physical meaning (period, orientation, depth,
duty cycle, phase depth, material, wavelength, extent, local frequency and phase, order) and
the calculated orders and efficiencies.
*Verification:* GUI and service tests (phases 1–2).

*Delivered (phase 2, REQ-CHAT-20261206-023):* `lumaforge/model/DiffractiveDesign`: the goals
(a grating, focusing, splitting into two or three beams, a structure of the user's own), the
recommended structure with its reason and scalar efficiency, the simulation by the engine's wave
optics (the orders' powers from the sampled transmission's Fourier coefficients, or the field
propagated to its focus or far field) beside scalar theory, and the relief. Every engine
primitive is accepted through the service (`diffractive.set`); the workspace's custom goal
offers linear, blazed, crossed, concentric and radial gratings with their period, orientation,
spokes and aperture. Holograms followed in phase 4 (below).

*Delivered (phase 3, REQ-CHAT-20261206-024):* two more goals in the diffractive workspace and the
service.
- **A vortex beam.** A spiral phase plate of charge −20..20, with 2 levels refused. Its focal
  plane is computed through an ideal lens; the charge is read off the light, and the ring is
  compared with the Hankel transform including the staircase's other charges.
- **A shaped beam.** A ring, top hat, rectangle, line or grid of spots in a lens's focal plane,
  inverse-designed by the engine's `WaveDesign` when the design is calculated. The design is kept
  in the project as a phase map with the fingerprint of its problem. Its metrics come from the
  independent propagation; the requested and computed light and their difference are shown, and
  the energy is accounted for.
- Both are assessed against the process templates like the other goals. The service adds
  `diffractive.algorithms` and `diffractive.design`.

*Delivered (phase 4, REQ-CHAT-20261206-025):* the image and hologram goals (RES-LUMA-028) in the
same workspace, and the Computer-Generated Hologram creation choice (a project of kind
`hologram`).

*Delivered (phase 5, REQ-CHAT-20261206-026):* the two-images goal (one phase relief, two
pictures under two angles, two wavelengths or in two planes) and the structural-colour goal (a
grating's or a free-standing film's colour from its computed spectral response, under sunlight,
an LED or a lamp, from any light and viewing angle, beside the matched pigment)
(`lumaforge/model/ConditionDesign`, `ColourDesign`). Every goal of the designer is now available.
Tested in `tests/lumaforge/test_lumaforge_conditions.cpp`, `test_lumaforge_diffractive.cpp` and
`test_lumaforge_diffractive_gui.cpp`.

### RES-LUMA-028 — The hologram designer

The user loads or draws a target: a grayscale or binary image, text, a logo, spots, an
intensity distribution, a beam profile, or several planes where supported. The user chooses the
hologram's type and algorithm, and sees:
- the target;
- the calculated phase;
- the microstructure;
- the reconstruction propagated by the engine (never the input image);
- the error map and the metrics with their sensitivities.

*Verification:* tests that the reconstruction is computed from the phase (phase 4).

*Delivered (phase 4, REQ-CHAT-20261206-025):* the hologram designer is the diffractive
workspace with the image and hologram goals.
- **The target.** Text, six built-in pictures (a portrait drawn from fixed numbers, the moon, a
  star, a heart, an arrow, the lens logo) or an image file, read into the design. Its size and
  centre are shares of the reconstruction window. Spots and shapes are the beam-shape goal's.
  Two planes are the two-images goal's (phase 5).
- **The hologram.** Its type (phase only, complex, amplitude only), its plane (a lens's focal
  plane or a distance) and its algorithm (Gerchberg-Saxton, the adjoint gradient, both; the
  direct algorithm for complex and amplitude).
- **What is shown.** The picture, the phase, the relief (or the element's amplitude), the
  reconstruction propagated by the engine, the error map, the convergence, the energy and the
  sensitivities to the wavelength, distance and depth.
- **Tests.** `tests/lumaforge/test_lumaforge_diffractive.cpp` checks that the reconstruction is
  the propagated light (it differs from the picture), and covers each type, the kept design and
  the refusals. `test_lumaforge_diffractive_gui.cpp` goes through the steps from the home
  screen.

### RES-LUMA-029 — Hybrid optical assemblies

A project can hold an assembly of components (lenses, plates, mirrors, freeform surfaces,
diffractive layers on their faces). Each component has:
- its geometry, material, position and orientation;
- its optical and surface properties;
- its simulation model and its fabrication requirements.

The assembly is simulated by the engine's hybrid coordinator, whose couplings and their
assumptions are shown with the result.
*Verification:* service tests of an assembly with a diffractive layer (phase 5).

*Delivered (phase 5, REQ-CHAT-20261206-026):* `lumaforge/model/HybridBench` and
`lumaforge/app/HybridWorkspace`. An assembly holds a light (a laser or a broadband source),
one diffractive plate (a linear grating), converging lenses of the engine's glasses and a
screen. Each component states its geometry, material, position, optical properties, its
simulation model and, for the plate, its fabrication requirements from the designer's relief.
It is simulated by the engine's hybrid coordinator:
- rays: each order a source traced by the engine's tracer through the real lenses;
- wave: a laser's field through the plate and ideal thin lenses.

The route is chosen from the light or by the user, and its statements and limits are shown.
Each order's spot is compared with the paraxial grating equation; for a laser, the ray route is
compared with the wave route. Tested in `tests/lumaforge/test_lumaforge_conditions.cpp` (both
routes, the plate's requirements, the refusals), `test_lumaforge_diffractive.cpp` (the service)
and `test_lumaforge_diffractive_gui.cpp` (the workspace). Mirrors, freeform surfaces, a lens
before the plate on the ray route and a second plate are not offered: the last two need the
tracer to start from given rays.

### RES-LUMA-030 — Sources as profiles

Light sources are reusable profiles. Each has:
- a spectrum or wavelength, power, extent, angular distribution, beam diameter and divergence;
- coherence, polarization and beam profile;
- temporal characteristics.

Each profile is idealized, manufacturer-specified or experimentally characterized. The presets
include sunlight, flashlights, white and monochromatic LEDs, laser diodes, fiber and
solid-state lasers, several simultaneous sources and custom spectra. Every simulation names
the source profile and the model it used: broadband light wavelength by wavelength, and
partially coherent light by its stated model.
*Verification:* service tests (phases 1, 5 and 6).

*Delivered in part (phase 5, REQ-CHAT-20261206-026):* sunlight, a white LED and a halogen lamp as
broadband, extended sources of the engine (`optics/BroadbandWave`): partially coherent light by
its stated model (mutually incoherent plane waves over the spectrum and the disc), with its
coherence length and width (`wave.coherence`), in the Optical Playground and the Hybrid Optical
Assembly. Reusable, characterized profiles follow with the fabrication and laboratory phases.

*Phase 6 (REQ-CHAT-20261206-027):* sources are unchanged. A fabrication laser's wavelength, power,
pulse and spot are parameters of its device profile (RES-OFAB-002), not a light source of a
simulation; reusable characterized source profiles follow with the laboratory phase
(REQ-CHAT-20261206-028).

*Phase 7 (REQ-CHAT-20261206-028):* not advanced. An experiment records the light its design was
simulated with, and a measured spectrum is imported, summarized and compared with a predicted
one, but reusable, experimentally characterized source profiles are not made: they remain open
(`docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md` §10.1).

### RES-LUMA-031 — The fabrication workspace

The user chooses a process, device and material from the profile library or their own. The
workspace shows:
- the feasibility with its classification, reasons, the three resolutions, the failing features
  and alternatives;
- the ideal and the as-made optical performance side by side;
- the geometry with its inspection (smallest feature, maximum depth, continuity, export
  resolution);
- the export and the job preview and preflight.

Theoretical, simulated, specified and measured capabilities are labelled as such everywhere.
Nothing executes a job.
*Verification:* GUI and service tests (phases 2 and 6).

*Delivered (phase 2, REQ-CHAT-20261206-023), in the diffractive workspace's steps 6 to 8:* the
process from the generic templates (or a profile of the user's own through
`fabrication.feasibility`); the classification with its reasons, the three resolutions, every
check with its basis, and the alternatives; the ideal and the as-made figure of merit and reliefs
side by side, both simulated; the geometry's inspection and its export. Devices, materials as
profiles, jobs and their preflight follow in phase 6 (REQ-CHAT-20261206-027).

*Delivered (phase 6, REQ-CHAT-20261206-027), in the Fabrication Engineering window (Design >
Fabrication Engineering, the diffractive designer's step 6;
`docs/lumaforge/FABRICATION_ENGINEERING.md`):* the process, device, material and replication
chain from the built-in, user and project profiles, kept in the project; how the process
resolves on the device, each limit with its value, basis (nominal, demonstrated, unknown) and
source; a device's parameters edited and saved as its next version (project) or to the user's
library; the feasibility against the resolved process with the secondary limits and a tolerated
roughness, the reliefs as designed and as made; fabrication-aware variants each simulated as
designed and as made; the replication route with its stages, located warnings and the copy
simulated; a job for the design or a calibration artifact with its layers, hatch, marking time,
preflight and export (never executed). Hybrid geometry on a macroscopic surface is not made.

### RES-LUMA-032 — Physical experiments

An experiment is created from a design and records:
- the project, design revision, simulation configuration, source, material, process, device,
  calibration revision and job;
- the fabrication date, process settings, measurement conditions, measurement files and
  photographs;
- the predicted and measured performance, the analysis and notes.

Experiments keep their history. A changed design never overwrites them. Two experiments can be
compared side by side, and an experiment exports as a report.
*Verification:* model and GUI tests (phase 7).

*Delivered (phase 7, REQ-CHAT-20261206-028), in the Laboratory (the home screen's Optical
Experiment, Design > Laboratory, the diffractive designer's step 9;
`docs/lumaforge/LABORATORY.md`):* an experiment created from the open design keeps the design's
snapshot, fingerprint and revision, the light, the simulation's configuration and fingerprint,
the process, device (and version), material and calibration revision, and the prediction of the
design's own forward simulation (its figures, orders and pictures as project files); the making
(fabrication date, process settings, job, measurement conditions, status, notes), measurement
files with their SHA-256 and provenance (measured or synthetic), photographs, analyses against
the prediction and the measured figures are added as revisions, every earlier state kept in its
history; `designChanged` says when the design has moved on. Two experiments compare field by
field; a report (Markdown or HTML, with the record as JSON) is exported. A Hybrid Optical
Assembly's experiment has no prediction yet (stated). Tested in
`tests/lumaforge/test_lumaforge_laboratory.cpp` and `test_lumaforge_laboratory_gui.cpp`.

### RES-LUMA-033 — The calibration manager

The Laboratory guides a calibration through eight steps:
1. choose a test artifact;
2. generate its geometry;
3. export it;
4. record the actual process parameters;
5. import the measurements;
6. analyse the deviations;
7. update the profile;
8. keep the previous revision.

A profile is shown as characterized only when such a calibration exists.
*Verification:* GUI and service tests (phase 7).

*Delivered in part (phase 6, REQ-CHAT-20261206-027):* steps 1 to 3 (the test artifacts for the
process and device, made and exported as jobs) and 7 and 8 for manual entries (measurements
recorded as the calibration's next revision, earlier revisions kept, applied only to its device,
process and material, which then shows as characterized). Recording the actual process
parameters, importing measurements and analysing deviations are phase 7.

*Delivered (phase 7, REQ-CHAT-20261206-028):* the Laboratory's Calibration tab guides all eight
steps: the artifact (eleven, each with what to measure on each step), its job prepared and
exported in Fabrication Engineering, the parameters as made (with the date, who and how it was
measured), each step's measurement (came out or not, the value, a note), the deviation analysis
(`calibration.run`: kept as a calibration experiment), the values it supports applied as the
calibration's next revision (`calibration.apply`) and the revisions listed with the earlier ones
kept; a run's measurements corrected as the run's next revision (`calibration.analyze`).

### RES-LUMA-034 — The nine demonstrations

LumaForge's Demo Studio holds the nine demonstrations:
- A Rainbow Signature;
- B Light Splitter;
- C Flat Lens;
- D Hidden Message;
- E Holographic Portrait;
- F Vortex Beam;
- G Two Images, One Surface;
- H Sculpted Light;
- I Structural Color.

Each is a project with:
- its explanation, objective and source;
- its structure and model;
- an interactive visualization and computed measurements;
- a feasibility assessment, exports and stated limitations;
- its acceptance criterion from the prompt, computed.

Each opens from the application and runs headless (`lumaforge --run-demo`, `demos.run`) with a
run manifest. A demo says whether its manufacturing route is simulated only or demonstrated by
a recorded experiment.
*Verification:* a test runs every demo and checks its acceptance criterion (phases 1, 3, 4, 5
and 8).

*Delivered (phase 1, REQ-CHAT-20261206-022):* LumaForge's Demo Studio window (the home screen and **Help > Demo Studio**), `lumaforge --run-demo` and `demos.list`/`demos.run`; demonstrations A (Rainbow Signature), B (Light Splitter) and C (Flat Lens) computed by the engine's wave optics with their acceptance criteria, views, measurements, model, limitations, feasibility note and run manifest; D-I described with the phase that delivers them (`examples/lumaforge-demos`, `docs/lumaforge/DEMO_STUDIO.md`).

*Delivered (phase 3, REQ-CHAT-20261206-024):* demonstrations F (Vortex Beam) and H (Sculpted
Light), computed with their acceptance criteria and feasibility against every process template.
- F: the phase winding, the dark core, and the ring's radius and profile against the Hankel
  transform.
- H: the share of the light in the shape, the correlation with it, the improvement over the
  starting phase, and every watt accounted for.

Both are tested in `tests/lumaforge/test_lumaforge_demos.cpp` (several charges, levels, shapes
and algorithms, and the refusals).

*Delivered (phase 4, REQ-CHAT-20261206-025):* demonstrations D (Hidden Message) and E
(Holographic Portrait), computed with their acceptance criteria and feasibility against every
process template.
- D: the message (text, a symbol or an image file) written by a phase hologram. At another
  wavelength it scales by λ/λ_d; with the light at another angle it moves by f sin θ. The
  element's own pattern does not show it.
- E: a grayscale picture (the built-in portrait, the moon, or a file) reconstructed at 1 m by a
  Fresnel propagation, or in a lens's focal plane. A control without the hologram shows no
  picture, and the picture is sharpest at its distance.

The Demo Studio takes text and file parameters. Both are tested in
`tests/lumaforge/test_lumaforge_demos.cpp` and `test_lumaforge_demos_gui.cpp`.

*Delivered (phase 5, REQ-CHAT-20261206-026):* demonstrations G (Two Images, One Surface) and I
(Structural Color), computed with their acceptance criteria; all nine are available.
- G: one relief, two pictures under two angles, two wavelengths or in two planes. The kept relief
  is propagated again under each condition, each picture is compared with the other's, and the
  compromise is measured against lone designs.
- I: twelve grating patches under sunlight from four settings of the light, the viewer and the
  surface; the main patch against its matched pigment; a transmissive sheet; a soap film. The
  colour comes from the integrated spectrum, follows the grating equation and turns with the
  angle, while the pigment's does not.

Both are tested in `tests/lumaforge/test_lumaforge_demos.cpp`, `test_lumaforge_demos_gui.cpp`
and `test_lumaforge_launch.cpp`.

### RES-LUMA-035 — The Optical Playground

An interactive window explores structures with the actual engine. It has:
- controls for grating period and orientation, zone-plate focal distance, wavelength,
  illumination and observation angles, phase depth, material, propagation distance, and
  coherence where supported;
- a switch between geometric, wave and hybrid optics;
- beginner presets and advanced controls.

It shows surfaces, microstructure, incident light, propagation, phase, intensity, orders and
focal distributions. Results are computed progressively (a preview grid first), never from
static pictures.
*Verification:* GUI tests that a control change recomputes through the engine (phases 2 and 5).

*Delivered (phase 2, REQ-CHAT-20261206-023):* `lumaforge/model/Playground` and
`lumaforge/app/PlaygroundWindow`: five presets, every listed control, wave and geometric optics,
the incident light, the screen at the propagation distance, the phase, the relief, the orders
and the focus, computed in the background as a preview and then in full. The
three-dimensional surface view is not part of this window yet.

*Delivered (phase 5, REQ-CHAT-20261206-026):* hybrid optics (a grating's orders traced as the
engine's rays; another structure's laser field propagated and returned as rays) and partially
coherent light (a white LED, sunlight or a halogen lamp of a chosen size, summed incoherently
and shown in colour, with its coherence length and width).

*Delivered (phase 8, REQ-CHAT-20261206-029):* the structure's surface in 3D beside its relief.
It is drawn from the relief the result shows (`reliefFromView`), as the fabrication library's
solid, with its height exaggeration stated. Every listed view is now in the window.

### RES-LUMA-036 — Project format version 2

The project package keeps:
- designs, assemblies, source profiles and materials;
- simulation settings, generated phase maps, fabrication profiles, geometry and toolpaths;
- experiments, measurements and calibration references;
- the demo configuration and the revision history.

The format is versioned. A tested migration opens every version-1 project and example
unchanged. A project carries what is needed to rerun its simulation on another installation.
*Verification:* migration and round-trip tests (phase 2 and every later phase).

*Delivered (phase 2, REQ-CHAT-20261206-023):* schema version 2 adds `kind`, `diffractive`,
`experiments` and `calibrations`; every version-1 project and every example opens through the
tested migration with its design, revisions and fingerprints unchanged, and a diffractive
project round-trips (`docs/lumaforge/PROJECT_FORMAT.md`). Phase maps, fabrication profiles,
geometry, toolpaths and measurements join it with the phases that make them.

*Delivered (phase 5, REQ-CHAT-20261206-026):* the `hybrid` kind keeps its assembly in
`diffractive`; a diffractive design keeps the `twoImages` and `colour` goals' fields. A project
written before them opens with their defaults.

*Delivered (phase 7, REQ-CHAT-20261206-028):* `experiments` holds the project's experiments and
calibration runs with their history; the measurement files, the predicted pictures and the
error maps are project files (`measurements/`, `experiments/`) and survive saving and opening.

*Delivered (phase 6, REQ-CHAT-20261206-027):* `calibrations` holds the project's calibration
records; `fabricationEngineering` its copies of device, process, material and chain profiles and
its choice (process, device, material, chain, job settings), each validated when the project
opens and kept in revisions. A project written before them opens with them empty.

*Delivered (phase 8, REQ-CHAT-20261206-029):* the inverse design's iterations
(`target.iterations`, written only when set so that an earlier design keeps its text and its
fingerprint). A tested move of a saved project, as a package and as a folder, to another folder:
it reopens with the same design and calculates the same figures, and no file of it names the
folder it was saved in.

### RES-LUMA-037 — Automation of every major operation

`LumaForgeService` exposes, with structured results and meaningful errors:
- diffractive design, gratings, zone plates and holograms;
- assemblies, source configuration, wave propagation, hybrid simulation and inverse design;
- feasibility, geometry and jobs;
- measurement import and analysis, experiments and calibration;
- demonstrations and reports.

They travel over the existing transport. The GUI uses the same operations, and no optical
calculation exists only in the GUI. Every operation is documented and tested.
*Verification:* service and transport tests (every phase).

*Delivered (phase 2, REQ-CHAT-20261206-023):* `project.new {kind}`, `diffractive.get`, `.set`,
`.goals`, `.structures`, `.recommend`, `.simulate`, `.relief`, `fabrication.processes`,
`fabrication.feasibility`, `playground.presets` and `playground.compute`, documented in
`docs/lumaforge/API.md` and tested through the service; the workspace and the Playground call
the same calculations.

*Delivered (phase 4, REQ-CHAT-20261206-025):* `project.new {kind: "hologram"}`,
`hologram.algorithms`, `hologram.picture`, and `diffractive.design` and `diffractive.simulate` for
the image and hologram goals.

*Delivered (phase 5, REQ-CHAT-20261206-026):* `project.new {kind: "hybrid"}`, `hybrid.get`,
`hybrid.set`, `hybrid.simulate`, `hybrid.requirements`, `colour.structural`,
`colour.illuminants`, `wave.coherence`, `diffractive.design` for the two-images goal, and
`playground.compute` with hybrid optics and partially coherent light.

*Delivered (phase 6, REQ-CHAT-20261206-027):* `fabrication.library`, `.save`, `.selection`,
`.select`, `.resolve`, `.optimize`, `fabrication.feasibility` with a device, material and
roughness, `replication.chains`, `replication.assess`, `jobs.prepare`, `jobs.export`,
`calibration.artifacts` and `calibration.record`; the Fabrication Engineering window runs the
same operations.

*Delivered (phase 7, REQ-CHAT-20261206-028):* `experiment.create`, `.list`, `.get`, `.update`,
`.compare`, `.report`, `measurement.import`, `measurement.analyze`, `calibration.run`,
`.analyze` and `.apply` (`LaboratoryOperations`), documented in `docs/lumaforge/API.md` and tested
through the service; the Laboratory window calls the same operations.

*Delivered (phase 8, REQ-CHAT-20261206-029):* `diffractive.element`, `diffractive.spectrum`,
`diffractive.propagate`, `diffractive.focalRegion` and `materials.dispersion`, called by the
Advanced Workspace. A test reads `docs/lumaforge/API.md` and checks that every operation the
service lists (111) is documented there.

### RES-LUMA-038 — Technically useful visualizations

The application shows:
- the three-dimensional surface and the microscopic relief;
- incident light, the propagated wavefront, phase and intensity maps;
- diffraction orders and the focal region;
- the holographic reconstruction;
- the fabrication geometry with a feasibility overlay;
- measured against predicted.

Each has colour scales and numerical legends:
- phase maps state their range and wavelength;
- intensity maps state their normalization and units;
- every view names its simulation method.

Incompatible representations are not mixed without the approximation explained.
*Verification:* GUI tests (phases 1–7).

*Delivered (phase 2, REQ-CHAT-20261206-023):* the microscopic relief (heights with their scale),
the incident light, the propagated intensity, the phase (its range and wavelength), the orders
(computed beside scalar theory), the far field and the focal region (axial and focal-plane), and
the ideal against the as-made relief; each view states its normalization and method.

*Delivered (phases 4 to 7):* the holographic reconstruction (phase 4), measured against predicted
with the difference map (phase 7, the Laboratory).

*Delivered (phase 8, REQ-CHAT-20261206-029):* the three-dimensional surface of the relief, in the
Advanced Workspace and the Playground (`reliefDrawing`: the fabrication library's solid of the
relief, its height exaggeration stated). The feasibility overlay: where the process changes the
relief (as made − as designed, nm, signed, the share of the samples changed stated), in the
designer's feasibility step and in Fabrication Engineering. The x-z focal region and the
propagated plane, each cropped to the light with the crop stated.

### RES-LUMA-039 — Documentation, verification and release of the second milestone

The guide and the architecture documents explain, with equations and references:
- geometric against wave optics, the propagation methods, diffractive structures, holography,
  hybrid systems and inverse design;
- fabrication processes, feasibility, material characterization, calibration and the
  experimental workflow;
- the API and each demonstration.

They separate analytical theory, numerical approximation, simulated results, manufacturer
specifications and measured results.

The release carries the demonstrations. The final audit checks the prompt's acceptance criteria
one by one and states what was verified, by which run, and what was not.
*Verification:* the t2 tier, the package lane and the audit (phase 8).

*Delivered (phase 8, REQ-CHAT-20261206-029):* the final audit
(`docs/audits/lumaforge-optical-engineering-acceptance.md`). It checks §34 of the prompt
criterion by criterion, with the evidence for each or the limitation, and covers:
- the documentation against §30;
- the performance review, through the automation transport;
- the nine demonstrations run from the command line (all passed, 38 criteria met);
- the t2 run and the package lane.

### RES-LUMA-040 — The demonstrations as narrated videos

Each of the nine Demo Studio demonstrations can be recorded as a narrated video, by LumaForge
itself and from the window a user sees:

```
lumaforge --record-demo <id|letter> --demo-output <folder> [--recording-profile <id>] [--demo-voice auto|off]
```

**What a video shows.** The Demo Studio window with the demonstration chosen, at the recording
profile's size, with the narration in a bar under it:
- a title card with the demonstration's letter, title and objective;
- how it works, and the settings;
- the run: *Run the demonstration* is pressed and the calculation is shown for as long as it
  really takes;
- the computed views one by one, the acceptance criteria with the measured values, and the
  model, limitations and manufacturing status.

Nothing is drawn for the video: every picture in it is the window's own. The window is small at
a video's size, so a bar chart whose labels do not fit under their bars writes them on two
alternating lines instead of letting them run into each other. The line under a view names
how it was computed and, only when the view states one, its scale: a chart whose axes carry the
units has no empty "Scale" clause.

**What is said.** Each demonstration has a presentation beside its definition
(`presentation.json`): its steps, and one narration line per step, which is spoken and shown.
- No number in a narration is typed. A line holds placeholders, filled from the run: a computed
  value, a measurement, a criterion's measured value, a setting, the count of criteria.
- A line with a digit outside a placeholder is refused, and so is a line before the run that
  names a result.
- The lines are filled from a calculation made before the recording, because the voice has to
  be made first. The recorded run is then compared with it: if a line filled from the recorded
  run differs from what was spoken, the recording fails.

**The voice** is the one Resonant's recordings use (RES-DEMO-014): the configured voice command,
else espeak-ng, else none, with the engine of every step named in the run manifest. A line the
voice command has spoken is kept, per engine and line, where Resonant's recordings keep theirs
(`RESONANT_NARRATION_CACHE`), and is not synthesized again; the manifest says which clips were
kept. A synthesized voice misreads some lines, and differently each time it speaks one: a kept
clip is what makes a line that was checked the line the video carries. The bundled narrations
hold no number with a zero right after the decimal point, which a synthesized voice was heard to
drop: such a value is given as a percentage.

**What a recording writes**, in `<folder>/<video id>-<UTC time>/`:
- `<video id>.mp4` (H.264 picture, AAC sound) and `narration.srt`;
- `run-manifest.json`: the steps with their narration as spoken, the voice, the demonstration's
  run (values, criteria, settings), the video with its SHA-256 and its check;
- `package/thumbnail.png`, and the demonstration's own run (`demo-run/`).

The video is checked with ffprobe against what was asked for: codec, size, rate, length, frame
count, and the sound's length against the picture's. A recording succeeds only when the
demonstration passed its acceptance criteria, the narration is the recorded run's, and the video
passed its check; the command then prints `video checked: ...` and exits 0.

The video's id is `lumaforge-<letter>-<demonstration>` and its name `LumaForge <letter>. <title>`.
`tools/demo/record_videos.py` records them with Resonant's (`--lumaforge <program>`) and lists
them in the same index. `tools/demo/video_gallery.py` gives each a card in the gallery, written
from its definition (the objective, the limitations), after Resonant's demonstrations.

LumaForge does not link Resonant's application (RES-LUMA-002): the recorder is LumaForge's own,
on the shared recording and narration planning of the core (`demo/Recording.h`,
`demo/Narration.h`).

*Verification:* `tests/lumaforge/test_lumaforge_presentation.cpp` (the format's rules; every
bundled presentation reads; no typed number); `tests/lumaforge/test_lumaforge_demos.cpp` (every
bundled presentation told from a real run of its demonstration; no number a voice misreads in
the runs the videos are recorded with);
`tests/lumaforge/test_lumaforge_recording_gui.cpp` (a recording from the window: frames, voice,
video, check, manifest, a kept clip used again; a run that does not match its narration fails;
the bar labels);
`tests/lumaforge/test_lumaforge_launch.cpp` (the command line);
`python/tests/test_record_videos.py`, `scripts/tests/test_video_gallery.py`;
`docs/lumaforge/DEMO_STUDIO.md` ("The videos"), `docs/demos/DEMO_VIDEOS.md` ("LumaForge").

