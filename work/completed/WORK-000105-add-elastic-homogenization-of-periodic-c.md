# WORK-000105: Add elastic homogenization of periodic cells: the full stiffness tensor, with stated reliability

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-2-homogenized-representation-req-chat-20261128-101.md
**Requirements:** RES-MECH-024, RES-MSC-019, RES-FAM-044
**Decision:** ADR-000243
**Evidence:** VER-000121
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261130T022513-415434

## Scope

Add elastic homogenization of periodic cells: the full stiffness tensor, with stated reliability

## Implementation

- **mechanics/ElasticHomogenization:** the effective 6x6 stiffness of a
  periodic voxel cell by finite elements (six unit strains, trilinear
  hexahedra, conjugate gradients).
  - No symmetry is assumed or imposed; the asymmetry and the Hill-Mandel
    residual are reported.
  - Voigt and Reuss averages, the effective density, engineering constants,
    and long-wavelength plane waves from the Christoffel tensor.
  - A zero stiffness is refused: an empty phase needs a small one.
- **Derivation `rve.elastic-stiffness`** (coupling/MultiscaleDerivations) with
  the model card `rve.elastic-fe`: the tensor, its symmetry class, engineering
  constants, the isotropic (Hill) average, density, quasi-static wave speeds.
  - Reliability: the voxel model's resolution, the change with the voxel
    size, the energy consistency, and the change when the empty phase's
    stiffness is ten times larger.
  - The scalar properties are components or the isotropic average; a tensor
    that is not isotropic comes with the warning that the scalar discards it.
  - A phase may be `void`.
- **Evaluation `homogenize`** (elastic, thermal) of a feature's or a region's
  cell, marked homogenized, with the family's relation beside the computed
  value.
- **References:** the exact Backus average of a laminate (matched to 1e-6);
  Voigt and Reuss bounds; cubic symmetry of a cubic cell; the cubic lattice's
  modulus against its strut cross-section; isotropic wave speeds.

## Tests

- **Tests:** ElasticHomogenization (5), MultiscaleElastic (2),
  MatterServices (+1). The registry of independent references has the method.

## Regression impact and documentation

- **Docs:** RES-MECH-024, RES-MSC-019, RES-FAM-044, ARCHITECTED_MATTER.md,
  REFERENCE_RESULTS.md, status.

## Traceability

REQ-CHAT-20261128-101 -> RES-MECH-024, RES-MSC-019, RES-FAM-044 -> WORK-000105 -> evidence (pending)

## Transitions

- 2026-11-30T04:18:21.087600+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-11-30T07:45:45.985734+00:00 active -> completed by agent-dev-20261128213103-dd8d61
