# Request: # 19. Numerical integrity and model fidelity

This milestone introduces addition

**Request ID:** REQ-CHAT-20261128-180
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:47:53-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 19. Numerical integrity and model fidelity

This milestone introduces additional complexity because local models, physical coupling, communication, and control all interact.

Establish explicit numerical and scientific safeguards.

For every model, identify:
- Governing equations.
- Assumptions.
- Boundary conditions.
- Spatial resolution.
- Temporal resolution.
- Solver method.
- Coupling method.
- Stability constraints.
- Convergence criteria.
- Model fidelity.
- Known limitations.

For coupled transient simulations, investigate:
- Time-step compatibility.
- Coupling stability.
- Numerical energy drift.
- Synchronization of subsystem solvers.
- Propagation-delay accuracy.
- Accumulated approximation error.

For frequency-domain network models, document assumptions about linearity, stationarity, and coupling.

Provide independent checks against simpler analytical or reduced-order models where possible.

Use appropriate convergence tests and conservation checks.

A visually impressive result is not sufficient evidence of a correct distributed simulation.

# 20. Testing requirements

Add comprehensive tests across the new architecture.

## Core tests

- Node identity and lifecycle.
- Physical network construction.
- Information network construction.
- Separation of physical and informational relationships.
- Coupling-model behavior.
- Node state propagation.
- Local sensing.
- State estimation.
- Local controller operation.
- Cooperative objectives.
- Synchronization.
- Communication latency.
- Message loss and stale information.
- Fault detection.
- Recovery.
- Distributed optimization.
- Energy accounting.
- Model-fidelity reporting.

## Physics tests

- Acoustic propagation between nodes.
- Phase-sensitive interference.
- Coupled resonator behavior.
- Frequency-dependent coupling.
- Material-state-dependent propagation.
- Conservation across connected nodes.
- Isolated-node versus coupled-network comparisons.

Use analytical solutions and independently constructed reference cases wherever possible.

## Integration tests

- Four-node CAN-1 construction.
- Independent operation.
- Centralized coordination.
- Decentralized coordination.
- Material-state cooperation.
- Fault recovery.
- Synchronization sensitivity.
- Energy accounting.
- Experimental Laboratory data association.
- Automation and MCP operations.
- Demo U execution.

## GUI tests

Test:
- Network creation.
- Node editing.
- Connection creation.
- Physical versus informational connection display.
- Node inspection.
- Local and global objectives.
- Simulation controls.
- Network analysis.
- Fault injection.
- Visualization synchronization.
- Save and reload.

## Regression tests

Run all relevant existing tests.

Do not weaken or delete existing tests to make the new implementation pass.

Investigate the known flaky cancellation test `Jobs/RunningJobIsCancelledPromptly` if it affects the full test suite.

# 21. Documentation and engineering governance

Create or update:

- Distributed Physical Systems architecture documentation.
- Physical coupling model documentation.
- Information-channel documentation.
- Distributed control architecture.
- Synchronization and timing documentation.
- Fault-tolerance documentation.
- Model-fidelity documentation.
- CAN-1 reference application documentation.
- Demo U documentation.
- API and MCP documentation.
- Numerical validation report.
- Test coverage report.

Update:
- `IMPLEMENTATION_STATUS.md`
- `DEMO_CATALOG.md`
- Relevant architecture indexes.
- Feature coverage documentation.
- Relevant user documentation.

Create the required:
- ADR.
- WORK record.
- VER evidence record.

Follow the existing request, ticket, and evidence conventions.

Do not invent request identifiers. Use the project's established intake and allocation process.

# 23. Definition of done

This milestone is complete only when:

1. RESONANT has a reusable Distributed Physical Systems Framework.
2. Physical coupling and information exchange are modeled separately.
3. Multiple independently identifiable physical nodes can be constructed.
4. Nodes can interact through actual modeled physical mechanisms.
5. Local sensing and state estimation are represented explicitly.
6. Centralized and decentralized coordination can be compared.
7. Communication latency and synchronization errors affect results where relevant.
8. Field-programmable material states can participate in cooperative behavior where supported.
9. Faults can be introduced and their physical and operational consequences evaluated.
10. Network-level energy accounting is implemented.
11. Distributed optimization can be evaluated against appropriate baselines.
12. The Distributed Physical Systems Studio is functional.
13. The CAN-1 reference application runs reproducibly.
14. Demo U uses real CAN-1 simulation results.
15. Automation and MCP interfaces expose the major capabilities.
16. Numerical and physical validation is documented.
17. Tests pass, including the relevant T2 completion gate.
18. Documentation, ADR, WORK, and VER records are complete.
19. Implementation status and demo coverage are accurate.
20. The work is committed and pushed according to project conventions.

# 24. Scientific and architectural principles

Throughout this milestone, preserve these principles:

- Physical coupling is not the same as software communication.
- Local knowledge is not global knowledge.
- A distributed system is not automatically decentralized.
- Coordination does not guarantee improved performance.
- Physical waves must obey the modeled propagation physics.
- Material-state changes must follow real constitutive mechanisms.
- Synchronization errors and delays must have consequences.
- Energy transferred between nodes must not be counted twice.
- Fault tolerance must be demonstrated through recalculated physical behavior.
- Emergent behavior must be reproducible and quantitatively demonstrated.
- Simulation, measurement, and experimental validation must remain distinguishable.
- Model limitations must be visible to the user.

Do not introduce unnecessary external dependencies.

Do not create placeholder controls that appear functional but have no meaningful implementation.

Do not substitute a graph visualization for physical network simulation.

Do not hide reduced-order approximations behind polished presentation.

The objective is not to make RESONANT appear more sophisticated. It is to make its underlying engineering capabilities more sophisticated.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: introduces, milestone
  - evidence: 'milestone' [head]; 'introduces' [head]; 'Provide' [body]; 'Add' [body]; 'objectives' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 8 of 8 of Prompt 38 (REQ-CHAT-20261128-173, distributed physical intelligence and cooperative wave systems): Numerical integrity, validation and completion. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 8 of 8 of Prompt 38 (REQ-CHAT-20261128-173, distributed physical intelligence and cooperative wave systems): Numerical integrity, validation and completion. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000239
- Evidence: pending
