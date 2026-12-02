# WORK-000190: Distributed physical systems: faults, resilience, distributed optimization and network energy (Prompt 38 stage 5)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-9-fault-tolerance-resilience-a-req-chat-20261128-177.md
**Requirements:** RES-DPS-026, RES-DPS-027, RES-DPS-028, RES-DPS-029, RES-DPS-030, RES-DPS-031
**Decision:** ADR-000289
**Evidence:** VER-000188
**Test-Suites:** core, audits
**Test-Run:** 20261202T125827-285752

## Scope

Stage 5 of 8 of Prompt 38 (REQ-CHAT-20261128-177): faults and their detection, isolation and
recovery; criticality and compensation recalculated on the network; distributed optimization
compared with centralized and independent choices; emergence assessed, not claimed; and the
network-level energy ledger.

The third of a batch of three (175, 176, 177) applied together and covered by one full t2 (ADR-000277);
this request's own run reuses the heavy groups of that run. The fault models and their detection
and recovery are part of the coordination engine (`DistributedCoordination.*`), committed with
REQ-CHAT-20261128-175; this request commits the analyses built on it.

## Implementation

- `src/core/coupling/DistributedResilience.{h,cpp}` (new): `analyzeResilience` (the failed node
  recalculated as a rigid aperture, the optimum with and without it, compensation within the
  others' authority and its additional control power, the synchronization graph's connectivity);
  `networkLedger` (an `accounting::Ledger`: nodes, medium, far field, supplies, sinks, shunt
  circuits; transfers between nodes once; coordination as its own supply and sink),
  `energyStatement` and `runEnergyStatement`.
- `src/core/coupling/DistributedOptimization.{h,cpp}` (new): the `DistributedEvaluator` adapter of
  the optimization framework; `compareOptimization` (independent, centralized through
  `optimization::runOptimization`, decentralized SPSA from broadcasts) against the closed-form
  optimum with convergence, messages, time, control power, starts, clock uncertainty, a node failing
  half-way and the Pareto points; `assessEmergence` and `isolatedFocusPrediction`.
- Requirements RES-DPS-026..031, ADR-000289, `docs/physics/DISTRIBUTED_RESILIENCE.md`, rows in
  `requirements.txt`, `decisions.txt`, `DECISIONS.md`, `docs/README.md`, `IMPLEMENTATION_STATUS.md`.

## Tests

- `tests/core/test_distributed_resilience.cpp` (new, 6 cases), each against an independent value:
  the optimum sum A_i |H_i| with and without each node, the critical node and a hub splitting the
  synchronization graph; a shutdown detected after three missed health periods, the focus of three
  while it is down and of four after its recovery; each fault's effect on the field against the
  closed-form sums, the channel statistics and the unstable gain against its root locus; the
  ledger's balance by the accounting framework, the duct's power booked once and the efficiency with
  control overhead; the optimization outcomes against the closed-form optimum (centralized above
  99 %, decentralized above 90 % with more messages); the coherent and incoherent sums of the
  emergence assessment.
- t2 run 20261202T125827-285752 (this request, the batch's final run after merging master 5d127f7): PASS
  with FLAKY cases listed - core/unit 1682 cases (all 40 distributed cases of stages 1-5 PASS), app/gui
  206, gui-demos 14, the audits and layering PASS. Four cases of other modules timed out or failed at
  load ~50-60 with 14 GB in swap and passed when re-run alone (SurfaceRadiation, StructurePropagation,
  DemoStudioTest, ElectricBellDemo).

## Regression impact and documentation

- **Impact.** New files in coupling; nothing outside the distributed module reads them.
- **Documentation.** The requirement section, ADR-000289, the physics document, the indexes and the
  status rows.
- **Limitations stated.** Simulated fault tolerance, not verified reliability; detection by a central
  controller only; recovery stability only for the linear loops; focusing as the optimized and
  assessed objective; no hierarchical optimization, decomposition, robust optimization or
  reconfiguration planning; the adapter is not in the Optimization Studio; the ledger is
  quasi-static and regenerative actuation is not modelled.

## Traceability

REQ-CHAT-20261128-177 -> RES-DPS-026, RES-DPS-027, RES-DPS-028, RES-DPS-029, RES-DPS-030, RES-DPS-031 -> WORK-000190 -> evidence (pending)

## Transitions

- 2026-12-02T17:27:06.628020+00:00 created in active by agent-dev-20261129232431-8704f6
- 2026-12-02T18:36:58.979496+00:00 active -> completed by agent-dev-20261129232431-8704f6
