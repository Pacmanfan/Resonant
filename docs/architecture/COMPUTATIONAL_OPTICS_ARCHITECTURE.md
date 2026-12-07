# Computational optics — audit, architecture and plan ("Sculpting Light")

**Status:** current (the plan before the engine; each phase corrects this document when it finds it wrong)
**Request:** REQ-CHAT-20261206-001 (the "Sculpting Light" prompt, PART I and PART XIII); its phases are
REQ-CHAT-20261206-002..010
**Decision:** ADR-000336
**Requirements:** `docs/requirements/computational_optics.md` (RES-COPT-001..010)

Resonant gains a computational optics capability: light from stated sources traced through
refracting and reflecting surfaces onto targets (forward simulation), the surface that
sends light where it is wanted (inverse design), the numbers that say how well it does
(analysis) and the drawings of those numbers (visualization). Eight demonstrations,
Sculpting Light A–H, show it. This document records what the application already has,
what the optics reuse and add, and the order of the work. The physics, the published
methods and the literature behind it are in `docs/optics/SCIENTIFIC_FOUNDATIONS.md`
(RES-COPT-034).

## 1. Scope

In scope:
- geometric optics of incoherent light with stated wavelengths;
- refraction, reflection, Fresnel losses, total internal reflection and absorption;
- sources with finite angular extent and spectra;
- irradiance on target surfaces and energy density in volumes;
- inverse design of one or two freeform surfaces;
- multi-condition and spectral designs;
- the Optical Engineering workspace, Demo Studio, automation and the flagship video.

Out of scope:
- **Manufacturing.** Fabrication planning, suppliers, procurement and building devices
  are excluded. The geometry exports through the existing STL/OBJ/STEP writers
  (`geometry/MeshChecks`, `geometry/StepWriter`), and the design report states the
  slopes and sag a maker would need. Manufacturing constraints are an interface
  (bounds on slope, sag and curvature in the objective), not a planning system.
- **Wave optics.** Diffraction, interference, coherence and polarization-resolved
  transport are not modelled. Fresnel coefficients are averaged over s and p for
  unpolarized light. Every result says so, and nothing is presented as a wave-optics
  result (RES-COPT-003).

## 2. The audit

The audit was read from the code and its tests on 2026-12-06 (commit 6d39d53a).

