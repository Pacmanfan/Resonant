# WORK-000166: Record the atomistic-to-continuum bridge as a workflow ending in a derived revision

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-x-atomistic-and-multiscal-req-chat-20261128-107.md
**Requirements:** RES-MSC-020
**Decision:** ADR-000243
**Evidence:** VER-000185
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261202T124309-168504

## Scope

Record the atomistic-to-continuum bridge as a workflow ending in a derived revision

## Implementation

- **Workflow** (coupling/AtomisticBridge): define, execute, validate, extract,
  uncertainty, units. Validation repeats the calculation at a second strain
  amplitude and checks stability and symmetry; it states the scope (0 K,
  perfect crystal, Cauchy relation).
- **Nothing invented:** an engine that is not available stops at step 2 with
  what is missing; there are then no properties and no transfer.
- **Revision:** bridgeTransferPlan assigns the properties as computed fields
  of a region with a transfer record of kind atomistic. It is accepted by
  deriving a revision; the source stays. The transfer status reports such a
  record as not re-derivable here.
- **Service:** the `atomistic-bridge` evaluation, from a representation at
  the atomistic scale.
- **Finding:** the in-house lattice's C12 of argon changes by 14 % at a strain
  amplitude of 1e-3; the workflow refuses it. The default second amplitude is
  twice the first.

## Tests

- **Tests:** AtomisticBridge (3).

## Regression impact and documentation

- **Docs:** RES-MSC-020, ATOMISTIC_INTEGRATION.md, status.

## Traceability

REQ-CHAT-20261128-107 -> RES-MSC-020 -> WORK-000166 -> evidence (pending)

## Transitions

- 2026-12-01T00:02:49.616324+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-12-02T17:55:25.306748+00:00 active -> completed by agent-dev-20261128213103-dd8d61
