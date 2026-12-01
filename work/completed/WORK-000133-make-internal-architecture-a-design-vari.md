# WORK-000133: Make internal architecture a design variable of the optimizer, manufacturing-aware

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-7-5-manufacturing-aware-optimi-req-chat-20261128-105.md
**Requirements:** RES-FAM-050
**Decision:** ADR-000243
**Evidence:** VER-000153
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261130T190026-4032533

## Scope

Make internal architecture a design variable of the optimizer, manufacturing-aware

## Implementation

- **Variables** (coupling/MatterAdapter): a feature's dimensions; the solid
  fraction of a feature of a family (sets its strut or wall through the
  family's geometry); the family among stated choices; the fraction of one of
  a region's two constituents.
- **Cell quantities:** the solid fraction, the effective density, engineering
  constants and conductivities of the homogenized cell.
  - Voxels cut by a strut or a wall are partly filled (32 levels, a
    low-discrepancy point set per voxel), so that a property follows a
    dimension continuously. With whole voxels it changed in steps of one voxel
    and the search stalled.
  - An evaluation warns when the voxel model does not resolve the feature:
    its values rank designs and are not converged.
- **Manufacturing** quantities come from the manufacturability report of the
  internal geometry and the layers together; the questions not assessed are
  counted, and a design with any is not feasible.
- **Derivation:** a phase may be a partly filled voxel ({material, fraction});
  the conduction derivations refuse such phases.
- **Robust:** featureTolerances gives a strut or wall as an uncertain
  parameter from the process's dimensional tolerance or repeatability; a
  process that states neither gives none.
- A configuration with cells needs no stack.
- **Reference:** the lightest cubic cell of a target stiffness found by the
  optimizer agrees with a bisection on the same model within 5 %.

## Tests

- **Tests:** MatterCellDesign (4); MatterOptimization unchanged.
- **Batch (ADR-000277):** 104, 105 and 106 were applied together; the heavy groups (core, gui, gui-demos, layering) ran once for the three in run 20261130T120300-336180 and passed there (that run failed only at audits/drift, on a duplicate request id on master since fixed). The linked run reuses them as cached and runs the audits.

## Regression impact and documentation

- **Docs:** RES-FAM-050, ARCHITECTED_MATTER.md, status.

## Traceability

REQ-CHAT-20261128-105 -> RES-FAM-050 -> WORK-000133 -> evidence (pending)

## Transitions

- 2026-11-30T07:47:08.897661+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-12-01T00:01:20.411058+00:00 active -> completed by agent-dev-20261128213103-dd8d61
