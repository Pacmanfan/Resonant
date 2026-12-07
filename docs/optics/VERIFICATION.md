# Sculpting Light: verification and the definition of done

The Sculpting Light prompt (REQ-CHAT-20261206-001) ends with a definition of done: 24 criteria.
This document maps each criterion to the requirements, tests and evidence that show it is met
(REQ-CHAT-20261206-010, RES-COPT-036). A criterion met only in part says so, with what is missing.
It also records the numerical convergence, the performance, the regression runs and the videos
checked in the verification phase.

The evidence records (`evidence/VER-*`) hold each phase's test runs:

| Phase | Request | Work | Evidence |
|---|---|---|---|
| The audit, architecture and plan | REQ-CHAT-20261206-001 | WORK-000280 | VER-000286 |
| 1. The optical engine | REQ-CHAT-20261206-002 | WORK-000281 | VER-000287 |
| 2. Inverse design; A, B and C | REQ-CHAT-20261206-003 | WORK-000285 | VER-000292 |
| 3. Several illuminations and wavelengths; D and E | REQ-CHAT-20261206-004 | WORK-000289 | VER-000294 |
| 4. Spatial distributions, volumes, beam shaping; F, G and H | REQ-CHAT-20261206-005 | WORK-000293 | VER-000298 |
| PART VIII. OpticsService and the automation interface | REQ-CHAT-20261206-006 | WORK-000295 | VER-000300 |
| 5. The Optical Engineering workspace and Demo Studio | REQ-CHAT-20261206-007 | WORK-000297 | VER-000306 |
| PART IX. The scientific foundations | REQ-CHAT-20261206-008 | WORK-000302 | VER-000307 |
| 6. The flagship presentation and the videos | REQ-CHAT-20261206-009 | WORK-000304 | VER-000311 |
| 7. Verification (this document) | REQ-CHAT-20261206-010 | WORK-000307 | VER-000312 |

## The 24 criteria

