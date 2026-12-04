# ADR-000319: Distributed systems in the laboratory, CAN-1 as a composed study, and Demo U

**Status:** ACCEPTED
**Date:** 2026-12-04
**Request:** REQ-CHAT-20261128-179 (Prompt 38 stage 7: sections 15, 16 and 17)
**Requirements:** RES-DPS-038..041 (`docs/requirements/distributed_physical_systems.md`)
**Builds on:** ADR-000227 (the laboratory), ADR-000281 (distributed physical systems), ADR-000303 (the studio), ADR-000316 (field-responsive materials in the laboratory)

## Context

Stage 7 asks that distributed systems be testable against measurements of several nodes (association,
timestamps, synchronization offsets, node and network comparisons, calibration, channels, coupling
accuracy, reports), a substantial reference application CAN-1 with six experiments and quantitative
outcomes, and Demo U on it. The audit found no laboratory integration of distributed systems, no CAN-1 and
no Demo U, but every physical and coordination model CAN-1 needs (the network operator, the coordination
engine with clocks, channels and faults, the optimization comparison, the material chain, the resilience
analysis, the energy statement) and the laboratory's import, calibration and validation.

## Decision

1. **Measurements of nodes stay separate; alignment is a record.** Node records keep their node, source
   and own clock; clock offsets are estimated from a shared acoustic event with their uncertainty and
   method, and applied only where an analysis is asked to use them. No synchronized dataset is formed.
2. **Node-specific calibration through one laboratory model.** `distributed.node-transfer` predicts a
   node's transfer with the network operator; its parameters are the ports' parameters, the nodes'
   positions and the sound speed. Applied, a calibration creates a new revision of the system beside the
   original, as other domains do.
3. **The studio's laboratory analyses are evaluations, not a second laboratory.** Association, alignment,
   node and field comparisons, channel evaluation, reports and synthetic campaigns are operations of
   `EvaluateDistributed`; files still enter through the laboratory's import.
4. **CAN-1 composes existing models.** It changes only copies of a stored system (architecture, policies,
   channels, clocks, faults) and measures every field the same way; it adds no physics. An experiment the
   models cannot carry is marked deferred.
5. **Demo U drives the studio.** The Demo Studio's `run` `distributed.evaluate` and `show` `panel:
   distributed` (section, node, dataset) call the studio's own evaluations through the service.

## Consequences

- The laboratory has one more model (24) and one more link kind; distributed systems gain calibrated
  revisions.
- CAN-1 is reproducible from the example and its options; its claims are those of its runs. The
  repository holds no measurement of a distributed system, so nothing is experimentally validated.
- The MCP tool rows of the distributed service (RES-DPS-037) remain open while their file is held.
