# WORK-000200: An isosurface or volume layer the layer check accepts is drawn: the check and the renderer ask one rule per technique

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-03-an-isosurface-layer-draws-noth-req-chat-20261203-002.md
**Requirements:** RES-VIS-072, RES-VIS-035
**Decision:** ADR-000269
**Evidence:** VER-000201
**Test-Suites:** core, app
**Test-Run:** 20261203T210916-2041682

## Scope

REQ-CHAT-20261203-002 (BUG): an isosurface layer of a full-wave run's three-dimensional peak pressure or exposure (`wave/<configuration>/peak`, `/exposure`, found while building Demo J, 87daa40) was accepted by the demonstration's `layers add` step and then drew nothing, with no message in the run.

Root cause: two rules for one question. The layer check (`visualization::LayerStack::check`, which the `layers` step of the Demo Studio, the dock's technique selector and the presets all ask) accepted an isosurface of any real scalar on a three-dimensional grid. The extraction (`visualization::isosurfaces`, which `render::LayerStackRenderer` calls when it builds the layer at the next paint) also refuses nearest-sample, cell-constant and sample-only data, since their level sets lie on cell faces (RES-VIS-035). The FDTD statistics are nearest-sample by design (`coupling::fdtdStatisticDataset`: a per-cell maximum or integral over time is not interpolable), so the check said yes, the step completed, and the renderer then refused the layer at paint time; its reason only reached the dock's tooltip. The same split existed, latent, for volumes: the check did not ask the volume layer's point-association rule (`render::VolumeLayer::setDataset`).

## Implementation

- `src/core/visualization/Isosurfaces.h`, `.cpp`: `isosurfaceSource(dataset)`, the one rule for whether a dataset has level sets to extract (a real scalar of point samples read linearly on a three-dimensional grid), with a reason that says what the data holds between its samples (constant per cell, nearest-sample, samples only, element shape functions), names the dataset, and says how to show it instead (as a volume, or with discrete colours; only discrete colours for per-cell data, which is not a volume). `isosurfaces()` asks it after validating the dataset; no other behaviour of the extraction changes.
- `src/core/visualization/VisualizationScene.h`, `.cpp`: `volumeSource(dataset)`, the volume layer's rule moved to the data side (a real scalar at the samples of a three-dimensional grid); `LayerStack::check` asks `volumeSource` for a volume and `isosurfaceSource` for an isosurface instead of its own shared shortcut, so a layer the check accepts is drawn and one it refuses is refused with the reason the drawing would give.
- `src/render/VolumeLayer.cpp`: `setDataset` asks `volumeSource` (the same messages as before).
- Nothing else changes: Demo J's choices stand (isosurfaces of the snapshots, volumes of the peak and exposure), and a `layers add` of an isosurface on a peak or exposure now fails the step with the reason instead of completing with an empty view.

## Tests

- `tests/core/test_visualization_adapters.cpp`, `VisualizationAdapters.TheLayerCheckAcceptsTheIsosurfacesTheExtractionDrawsAndRefusesTheRestForItsReason`: a full-wave result whose snapshot, peak and exposure are r^2, wrapped by the real adapters, plus the same samples declared sample-only and per cell. For every dataset the check's verdict equals the extraction's; refused ones carry the extraction's own message; the accepted snapshot gives the sphere of radius 1/2 (area pi within the coarse grid's error). The peak and exposure are refused with a reason that names the dataset, says nearest-sample and offers a volume, and the volume check accepts the peak; the per-cell dataset is refused as a volume with the volume layer's reason. Before the fix the first assertion fails on the peak (the check accepted what the extraction refused).
- `tests/app/test_layer_stack_render.cpp`, `LayerStackRender.AnIsosurfaceOrVolumeTheCheckAcceptsIsDrawnAndOneItRefusesGivesTheCheckReason`: the same run's datasets drawn through `render::LayerStackRenderer` (offscreen OpenGL): every isosurface or volume layer the check accepts is drawn (the snapshot's sphere covers its disc, not outside it), every one it refuses is not drawn and the renderer's problem is the check's message; the peak and exposure, refused as isosurfaces, are drawn as volumes.
- t2 run 20261203T210916-2041682: PASS, 14 groups (core 1729 cases in 4 shards, app/gui 215 cases, app/gui-demos 18 cases including Demo J, the static audits and layering). Run locally before t2: the core `VisualizationAdapters.*`, `VisualizationIsosurfaces.*`, `VisualizationScene.*`, `VisualizationVolume.*` cases and the GUI `LayerStackRender.*`, `IsosurfaceRender.*`, `VolumeRender.*`, `VisualizationDemo.*`, `VisualizationPanelTest.*` cases passed.

## Regression impact and documentation

- What the check accepted before and the renderer drew is unchanged. What it accepted and the renderer refused is now refused by the check: an isosurface layer of nearest-sample, cell-constant or sample-only data, and a volume of cell-associated data, in the Demo Studio's `layers` step, the dock and the presets (a preset now lists such a layer as not shown, as it does any other misfit). No demonstration in `demos/` adds such a layer (Demo J's isosurfaces are of the snapshots).
- Docs: RES-VIS-072 (one rule per technique for volumes and isosurfaces, the check and the drawing agree) and RES-VIS-035 in `docs/requirements/visualization.md`; the isosurface row of `docs/visualization/TECHNIQUES.md`; the dock's help (`help/src/ui/visualization-workspace.md`: why an isosurface of a peak or an exposure is refused and that it is shown as a volume). No ADR: ADR-000269 (techniques checked against the data) and ADR-000261 (cell-constant data has no isosurface) stand; this makes the check apply them.

## Traceability

REQ-CHAT-20261203-002 -> RES-VIS-072, RES-VIS-035 -> WORK-000200 -> evidence (pending)

## Transitions

- 2026-12-04T02:03:46.901244+00:00 created in active by agent-dev-20261203210017-7d90fb
- 2026-12-04T02:24:37.003202+00:00 active -> completed by agent-dev-20261203210017-7d90fb