| Need | What exists | Category | Use |
|---|---|---|---|
| Vectors, units, ids, results | `foundation` (Eigen `Vec3`, SI, `Result`, `Id`) | existing, reusable | as is |
| Ray–geometry intersection | `geometry/TriangleMesh.h` `intersect(Ray, mesh, model)`: a linear scan over the triangles, built for picking | existing, needs extension | kept for picking; optics adds a bounding-volume hierarchy for millions of rays on mesh targets |
| Specular reflection | `manipulators/ReflectorSurface.h` `reflectRay`: one reflection on an acoustic reflector's geometry (geometrical acoustics) | existing, not reusable for light | no refraction, losses or spectrum; its geometries can be projection targets |
| Snell's law | `manipulators/Analytics` (acoustic lens estimates); `electromagnetics/OpticalResonator` (paraxial Gaussian modes of two-mirror resonators) | existing, other purpose | not a ray tracer; the resonator stays in electromagnetics |
| Optical materials | `materials`: property sets per `PhysicsDomain` (acoustic, mechanical, electromagnetic, thermal), each value with provenance, source, validity range and a frequency table | existing, needs extension | a fifth domain, `Optical`, holds the refractive index and extinction coefficient as tables over frequency |
| Scene objects | `scene` (objects, transforms, geometry and material references) | existing, reusable | optical elements, sources and targets are scene objects with an optics role, like the acoustic and electromagnetic objects |
| Background work | `simulation/Job`, `JobManager` (progress, cancellation); `compute/ThreadPool` (deterministic) | existing, reusable | forward runs and inverse designs are jobs; rays are traced in deterministic chunks with seeded generators |
| Optimization | `optimization` (problems, L-BFGS-B, Nelder-Mead, differential evolution, NSGA-II, sensitivity, runs, persistence; adapters registered in `coupling/OptimizationRegistry`) | existing, reusable | parametric studies of an optical design go through an adapter `optics.design`; the surface solvers of §4 are optics' own (their unknowns are fields, not a handful of variables) |
| Visualization | `visualization` data model (grids, meshes, point sets, polylines through `FlowLines`, `DensityMap`, transfer functions, volumes) and `render` layers (`FieldLayer`, `ScalarMeshLayer`, `VolumeLayer`, `ParticleLayer`, line items), one layer stack per viewport | existing, reusable | results are mapped onto datasets in `coupling/OpticsVisualization`; no second renderer |
| Application services | `services` (`Session`, `Mutation`, `applyCopy`, jobs, audit), one service per subsystem, JSON operations by name | existing, reusable | a new `OpticsService` |
| Automation | `proto/resonant/v1/*` with `google.protobuf.Struct` payloads, `automation_api/Handlers.cpp`, Python client, MCP tools | existing, reusable | `proto/resonant/v1/optics/optics_service.proto` |
| Demonstrations | `demo` (profiles, sequences, run kinds, validation, packages), `app/DemoController`, the recorder `tools/demo/record_videos.py` | existing, reusable | run kinds `optics.*`; profiles `demo-optics-a-…` to `demo-optics-h-…`; the flagship is a ninth sequence |
| Text, images and vector targets | nothing in `src/core` (the core has no Qt; `automation_host` has no Qt either) | missing, required | vendored single-file readers: `stb_truetype` (fonts), `stb_image` (PNG, JPEG), `nanosvg` (SVG), with their licences in the bundle |
| A ray tracer for light | nothing | missing, required | `src/core/optics` |
| Wave optics | nothing (the FDTD solvers are acoustic and microwave-scale electromagnetic) | optional, future | not attempted; stated as a limitation |

Names that suggest more than they do: `manipulators/ReflectorSurface` traces sound, not
light, and `electromagnetics/OpticalResonator` is a paraxial mode model, not an optics
engine.

## 3. Architecture

### 3.1 The domain `src/core/optics`

`optics` is a physics domain like acoustics or mechanics: no Qt, no OpenGL, and no
other physics domain (the layering check gains the rule). Mapping onto other
subsystems (visualization datasets, the optimization adapter, the accounting
adapter) lives in `src/core/coupling`. The application layer reaches it only
through `OpticsService`.

