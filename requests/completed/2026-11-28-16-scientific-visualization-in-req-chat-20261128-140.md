# Request: # 16. Scientific visualization

Integrate fully with the Universal Scientific Vi

**Request ID:** REQ-CHAT-20261128-140
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:53:36-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 16. Scientific visualization

Integrate fully with the Universal Scientific Visualization Engine.

Do not create a separate rendering architecture.

The user must be able to inspect both the current physical configuration and the process of changing between configurations.

Provide:

**Geometry**
- Current configuration.
- Previous configuration.
- Target configuration.
- Intermediate geometry.
- Joint motion.
- Component displacement.
- Collision and clearance visualization.

**Connectivity**
- Active connections.
- Disabled connections.
- Coupling strength where calculated.
- Connectivity graph.
- Topology changes.

**Mechanical response**
- Deformation.
- Stress.
- Strain.
- Mode shapes.
- Natural frequencies.
- Energy distribution.

**Wave behavior**
- Acoustic pressure.
- Particle velocity.
- Acoustic intensity.
- Wave propagation.
- Transmission and reflection.
- Focusing.
- Localization.
- Dispersion and bandgaps where supported.

**Control and actuation**
- Actuator commands.
- Actuator positions.
- Transition progress.
- Sensor readings.
- Controller state.
- Configuration state.

**Energy accounting**
- Transition energy.
- Stored energy.
- Dissipation.
- Useful output.
- Net energy.

## 16.1 Configuration comparison

Provide a synchronized comparison view.

Allow the user to compare two or more configurations of the same physical design.

Display:

- Geometry differences.
- Connectivity differences.
- Material-state differences.
- Resonance changes.
- Wave-field changes.
- Structural performance.
- Energy performance.

## 16.2 Transition playback

Provide simulation-time-based playback of reconfiguration.

The visual representation must follow the actual modeled transition.

Do not interpolate geometry merely to make a transition look smooth if that interpolation does not correspond to the physical mechanism.

Clearly distinguish a visual transition preview from a physically simulated transition.

---

# 17. Dedicated Programmable Structures workspace

Create a coherent workspace for designing reconfigurable physical systems.

Suggested sections:

1. **Structure** — define the base geometry and component architecture.
2. **Materials** — assign architected and configuration-dependent materials.
3. **Connections** — define joints, links, interfaces, and switchable coupling.
4. **Configurations** — define valid physical states.
5. **Actuation** — configure physical mechanisms.
6. **Transitions** — define and validate transition paths.
7. **Wave Engineering** — configure acoustic or mechanical wave behavior.
8. **Simulation** — run structural, dynamic, and wave analyses.
9. **Control** — configure automated reconfiguration.
10. **Optimization** — optimize configuration and transition strategy.
11. **Manufacturing** — inspect manufacturability and export geometry.
12. **Validation** — compare simulated behavior with experimental measurements.

The workspace must integrate with existing geometry, materials, simulation, and optimization tools.

Avoid duplicating those tools inside a new application-specific subsystem.

The workflow should support:

1. Design a base structure.
2. Define its reconfigurable components.
3. Define valid configurations.
4. Specify physical transition mechanisms.
5. Simulate each configuration.
6. Simulate transitions where supported.
7. Compare wave and mechanical behavior.
8. Optimize the configuration strategy.
9. Validate against measurements.
10. Export a reproducible engineering design.

---

# 18. Automation and API integration

Expose programmable structure functionality through the existing service and automation architecture.

Provide appropriate API and MCP operations for:

- Creating programmable structures.
- Adding components.
- Defining joints.
- Defining connections.
- Creating configurations.
- Validating configurations.
- Planning transitions.
- Simulating transitions.
- Calculating configuration-dependent properties.
- Running wave propagation analysis.
- Comparing configurations.
- Optimizing configuration sequences.
- Exporting geometry and results.

Automation must use the same validation and constraint logic as the GUI.

It must not be possible to bypass physical constraints simply by calling an API directly.

All operations must preserve:

- Structure revision.
- Configuration identifier.
- Geometry revision.
- Material revision.
- Connection topology.
- Actuator configuration.
- Solver configuration.
- Simulation results.
- Transition history.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Integrate
  - evidence: 'Integrate' [head]; 'create' [body]; 'must be able' [body]; 'Provide' [body]; 'Provide' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 8 of 10 of Prompt 35 (REQ-CHAT-20261128-133, programmable matter and reconfigurable wave structures): Programmable Structures workspace, visualization and automation. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 8 of 10 of Prompt 35 (REQ-CHAT-20261128-133, programmable matter and reconfigurable wave structures): Programmable Structures workspace, visualization and automation. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000154
- Evidence: pending