| # | Criterion | Requirements | Shown by | Status |
|---|---|---|---|---|
| 1 | A reusable computational optics engine is integrated into RESONANT | RES-COPT-002, 013, 031; ADR-000336 | `src/core/optics` (a physics domain of its own); `OpticsOperations.*` (every configuration is a document run through one funnel); LumaForge (ADR-000337) builds on the same engine | Met |
| 2 | Refractive ray tracing works | RES-COPT-003, 012, 013 | `OpticsInterface.RefractionFollowsSnellsLaw`, `TotalInternalReflectionBeyondTheCriticalAngle`; `OpticsTracer.APlanoConvexLensFocusesAtItsBackFocalLength`, `AFlatPlateTransmitsWhatTheIncoherentSumOfItsReflectionsGives`, `TotalInternalReflectionReflectsEverything`; `OpticalAssembly.AFlatPlateTransmitsWhatFresnelPredicts` | Met |
| 3 | Reflective ray tracing works | RES-COPT-003, 012, 013 | `OpticsInterface.ReflectionKeepsTheAngleWhicheverWayTheNormalFaces`, `MetalReflectanceFromTheComplexIndex`; `OpticalAssembly.ATiltedMirrorSendsTheReflectedPowerToTheSideScreen`; `OpticsDemonstrations.CAReflectiveSurfaceWritesAWordWithItsReflectivityLosses` | Met |
| 4 | Optical materials are implemented | RES-COPT-007 | `OpticsMaterials.*` (d-line indices against their sources, absorption from k, catalogue data); `OpticsSpectralPhysics.APrismDispersesAsSellmeierPredicts` | Met |
| 5 | Source models are implemented | RES-COPT-011 | `OpticsSources.*`: collimated, Gaussian, solar disc, point, spot, Lambertian, laser divergence; spectra sampled by power; determinism by seed | Met |
| 6 | Target irradiance calculation works | RES-COPT-006, 014 | `OpticsTracer.AUniformBeamLightsTheScreenUniformly`, `APointSourceFollowsTheInverseSquareAndCosineCubedLaws`, `TheLedgerClosesWithAbsorptionMetalAndTruncation`; `OpticsConvergence.TheIrradianceConvergesToTheClosedFormAsTheRaysIncrease`; `IrradianceQuality.*` | Met |
| 7 | Inverse optical design works for supported target types | RES-COPT-016 to 019, 025, 027 | `OpticsInverse.*`; `OpticsTargets.*` (text, fonts, SVG, pictures, shapes); `OpticsSpatialGenerators.*` (distributions without pictures); `OpticsConvergence.ThePoissonSolverIsSecondOrderInTheGridSpacing`, `TheTransportMapConvergesInItsIterationsAndUnderRefinement`, `ADesignDoesNotGetWorseWithMoreCorrectionsOrAFinerGrid` | Met, within the limits below |
| 8 | All eight demonstration configurations exist | RES-COPT-008 | `examples/optics/*.json` and `sculpting-light.resonant`; `OpticsOperations.TheCatalogListsTheEightConfigurations`, `EveryConfigurationIsAValidDocumentOfItsKind` | Met |
| 9 | All eight demonstrations are independently executable | RES-COPT-008, 031, 033 | `OpticsOperations.EveryConfigurationIsDesignedThroughTheFunnel`; Demo Studio's `demo-optics-a` to `-h`, each run alone from a clean state by `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`; the Python client (`test_a_scene_is_kept_edited_and_run_by_name`) | Met |
| 10 | A, B and C have validated inverse-design workflows | RES-COPT-019, 020 | `OpticsDemonstrations.ARefractiveTypographyProjectsAReadableResonant`, `BGrayscaleImagesAreReproducedWithMeasuredImprovement`, `BGrayscaleBeatsBinaryAndResolutionAndRaysAreCompared`, `CAReflectiveSurfaceWritesAWordWithItsReflectivityLosses`, `TheSameWordByRefractionAndByReflection`: each design validated by an independent forward trace | Met |
| 11 | D evaluates one shared geometry under several illumination conditions | RES-COPT-021, 024 | `OpticsMultiCondition.TheMirrorShowsEachConditionsOwnPicture`, `TheTransitionMovesThePicturesThroughTheWindow`, `JointCorrectionIsComparedWithSeparateDesigns`; `OpticsMultiConditionDesign.*` | Met; the separation is bounded by the sun's size (limits) |
| 12 | E models wavelength-dependent behaviour | RES-COPT-022, 023 | `OpticsSpectral.LateralColourFollowsTheAbbeNumberAndItsPrediction`, `WhiteLightKeepsTheDesignAndShowsItsColourFringes`; `OpticsSpectralPhysics.*` | Met; designed at one wavelength, analysed at the others |
| 13 | F calculates multiple focal and illumination distributions | RES-COPT-025, 030 | `OpticsSpatialGenerators.FocalPatternsAreDesignedAndValidated`, `GeneratorsMakeDistributionsWithoutPictures` | Met |
| 14 | G evaluates three-dimensional spatial distributions | RES-COPT-026, 027, 030 | `OpticsSpatialVolume.*` (fluence and energy density against closed forms); `OpticsSpatial.PointsAtSeveralDepthsAreReached`, `AFocalLineIsConcentratedAlongItsLength`, `TwoPlanesReceiveTheirOwnDistributions` | Met; ray concentration, not an image in space (limits) |
| 15 | H calculates and evaluates beam-shaping distributions | RES-COPT-028, 030 | `OpticsBeam.TheShapedBeamIsMoreUniformThanTheUnmodifiedBeam`, `BeamMetricsAddUp`; `OpticsBeamMetrics.AUniformBeamMeasuresUniform` | Met |
| 16 | The Optical Engineering workspace is operational | RES-COPT-033 | `OpticsPanelTest.*` (keep, edit and undo; a design as a job with every view; several conditions; cancellation); `OpticsVisualization.*` | Met |
| 17 | Protobuf operations support the implemented capabilities | RES-COPT-032 | `proto/resonant/v1/optics/optics_service.proto` (10 operations: catalog, scenes, evaluate, jobs, results, export); `python/tests/test_optics_api.py`; `OpticsService.AViewOfAKeptResultAndItsAutomationForm` | Met |
| 18 | GUI and automation use the same underlying services | RES-COPT-031 | `OpticsService` is the only way to the engine: neither `src/app` nor the automation API includes an engine header (`src/core/optics`), checked for this phase; the panel's and the API's runs (`OpticsPanelTest.ADesignRunsAsAJobAndEveryViewShowsItsResult`, `test_the_workspace_views_of_a_design_come_from_its_run`) | Met |
| 19 | Quantitative analysis is available | RES-COPT-019, 028, 029 | the design report (NCC, contrast, efficiency, the ledger); `IrradianceQuality.*`; `OpticsBeam.SensitivitySweepsChangeOneParameter`, `ComparisonsShareOneScale`; `OpticsService.ADesignJobIsAnalysedSweptComparedAndExported` | Met |
| 20 | The flagship video is generated from real simulation output | RES-COPT-035 | `demo-optics-flagship`: every picture a view of a result designed or traced in the run, 22 of 22 checks of the eight designs' numbers; recorded by `tools/demo/record_videos.py` (`docs/demos/DEMO_VIDEOS.md`) | Met |
| 21 | Scientific documentation is complete | RES-COPT-034 | `docs/optics/SCIENTIFIC_FOUNDATIONS.md` and the subsystem documents (`OPTICAL_ENGINE.md`, `INVERSE_DESIGN.md`, `MULTI_CONDITION_AND_SPECTRAL.md`, `SPATIAL_AND_BEAM_SHAPING.md`, `API_AND_AUTOMATION.md`, `WORKSPACE_AND_DEMONSTRATIONS.md`, this one); `doc_integrity` | Met |
| 22 | Automated tests pass | RES-COPT-036 | each phase's t2 run (the evidence above) and this phase's t3 run (below) | Met |
| 23 | Existing functionality remains intact | RES-COPT-010, 036 | the t3 run over every suite (below); Demo Studio's 32 demonstrations each run from a clean state | Met |
| 24 | All applicable audit and completion gates pass | — | each phase's completion gate, PASS: `evidence/gates/WORK-000280.json`, `-281`, `-285`, `-289`, `-293`, `-295`, `-297`, `-302`, `-304` and this phase's `-307`; drift, documentation integrity and the layering rules in each run | Met |

