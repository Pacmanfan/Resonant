# WORK-000101: Add explicit microstructure: what a voxel model resolves, and its local fields

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-1-explicit-microstructure-al-req-chat-20261128-100.md
**Requirements:** RES-MSC-018, RES-FAM-043
**Decision:** ADR-000243
**Evidence:** VER-000100
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261129T224819-2251459

## Scope

Add explicit microstructure: what a voxel model resolves, and its local fields

## Implementation

- **multiscale/Resolution:** of a voxel RVE, the resolved dimensions, the
  voxel size, each phase's thickness (the mean of the shortest chord through
  each of its voxels) in metres and in voxels, its under-resolved share, and
  the interfaces between phases with their area.
  - A phase is resolved when it is at least a stated number of voxels thick
    (four by default). A model with a thinner phase is reported
    under-resolved, with the phase; it is never called resolved.
  - Every report lists what a voxel model cannot show.
- **Local fields** (multiscale/PotentialHomogenization): per voxel, the mean
  gradient and the flux of a periodic cell under a macroscopic gradient, with
  the largest flux and where it is.
- **Evaluation `microstructure`** (coupling/MatterMicrostructure): the voxel
  model of a feature's family cell or of a region's RVE, its resolution, the
  feature's smallest stated dimension in voxels, and on request the local
  conduction fields per phase. Marked resolved fidelity.
  - An under-resolved model's fields carry that warning.
  - An empty phase has no conductivity: the solve is refused until one is
    stated.
- **References:** the series and parallel fields of a laminate (exact); the
  uniform field inside a sphere (Maxwell), approached from above as the voxels
  shrink (14 % with 6 voxels across, 4 % with 18).

## Tests

- **Tests:** MicrostructureResolution (4), MatterServices (+1).

## Regression impact and documentation

- **Docs:** RES-MSC-018, RES-FAM-043, ARCHITECTED_MATTER.md, status.

## Traceability

REQ-CHAT-20261128-100 -> RES-MSC-018, RES-FAM-043 -> WORK-000101 -> evidence (pending)

## Transitions

- 2026-11-30T02:42:40.744377+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-11-30T04:17:50.728638+00:00 active -> completed by agent-dev-20261128213103-dd8d61
