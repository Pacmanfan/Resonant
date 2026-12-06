# WORK-000285: Sculpting Light phase 2: inverse caustic design and demonstrations A, B and C

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-06-sculpting-light-phase-2-refrac-req-chat-20261206-003.md
**Requirements:** RES-COPT-016, RES-COPT-017, RES-COPT-018, RES-COPT-019, RES-COPT-020, RES-COPT-002, RES-COPT-004, RES-COPT-009
**Decision:** ADR-000336
**Evidence:** VER-000292
**Test-Suites:** core
**Test-Run:** 20261206T161642-2422266

## Scope

Phase 2 of the Sculpting Light prompt (`tmp/optics-prompt/full.md`, REQ-CHAT-20261206-001):
- target representation;
- the transport map;
- refractive and reflective surface construction;
- forward validation and the design report;
- demonstrations A (refractive typography), B (grayscale caustics) and C (reflective
  caustics) with their tests and comparisons.

The demonstrations' Demo Studio entries, views and interaction are phase 5
(REQ-CHAT-20261206-007); the automation interface is REQ-CHAT-20261206-006.

## Implementation

- `src/core/optics/TargetDistribution.{h,cpp}`: text, image, SVG, shapes, points and
  values targets; region, margin and fit; processing (RES-COPT-016).
- `StrokeFont`: the built-in stroke font. `SvgShapes`: the SVG reader. `ImageFile`:
  pictures, TrueType and PNG output through stb. `VectorRaster`: filling, stroking,
  blur and resampling.
- `src/core/optics/NeumannPoisson.{h,cpp}`: the DCT Poisson solver.
- `TransportMap.{h,cpp}`: the back-and-forth method for L2 optimal transport
  (RES-COPT-017). A Poisson grid deformation was tried first and rejected; the reason is
  recorded in the header and in architecture §4.
- `src/core/optics/SurfaceDesign.{h,cpp}`: normals by vector Snell or reflection, the
  least-squares height integration alternating with the exit points, the axis alignment
  and the slope limit (RES-COPT-018).
- `CausticDesign.{h,cpp}`: the design specification `resonant.caustic-design`, the design
  loop with correction rounds, the report `resonant.design-report`, progress over the
  whole design, cancellation, and the pictures (RES-COPT-019).
- `src/core/optics/ImageMetrics.{h,cpp}`: NCC, RMSE, PSNR, SSIM, mask power and contrast.
- `src/core/optics/OpticalSurface.{h,cpp}`: the height range of a freeform surface is
  kept when the field is set (`setField`), instead of being scanned on every
  intersection. Traces of designed surfaces became 13× faster, with identical results.
  The range is the bound of the interpolated surface, not of its nodes. Catmull-Rom
  overshoots by up to 9/32 of the node range, and a ray through an overshoot used to
  miss the face. The LumaForge agent found this (MSG-a143e2f6bc).
  Planes can be bounded by two profiles (`setProfile`, in their JSON).
- `src/core/optics/OpticalScene.cpp`: a plate's edges are clipped to the curves where
  its faces meet them. A wall used to stand above a face that was lower at the edge.
  A ray leaving the front face there met the wall from inside and was counted as lost:
  up to 3.8% of a refractive design's power (RES-COPT-012). Designs now lose none, and
  the standard-fidelity efficiencies rose by 0.01–0.03.
- `third_party/stb`: stb_image 2.34, stb_image_write 1.19 and stb_truetype 1.28, vendored
  under MIT. Added to `src/core/core.pro` and `src/core/CMakeLists.txt` as a system
  include, and to `tools/release/third_party.json`.
- `examples/optics/*.json`, the README and the assets (a public-domain portrait, an
  authored SVG logo): demonstrations A, B and C (RES-COPT-020).

## Tests

- `tests/core/test_optics_targets.cpp` (`OpticsTargets.*`, 7 tests): letters, fonts, SVG,
  pictures, shapes, processing, refusals, metrics.
- `tests/core/test_optics_design.cpp` (`OpticsInverse.*`, 4 tests;
  `OpticsDemonstrations.*`, 9 tests):
  - the Poisson solver, the transport map, Snell's law, and uniform targets by
    refraction and reflection;
  - A readable, with the tilted-sun shift;
  - B: the portrait, the grey levels, and the binary, resolution and ray-count
    comparisons;
  - C: the word with the coating's losses, three coatings, and lens against mirror;
  - slope and sag limits, progress and cancellation, and spec round trips.

  All run at preview fidelity, about 22 s in total. Every design's ledger closes with no
  lost power.
- `tests/core/test_optics_physics.cpp`:
  - `OpticsSurfaces.ARayFindsAHeightFieldWhereItRisesAboveItsHighestNode`: the
    overshoot is hit from both sides, the bounds hold on arbitrary fields, and the 9/32
    bound is reached.
  - `OpticsSurfaces.APlanesProfileBoundsItsApertureLikeAPlatesWallMeetsItsFaces`:
    clipping, area and the JSON round trip.

## Regression impact and documentation

- Regression impact:
  - The core library gains new optics units only.
  - `OpticalSurface`'s mutable `field()` accessor is replaced by `setField()`; no caller
    outside optics used it.
  - The stb headers are a system include of `resonant_core` only.
  - Plates with freeform faces trace differently at their edges: no lost power, and
    rays through overshoots now hit. Flat plates are unchanged, and all optics tests
    pass.
- Documentation:
  - `docs/requirements/computational_optics.md`: RES-COPT-016..020 added; RES-COPT-002
    reworded to "the RESONANT application" at the LumaForge agent's request; the
    verification of 004 and 009 filled in.
  - `docs/requirements/requirements.txt`.
  - `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` §4 and the plan: back-and-forth
    transport instead of the Poisson deformation; the correction rounds.
  - `docs/optics/INVERSE_DESIGN.md` (new; results re-measured after the edge fix);
    `docs/optics/OPTICAL_ENGINE.md` (surfaces, plate, limitations).
  - RES-COPT-012: a plate is closed; the height-field march spans the interpolated
    bounds.
  - `examples/optics/README.md`; `examples/README.md`.
  - `IMPLEMENTATION_STATUS.md`; `docs/README.md`.

## Traceability

REQ-CHAT-20261206-003 -> RES-COPT-016, RES-COPT-017, RES-COPT-018, RES-COPT-019, RES-COPT-020, RES-COPT-002, RES-COPT-004, RES-COPT-009 -> WORK-000285 -> evidence (pending)

## Transitions

- 2026-12-06T19:27:11.389286+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-06T21:29:14.936385+00:00 active -> completed by agent-dev-20261204224355-fd84e4
