# CAN-1, the Cooperative Acoustic Network

**Requirements:** `docs/requirements/distributed_physical_systems.md` RES-DPS-040, -041 (Prompt 38 stage 7,
REQ-CHAT-20261128-179) **Decision:** ADR-000319
**Code:** `src/core/coupling/DistributedCan1.{h,cpp}`; the evaluation `can1` of
`DistributedSystemService.EvaluateDistributed`; **CAN-1 study** in the studio's Analysis section
**Tests:** `tests/core/test_distributed_can1.cpp` (`Can1`), Demo U in `tests/app/test_demo_studio.cpp`
**Example:** `examples/distributed/can-1.resonant`
**Status:** current. A simulation of illustrative values: CAN-1 has not been built and nothing is measured.

## The network

Four acoustic nodes N1-N4 stand in a line in air, 1.65 m wide. Each has a loudspeaker (a volume-velocity
driver, 2e-3 m^3/s at most) and a microphone at its mouth, a piston 50 mm across on a shunted PZT-5A strip
5 cm beside it (its resonant structure, near 1 kHz, and its field-programmable region, material
`pzt-membrane`), a local policy and a radio. A target microphone T stands 2 m away in the target region;
a quiet-zone monitor Q watches a region the field should spare; a coordinator C reaches every node by
radio. The study is a reusable function of any stored system: its options name the system, the target
and unwanted sensors, the regions, the coordinator and every experiment's parameters.

## The experiments

| Experiment | What runs | What it reports |
|---|---|---|
| A. Independent operation | every cooperating driver at its maximum, phase zero | the field and its measures; the fraction of the optimum (the optimization comparison's independent outcome) |
| B. Centralized coordination | the coordination engine with the coordinator stepping the phases from the target's reports; the centralized optimization | efficiency, time to 90 %, messages, latency, control and communication energy; the field at the final commands |
| C. Decentralized cooperation | each node conjugating the target's pilot; SPSA with broadcasts; latency and message loss swept on both architectures | the same, convergence, communication overhead, sensitivity to latency and loss |
| D. Material-state cooperation | the membranes' shunts chosen per node and jointly (exhaustive over the candidates) at B's drive, for the target and for the quiet zone, against fixed open shunts | the objectives, the fields, the chain from each shunt to the strip's stiffness to the field |
| E. Fault and recovery | the most critical node (resilience analysis) shut down for four seconds under centralized coordination; its radio lost instead | detection latency, degradation, recovery, the decisions, the additional control energy |
| F. Synchronization sensitivity | clock offsets (alone, then a drift alone) with and without synchronization to the coordinator | efficiency against the coherence the offsets predict; the delay is C's latency |

Each field is measured the same way: the pressure at the target and the quiet zone, the regions' mean
square, a 25 x 25 map around the target with the spot's width at half maximum, its concentration and its
largest sidelobe, the energy injected, radiated and dissipated with the residual, and a sweep from 800 to
1200 Hz.

## The numbers, as calculated when this page was written

- A: independent operation reaches 4.8 % of the target power the nodes reach together (0.57 Pa at the
  target).
- B: the coordinator ends at 99.9 % of the optimum, 90 % after 2.8 s: 2.6 Pa at the target, **20.7 times
  the power of independent operation**.
- C: local conjugation of the pilot ends at 100 %; the searching decentralized strategy needs 3200
  broadcasts against 4 for the centralized search; latency slows the coordinator (90 % after 2.8 s at
  2 ms, later at 100 ms) and leaves conjugation unchanged.
- D: open shunts are already the best for the target at B's drive; chosen together, the membranes take the
  quiet zone's pressure from 2.4 to 1.94 Pa (chosen per node: 2.25 Pa).
- E: the node shut down is detected after 0.15 s, the efficiency falls to about 5 % and recovers to 100 %;
  losing its radio instead costs less.
- F: with clock offsets up to 200 us the unsynchronized efficiency is 5.7 %, equal to the coherence the
  offsets predict; synchronized to the coordinator, 100 %; a 20 ppm drift alone: 13.6 % unsynchronized,
  97.6 % synchronized.
- Every field's energy balances to its residual (below 1e-9 of the injected power).

## Limitations

- The network operator: free-field point apertures with multiple scattering; no room, walls, floor or
  directivity; a coordination epoch is a steady state.
- The membranes are lumped pistons on shunted 31-mode strips and scatter as points: their effect on the
  focus is small, on the quiet zone larger.
- Clocks, channels, faults and sensors are the coordination engine's models; latency and loss are applied
  to every channel at once.
- Nothing is measured; CAN-1 has not been built. The laboratory's synthetic campaign
  (`EXPERIMENTAL_VALIDATION.md`) verifies the measurement method, not the network.
