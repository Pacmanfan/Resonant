# WORK-000170: Plates of any outline: triangular Kirchhoff element, outline meshing, supports, harmonic power

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-11-30-plates-of-any-outline-prompt-4-req-chat-20261130-009.md
**Requirements:** RES-VMF-011, RES-VMF-012, RES-VMF-013, RES-VMF-014
**Decision:** ADR-000293
**Evidence:** VER-000173
**Test-Run:** 20261202T112345-3537188

## Scope

Prompt 40 stage 2a (REQ-CHAT-20261130-009, part of REQ-CHAT-20261129-004): plates of any outline on the existing structural model - a triangular Kirchhoff element, outline meshing, edge conditions and point supports, the deflection inside elements, and the steady-state power of a harmonic response; validated against closed forms.

## Implementation

- `mechanics/PlateTriangle` (new): the discrete Kirchhoff triangle built numerically from its definition (edge-constrained quadratic slopes, exact three-point stiffness; translational mass from the reduced cubic, exact collapsed Gauss rule) and its deflection interpolation.
- `mechanics/PlateOutline` (new): outlines (disc, rectangle, regular polygon, equilateral triangle, custom star-shaped polygon), validation with reasons, triangulation (disc rings, centroid fan), `buildPlate` (edge conditions per outline or polygon edge, point supports), `PlateDeflectionSampler`.
- `mechanics/HarmonicPower` (new): input power, damping dissipation from the same dynamic stiffness, mean kinetic and strain energies.
- `mechanics/StructuralModel`: the element kind `PlateTriangle` (node count, dofs, mass, validation, element matrices, stress, `isPlateKind`, `plateTriangleCorners`); `DisplayMesh` draws it (both faces, outline), `Study` gives its bending wavelength.
- Docs: `docs/mechanics/PLATE_OUTLINES.md` (new), `STRUCTURAL_MECHANICS.md`, RES-VMF-011..014, registry entry `mechanics.plate-triangle`, `REFERENCE_RESULTS.md`, status rows, indexes.

## Tests

- `tests/core/test_plate_outlines.cpp` (11 tests): patch test and rigid motions; Navier square, Lame triangle, clamped and free circle (Bessel, computed in the test), cantilever square, second-order convergence, refusals, supports and sampler, drawing, input power = dissipation. Run in the t2 linked below as **Test-Run:**.

## Regression impact and documentation

- The new element kind is handled wherever the code switches on the kind (StructuralModel, DisplayMesh, Study); existing kinds are unchanged. The scene's plate idealization still builds rectangles (stated).

## Traceability

REQ-CHAT-20261130-009 -> RES-VMF-011, RES-VMF-012, RES-VMF-013, RES-VMF-014 -> WORK-000170 -> VER-000173

## Transitions

- 2026-12-01T00:04:58.192555+00:00 created in active by agent-dev-20261130145216-3b60d4
- 2026-12-02T16:40:10.852419+00:00 active -> completed by agent-dev-20261130145216-3b60d4
