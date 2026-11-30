# WORK-000099: Add the through-thickness response of non-ideal interfaces: stiffness, jumps, energy, damping, contact

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-vi-interfaces-and-interph-req-chat-20261128-099.md
**Requirements:** RES-MECH-023, RES-FAM-042
**Decision:** ADR-000243
**Evidence:** VER-000095
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261129T211439-1295525

## Scope

Add the through-thickness response of non-ideal interfaces: stiffness, jumps, energy, damping, contact

## Implementation

- **mechanics/InterfaceResponse:** layers and interfaces in series under a
  uniform normal and shear stress.
  - Interface kinds: perfect, finite stiffness, sliding, Coulomb contact; an
    optional loss factor (interfacial damping) and strengths.
  - Results: the series stiffness as it is and with every interface perfect;
    per interface the displacement jump, stored energy, energy dissipated per
    cycle and energy share; the loss factor from the complex series
    compliance, with the strain-energy form beside it; contact states (open,
    sticking, slipping, sliding); the initiation index.
  - A spring in series with a Coulomb slider dissipates 4 tau_c (X - tau_c/k)
    per cycle beyond its sticking amplitude.
- **Analysis `interface-response`** of a stack (coupling/MatterAnalyses), with
  its capability declaration and metrics.
  - It says, in words, when the interfaces are not perfect bonds.
  - Each interface parameter is listed with its provenance and uncertainty;
    the interfaces' stiffness uncertainty is carried to the stack's.
  - A cohesive zone is bonded with its initiation index: nothing evolves.
- **Interfacial damping** is an interface model kind of its own. It
  accompanies a finite-stiffness model and never governs alone. An analysis
  that does not represent it says so (a warning in the stack check).
- **References:** the complex series stiffness computed in the test; a
  frictional hysteresis loop integrated step by step; hand sums. The registry
  of independent references has the new analysis.

## Tests

- **Tests:** InterfaceResponse (6), MatterInterfaceResponse (2).

## Regression impact and documentation

- **Docs:** RES-MECH-023, RES-FAM-042, ARCHITECTED_MATTER.md,
  REFERENCE_RESULTS.md, status.

## Traceability

REQ-CHAT-20261128-099 -> RES-MECH-023, RES-FAM-042 -> WORK-000099 -> evidence (pending)

## Transitions

- 2026-11-30T01:13:12.716741+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-11-30T02:42:08.541664+00:00 active -> completed by agent-dev-20261128213103-dd8d61
