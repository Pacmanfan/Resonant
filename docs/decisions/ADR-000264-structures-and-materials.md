# ADR-000264: Structures and materials: fields on outer surfaces unchanged, deformation stated, regions of a kind

**Status:** ACCEPTED
**Date:** 2026-11-29
**Request:** REQ-CHAT-20261128-021 (Prompt 28, Part IX)
**Requirements:** `docs/requirements/visualization.md` RES-VIS-047..051.

**Builds on:** ADR-000248 (meshes to 20-node hexahedra, regions, features, adapters).

## Context

Structural results are fields on solid meshes: displacement at nodes, stress and strain per
element, interface states between layers. Part IX asks for deformation, stress and strain,
layers, interfaces, coatings, grains and atomistic structures - and the classic failure modes
of such displays are averaging element stresses to the nodes, showing an exaggerated
deformation as if true, and presenting a continuum as if it resolved its microstructure.

## Decision

1. **The outer surface carries fields unchanged** (`outerSurface`, `onSurface`): the faces of
   one cell only, on the solid's own points; point values stay at their points, element values
   go to their element's triangles - never averaged.
2. **Deformation states its exaggeration** (`deformed`): any scale other than 1 is stated with
   the largest true displacement; a mode's arbitrary amplitude is said so; the reference shape
   stays available.
3. **Regions say what they are** (`Region::kind`: layer, coating, grain, inclusion, pore, phase,
   interface, domain), and **particles what they stand for** (`ParticleDataset::representation`:
   atom, molecule, grain, parcel, tracer).
4. **Interfaces show their states** (`coupling::layeredInterfaceDatasets`): the layered solid's
   interface points with state, tractions, opening, slip and failure index, wrapped where the
   solver stored them.

## Consequences

- The outer-surface search keys faces by their sorted corner nodes: O(cells log cells).
- Graded properties are property fields (datasets), not new geometry.