## Numerical convergence

`tests/core/test_optics_convergence.cpp` (RES-COPT-036). Each method is checked at the rate it
should converge, not only at one setting.

- **The tracer's irradiance.** An isotropic lamp of 1 W/sr 0.1 m above a 0.2 m screen of 20 × 20
  cells, against the exact cell averages of E = I cos³θ / h²:

  | Rays | RMS error (of the mean irradiance) | Error each cell states (RMS) |
  |---:|---:|---:|
  | 50 000 | 9.8 % | 23.7 % |
  | 200 000 | 3.0 % | 11.8 % |
  | 800 000 | 1.1 % | 5.9 % |
  | 3 200 000 | 0.40 % | 2.9 % |

  The error falls as N^-0.76: faster than Monte Carlo's N^-0.5, because the emission is
  quasi-random (Halton). Each cell states its error as 1/sqrt(rays in it), the Monte Carlo bound,
  so the stated error is conservative: larger than the error made.
- **The Poisson solver** (the surface's normal integration and each transport step). The
  cell-centred Neumann solve of laplacian u = f for u = cos(πx/L) cos(πy/L): the error falls from
  1.6 × 10⁻³ at 16 cells a side to 2.5 × 10⁻⁵ at 128, as h^2.00. That is the second order of the
  five-point Laplacian.
- **The transport map** for a smooth target, at 16, 32, 64 and 128 cells a side. The L1 residual of
  the pushed-forward density falls from 0.36 to 0.030–0.033 in 39 to 46 iterations. That is the
  floor of the push-forward estimate's own sampling, as `TransportMap.h` states. The dual functional
  rises. Against the 128-cell map, the map at fixed aperture points differs by 0.0021, 0.00094 and
  0.00049 of the target's side at 16, 32 and 64 cells: first order (cells^-1.04).
  The iteration stops when the residual stops falling, before the dual functional's strict
  criterion (a relative rise below 10⁻⁷ over 10 iterations) is met. So the result's `converged` flag
  is false at 16, 32 and 128 cells and true at 64, while the residual is at its floor at every size.
  The flag records which rule stopped the iteration; it is not a sign that the map failed.
- **The design loop** (A at preview fidelity). NCC against the target: 0.887 with no correction
  round, 0.900 with two, 0.522 on a 24-cell transport grid. A round is kept only if it measures
  better, so more rounds never measure worse.

## Performance

`OpticsBenchmark.DISABLED_BenchmarkTheTracerAndTheEightDesigns`, in the perf lane
(`python3 scripts/run_tests.py --tier perf`, or the core test binary with
`--gtest_also_run_disabled_tests --gtest_filter=OpticsBenchmark.*`). It is not part of t2: its
numbers depend on the machine and its load. Set `RESONANT_BENCHMARK_OUTPUT` to keep them as JSON.

Measured on 2026-12-07 with the Debug tree's build (`-O2`) on 16 threads, while another agent's
builds kept the machine's load average at about 12:

| Measured | Result |
|---|---|
| The tracer: an isotropic lamp over a 64 × 64-cell screen, 4 million rays | 0.114 s: 3.5 × 10⁷ rays a second. A scene of one plane, so an upper bound; a designed plate adds a height-field intersection and two refractions per ray |
| A. Refractive typography | 10.7 s |
| B. Grayscale image caustics | 11.0 s |
| C. Reflective caustic sculpture | 3.8 s |
| D. Angularly multiplexed images (three conditions) | 22.5 s |
| E. Chromatic and multispectral caustics | 205.3 s: the design, then its chromatic study (three wavelengths and a 16-band blackbody spectrum, for the design and each of its five variants: three materials and two geometries), each a full trace at a million rays |
| F. Multiple focal points | 8.6 s |
| G. Three-dimensional caustic formation (a volume of voxels) | 12.9 s |
| H. Precision beam shaping | 11.9 s |

Each design is the whole operation the workspace runs: the design, two forward-validated
correction rounds and the final trace, at standard fidelity (a million rays, a 128-cell transport
grid). The demonstrations run at preview fidelity, faster.

## Regression

PART XIII asks that existing capabilities stay intact. Each phase ran the t2 tier on its own code
(the evidence above). This phase ran the t3 tier: every suite, the CMake build and its tests
included.

t3, run `20261207T034850-1820348`, then `20261207T042010-1937270` for the CMake build (below):

| Suite | Result |
|---|---|
| core/unit | PASS, 2247 cases (the four convergence tests included) |
| app/gui | PASS, 334 cases |
| app/gui-demos | PASS, 55 cases: the 32 bundled demonstrations, each run from a clean state |
| lumaforge/model, diffractive, demos, gui, examples | PASS, 74, 15, 14, 40 and 8 cases |
| scripts/unit, audit_py/unit | PASS |
| audits (structure, drift, documentation integrity, invariants, repository, evidence paths), layering rules | PASS |
| cmake/build_and_ctest | PASS: the CMake build and CTest |
| Python (`python -m pytest python/tests`, not in a tier) | 152 passed, 7 subtests |

The CMake job failed first with "No space left on device" when it linked the test executables: the
machine's disk was full, not the code. It passed when built with `RESONANT_CMAKE_DEBUG_FLAGS="-g0 -O1"`,
the same code without debug symbols, which `tools/verify_cmake_build.sh` provides for this. The runs
are on the Debug tree; t3 asks for the Release tree too, which was not built in this phase.

## Videos

The flagship and the eight demonstration videos, as published in the `demo-videos-2026-12-06`
release, were checked again with `ffprobe` and against their checksums:

| Video | Codec | Size | Rate | Length | Sound |
|---|---|---|---|---|---|
| Sculpting Light: Eight Optical Experiments | H.264 | 1920 × 1080 | 30 fps | 249.77 s (7493 frames) | AAC, 249.77 s |
| Optics A | H.264 | 1920 × 1080 | 30 fps | 150.97 s | AAC, 150.97 s |
| Optics B | H.264 | 1920 × 1080 | 30 fps | 139.63 s | AAC, 139.63 s |
| Optics C | H.264 | 1920 × 1080 | 30 fps | 130.40 s | AAC, 130.40 s |
| Optics D | H.264 | 1920 × 1080 | 30 fps | 110.17 s | AAC, 110.17 s |
| Optics E | H.264 | 1920 × 1080 | 30 fps | 122.87 s | AAC, 122.87 s |
| Optics F | H.264 | 1920 × 1080 | 30 fps | 126.20 s | AAC, 126.20 s |
| Optics G | H.264 | 1920 × 1080 | 30 fps | 111.70 s | AAC, 111.70 s |
| Optics H | H.264 | 1920 × 1080 | 30 fps | 126.50 s | AAC, 126.50 s |

Each download matches the SHA-256 in the release's `SHA256SUMS.txt`. The narration is in the
owner's synthesized voice. Its intelligibility, measured by transcription, is in
`docs/demos/DEMO_VIDEOS.md`.

## Limitations

What the capability does not do, stated in the documents that own it:

- **Geometric optics of incoherent light.** No diffraction or interference in the Sculpting Light
  engine. An irradiance map is a concentration of rays, not an image formed by a lens
  (`OPTICAL_ENGINE.md`). Wave optics is a separate engine, built for LumaForge
  (`WAVE_OPTICS.md`, ADR-000338).
- **Design.** A design is computed for the source's central direction and mean wavelength. A
  continuous surface cannot keep a dark cell completely dark between bright ones. Refractive designs
  need a collimated source. Fresnel losses are measured by the forward trace, not designed for
  (`INVERSE_DESIGN.md`).
- **Several illuminations and wavelengths.** A multi-condition element shares its aperture band by
  band, and its separation is bounded by the source's angular size. A chromatic design is made at
  one wavelength and analysed at the others (`MULTI_CONDITION_AND_SPECTRAL.md`).
- **Volumes.** A spatial design shares its aperture in tiles. Probes and voxels measure where rays
  concentrate, not an image in space. Targets that are not convex make the transport
  discontinuous (`SPATIAL_AND_BEAM_SHAPING.md`).
- **The transport map's `converged` flag**, above: it can be false with the residual at its floor.
- **Manufacturing is out of scope** (RES-COPT-009). Nothing was fabricated or measured. Every
  result is a simulation of an idealized scene, as every result and the flagship's closing state.
