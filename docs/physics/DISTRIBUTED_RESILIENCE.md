# Faults, resilience, distributed optimization and network energy

Prompt 38, stage 5 (REQ-CHAT-20261128-177; requirements RES-DPS-026..031 in
`docs/requirements/distributed_physical_systems.md`; decision ADR-000289). Code:

- `src/core/coupling/DistributedCoordination.{h,cpp}` (faults, detection and recovery in a run);
- `src/core/coupling/DistributedResilience.{h,cpp}` (criticality and the network ledger);
- `src/core/coupling/DistributedOptimization.{h,cpp}` (optimization and emergence).

Tests: `tests/core/test_distributed_resilience.cpp`.

Everything here is computed with the network operator (`docs/physics/DISTRIBUTED_NETWORK.md`)
and the coordination engine (`docs/physics/DISTRIBUTED_CONTROL.md`). It is a simulation of
fault tolerance under the stated models, not verified physical reliability.

## Faults

A fault is active over [time, until) in a coordination run (`CoordinationOptions::faults`):

| Fault | Target | What the models do |
|---|---|---|
| `sensor-failure` | node | its sensor gives no reading |
| `actuator-failure` | node | its actuator gives nothing, whatever the command |
| `node-shutdown` | node | silent, deaf and idle; it restarts at `until` |
| `communication-loss` | channel | every message on it is lost |
| `delayed-information` | channel | every message on it arrives `value` s late |
| `stale-measurements` | channel | the same, labelled: the receiver's age check flags the messages |
| `reduced-authority` | node | its actuator's maximum times `value` |
| `controller-instability` | node | its synchronization gain becomes `value` |
| `coupling-degradation` | coupling | the coupling is gone from the physics (a screen); the network is solved again |
| `material-failure` | port | its shunt sticks open (stage 4) |

An unknown fault is refused. The run's fault log records when each begins and ends.

## Detection, isolation and recovery

The nodes see a fault only through what reaches them:

- a central controller (phase stepping or supervision) hears every node's health reports. A
  node silent for `silenceFactor` of its periods is declared failed and isolated. From the
  centre a node failure and a link failure cannot be told apart, and the diagnosis says so;
- phase stepping then **reconfigures**: it steps the remaining nodes again. Supervision
  commands the silent node to its fallback;
- a node heard again is **reintegrated** (recovery);
- when the objective degrades, the supervisor switches a node that reports a failed sensor to
  its fallback;
- every detection carries its latency after the injected fault.

Decentralized nodes do not supervise each other. In the test a node shut down from 4 s to
12 s is detected about 0.25 s after it fails (three missed 50 ms health periods and the next
law run), the three others are stepped to the focus of three, and after its restart the four
focus again (final efficiency above 95 %).

A controller pushed past its stability bound diverges as the loop analysis of ADR-000286
says (a reference synchronization gain of 2.5 with no delay). Recovery stability beyond those
linear loops is not established.

## Criticality and compensation

`coupling::analyzeResilience` asks, for every driven node, whether the objective survives its
failure. The network runs at a fraction of each actuator's declared maximum; the rest is the
reserve.

1. The failed node is **recalculated, not removed**: its actuator gives nothing, its aperture
   stays in the field as a rigid body, and a failed resonator's device is gone. The network
   operator is solved again.
2. The optimum of phase-aligned focusing at the target is sum A_i |H_i| with and without the
   node. The loss is 1 - (without / with)^2 of the intensity.
3. The others can compensate if the factor with / without times the operating fraction stays
   within their authority. If not, the node is **critical**.
4. The compensated network is solved again: its injected power against the nominal one is the
   additional control power. It can be negative: the failed node's own share is saved.
5. The synchronization graph without the node is checked for connectivity (its algebraic
   connectivity). A hub whose loss splits it leaves the clocks without agreement.

For rigid velocity sources, which do not scatter, the optimum without a node is the sum of the
others, which the test checks in closed form.

## The network ledger

`coupling::networkLedger` books a solved network in the accounting framework
(`accounting::Ledger`, rates in W):

| Entity | Kind |
|---|---|
| each node | body |
| the medium | field |
| the far field, beyond the modelled boundary | environment |
| each actuator's supply | source |
| each device's or damper's heat; each coupling's loss | sink |
| each shunt's circuit | sink (electrical) |
| coordination: supply and use | source and sink, outside the physical balance |

