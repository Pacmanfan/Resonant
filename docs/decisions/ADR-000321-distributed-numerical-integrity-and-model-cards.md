# ADR-000321: Numerical integrity and model cards of distributed physical systems

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-180 (Prompt 38 section 19 with sections 20, 21 and 23)
**Requirements:** RES-DPS-042 (`docs/requirements/distributed_physical_systems.md`)
**Builds on:** ADR-000283 (the network operator), ADR-000286 (the coordination engine), ADR-000289 (the
network ledger), ADR-000302 (the numerical integrity of physical computation), ADR-000303 (the studio)

## Context

Local models, physical coupling, communication and control interact in a distributed run. The
milestone asks that every model state its equations, assumptions, resolution, solver, coupling,
stability, convergence, fidelity and limitations, and that coupled runs be checked for time-step
compatibility, coupling stability, energy drift, the synchronization of the subsystems, propagation
delays and accumulated error. The audit of the code found the model statements spread over headers and
documents with no single place a client could read; and five gaps in the run itself: the epoch was not
checked against the ports' ringing (although its header said so), the run's energy statement left out
the ducts' wall losses, the network's per-epoch warnings were dropped, the linear solves reported no
residual or condition, and a remainder of the duration or a policy's off-grid period changed the run
without a word.

## Decision

1. **One place for model fidelity.** `coupling::distributedModelCards()` holds a card for every model the
   framework runs, served in the distributed catalogue. Every coupling and port model the catalogues offer
   as available must have one (a test enforces it).
2. **The integrity checks are an evaluation, not a second run.** `checkDistributedIntegrity` uses the
   network operator and the coordination run as they are and reports checks with the statuses and the
   record of the computing milestone (`IntegrityCheck`, ADR-000302): verified, failed, assumed,
   not applicable, not evaluated. It is the evaluation `integrity` of the service, Python and MCP (through
   the existing `evaluate_distributed` tool).
3. **The run states what its epochs do not resolve.** The engine computes the ports' decay times
   (`portDecayTimes`) and warns when the epoch is short against them; it warns of a remainder of the
   duration and of periods off the epoch grid; it keeps the network's warnings (once each), the duct
   loss, the worst epoch's energy residual and the solves' residual and condition. The run's energy
   statement books the duct loss.

## Consequences

- A run's record and statement change only where they were incomplete: the duct loss is booked, and
  warnings are added; no result of a run without ducts changes.
- The checks do not make the quasi-static run a transient simulation: they say where it is a poor
  approximation.
- No new dependency.