| Prompt's abstraction | In Resonant | Responsibility |
|---|---|---|
| OpticalMaterial | `optics/OpticalMaterialData`, `optics/OpticalMedium` | complex refractive index n(λ) + i k(λ): the reference catalogue's dispersion models (two Sellmeier forms, the dispersion formula for air, n-k tables) with provenance and the wavelength range they hold for; `OpticalMedium` is what a ray sees, read from a library material's `Optical` property set, from the catalogue or from constants (Phase 1: no Cauchy model was needed) |
| — | `optics/OpticalSpectrum` (class `Spectrum`) | a spectral power distribution (lines, tables, Gaussian bands, a blackbody, a white LED) and its sampling |
| OpticalSource | `optics/OpticalSource` | eight kinds: directional, sun (finite angular disc), point, extended (emitting area), spotlight, LED (cos^m with a spectrum), laser (Gaussian beam with divergence), multispectral; each emits rays with power, wavelength and direction drawn from its angular and spectral distribution |
| OpticalRay, OpticalRayBundle | `Ray` in `optics/OpticalSource` | position, direction, wavelength, power, optical path length, the medium it is in, its history (depth, events) |
| OpticalSurface | `optics/OpticalSurface` | plane, sphere, height field (freeform, bicubic over a grid), triangle mesh with a bounding-volume hierarchy; intersection and normal |
| OpticalElement | elements in `optics/OpticalScene` | a plate (a medium between a front and a back face, each flat or a freeform height field, and four edges), a singlet lens, a mirror (a metal's complex index), a surface between two media, an absorber; compiled into boundaries, each a surface with a medium on either side |
| OpticalTarget | `OpticalTarget` in `optics/OpticalScene` | a receiver: plane, curved surface or a scene object's mesh, with the grid on which irradiance is accumulated |
| OpticalScene | `optics/OpticalScene` | media, elements, sources, targets, volumes; JSON form `resonant.optical-scene` |
| — | `optics/Interface` | reflection, Snell's law in vector form, total internal reflection and the Fresnel coefficients (complex indices) as pure functions |
| OpticalSimulation | `optics/Tracer`, `optics/OpticsJob` | the non-sequential tracer: intersection, a Fresnel split at every boundary, refraction by Snell's law in vector form, total internal reflection, absorption by Beer–Lambert and at metals, truncation counted in the ledger; deterministic in parallel; `OpticsTraceJob` runs it on the job manager |
| OpticalDistribution, OpticalField | `optics/Irradiance`, `optics/Fluence` | irradiance on a target's grid or a mesh target's triangles (W/m², per area on the surface) with its sampling uncertainty and optional wavelength bands; fluence rate and energy density in a voxel grid (W/m², J/m³, track-length estimator) and focal probes (Phase 4) |
| — | `optics/EnergyLedger` | incident; on each target; absorbed in each medium and at each surface; escaped forward and backward of the emitted direction; truncated; lost (inconsistent geometry); per boundary the incident, reflected, transmitted and absorbed flows. It closes to the incident power to rounding, because every dropped branch is counted |
| — | `optics/TargetDistribution` | a desired distribution: text (a TrueType font), binary, grayscale and colour images, SVG shapes, geometric generators (points, rings, rectangles, lines, grids, regions), multiple planes and points in space |
| CausticSolver, InverseOpticalDesigner | `optics/TransportMap`, `optics/SurfaceDesign`, `optics/MultiConditionDesign`, `optics/SpatialDesign` | §4; spatial targets (points, focal lines, curves, planes in three dimensions) by aperture tiles (Phase 4) |
| OpticalOptimizationResult | `optics/DesignReport` | the target, initial and final geometry, initial and final forward results, error metrics, convergence history, ray count, resolution, energy ledger, limitations |
| OpticalAnalysisResult | `optics/ImageMetrics`, `optics/OpticalAnalysis` | image metrics; spot metrics, beam metrics (uniformity, deviation, efficiency, power outside), sensitivity sweeps, comparisons on one scale (Phase 4) |
| — | `optics/OpticsWorkspace` | scenes, designs and runs kept in the project (extension `optics`); a result's cache key is the hash of its configuration |

### 3.2 Four separate capabilities

- **Forward simulation** (`Tracer`) takes a scene and returns rays, irradiance, fluence
  and the ledger. It never reads a target distribution.
- **Inverse design** (`SurfaceDesign`, `MultiConditionDesign`) takes a scene, a target
  distribution and an objective, and returns a surface. Its last step is always a forward
  simulation by the same `Tracer`, and the report compares the two. The designer's
  internal models (the transport map, the normals) are never shown as the result.
- **Analysis** (`OpticalAnalysis`, `EnergyLedger`) computes metrics from forward results
  and targets.
- **Visualization** (`coupling/OpticsVisualization`) maps results onto datasets: the
  surface mesh, sampled ray paths as polylines, irradiance on the target's grid,
  fluence volumes and slices, the target and the difference map. It draws only what a
  result holds.

### 3.3 Materials

`PhysicsDomain::Optical` adds two keys to the material library:
- `refractiveIndex` (dimensionless);
- `extinctionCoefficient` (dimensionless; absorption α = 4πk/λ).

Both are tables over frequency f = c/λ, with provenance and validity. The reference
catalogue (`optics/OpticalMaterialData`) holds the published dispersion models and
generates those tables:
- air (Ciddor);
- water (Daimon–Masumura);
- fused silica (Malitson);
- borosilicate (SCHOTT BOROFLOAT 33);
- optical glass (SCHOTT N-BK7);
- PMMA and polycarbonate (Sultanova et al.);
- sapphire (Malitson, ordinary ray);
- aluminium (Rakić);
- polished stainless steel (tabulated n, k with a stated source);
- gold (Johnson and Christy).

A project material can be edited like any other. The tracer reads the library, so
configurable properties and the reference data have one path.

### 3.4 Sampling, determinism and fidelity

- Each emitted ray's samples depend only on the run's seed and the ray's index (a Halton
  sequence, rotated by the seed). The rays are traced in a fixed number of blocks (set
  by the ray count, never by the thread count), each with its own sums, merged in block
  order: a result is bit-identical for any number of threads. (Phase 1 correction: no
  per-chunk generator.)