A transfer between two nodes (a duct, a spring) is one exchange from one to the other, so it
is counted once. Free-field interactions pass through the medium. The ledger validates with
the framework's own checks.

`coupling::energyStatement` reports:

| Quantity | Definition |
|---|---|
| entering | the actuators' work on the network |
| gross useful | absorbed or harvested at the ports declared useful |
| control overhead | communication and coordination power inside the boundary |
| net useful | gross useful - control overhead |
| losses | devices, dampers, couplings and the shunts that are not useful |
| radiated out | beyond the modelled boundary |
| transferred between nodes | the sum of the exchanges between nodes, once |
| stored change | zero: a steady state stores nothing on average |
| residual | entering - useful - losses - radiated - stored |
| efficiency | gross useful / (entering + control overhead) |

The boundary is stated with every statement. A configuration that delivers the same useful
power while spending ten times the entering power on coordination has a tenth of the
efficiency and a negative net useful power: it is not called more efficient.
`coupling::runEnergyStatement` does the same over a coordination run in joules, epoch by epoch
(quasi-static).

Recovered energy is the shunts' power when their ports are declared useful (harvesting).
Regenerative actuation is not modelled.

## Distributed optimization

`coupling::compareOptimization` compares three ways to choose the phases of the driven nodes
for cooperative focusing at a target. The optimum sum A_i |H_i| is known in closed form, and
every result is reported as a fraction of it.

| Method | What it knows | How |
|---|---|---|
| independent | nothing about the others | every node keeps its phase |
| centralized | the model of the system as described | the existing optimization engine through the `DistributedEvaluator` adapter (Nelder-Mead by default), then one command per node |
| decentralized | the target's two broadcast measurements per iteration | simultaneous perturbation (SPSA): every node perturbs its own phase by a random sign and updates it from the correlation of its sign with the change |

Each is measured by: the fraction of the optimum; the iteration reaching 95 % of its final
value (convergence); evaluations or measurements; messages; time; the injected control power;
the results from several random starts and their spread; the mean fraction under random clock
offsets (one-way phase error omega delta); and, for the decentralized method, a node failing
half-way with what the others could still reach. A weighted objective with an unwanted
exposure at a protected output gives the Pareto points of the trade-off.

A decentralized result below 90 % of the optimum says so. A distributed optimizer is not
assumed to win: in the test the centralized one reaches more than 99 % from the model, and
the decentralized one more than 90 % from broadcasts only, with more messages.

Not implemented: hierarchical optimization, decomposition of the objective across nodes,
robust optimization (only the robustness figures above), reconfiguration planning. The
adapter is used by this comparison and is not registered in the Optimization Studio.

## Emergence

The request's definition is used, and only it: a collective result is emergent when it cannot
be understood from the isolated nodes' behaviour. `coupling::assessEmergence` takes a claim
with:

- its local rules, physical coupling, communication assumptions and initial conditions;
- the reproducible test (suite, case, seed);
- the collective result and the prediction from isolated nodes.

A claim without its test or rules is not assessed. Otherwise it is emergent when the ratio
departs from 1 by more than the threshold (10 % by default).

For focusing, `isolatedFocusPrediction` is the incoherent sum of each node's field alone at
the target. Phase-aligned focusing exceeds it because the fields interfere. That is the linear
superposition of the network operator, called emergent here only in the request's sense: one
node alone is not, and the test checks that too.

## Verification

`tests/core/test_distributed_resilience.cpp` (`DistributedResilience`):

| Case | Independent value |
|---|---|
| `AFailedNodeIsRecalculatedAndItsLossAndCompensationAreTheClosedForms` | the optimum sum A_i \|H_i\| with and without each node; the critical node; a hub splitting the synchronization graph |
| `AShutdownIsDetectedIsolatedReconfiguredAroundAndRecovered` | the detection latency from the health period; the focus of three while down; the focus of four after recovery |
| `FaultsChangeTheRunAsTheirModelsSay` | the field as the others' sum after an actuator failure or a degraded coupling; reduced authority scaling one term; channel statistics; the unstable gain against its root locus |
| `TheNetworkLedgerBooksEveryTransferOnceAndBalances` | the accounting framework's balance; the duct's power booked once; efficiency with control overhead |
| `CentralizedDecentralizedAndIndependentOptimizationAreCompared` | the closed-form optimum; the independent fraction \|sum A H\|^2 / (sum A \|H\|)^2 |
| `EmergenceIsAssessedAgainstIsolatedNodesNotClaimed` | the coherent and incoherent sums by hand |
