# WORK-000293: Sculpting Light phase 4: spatial distributions, energy in volumes and beam shaping, demonstrations F, G and H

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-sculpting-light-phase-4-spatia-req-chat-20261206-005.md
**Requirements:** RES-COPT-025, RES-COPT-026, RES-COPT-027, RES-COPT-028, RES-COPT-029, RES-COPT-030, RES-COPT-003, RES-COPT-019
**Decision:** ADR-000336
**Evidence:** VER-000298
**Test-Run:** 20261206T191150-3105595
**Test-Suites:** core

## Scope

Sculpting Light phase 4 (the prompt's PART III F, G, H and the analysis of PART IV §13):
distributions that are not pictures (focal points, grids, rings, rectangles, lines,
regions, masks) designed by inverse design; energy in a volume (fluence rate and energy
density, focal probes) in the forward tracer; targets in three dimensions (points at
several depths, focal lines, curves of points, planes) evaluated in three dimensions;
beam metrics, sensitivity sweeps and comparisons on one scale; demonstrations F, G and H
as specifications in `examples/optics`. The workspace and Demo Studio entries are phase 5
(REQ-CHAT-20261206-007).

## Implementation

- `src/core/optics/Fluence.{h,cpp}` (new): `OpticalVolume` (a box of voxels, at most 2.5
  million), `OpticalProbe`, `FluenceGrid` (track-length sums: fluence rate P L / V, energy
  density P L n / (c V), relative error; peak, slices, maximum projections, profiles),
  `accumulateSegment` (slab clipping, Amanatides-Woo walk, Beer-Lambert decay within a
  segment), `probeApproach`.
- `src/core/optics/OpticalScene.{h,cpp}`, `Tracer.{h,cpp}`: scenes and compiled scenes
  hold volumes and probes (JSON `volumes`, `probes`; unique names; the extent grows to
  hold them); each block accumulates them before absorption at a target or boundary and
  along an escaping ray; a probe counts a branch once; `TraceResult::volume`, `probe`,
  and both in the summary.
- `src/core/optics/SurfaceDesign.{h,cpp}`: `constructSurfaceToPoints`, a surface sending
  each node's light to its own point in space; `constructSurface` now computes its target
  points and calls it.
- `src/core/optics/TargetDistribution.{h,cpp}`: the `grid` kind; an explicit `mask` of
  shapes; spots drawn as Gaussians of their own power.
- `src/core/optics/SpatialDesign.{h,cpp}` (new): `resonant.spatial-design` (points, lines,
  arcs and helices of points, planes as detectors, weights); aperture tiles in rows that
  keep them closest to square; a lens zone, a focal-line zone or a caustic design per
  tile; least-squares seam offsets on a grid twice as fine; evaluation by probes (with
  depth probes before and after each point), the energy density across each beam and the
  planes' irradiance; outputs (relief, slices, projections, VTK volume, OBJ ray paths,
  report).
- `src/core/optics/OpticalAnalysis.{h,cpp}` (new): spot metrics, beam metrics (two-pass
  variance; mask inset), sensitivity sweeps of eight parameters, comparisons on one scale
  and their heat maps.
- `src/core/optics/ImageFile.{h,cpp}`: `writeHeatmapPng` (viridis).
- `examples/optics/f-focal-patterns.json`, `g-volumetric-caustics.json`,
  `h-beam-shaping.json` (new).
- While measuring: F's line was made horizontal (an oblique 6 mm strip reaches only NCC
  0.63, the transport solver stalls on it; stated in the documentation), and H's ramp was
  confined to its square (a gradient covers the whole target unless painted over).
  `IrradianceQuality` (LumaForge, REQ-CHAT-20261206-016, uncommitted) is not referenced:
  the requirement states the uniformity's definition instead.

## Tests

- `tests/core/test_optics_spatial.cpp` (new): `OpticsSpatialGenerators.*` (generators and
  masks; F's seven targets designed and traced), `OpticsSpatialVolume.*` (a collimated
  beam's fluence and energy density, n times the energy in glass, a lens's focus, probes
  against P pi r^2 / A, determinism), `OpticsSpatial.*` (G: points at three depths with
  depth probes, the helix, the focal line, two planes each matching its own distribution).
- `tests/core/test_optics_beam.cpp` (new): `OpticsBeamMetrics.AUniformBeamMeasuresUniform`
  (constructed fields with known values), `OpticsBeam.*` (H's six fields against the
  unmodified beam, metrics adding up with the ledger, the eight sweeps, one scale).
- The whole optics suite (94 tests) passes with the new code.

## Regression impact and documentation

- The tracer's inner loop gains the volume and probe accumulation, skipped when a scene
  has neither; phases 1 to 3 pass unchanged. `constructSurface` is refactored onto
  `constructSurfaceToPoints` with identical targets.
- Documentation: `docs/optics/SPATIAL_AND_BEAM_SHAPING.md` (new: method, demonstrations F,
  G, H measured at standard fidelity, the sensitivity table, verification, limitations,
  references); `docs/optics/OPTICAL_ENGINE.md` (volumes, probes, the scene format, tests);
  `docs/optics/INVERSE_DESIGN.md` (grid, mask, non-convex targets);
  `docs/architecture/COMPUTATIONAL_OPTICS_ARCHITECTURE.md` (modules, plan row);
  `docs/requirements/computational_optics.md` (RES-COPT-025..030),
  `docs/requirements/requirements.txt`; `examples/optics/README.md`, `examples/README.md`,
  `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Traceability

REQ-CHAT-20261206-005 -> RES-COPT-025, RES-COPT-026, RES-COPT-027, RES-COPT-028, RES-COPT-029, RES-COPT-030, RES-COPT-003, RES-COPT-019 -> WORK-000293 -> evidence (pending)

## Transitions

- 2026-12-06T22:55:40.298448+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-07T00:26:20.259619+00:00 active -> completed by agent-dev-20261204224355-fd84e4