- At a boundary the power is split into a reflected and a transmitted branch. A branch
  below a fraction of its emitted ray's power (`minRelativePower`) or past the depth
  limit is truncated, and its power is counted as truncated in the ledger, so the
  ledger closes exactly. (Phase 1 correction: no Russian roulette; truncation is
  deterministic and stated.)
- Irradiance on a grid is power per cell area on the surface, in the cell the hit falls
  in, or shared by the four nearest cells (cloud in cell) on request. Its relative
  standard error is reported per cell from the rays that reached it.
- Fidelity presets name the ray count, the grid resolutions and the design iterations:
  - **preview:** about 10⁵ rays and a 64² target;
  - **standard:** about 10⁶ rays and 128²;
  - **high:** 8 × 10⁶ rays and 256², with convergence checked by halving.

  No preset changes the physics. A run states its preset and its numbers.

## 4. Inverse design

Every design follows the prompt's twelve-step workflow. Its stages are separate,
tested units:

1. **Source and target distributions.** The source's irradiance on the element's
   aperture comes from tracing the source to the aperture. The target's comes from
   the target distribution on the target's grid. Both are normalized to the same total
   power, after the stated efficiency. Energy is conserved by construction: a target
   cannot ask for more than arrives.
2. **The transport map.** Each part of the aperture is assigned to the part of the
   target that receives its power.
   - **Continuous targets** (text, images, rings, rectangles): the L²-optimal transport
     map from the source's irradiance to the target, T(x) = x − ∇ψ(x). It is computed by
     the back-and-forth method of Jacobs and Léger (2020): gradient ascent on the dual
     Kantorovich functional in the H¹ metric, alternating between the two potentials
     linked by the c-transform. *Corrected in phase 2 (REQ-CHAT-20261206-003):* the plan
     named the Poisson grid deformation of Yue et al. (2014). It was implemented and
     rejected. On high-contrast targets (a bright square, text), the cells next to a
     corner shear to zero area while still short of power, and the iteration stalls.
     The optimal map has no mesh to fold, and as the gradient of a convex function it is
     what a smooth surface can produce. See `docs/optics/INVERSE_DESIGN.md`.
   - **Point targets** (focal points, grids, points at several depths): a semi-discrete
     assignment of aperture cells to points, with weights iterated until each point
     receives its power. These are Laguerre cells on the grid (Aurenhammer et al. 1998;
     Mérigot), the discrete form of the supporting-quadric method.
3. **Normals.** At each aperture point, the normal that sends the ray to its assigned
   target point follows from the vector form of Snell's law for a refracting surface,
   or from the law of reflection for a mirror.
4. **The surface.** The height field whose normals best match them is found by a
   least-squares (Poisson) integration. The ray exit points move with the heights, so
   steps 3 and 4 alternate until the heights change less than a tolerance.
   Fresnel losses and the source's extent are not in this model. Phase 2 therefore adds
   forward-validated correction rounds: the distribution given to the transport is
   multiplied by a damped ratio of target to traced result, and the design is rebuilt.
   The best round by a stated score is kept.
