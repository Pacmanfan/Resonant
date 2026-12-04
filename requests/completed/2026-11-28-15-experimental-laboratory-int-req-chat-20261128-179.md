# Request: # 15. Experimental Laboratory integration

Distributed physical systems must be 

**Request ID:** REQ-CHAT-20261128-179
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:47:53-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 15. Experimental Laboratory integration

Distributed physical systems must be testable against real measurements.

Extend the Experimental Laboratory so users can:

- Import measurements from multiple physical nodes.
- Associate measurements with network nodes and interfaces.
- Align timestamps.
- Estimate synchronization offsets.
- Compare local measurements with predicted states.
- Compare network-level field predictions with measured results.
- Calibrate node-specific parameters.
- Evaluate communication-channel models.
- Assess coupling-model accuracy.
- Identify discrepancies between isolated and coupled models.

Support measurement uncertainty, calibration history, provenance, and independent validation.

Where multiple physical nodes have been measured, preserve the identity and timing of each measurement source.

Do not merge asynchronous measurements into a fictional synchronized dataset without recording the alignment method and uncertainty.

Create explicit validation reports for:
- Individual node behavior.
- Physical coupling.
- Communication behavior.
- Cooperative system performance.

# 16. Reference application — Cooperative Acoustic Network CAN-1

Implement a substantial reference application:

**CAN-1 — Cooperative Acoustic Network**

The purpose is to demonstrate multiple spatially separated acoustic nodes cooperating to achieve a shared acoustic field objective.

This must be a reusable, parameterized study, not a hardcoded presentation.

## 16.1 Physical configuration

Create a network of at least four independently identifiable acoustic nodes.

Each node should contain a configurable combination of:
- Acoustic interface.
- Resonant structure.
- Field-programmable material region, where supported.
- Local sensor.
- Local actuator or controllable boundary.
- Local control policy.
- Communication interface.

Arrange the nodes in a spatial environment with an explicitly defined target region.

The environment must support meaningful acoustic propagation between nodes.

## 16.2 Required experiments

Implement at least these experiments.

**Experiment A — Independent operation**

Each node operates independently.

Measure:
- Local performance.
- Network-wide field distribution.
- Energy delivered to the target.
- Unwanted field regions.
- Total energy losses.

This establishes the baseline.

**Experiment B — Centralized coordination**

A central controller coordinates the nodes to improve the shared objective.

Compare the resulting field against independent operation.

**Experiment C — Decentralized cooperation**

Nodes coordinate using local information and permitted communication with neighboring nodes.

Measure:
- Objective performance.
- Convergence.
- Communication overhead.
- Sensitivity to latency.
- Sensitivity to information loss.

**Experiment D — Material-state cooperation**

Where the available FPCM models support it, allow nodes to change local constitutive states to alter the network's collective response.

Demonstrate the actual chain from control input to material state to physical response.

Compare against an equivalent system with fixed material states.

**Experiment E — Fault and recovery**

Disable one node or introduce a communication failure.

Measure:
- Degradation.
- Recovery behavior.
- Reconfiguration.
- Additional control effort.
- Final objective performance.

**Experiment F — Synchronization sensitivity**

Introduce clock offset, drift, and communication delay.

Measure how synchronization errors affect cooperative field behavior.

## 16.3 Quantitative results

Every experiment must report measurable outcomes.

Include:
- Target-region pressure or intensity.
- Focal-region dimensions where applicable.
- Field uniformity or concentration.
- Sidelobe levels.
- Unwanted-region exposure.
- Frequency response.
- Energy delivered to the target.
- Energy dissipated.
- Control overhead.
- Network-level conservation residual.
- Communication latency.
- Synchronization error.
- Optimization convergence.
- Fault-recovery performance.

Use actual solver outputs.

Do not hardcode desired outcomes into the reference application.

If a particular experiment cannot yet be supported by a validated physical model, mark it as deferred rather than substituting an invented result.

# 17. Demo Studio — Demo U: A Cooperative Physical Network

Create a flagship Demo Studio presentation:

**Demo U — A Cooperative Physical Network**

The presentation should demonstrate the transition from isolated physical nodes to coordinated distributed behavior.

Suggested sequence:

1. Introduce the four-node acoustic network.
2. Inspect each node's physical construction and local capabilities.
3. Run independent operation.
4. Display the resulting field.
5. Introduce centralized coordination.
6. Show the improvement or tradeoff in network-level performance.
7. Switch to decentralized coordination.
8. Show the local information available to each node.
9. Introduce communication latency.
10. Demonstrate the effect of imperfect synchronization.
11. Enable field-programmable material behavior where supported.
12. Show the actual material-state changes and their effect on propagation.
13. Disable one node.
14. Demonstrate fault detection and recovery.
15. Compare energy accounting across operating strategies.
16. Present the final network-level analysis.

The demo must use the actual CAN-1 reference application and its real simulation results.

Use the existing Demo Studio's presentation timeline, camera system, scientific visualization, annotations, and video-production infrastructure.

Do not build a separate demonstration engine.

The presentation should make the central idea clear:

**The network's collective physical behavior is more capable than the isolated behavior of its individual components.**

But only claim improvements demonstrated by the actual results.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: integration
  - evidence: 'integration' [head]; 'Extend' [body]; 'users can' [body]; 'Support' [body]; 'Create' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 7 of 8 of Prompt 38 (REQ-CHAT-20261128-173, distributed physical intelligence and cooperative wave systems): CAN-1 cooperative acoustic network, laboratory integration and Demo U. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 7 of 8 of Prompt 38 (REQ-CHAT-20261128-173, distributed physical intelligence and cooperative wave systems): CAN-1 cooperative acoustic network, laboratory integration and Demo U. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000232
- Evidence: pending
