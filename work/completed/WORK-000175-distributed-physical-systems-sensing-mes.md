# WORK-000175: Distributed physical systems: sensing, messages, clocks and coordination (Prompt 38 stage 3)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-4-distributed-sensing-and-loca-req-chat-20261128-175.md
**Requirements:** RES-DPS-014, RES-DPS-015, RES-DPS-016, RES-DPS-017, RES-DPS-018, RES-DPS-019, RES-DPS-020
**Decision:** ADR-000286
**Evidence:** VER-000175
**Test-Suites:** core, audits
**Test-Run:** 20261202T114533-3781997

## Scope

Stage 3 of 8 of Prompt 38 (REQ-CHAT-20261128-175): what a node measures, what it is told, by whose
clock, and how a network decides - executed on the stage-2 network operator. True, measured and
estimated values are never mixed; the information a node acts on reaches it through modelled
channels; every coordination architecture is an execution model, not a label.

Landed as the first of a batch of three (175, 176, 177) that were applied together and covered by one
full t2 (Cody's approval under ADR-000277). The shared core files (`DistributedSystem.*`,
`DistributedCoordination.*`, `DistributedMessaging.*`, `test_distributed_architecture.cpp`,
`test_distributed_network.cpp`) carry the changes of all three stages and are committed with this
request; 176 and 177 commit their own files.

## Implementation

- `src/core/distributed/DistributedSystem.{h,cpp}`: sensor characteristics, clock models, executable
  policy fields (control law, objective, estimates, sends, constraints, calibration, envelope), the
  coordination block (architecture, central node, groups, target), wave signalling and energy per bit
  of channels, the coordination laws catalogue; validation of each (a law of the wrong policy kind,
  a learned policy without data, a sensor-less conjugation are refused). Stages 4 and 5 add the
  material port fields and the fault and optimization fields in the same files.
- `src/core/coupling/DistributedSensing.{h,cpp}` (new): phasor sensors read against the node's clock
  with bias, drift, noise, latency, range, dropouts and failures; estimators from `control/`.
- `src/core/coupling/DistributedMessaging.{h,cpp}` (new): one message protocol (kinds, sequence,
  expiry, acknowledgment, retransmission) over digital channels (latency + bits / bandwidth, loss,
  energy per bit) and wave-mediated channels (M-ary FSK on the network operator's transfer, Es / N0
  and the error probability); statistics per channel.
- `src/core/coupling/DistributedCoordination.{h,cpp}` (new): the run engine - quasi-static epochs on
  the operator, actuators with response lags, sensors, estimators, messages, clocks with their
  synchronization (reference, consensus), the four architectures, the laws hold, report, pilot, phase
  conjugation, phase stepping, model phase and supervise; the record (true and reported target,
  optimum, efficiencies over the epochs without a pilot, node traces, channel statistics, message
  flow, energies, decisions); the stability of the correction loop and of consensus.
- Requirements RES-DPS-014..020, ADR-000286, `docs/physics/DISTRIBUTED_CONTROL.md`, rows in
  `requirements.txt`, `decisions.txt`, `DECISIONS.md`, `docs/README.md` (a stale duplicate line of
  this module removed), `IMPLEMENTATION_STATUS.md`.

## Tests

- `tests/core/test_distributed_control.cpp` (new, 11 cases), each against an independent value: a
  sensor read through its clock and characteristics by hand; the message protocol's latency, loss
  fraction, expiry and energy on a digital channel; FSK error probability against its closed form;
  clock offsets and the synchronization loop's convergence against its eigenvalue; phase conjugation
  reaching the coherent optimum, phase stepping from reports, the model-phase law missing by the
  closed-form clock error; hierarchical and hybrid supervision; refusals.
- `tests/core/test_distributed_architecture.cpp`, `tests/core/test_distributed_network.cpp`:
  initializers for the new fields.
- The full t2 of the batch (175, 176, 177 applied together, after merging master d42474c): run
  20261202T114533-3781997, PASS with FLAKY cases listed - core/unit 1639 cases PASS, the stage tests
  among them; app/gui 206 and gui-demos 14 PASS, two load-sensitive GUI cases of other modules
  (LivingWaveEngineUi.ThePlaybackLine..., DemoStudioTest.EveryDemonstration...) passed when re-run
  alone at load ~60. The earlier failure of run 20261130T194340 (AutomationApi dispatcher) was a
  build-order race (the test binary linked before the automation library was rebuilt); this run
  relinked the test binaries after the full build.

## Regression impact and documentation

- **Impact.** New files in coupling; new optional fields in the distributed description (old documents
  load unchanged). Nothing outside the distributed module reads them.
- **Documentation.** The requirement section, ADR-000286, the physics document, the indexes and the
  status rows.
- **Limitations stated.** Quasi-static epochs (each a steady state of the operator); wave channels
  evaluated per message from the transfer, not sample by sample; no learned policy executes;
  stability established only for the linear loops.

## Traceability

REQ-CHAT-20261128-175 -> RES-DPS-014, RES-DPS-015, RES-DPS-016, RES-DPS-017, RES-DPS-018, RES-DPS-019, RES-DPS-020 -> WORK-000175 -> evidence (pending)

## Transitions

- 2026-12-01T00:13:50.589956+00:00 created in active by agent-dev-20261129232431-8704f6
- 2026-12-02T17:09:45.400743+00:00 active -> completed by agent-dev-20261129232431-8704f6
