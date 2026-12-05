# WORK-000239: Distributed physical systems stage 8: numerical integrity, model cards and the milestone's verification

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-19-numerical-integrity-and-mod-req-chat-20261128-180.md
**Requirements:** RES-DPS-042
**Decision:** ADR-000321
**Evidence:** VER-000241
**Test-Suites:** core, app, layering, audits

## Scope

REQ-CHAT-20261128-180, Prompt 38 stage 8: section 19 (numerical integrity and model fidelity), 20
(testing requirements), 21 (documentation and governance) and 23 (definition of done) for the
distributed physical systems milestone, built on stages 1 to 7 (RES-DPS-001..041; 178 f6610f0, 179
c390f26). Following the computing milestone's integrity report (168, `coupling/ComputingIntegrity`).

Audit (existing = implemented and tested before this request; added = this request):

- Model statements existed per result (the network's fidelity, assumptions, warnings and notComputed;
  the coupling and port catalogues; inspectNode's fidelity) but no model had one card with its
  equations, resolution, solver, stability, convergence and limitations: added for every model
  (`distributedModelCards()`, 17 cards; every available coupling and port model covered, enforced).
- Coupled transient checks: none existed as a report. Added `checkDistributedIntegrity` (9 checks) and
  the evaluation `integrity`.
- Independent checks against simpler models: existing (two monopoles, Foldy, lambda^2 / 4 pi, Helmholtz
  share, duct solver, two masses, FDTD, CAN-1 independent operation); added the far-field integral as
  a check of every run and the decay time against the swept bandwidth.
- Section 20 tests: every core, physics, integration and GUI item mapped
  (`docs/distributed/NUMERICAL_INTEGRITY.md`); added GUI save and reload. The flaky
  `Jobs.RunningJobIsCancelledPromptly` was investigated: fixed by REQ-CHAT-20261128-003 (c95753e5), it
  passed in this request's runs.

Model problems found and fixed (the model, not a tolerance):

- The coordination engine's header said the epoch was checked against the settling times; only the
  propagation delays were. `portDecayTimes` (2 M / R of a Helmholtz port, 2 m / c of membrane and
  mechanical ports) now feeds a warning of the run and the compatibility check; it agrees with
  1 / (pi df) of the swept resonance within 3 %.
- The run's energy statement left out the ducts' wall losses (the record did not keep them): a run
  with ducts could never balance. The record keeps `ductLossEnergy` and the statement books it.
- The network's per-epoch warnings were dropped from the run; a remainder of the duration and a
  policy's off-grid period changed the run silently; the solves reported no residual or condition; the
  record's document left out the radiated and absorbed energies. All added.
- The wave channel's header described the interference amplitude as rms in a formula for the peak
  amplitude (the code and the physics document were right).
- Stated, not changed: a free-field coupling's declared waypoints are not followed (straight line);
  the propagation-delay check fails such a coupling with its delay error.
- Found in the examples, stated: CAN-1's membranes ring for 0.74 s with open shunts against its 50 ms
  epochs, so its coordinated runs do not resolve their settling after a change of the drive; its runs
  now warn and its integrity report fails time-step compatibility and accumulated error. CAN-1's stage-7
  results are left as recorded.

## Implementation

- `src/core/coupling/DistributedIntegrity.{h,cpp}` (new): the model cards and the nine checks, with
  the `IntegrityCheck` record and statuses of `ComputingIntegrity`.
- `src/core/coupling/DistributedNetwork.{h,cpp}`: `portDecayTimes` (a material port's shunt loss from the solved layer); the solve's relative residual and
  reciprocal condition (`linearSolve` in the document).
- `src/core/coupling/DistributedCoordination.{h,cpp}`: the settling warning, the remainder and off-grid
  warnings, the network's warnings once each, `ductLossEnergy`, the worst epoch's energy residual, the
  solves' worst residual and condition, `epochsSimulated`; the document's energies and `integrity`.
- `src/core/coupling/DistributedResilience.cpp`: the run statement books the duct loss.
- `src/core/coupling/DistributedOperations.{h,cpp}`: the evaluation `integrity`; `modelCards` and
  `integrityChecks` in the catalogue.
- `src/core/coupling/DistributedMessaging.h`: the interference amplitude's definition.

## Tests

- `tests/core/test_distributed_integrity.cpp` (new, 7 cases): `DistributedIntegrity.EachDelayIsItsPathOverTheSpeedOfSound`,
  `DistributedIntegrity.AResonantPortRingsForTheReciprocalOfPiTimesItsBandwidth`,
  `DistributedIntegrity.TheNetworkSolveIsConditionedAndItsFarFieldIsItsRadiatedPower`,
  `DistributedIntegrity.TheRunsBooksCloseEpochByEpochWithDucts`,
  `DistributedIntegrity.TheClockLoopIsCheckedWhereItsRootsSayItIsStable`,
  `DistributedIntegrity.ARunStatesWhatItsEpochsDoNotResolve`,
  `DistributedIntegrity.EveryModelHasACardWithEveryFieldAndTheServiceRunsTheChecks`.
- `tests/app/test_distributed_panel.cpp`: `DistributedPanelTest.TheEditedNetworkIsKeptWithTheProjectFile`.
- The existing distributed, CAN-1 and job tests rerun unchanged (79 cases) and the panel's 6.

**Test-Run:** 20261204T114454-3134312 (t2, PASS: core/unit 1910 cases, app/gui 272, app/gui-demos 39, audits, layering)

## Regression impact and documentation

- A run's results are unchanged; its record gains fields and warnings; its energy statement now
  balances with ducts. The catalogue gains the model cards and one evaluation name.
- Documentation: `docs/distributed/NUMERICAL_INTEGRITY.md` (new: statuses, model cards, checks,
  coupled-transient and frequency-domain statements, independent checks, findings, test coverage,
  definition of done, limitations), RES-DPS-042 and ADR-000321, `docs/requirements/requirements.txt`,
  `DECISIONS.md`, `docs/decisions/decisions.txt`, `docs/distributed/STUDIO_AND_AUTOMATION.md`,
  `docs/architecture/DISTRIBUTED_ARCHITECTURE.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`.
- Open: the MCP tool rows of RES-DPS-037 (python/resonant_api/mcp.py is held by an unpublished
  request; the evaluation is reachable through the existing `evaluate_distributed` tool). No demonstration
  or help page changed, so the generated catalogue and coverage reports are unchanged.
- Stated limitations: the run stays quasi-static; decay times leave out coupling dampers and shunt
  losses; the full-wave reference has no grid convergence study; waypoints are not followed; nothing is
  experimentally validated.

## Traceability

REQ-CHAT-20261128-180 -> RES-DPS-042 -> WORK-000239 -> evidence (pending)

## Transitions

- 2026-12-04T16:28:59.788095+00:00 created in active by agent-dev-20261204103256-eeab5e
- 2026-12-04T17:06:06.156692+00:00 active -> completed by agent-dev-20261204103256-eeab5e
