# ADR-000253: Scalar-field visualization: colour maps as data, scales and legends in the core, contours and density maps on the data model, one render layer that maps values per fragment

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-013 (Prompt 28, Part III, sections 3.1-3.3)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-013..018.

**Builds on:** ADR-000248 (the unified visualization data model).

## Context

The render layers each carry their own fixed colours (viridis in the field and
scalar-mesh layers, a cool-warm diverging scale, an HSV hue wheel for phases)
and no layer draws a legend, a threshold, a logarithmic scale, discrete bands,
contours or a density map. Part III asks for all of them, for custom colour
maps, for colour-blind-friendly and cyclic maps, and for legends that state
units and ranges.

## Decision

1. **Colour maps, scales and legends are core data**
   (`src/core/visualization/ColorMap`): a map is stops on 0..1 of a stated kind
   with its design stated; a scale is the range, scaling, bands, thresholds and
   opacity; a legend is computed from both and the dataset (quantity, unit,
   ticks, colours, notes). The core computes the same colours the GPU draws
   (the layer's table is sampled from the map), so a legend never disagrees
   with the picture and tests can check both.
2. **Perceptual maps are built in OKLab** (Ottosson 2020) and their claimed
   properties are tested (isoluminance and equal hue steps of the phase
   circle, the lightness of grey, the lightness symmetry of blue-orange).
   Published maps are only used where their samples are known exactly
   (viridis, the palette the layers already used); the existing layer colours
   are kept as built-in maps, so nothing that is drawn today changes.
3. **Contours and density maps are algorithms on the data model**
   (`Contours`, `DensityMap`), independent of rendering: marching squares with
   the asymptotic decider on grids, exact segments on triangles, exact band
   clipping; nearest-grid-point histograms for particle densities. They refuse
   what has no meaningful result (cell-constant contours, complex values,
   volumes) instead of approximating it.
4. **One render layer** (`render::ScalarFieldLayer`) draws planar grids and
   triangle / quadrilateral surfaces of any real scalar dataset, mapping the
   interpolated value per fragment through a 256-entry table; scale changes
   upload only the table. Existing layers are not changed; their displays move
   onto it with the layer manager (Part XIII).
5. **The legend widget is in the application** (`app/ColorLegendWidget`), a
   painter of `visualization::Legend`; where it is placed in the workspace is
   Part XIX's.

## Consequences

- Every later technique colours through the same maps and scales and gets its
  legend for free.
- The existing acoustic, electromagnetic and mechanical displays keep their
  fixed colours until they move onto the new layer.
- Filled contours on grid cells are piecewise linear inside a cell (stated);
  contour labels are anchors, the text is drawn by the application.
