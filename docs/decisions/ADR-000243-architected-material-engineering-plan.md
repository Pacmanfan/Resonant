# ADR-000243: Architected-material engineering: one architecture record extended, twenty requests, resolved and homogenized results kept apart

**Status:** ACCEPTED
**Date:** 2026-11-28
**Request:** REQ-CHAT-20261128-094 (Prompt 32, the full statement and Part I)
**Requirements:** `docs/requirements/architected_matter.md` RES-FAM-028, RES-FAM-029.

**Builds on:**
- ADR-000228 (functionally architected matter);
- ADR-000224 and ADR-000234 (multiscale representations, tensor fields, engine adapters);
- ADR-000232 (layered three-dimensional solids with explicit interfaces);
- ADR-000236 and ADR-000237 (manufacturing-aware design, the 3D material view, the editor);
- ADR-000238 (measurement domains in the laboratory).

## Context

Prompt 32 asks for an architected-material engineering environment:
- material architecture as a design variable;
- a hierarchy from the constituent to the assembly;
- architectural families;
- a multiscale workflow with stated validity;
- interfaces as physical objects;
- manufacturing awareness;
- experimental characterization, with calibration kept apart from validation.

Its Part I asks for an audit first, and forbids a parallel material system.
Most of what the prompt names was built by the request for functionally
architected matter and by milestone 27. The audit
(`docs/materials/ARCHITECTED_MATERIAL_ENGINEERING_AUDIT.md`) records what
exists, what is missing, and what each gap depends on.

## Decision

1. **One record.** `matter::Architecture` (project extension `matter`) stays
   the only description of an architected material. New concepts (features
   such as inclusions, voids, channels and lattices; hierarchy levels;
   architectural families; process descriptions) are fields of that record or
   catalogues beside it in `src/core/matter`. Tensor fields stay in
   `materials::MaterialField`. Representations, RVEs and derivations stay in
   `multiscale`. Studies, calibrations and validations stay in `laboratory`.
   Cross-domain analyses stay in `src/core/coupling`.
2. **Twenty requests.** The prompt is processed as REQ-CHAT-20261128-094..113,
   one per step of its Part XVI, in order. Each request starts from the audit's
   row for its part, names what already satisfies it, and adds only the gap.
3. **Resolved or homogenized, always stated.** A result says whether the
   internal geometry was in the solved model (with its resolution) or was
   replaced by an effective description (with the method and its validity).
   A homogenized result reports no local quantity inside the architecture it
   replaced.
4. **Five categories.** Every capability of the milestone is reported in one
   of the five categories of `IMPLEMENTATION_STATUS.md`. A record, an
   interface or a panel without physics is category 3.
5. **No engine is installed.** The atomistic adapters run only when their
   engine is found; nothing is fabricated when it is not.
6. **Visualization.** The prompt's Part XII uses the existing 3D material view
   and the visualization data model that milestone 28 builds. This milestone
   adds no second renderer.

## Consequences

- The requirements of the milestone continue `architected_matter.md` from
  RES-FAM-028; a requirement that belongs to another owner (multiscale,
  mechanics, laboratory, optimization) is added to that owner's document.
- New solvers need an independent reference and an entry in the registry of
  `tests/core/test_reference_results.cpp`.
- The audit lists the capabilities that will remain limited after the
  milestone: no process simulation, no installed atomistic engine, no
  cohesive-zone damage evolution, no microscopy import. These stay stated in
  the status, not hidden.

## Alternatives considered

- **A new "architected material" module beside `matter`:** rejected. It would
  be the parallel system the prompt forbids, and two records would describe one
  material.
- **One request for the whole prompt:** rejected. Twenty independently
  verified requests keep each change small and its evidence specific.