5. **Regularization and constraints.** Smoothness, maximum slope, maximum sag and
   deformation enter as weighted terms and bounds. These are the manufacturing
   interface of §1. In phase 2, smoothing weights the integration, a maximum slope
   limits the wanted normals, and the maximum sag is checked. Each is reported as met
   or not.
6. **Forward validation.** The `Tracer` runs on the final surface at the requested
   fidelity, with Fresnel losses, TIR and the source's angular extent. Error metrics,
   the ledger and the convergence history go into the `DesignReport`.

Multi-condition designs (Demonstration D) and spectral weighting (E) refine a height
field by gradient-based optimization (L-BFGS-B of the optimization framework) of a
weighted sum of per-condition errors. Each condition's forward model is the same
tracer with a smooth (differentiable) splat. The separation between the conditions'
images is measured and reported; it is limited by the étendue of one surface, and the
report states the limit rather than a target. Volumetric targets (G) use point and
multi-plane targets, and their result is the energy density of the traced rays. A ray
concentration is not presented as a three-dimensional image (RES-COPT-003).

## 5. Layers above the engine

- **Service** `OpticsService` (`services/OpticsServices.cpp`, done in
  REQ-CHAT-20261206-006, RES-COPT-031; `docs/optics/API_AND_AUTOMATION.md`):
  - `catalog` (operations, document kinds, fidelities, sources, elements, surfaces,
    distributions, materials, sensitivity parameters, export formats, the eight
    configurations);
  - `scenes`, `scene`, `setScene`, `setScenePart` and `deleteScene`: the scenes and designs
    a project keeps by name (extension `optics`), each change validated by the engine and
    undoable;
  - `evaluate` (now) and `start` (a job with progress and cancellation): validate,
    forward, design, analysis, sensitivity, compare;
  - `result` and `exportResult` (JSON, CSV maps and heights, STL/OBJ solids, the engine's
    own outputs).

  A run's result is kept by the session, like every job result, not in the project. The
  latest six runs are also kept in full, for analysis, sensitivity and the engine's
  outputs. A design is kept in the project by storing its result's designed scene or its
  document. Every operation goes through one funnel, `coupling/OpticsOperations`, which
  runs the engine's own functions on its own JSON documents.
- **Views** `coupling/OpticsVisualization` (REQ-CHAT-20261206-007, RES-COPT-033): the six
  views of a kept run (engineering, ray paths, surface, irradiance, volume, presentation) as
  visualization-engine datasets, layers and a summary, built from the run's own scene,
  trace and design. The service offers them as `view`; nothing in the application
  computes a view itself.
