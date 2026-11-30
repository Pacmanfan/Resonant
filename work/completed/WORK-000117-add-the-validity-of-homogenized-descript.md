# WORK-000117: Add the validity of homogenized descriptions and the multiscale transfer from cell to component and back

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-4-scale-separation-every-hom-req-chat-20261128-102.md
**Requirements:** RES-FAM-045, RES-FAM-046
**Decision:** ADR-000243
**Evidence:** VER-000122
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261130T024505-639706

## Scope

Add the validity of homogenized descriptions and the multiscale transfer from cell to component and back

## Implementation

- **matter/ScaleSeparation:** the criteria of scale separation, each with its
  ratio, the thresholds it was held against and a status.
  - wavelength over cell size; cells across the component; excitation over
    the cell's first resonance; grading length over cell size; contrast;
    anisotropy; periodicity.
  - A criterion whose input is not known is not assessed, and the validity is
    then not established.
  - Near a resonance of the cell, or when the wave resolves the cell, local
    homogenization is reported invalid, with the reason.
- **Evaluation `scale-separation`:** the cell size and periodicity from the
  feature, the component size from the host region's extent; each input
  states where it came from.
- **Evaluation `finite-cells`:** the apparent conductivity of N x N x N cells
  under the uniform-gradient and uniform-flux conditions beside the periodic
  value. The gap closes as the count grows.
- **The transfer** (evaluations `transfer`, `transfers`): a feature's or a
  region's cell is homogenized, its validity assessed, and the result written
  as computed material fields of a region (provenance homogenized) with a
  transfer record.
  - The plan changes nothing. It is accepted by deriving a revision.
  - The record keeps the mapping: source, method, the key of the detailed
    model, region, fields, validity and reliability.
  - A changed detailed model makes the transfer stale.
  - An invalid homogenization is not transferred unless accepted explicitly.
- **Reference:** the full path on the thermal barrier. The transferred k_zz
  of a porous top coat changes the three-dimensional conduction through the
  wall by h (1/k_zz - 1/k_dense), as the series sum says, and the cell's mean
  flux under the gradient found there is the wall's heat flux.

## Tests

- **Tests:** ScaleSeparation (4), MatterTransfer (3), MatterServices (+1).

## Regression impact and documentation

- **Docs:** RES-FAM-045, -046, ARCHITECTED_MATTER.md, status.

## Traceability

REQ-CHAT-20261128-102 -> RES-FAM-045, RES-FAM-046 -> WORK-000117 -> evidence (pending)

## Transitions

- 2026-11-30T06:25:03.617360+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-11-30T07:46:05.663232+00:00 active -> completed by agent-dev-20261128213103-dd8d61
