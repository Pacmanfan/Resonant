# LumaForge — standalone computational optical design

**Owner of:** `RES-LUMA-001..023`
**Source:** REQ-CHAT-20261206-012 (the LumaForge prompt: "LumaForge — Computational Optical Design by RESONANT. Shape Light. Create Form."). Its phases 1–8 are REQ-CHAT-20261206-013..020; each extends this document.
**Decisions:** ADR-000337 (builds on ADR-000336)
**Documents:** `docs/architecture/LUMAFORGE_ARCHITECTURE.md` (audit, architecture, plan)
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
