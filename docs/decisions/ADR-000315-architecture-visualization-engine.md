# ADR-000315: The internal architecture of matter is shown through the visualization engine, with multiscale labels on its datasets

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-110 (Prompt 32 step 17, "Microstructure and material visualization")
**Requirements:** RES-FAM-054 (`docs/requirements/architected_matter.md`), RES-VIS-003 (`docs/requirements/visualization.md`)
**Builds on:** ADR-000248 (the visualization data model), ADR-000237 (the 3D material view of a stack),
ADR-000243 (architected-material engineering), the voxel models, local fields and homogenization of
`coupling/MatterMicrostructure` (RES-FAM-043..046), the process descriptions and manufacturability
report (RES-FAM-047..049), the laboratory's field comparison (RES-FAM-052)
**Documents:** `docs/materials/MATTER_VISUALIZATION.md`, `docs/visualization/DATA_MODEL.md`

## Context

The request asks to make the internal architecture of a material and its consequences visible:
unit cells, lattices, cellular structures, inclusions, voids, interfaces, graded properties and
orientation; computed fields; tensors in their frame; the levels from the component to a local
region, with homogenized and resolved fields told apart; manufacturing constraints; and a
comparison with measurements that never shows reconstructed values as measured. It is to be
integrated with the visualization system of Prompt 28.

What existed: the voxel model of a feature or region and its local fields as summaries
(`explicitMicrostructure`), the effective tensors (`homogenizeMicrostructure`), the
manufacturability report, the laboratory's field comparison, and the visualization engine with
tensor glyphs, directional surfaces, residuals and linked views. The Matter panel drew the layer
stack's view with its own render items; its dataset adapter (`matterViewDataset`) was never
registered with the visualization workspace. The engine's datasets had no way to say whether a
field resolves an architecture or stands for it.

## Decision

1. **One display system.** Everything the request shows is a dataset of the visualization
   engine, built by adapters in `coupling/ArchitectureVisualization` from the models that compute
   it: the phase map, interfaces and grain axes of the voxel model, a repeated cell, the local
   fields of conduction and electrostatics per voxel (cell and local region), the homogenized
   conductivity as a tensor dataset and its directional surface, the thin-feature and overhang
   maps, and the four datasets of a field comparison. The engine's layers, glyphs, tensor glyphs,
   probes and comparisons show them; nothing draws them separately.
2. **Multiscale labels in the data model.** `visualization::Metadata` gains `representation`
   (`resolved` or `homogenized`) and `scale` (`component`, `representative`, `cell`, `local`),
   validated, written to JSON only when stated (every existing dataset keeps its form), and said in
   the legend. A homogenized dataset is never mistaken for a field inside the architecture.
3. **One local-field computation.** The solve behind the report's summaries is extracted as
   `microstructureLocalFields` and used by the report and by the datasets alike.
4. **Measured stays measured.** A comparison keeps the measured values on the measured points
   (Provenance Measured, no interpolation). A reconstructed or interpolated measurement is
   Derived, with the reconstruction in its assumptions. The prediction, residual and uncertainty
   share the measured points' geometry, so one probe or selection reads the same point in each.
5. **Manufacturing maps answer only what a process states.** Thin features are judged by the
   local thickness, known to one voxel, with a class for the undecided. Overhangs are judged for an
   axis-aligned build direction. Anything else is reported not assessed, with the reason.
6. **Through the service.** The architecture service's `visualization` evaluation gives the rows,
   the levels and, on request, the datasets. The Matter panel registers them in the workspace under
   `matter/`. The stack view (ADR-000237) keeps its drawing in the panel. It is also offered as an
   engine dataset through the same evaluation (`stack` with one of its fields), so the two paths show
   the same data.

## Consequences

- New views of architected matter are adapters to datasets, not new renderers.
- The data model's JSON gains two optional keys. Readers of older files are unaffected.
- Local stress or strain inside a cell is not shown: the elastic homogenization gives the
  effective stiffness only. The component level shows the conduction tensor. Process-induced
  fields are not shown because no process simulation computes one. These limits are stated in
  `IMPLEMENTATION_STATUS.md`.
