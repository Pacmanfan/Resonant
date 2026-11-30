# WORK-000057: Grading functions, orientation fields, tensor symmetry and consistency checks that give their reason

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-v-functionally-graded-and-req-chat-20261128-098.md
**Requirements:** RES-FAM-039, RES-FAM-040, RES-FAM-041
**Decision:** ADR-000243
**Evidence:** VER-000093
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261129T195655-619149

## Scope

Grading functions, orientation fields, tensor symmetry and consistency checks that give their reason

## Implementation

- **Grading functions** (matter/PropertyField): polynomial, layered steps,
  user-defined expressions of the position, sums and products of fields, and a
  geometry-driven measure (the distance from the nearest surface).
  - Means in parallel and in series are integrated piece by piece between
    jumps and kinks; extremes are found without assuming monotony.
  - Every stack analysis reads them as it read the others.
  - Fields written before are stored as before.
- **Orientation field:** the in-plane turn of the material axes through a
  layer (`orientation.angle`). Lamination theory turns each sublayer by it.
- **Anisotropy** (materials/TensorAnalysis): principal values and directions;
  rotation of second-order tensors and the 6x6 stiffness; the symmetry class
  of a stiffness in its own basis, from isotropic to triclinic. A material
  turned away from the basis shows less symmetry there, and the result says
  that its axes are not searched for.
- **Consistency:** a refusal states the numerical finding and its physical
  meaning. Checked: tensor symmetry and positive definiteness, in-plane
  elastic constants, principal conductivities, the physical range of a field's
  property, a field's unit against the property's dimension, orientations,
  continuity where required. Nothing is repaired.
- **Evaluation:** anisotropy (a region in the stack's frame).
- **References:** closed-form integrals (pi/4, log 2, 1 - 1/e) and through the
  thermal analysis; a helicoidal layer against the laminate invariants
  U1, U4, U5; an unstable stiffness against its volumetric mode.

## Tests

- **Tests:** MatterGrading (4), TensorAnalysis (3), MatterServices (+1).

## Regression impact and documentation

- **Docs:** RES-FAM-039..041, ARCHITECTED_MATTER.md, status.

## Traceability

REQ-CHAT-20261128-098 -> RES-FAM-039, RES-FAM-040, RES-FAM-041 -> WORK-000057 -> evidence (pending)

## Transitions

- 2026-11-29T08:58:35.370524+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-11-30T01:12:33.470699+00:00 active -> completed by agent-dev-20261128213103-dd8d61
