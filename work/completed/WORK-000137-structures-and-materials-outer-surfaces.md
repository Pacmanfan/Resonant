# WORK-000137: Structures and materials: outer surfaces, stated deformation, region kinds and interface states

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-ix-structural-and-materia-req-chat-20261128-021.md
**Requirements:** RES-VIS-047, RES-VIS-048, RES-VIS-049, RES-VIS-050, RES-VIS-051
**Decision:** ADR-000264
**Evidence:** VER-000128
**Test-Suites:** core, app
**Test-Run:** 20261130T025723-799462 20261130T024514-641544

## Scope

Prompt 28, Part IX (step 10 of 21): structures and materials - deformation,
displacement, stress and strain, failure indices, material regions, layered structures,
interfaces, coatings, graded properties, microstructure, grains, inclusions, pores,
phases and atomistic structures - with exaggerated deformation always labelled and
microstructure and continuum fields kept apart.

## Implementation

- `src/core/visualization/Structures`: `outerSurface` (the faces of one cell only, on the
  solid's points), `onSurface` (point values at their points, element values on their
  element's triangles), `deformed` (the exaggeration and the largest true displacement
  stated; modes and harmonics at a phase), `automaticDeformationScale`, `regionMap`.
- `src/core/visualization/DataGeometry`: `Region::kind` (layer, coating, grain, inclusion,
  pore, phase, interface, domain; validated, in JSON). `ParticleDataset::representation`
  (atom, molecule, grain, parcel, tracer; validated, in JSON).
- `src/core/coupling/VisualizationAdapters`: `layeredInterfaceDatasets` (state, tractions,
  opening and slip wrapped, failure index masked without strengths); the layered geometry's
  regions are layers; atoms say they are atoms.

## Tests

- `tests/core/test_visualization_structures.cpp` (3): the outer surface has only the outer
  faces and carries fields unchanged; deformation states its exaggeration and the true
  displacement; region kinds and particle representations are stated, validated and kept
  in JSON.
- `tests/core/test_visualization_adapters.cpp` (+1): the layered solid's interfaces show
  their states, tractions, opening, slip and failure index (wrapped; perfect bonds bonded).
- `tests/app/test_structure_render.cpp` (1, the real OpenGL pipeline): element stress stays
  sharp on the surface, and the deformed shape is drawn where the displacement puts it.

## Regression impact and documentation

- `Region` and `ParticleDataset` gain a field each (empty: not stated, as before); JSON
  without them reads as before.
- Documentation: `docs/requirements/visualization.md` (RES-VIS-047..051), the ADR,
  `docs/visualization/DATA_MODEL.md`, `docs/visualization/TECHNIQUES.md`,
  `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `DECISIONS.md`, the manifests.

## Traceability

REQ-CHAT-20261128-021 -> RES-VIS-047, RES-VIS-048, RES-VIS-049, RES-VIS-050, RES-VIS-051 -> WORK-000137 -> evidence (pending)

## Transitions

- 2026-11-30T07:57:20.821922+00:00 created in active by agent-dev-20261129101237-91b41e
- 2026-11-30T07:57:36.779726+00:00 active -> completed by agent-dev-20261129101237-91b41e