- **Automation** `OpticsService` in `proto/resonant/v1/optics/optics_service.proto` (eleven
  RPCs with `GetOpticsView`, `Struct` payloads, a member's value as `Value`), handlers in
  `automation_api`, the Python client and eleven MCP tools (RES-COPT-032). The GUI and Demo
  Studio call the same service operations.
- **Application** `app/OpticsController` and `app/OpticsPanel` (`forms/OpticsPanel.ui`),
  the Optical Engineering workspace (done in REQ-CHAT-20261206-007, RES-COPT-033,
  `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md`), a dock of the main window:
  - configuration, scene, target and design editors;
  - solver controls (design, forward validation, analysis, sensitivity) as jobs with
    progress, cancel and convergence;
  - six views, shown in the application's viewport with a heat map or picture beside it.

  The controller asks the service and puts the view's layers into the viewport; the
  physics stays in the core.
- **Demonstrations** `demo-optics-a-refractive-typography`, `-b-grayscale-caustics`,
  `-c-reflective-caustics`, `-d-angular-multiplexing`, `-e-chromatic-caustics`,
  `-f-focal-patterns`, `-g-volumetric-caustics` and `-h-beam-shaping`, named "Optics A.
  ..." to "Optics H. ..." (the series "Sculpting Light A–H"). The existing demonstrations
  A–W keep their letters. Each runs through the run kinds `optics.scene`, `optics.design`,
  `optics.forward`, `optics.analysis` and `optics.view`, which drive the workspace's own
  buttons (`OpticsPanel::runDemoStep`). The
  flagship "Sculpting Light — Eight Optical Experiments in Resonant" is a ninth sequence
  of the same steps, recorded by `tools/demo/record_videos.py`.

## 6. Plan

| Request | Phase | Delivers | Its own acceptance |
|---|---|---|---|
| REQ-CHAT-20261206-001 | PART I | this audit and architecture, ADR-000336, RES-COPT-001..010 | review |
| REQ-CHAT-20261206-002 | 1 core engine | materials (`Optical` domain and catalogue), spectra, sources, surfaces, elements, targets, tracer, irradiance, energy ledger, fidelity, jobs | Snell, reflection, TIR, Fresnel, flat-plate transmission, dispersion, intersection, irradiance and ledger tests against closed forms |
| REQ-CHAT-20261206-003 | 2 inverse design; A, B, C | target distributions (text, images, SVG), transport maps, surface construction, refractive and reflective designs, design reports | a readable RESONANT, a grayscale target with measured improvement, a reflective pattern, all by forward validation (done: RES-COPT-016..020, `docs/optics/INVERSE_DESIGN.md`) |
| REQ-CHAT-20261206-004 | 3; D, E | multi-condition design, spectral tracing and weighting | one surface, several directions, distinguishable outputs with their separation measured; chromatic displacement consistent with the dispersion model (done: RES-COPT-021..024, `docs/optics/MULTI_CONDITION_AND_SPECTRAL.md`; one surface is realized as aperture bands, one per condition, corrected jointly, because a smooth surface moves its picture under tilted light rather than replacing it) |
| REQ-CHAT-20261206-005 | 4; F, G, H | point and region targets, volumetric fluence, beam shaping and uniformity metrics, sensitivity and comparison | three distributions each for F and H; a non-planar target evaluated in 3D (done: RES-COPT-025..030, `docs/optics/SPATIAL_AND_BEAM_SHAPING.md`; seven F targets, six H fields and G's points at three depths, a focal line, a helix and two planes, all by forward simulation; spatial targets share the aperture in tiles) |
| REQ-CHAT-20261206-006 | PART VIII | the protobuf service, Python client, MCP tools | every operation through the automation interface (done: RES-COPT-031..032, `docs/optics/API_AND_AUTOMATION.md`; `OpticsService` over one funnel `coupling/OpticsOperations`; the eight configurations designed through it; results kept by the session) |
| REQ-CHAT-20261206-007 | 5 | the Optical Engineering workspace, the eight Demo Studio entries | each demonstration independently executable and restorable (done: RES-COPT-033, RES-COPT-008, `docs/optics/WORKSPACE_AND_DEMONSTRATIONS.md`; the views built in the core by `coupling/OpticsVisualization` and offered by `GetOpticsView`; each demonstration checks its numbers against stated ranges) |
| REQ-CHAT-20261206-008 | PART IX | `docs/optics/` scientific documentation with references | review, doc integrity |
| REQ-CHAT-20261206-009 | 6 | the flagship video | recorded, checked by the recorder, watched against its narration |
| REQ-CHAT-20261206-010 | 7 | verification against the definition of done (PART XIII) | every criterion with its evidence, or the limitation stated |

Each phase keeps the earlier demonstrations working: they are regression tests from
the moment they exist.

## 7. Risks stated in advance

- **D (angular multiplexing).** One continuous surface under several directions has
  limited separation, because the outputs overlap where the surface must serve two
  conditions. The result reports the measured cross-talk.
- **E (dispersion).** A single material cannot remove its own dispersion. The
  "reduced chromatic separation" experiment reports what a weighted design achieves,
  not an achromat.
- **G (volumes).** Energy density from a ray concentration is a time-averaged
  incoherent quantity. It is shown as such, never as a volumetric image.
- **High-contrast targets.** Geometric optics gives infinite irradiance on caustic
  curves. Finite cells and the source's angular extent regularize it, and the
  resolution is reported with every image.
