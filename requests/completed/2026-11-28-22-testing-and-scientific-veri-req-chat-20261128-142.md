# Request: # 22. Testing and scientific verification

This milestone must have rigorous eng

**Request ID:** REQ-CHAT-20261128-142
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:53:36-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 22. Testing and scientific verification

This milestone must have rigorous engineering verification.

## 22.1 Geometry and configuration

Test:

- Configuration creation.
- Configuration serialization.
- Configuration restoration.
- Component identity preservation.
- Geometry validity.
- Joint constraints.
- Configuration comparison.
- Invalid configuration rejection.

## 22.2 Connectivity and topology

Test:

- Connection creation.
- Connection removal.
- Switchable connection states.
- Connectivity graph correctness.
- Connected-component analysis.
- Topology changes.
- Mechanical interpretation of connection states.

## 22.3 Reconfiguration mechanics

Test:

- Joint movement.
- Actuator travel.
- Actuator limits.
- Transition feasibility.
- Collision detection.
- Transition timing.
- Transition energy.
- Invalid intermediate states.

## 22.4 Structural physics

Test:

- Static response in multiple configurations.
- Modal response.
- Forced response.
- Configuration-dependent stiffness.
- Configuration-dependent mass.
- Stress and strain.
- Boundary-condition changes.

## 22.5 Wave physics

Test:

- Transmission changes.
- Reflection changes.
- Frequency-response changes.
- Configuration-dependent resonance.
- Waveguide routing where implemented.
- Metamaterial dispersion where supported.
- Energy conservation.

Use analytical or independently established reference cases wherever feasible.

## 22.6 Control and actuation

Test:

- Configuration selection.
- Transition planning.
- Actuator command generation.
- Constraint enforcement.
- Sensor feedback.
- Transition completion.
- Failed transition handling.
- Safe fallback behavior.

## 22.7 Energy accounting

Test:

- Actuator energy.
- Mechanical work.
- Dissipation.
- Stored energy changes.
- Recovered energy where supported.
- Net useful energy.
- Conservation residual.

## 22.8 GUI and automation

Test:

- Structure creation.
- Configuration editing.
- Joint editing.
- Transition execution.
- Wave analysis.
- Configuration comparison.
- Project persistence.
- Automation and MCP workflows.
- Export.
- Demo Q execution from a clean state.

Tests must verify actual physical and numerical behavior, not simply successful method execution.

---

# 23. Fidelity, limitations, and scientific honesty

Every capability must identify its actual physical and numerical fidelity.

Use explicit classifications such as:

- Geometric configuration only.
- Kinematic transition.
- Dynamic mechanical transition.
- Quasi-static reconfiguration.
- Fully simulated transition.
- Static wave analysis.
- Configuration-dependent wave analysis.
- Time-dependent wave analysis.
- Homogenized material model.
- Explicit unit-cell model.
- Finite-structure model.
- Experimentally calibrated.
- Independently validated.

A kinematic model must not be presented as a dynamic mechanical simulation.

A static wave solution for two configurations must not be presented as a time-dependent wave simulation during reconfiguration.

A graph-level connection change must not be presented as a fully modeled physical contact transition.

A visualized actuator must not be represented as physically modeled unless its forces, motion, and energy are included.

If a capability is not supported, clearly state that limitation.

**A smaller physically correct programmable structure is preferable to an impressive but fictional simulation of programmable matter.**

# 25. Documentation and governance

Create or update:

- Programmable structure architecture.
- Configuration data model documentation.
- Joint and connection model documentation.
- Reconfiguration mechanics.
- Actuator model documentation.
- Transition energy accounting.
- Reconfigurable metamaterial documentation.
- Programmable waveguide documentation.
- Manufacturing and assembly documentation.
- Fidelity and limitation documentation.
- PWS-1 reference study.
- Demo Q documentation.
- `DEMO_CATALOG.md`.
- Feature coverage reports.
- `IMPLEMENTATION_STATUS.md`.

Create the appropriate ADR, WORK item, and VER evidence record using established project conventions.

Update the project roadmap with capabilities that are explicitly deferred.

Do not mark placeholders or planned extensions as completed features.

# 27. Completion criteria

This milestone is complete only when:

1. A reusable programmable structure data model exists.
2. Physical configuration states can be created and saved.
3. Component identity survives configuration changes.
4. Supported joints and connections are modeled.
5. Configuration validity is checked.
6. Switchable connectivity is operational.
7. Supported actuators can change physical configurations.
8. Transition feasibility is evaluated.
9. Transition energy is calculated where modeled.
10. Multiple configurations can be simulated independently.
11. Configuration-dependent structural response is available.
12. Configuration-dependent wave response is available.
13. Reconfigurable metamaterial behavior is calculated where supported.
14. A configuration comparison workflow exists.
15. Reconfiguration can be controlled through the existing control architecture.
16. Optimization can evaluate configuration choices.
17. Energy accounting includes reconfiguration costs.
18. Manufacturing constraints are integrated.
19. Project persistence preserves configuration and transition history.
20. The visualization engine displays actual configuration and simulation data.
21. PWS-1 is reproducible.
22. Demo Q executes from a clean state.
23. Core, GUI, CMake build, CTest, and relevant audits pass.
24. The formal T2 completion gate passes.
25. ADR, WORK, VER, and documentation are complete.
26. The work is committed and pushed according to project conventions.

Do not declare completion while mandatory criteria remain unfulfilled.

Report partial implementations and deferred capabilities honestly.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: milestone
  - evidence: 'milestone' [head]; 'capability' [body]; 'capability' [body]; 'Create' [body]; 'Feature' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 10 of 10 of Prompt 35 (REQ-CHAT-20261128-133, programmable matter and reconfigurable wave structures): Verification and completion. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 10 of 10 of Prompt 35 (REQ-CHAT-20261128-133, programmable matter and reconfigurable wave structures): Verification and completion. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000237
- Evidence: pending
