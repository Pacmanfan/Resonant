# ADR-000289: Resilience, distributed optimization and network energy are recalculated on the network operator

**Status:** ACCEPTED
**Date:** 2026-12-02
**Request:** REQ-CHAT-20261128-177 (Prompt 38, stage 5 of 8)
**Requirements:** RES-DPS-026..031 (`docs/requirements/distributed_physical_systems.md`)
**Builds on:** ADR-000283 (the network operator), ADR-000286 (sensing, messages, clocks and
coordination), ADR-000288 (material ports), the accounting framework (`src/core/accounting`), the
optimization framework (`src/core/optimization`)
**Method:** `docs/physics/DISTRIBUTED_RESILIENCE.md`

## Context

Stage 5 asks for three things:

- **Faults and resilience:** fault models of sensors, actuators, nodes, channels, information,
  materials, authority, controllers and couplings; detection, isolation, health, fallback,
  reconfiguration and recovery; and answers to "can the objective still be achieved, which
  nodes are critical, what is lost, can the others compensate, at what control energy, is
  the recovery stable". Removing a node from a graph is not fault tolerance.
- **Distributed optimization and emergence:** centralized, distributed and independent
  optimization compared by quality, convergence, time, communication, control energy and
  sensitivity; emergence defined, never used as marketing.
- **Network-level energy accounting:** physical, control and recovered energy, no
  double-counting of transfers between nodes, an explicit boundary, and no "more efficient"
  for a result bought with more control energy.

The existing pieces are the stage-3 coordination engine, the network operator, the accounting
ledger with its validation (`accounting::Ledger`) and the optimization engine
(`optimization::runOptimization`).

## Decision

1. **Faults are models inside a coordination run** (`CoordinationOptions::faults`), each over a
   time interval: sensor failure, actuator failure, node shutdown (with restart), communication
   loss, delayed information, stale measurements, reduced authority, controller instability
   (a synchronization gain past its bound), coupling degradation (the coupling is gone from the
   physics) and material failure (the shunt sticks open). An unknown fault is refused.
2. **Detection and recovery are what the nodes can see.** A central controller (phase
   stepping or supervision) detects a silent node from its missing health reports
   (`silenceFactor` periods); from there a node failure and a link failure look the same. It
   isolates the node, then either steps the remaining nodes again (reconfiguration) or
   commands the node to its fallback, and reintegrates it when it is heard again. When the
   objective degrades, the supervisor switches a node that reports a failed sensor to its
   fallback. Every detection carries its latency
   after the injected fault. Decentralized nodes do not supervise each other.
3. **Criticality is recalculated** (`coupling::analyzeResilience`). A failed driven node is
   silent and its aperture stays in the field as a rigid body; the network operator is solved
   again. The others' compensation is bounded by their declared authority. The
   synchronization graph is analysed without the node. The report says it is simulated fault
   tolerance under the stated models, not verified physical reliability.
4. **The network ledger is an `accounting::Ledger`** (`coupling::networkLedger`). Nodes, the
   medium and the far field are entities; a transfer between two nodes is one exchange;
   devices, dampers, couplings and shunt circuits are sinks; coordination (sensing, messaging,
   computing) is its own supply and sink, outside the physical balance.
   `coupling::energyStatement` reports gross useful energy, control overhead, net useful
   energy, losses, radiation beyond the boundary, transfers between nodes (counted once), the
   stored change, the residual and an efficiency whose denominator includes the control
   overhead. `runEnergyStatement` does the same over a run, in joules.
5. **Optimization is compared, not presumed** (`coupling::compareOptimization`) on cooperative
   focusing, whose optimum sum A_i |H_i| is known in closed form:
   - independent nodes keep their phases (no information to choose another);
   - centralized uses the existing optimization engine through the `DistributedEvaluator`
     adapter, from the model;
   - decentralized is simultaneous perturbation (SPSA) from the target's two broadcast
     measurements per iteration, without the model.
   Each is measured by quality against the optimum, convergence, evaluations, messages, time,
   control power, the spread over starts, the loss under clock offsets and a node failing
   half-way. A weighted trade-off against an unwanted exposure gives the Pareto points.
6. **Emergence is assessed against isolated nodes** (`coupling::assessEmergence`). A claim must
   state its local rules, physical coupling, communication assumptions, initial conditions and
   a reproducible test; without them it is not assessed. The collective result is compared with
   the prediction from isolated nodes (`isolatedFocusPrediction`: the incoherent sum).

## Consequences

- Fault tolerance is computed under the stated models; physical reliability is not verified.
- Hierarchical optimization, objective decomposition, robust optimization (as opposed to the
  robustness figures) and reconfiguration planning are not implemented. The adapter is not
  registered in the Optimization Studio; stage 6 brings the studio.
- Recovery stability is established only for the linear loops of ADR-000286 (a controller
  pushed past its bound diverges as the loop analysis says); elsewhere it is not established.
- The ledger is quasi-static: a steady state stores nothing on average, and a run is summed
  epoch by epoch.
