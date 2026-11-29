# WORK-000079: Scalar-field visualization: colour maps, scales, legends, contours, density maps and the scalar-field layer

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-iii-scalar-field-visualiz-req-chat-20261128-013.md
**Requirements:** RES-VIS-013, RES-VIS-014, RES-VIS-015, RES-VIS-016, RES-VIS-017, RES-VIS-018
**Decision:** ADR-000253
**Evidence:** VER-000076
**Test-Suites:** core, app
**Test-Run:** 20261129T140100-1653178

## Scope

Prompt 28, Part III, sections 3.1-3.3 (step 2 of 21): colour-mapped surfaces
with continuous, discrete, sequential, diverging, cyclic and custom maps,
linear, logarithmic and symmetric scaling, automatic and fixed ranges,
legends with units and ranges, thresholds, transparency and interpolation;
density maps; contour lines and filled contours with automatic and user
levels and labels. Isosurfaces (3.4) are REQ-CHAT-20261128-018.

## Implementation

- `src/core/visualization/ColorMap`: colour maps (stops, kinds, OKLab
  construction and checks, built-in maps including the render layers' existing
  colours, custom maps from JSON), colour scales (`resolve`, `normalized`,
  `colorOf`), nice ticks and their formatting, legends (`makeLegend`).
- `src/core/visualization/Contours`: marching squares with the asymptotic
  decider on planar grids, exact segments on triangles, exact band clipping,
  automatic levels, label anchors; refusals of cell-constant, complex and
  volume data.
- `src/core/visualization/DensityMap`: particle number / attribute densities
  per cell (volumes, column densities, slabs).
- `src/render/ScalarFieldLayer`: a render layer for real scalar datasets on
  planar grids and triangle / quadrilateral meshes, mapped per fragment through
  a 256-entry table, with thresholds, bands, masks, opacity and contour lines.
- `src/app/ColorLegendWidget`: draws a `visualization::Legend`.

## Tests

- `tests/core/test_visualization_scalar.cpp` (12): built-in maps and their
  claimed perceptual properties (OKLab white point and inversion, isoluminance
  and equal hue steps of the phase circle, grey's lightness steps, blue-orange's
  symmetry), custom map validation, scales (linear, logarithmic, symmetric,
  bands, thresholds, cyclic wrapping), automatic ranges over valid values only,
  ticks, legends and their notes, contours of a linear field (exact level
  lines), the circle of r^2 (second order), the saddle decider, filled band
  areas, masked cells and refusals, density maps against hand counts.
- `tests/app/test_scalar_field_render.cpp` (6): the real OpenGL pipeline -
  the colour at a point is the map's colour of the value there, logarithmic,
  banded and thresholded scales, masked samples, sharp cell boundaries,
  bilinear quadrilaterals, opacity, upload counts, contour lines; the legend
  widget's bar colours.

## Regression impact and documentation

- New files only in core, render and app; the existing layers, panels and
  colours are unchanged (their colours are kept as built-in maps).
- Documentation: `docs/requirements/visualization.md` (RES-VIS-013..018),
  ADR-000253, `docs/visualization/TECHNIQUES.md` (new catalog),
  `docs/visualization/DATA_MODEL.md`, `IMPLEMENTATION_STATUS.md`,
  `docs/README.md`, `DECISIONS.md`, the requirement and decision manifests.

## Traceability

REQ-CHAT-20261128-013 -> RES-VIS-013, RES-VIS-014, RES-VIS-015, RES-VIS-016, RES-VIS-017, RES-VIS-018 -> WORK-000079 -> evidence (pending)

## Transitions

- 2026-11-29T18:26:40.126045+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-29T19:17:00.273012+00:00 active -> completed by agent-dev-20261129101237-91b41e
