# ADR-000281: Distributed physical systems: a description module with physical couplings and information channels kept apart

**Status:** ACCEPTED
**Date:** 2026-11-30
**Request:** REQ-CHAT-20261128-173 (Prompt 38, stage 1 of 8)
**Requirements:** RES-DPS-001..007 (`docs/requirements/distributed_physical_systems.md`)
**Architecture:** `docs/architecture/DISTRIBUTED_ARCHITECTURE.md`

## Context

Prompt 38 asks for collections of spatially separated physical nodes. Each node has its own
sensors, actuators, programmable regions and local controller. The nodes cooperate through
physical waves and through messages. The prompt insists on several things:

- physical coupling is not information exchange;
- a network transfer must be built from physics, not from gains;
- a node must not know more than its sensors and channels tell it;
- no infrastructure may be duplicated.

The audit (RES-DPS-001) found the building blocks:

- free-field and duct acoustics, and FDTD;
- coupled oscillators;
- estimators, sensor and actuator models;
- encodings and readout;
- accounting, optimization, the laboratory;
- programmable structures and field-programmable regions.

It also found three gaps: no type for separated nodes, no type for message channels, and no
place in the project for either.

## Decision

1. **A description module, `src/core/distributed`, under the physics-free layering rule.** It
   holds no physics. The coupling models' physics is computed from stage 2 on in `coupling/`,
   by the existing solvers. What a node is made of is referenced by kind and id (scene
   object, programmable structure or component, fpcm region or material, matter
   architecture, computing device), never copied. `unresolvedReferences` checks the
   references against the project.
2. **Two relations, two types.**
   - A `PhysicalCoupling` joins two node interfaces through a mechanism and a model.
   - An `InformationChannel` joins controllers through message ports and carries named
     message kinds.
   - A digital channel cannot name a coupling. A wave-mediated channel must name the
     couplings its signal travels through, of a matching mechanism, joining its ends.
   - The relation of two nodes is one of four cases, computed from the two lists: independent,
     physical only, information only, both.
3. **A catalogue of coupling models instead of free transfer values.** Every model states the
   existing code that computes it, its domain, fidelity and limits, and whether a solver
   exists (*available*) or not (*interface*). A coupling carries exactly its model's
   parameters, in units of their dimension. A gain is not a parameter of any model.
4. **State values carry their origin** (simulated, measured, estimated). Local control
   declares sensors and actuators at the node's own interfaces. A policy may name only those
   sensors and actuators, and messages only when the node has a port.
5. **Objectives are measured by a catalogue of metrics with units**, never by an abstract
   score.
6. **Persistence** in the project extension `distributed` (schema 1). Storing refuses an
   invalid workspace.
7. **Reused primitives.** `computing::Quantity`, `Identity` and `Provenance` are shared rather
   than redefined. Moving them to `foundation` is left to their owner.

## Consequences

- Later stages add behaviour without changing what a node, a coupling or a channel is:
  - the network operator from the available acoustic models (stage 2);
  - local estimation and control, messages and clocks (stage 3);
  - cooperative material states (stage 4);
  - faults, optimization and accounting (stage 5);
  - the studio (stage 6);
  - CAN-1 and Demo U (stage 7).
- Stage 1 delivers a description with validation. No solver, editor, service or simulation
  reads it yet; `IMPLEMENTATION_STATUS.md` says so.
- Elastic, thermal, electrical and near-field couplings between nodes are declared in the
  catalogue as *interface*. A system may describe them, but no result will be computed for
  them until a solver exists.
