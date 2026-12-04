# WORK-000224: Microstructure and material visualization through the visualization engine

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-28-part-xii-microstructure-and-ma-req-chat-20261128-110.md
**Requirements:** RES-FAM-054, RES-VIS-003
**Decision:** ADR-000315
**Evidence:** VER-000224

## Scope

REQ-CHAT-20261128-110, Prompt 32 step 17 ("PART XII - Microstructure and material visualization"),
integrated with the visualization engine of Prompt 28 (RES-VIS). Decision ADR-000315.

Audit, item by item (existing = before this request, with where; added = this request):

- 12.1 architecture: existing - the stack view (regions, layer boundaries, interfaces, directions, graded
  layers as sublayers; `coupling/MatterVisualization`, RES-FAM-025), region kinds and region maps in the
  engine (`visualization/Structures`), Bloch modes on a wave cell. Added - the voxel model of a feature or
  region as engine datasets: phases with their roles (lattice, inclusion, void, host), interfaces, grain
  c-axes, the representative tiling; the levels component / representative / cell / local
  (`coupling/ArchitectureVisualization`); the stack view as an engine dataset through the service.
- 12.2 fields: existing - stress, strain, energy density, displacement, temperature and the piezoelectric
  field of a stack (stack view), layered displacement and stress adapters (RES-VIS-049). Added - per-voxel
  local fields: temperature gradient and heat flux; electric field, displacement and energy density, over
  the cell and a local region.
- 12.3 tensors: existing - tensor glyphs and ellipsoids, principal values and directions, frame transforms,
  directional surfaces (RES-VIS-038..041). Added - the homogenized conductivity as a tensor dataset in the
  architecture's frame and its directional surface as a dataset (the directional property map).
- 12.4 multiscale: existing - homogenization, transfer, scale separation as data (RES-FAM-043..046).
  Added - the levels with how the cell contributes to the component; `Metadata::representation`
  (resolved / homogenized) and `Metadata::scale`, validated, in JSON and in the legend (RES-VIS-003).
- 12.5 manufacturing: existing - the manufacturability report and process descriptions (RES-FAM-047..049).
  Added - thin-feature map (local thickness, known to a voxel, three classes) and overhang map (support by
  the layer below within the self-supporting angle along an axis-aligned build direction), the build
  direction as a feature; not-assessed with the reason where the process states nothing or the model
  cannot show it.
- 12.6 experimental comparison: existing - measurement datasets with reconstructed data as Derived
  (`measurementDataset`), residuals and uncertainty displays, linked views, the laboratory's field
  comparison. Added - a field comparison as four synchronized datasets on the measured points
  (measured / predicted / residual / combined uncertainty), a reconstructed measurement labelled Derived.

## Implementation

- `src/core/coupling/ArchitectureVisualization.{h,cpp}` (new): microstructureDatasets, localFieldDatasets,
  tensorBoxDataset, directionalPropertyDataset, manufacturingLimitsOf, manufacturingDatasets,
  comparisonDatasets, architectureView.
- `src/core/coupling/MatterMicrostructure.{h,cpp}`: the local-field solve extracted as
  microstructureLocalFields (one implementation for the report and the datasets).
- `src/core/visualization/DataMetadata.{h,cpp}`, `DatasetJson.cpp`, `ColorMap.cpp`: representation and
  scale, validated, written to JSON only when stated, said in the legend.
- `src/core/services/MatterServices.cpp`: the evaluation `visualization` (feature / region / stack; the
  datasets with "datasets": true).
- `src/app/MatterPanel.{h,cpp}`, `forms/MatterPanel.ui`, `MatterController.{h,cpp}`, `MainWindow.cpp`: the
  3D View tab's "Inside" options and "Open in the visualization workspace"; the datasets registered under
  matter/.

## Tests

- `tests/core/test_architecture_visualization.cpp` (new): phases, interfaces (counted by hand), tiling and
  grain axes; the laminate's local fields against the series and parallel closed forms (conduction and
  electrostatics); the effective tensor's principal and directional values and the legend's label;
  thin walls and overhangs counted by hand (45 and 30 degrees, built upside down), not-assessed cases; a
  comparison kept on the measured points with a reconstructed measurement labelled; the lattice core of
  the multimaterial example from the component to the local region; the service evaluation.
- `tests/app/test_matter_panel.cpp`: MatterPanelTest.TheLatticeCoreGoesToTheVisualizationWorkspaceWithEachLevelLabelled.

**Test-Run:** 20261204T050436-938795 (t2, PASS: core/unit 1829 cases, app/gui 258, app/gui-demos 37, audits, layering)

## Regression impact and documentation

- The dataset JSON gains two optional keys, written only when stated: existing datasets are unchanged.
- Documentation: ADR-000315, RES-FAM-054, RES-VIS-003 (extended), `docs/materials/MATTER_VISUALIZATION.md`,
  `docs/visualization/DATA_MODEL.md`, `IMPLEMENTATION_STATUS.md` (milestone 32), the help page
  `help/src/core-concepts/architected-matter.md`, the manifests.
- Stated limitations: voxel models only; no local stress or strain inside a cell (its effective stiffness
  only); the component level shows the conduction tensor; overhangs for axis-aligned build directions; no
  process-induced field (no process simulation); the stack view keeps its own drawing in the panel and is
  also an engine dataset. Python and MCP reach the evaluation through the existing generic call
  (MatterService.EvaluateArchitecture; the MCP tool evaluate_architecture): python/resonant_api/mcp.py is
  unchanged.

## Traceability

REQ-CHAT-20261128-110 -> RES-FAM-054, RES-VIS-003 -> WORK-000224 -> evidence (pending)

## Transitions

- 2026-12-04T09:24:10.484763+00:00 created in active by agent-dev-20261204031431-68f802
- 2026-12-04T10:22:13.875145+00:00 active -> completed by agent-dev-20261204031431-68f802
