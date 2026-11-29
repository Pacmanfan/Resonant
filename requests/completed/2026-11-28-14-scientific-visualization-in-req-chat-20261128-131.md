# Request: # 14. Scientific visualization

Integrate with the Universal Scientific Visualiz

**Request ID:** REQ-CHAT-20261128-131
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:52:01-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 14. Scientific visualization

Integrate with the Universal Scientific Visualization Engine.

Do not introduce a separate renderer.

Provide synchronized visualization for:

**Physical dynamics**
- Position.
- Velocity.
- Acceleration.
- Displacement.
- Stress.
- Strain.
- Mode shapes.
- Nonlinear deformation.

**Nonlinear response**
- Amplitude-frequency curves.
- Hysteresis loops.
- Phase portraits.
- Poincaré sections.
- Bifurcation diagrams.
- Stability regions.
- Energy exchange.

**Control systems**
- Setpoint.
- Measured output.
- Estimated state.
- Controller output.
- Actuator state.
- Tracking error.
- Control effort.
- Saturation.

**Adaptive operation**
- Resonance estimate over time.
- Tuning parameter over time.
- Environmental frequency.
- Retuning events.
- Useful output.
- Control consumption.
- Net energy.

## 14.1 Phase-space visualization

Provide phase portraits for supported dynamical systems.

For a second-order oscillator:

\[
(x,\dot{x})
\]

Display:

- Trajectories.
- Equilibrium points.
- Limit cycles where calculated.
- Transient behavior.
- Periodic responses.
- Poincaré sampling where appropriate.

Do not draw stability boundaries or attractors based on illustrative graphics. They must be derived from the model.

## 14.2 Synchronized playback

Allow users to inspect a common simulation timeline across:

- Physical geometry.
- Resonator state.
- Sensor measurements.
- Controller outputs.
- Energy accounting.
- Environmental conditions.

The playback must use actual simulation time and preserve synchronization.

---

# 15. Adaptive Systems workspace

Create a dedicated workspace for building and analyzing adaptive systems.

Suggested sections:

1. **Plant** — define the physical system.
2. **Nonlinear Dynamics** — configure nonlinear constitutive and force models.
3. **Sensors** — configure measurement channels and sensor models.
4. **State Estimation** — configure observers and filters.
5. **Controller** — define control architecture and parameters.
6. **Actuators** — define physical tuning mechanisms and limits.
7. **Simulation** — configure transient and parameter studies.
8. **Analysis** — inspect resonance, stability, bifurcations, and phase space.
9. **Optimization** — optimize physical and control parameters.
10. **Energy Accounting** — calculate gross and net energy.
11. **Validation** — compare with experimental observations.

Follow existing RESONANT UI conventions.

Do not create a sprawling interface that duplicates functionality in existing panels.

The workspace should support a coherent workflow:

1. Define a physical system.
2. Add nonlinear behavior.
3. Add sensors.
4. Define a tuning mechanism.
5. Add a controller.
6. Simulate changing conditions.
7. Analyze stability and performance.
8. Optimize the design.
9. Validate against measurements.

---

# 16. Automation and reproducibility

Expose the new functionality through the existing service and automation architecture.

Provide appropriate API and MCP capabilities for:

- Creating nonlinear dynamic models.
- Configuring nonlinear parameters.
- Running transient simulations.
- Running nonlinear frequency sweeps.
- Analyzing stability.
- Configuring resonance tracking.
- Creating controllers.
- Connecting sensors and actuators.
- Running closed-loop simulations.
- Performing adaptive energy studies.
- Optimizing physical and control parameters.
- Exporting results.

Use existing naming, error handling, versioning, and request-management conventions.

Automation must not silently bypass safety limits or model validation.

All simulation and control results must preserve:

- Model revision.
- Parameter configuration.
- Solver configuration.
- Initial conditions.
- Excitation.
- Controller configuration.
- Sensor configuration.
- Random seed where applicable.
- Environmental conditions.
- Output metrics.

A user must be able to reproduce a result from its saved configuration.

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
  - evidence: 'Integrate' [head]; 'introduce' [body]; 'Provide' [body]; 'Provide' [body]; 'Allow' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 9 of 10 of Prompt 34 (REQ-CHAT-20261128-123, adaptive resonant systems: nonlinear dynamics, resonance tracking, feedback control): Adaptive Systems workspace, visualization and automation. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 9 of 10 of Prompt 34 (REQ-CHAT-20261128-123, adaptive resonant systems: nonlinear dynamics, resonance tracking, feedback control): Adaptive Systems workspace, visualization and automation. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000088
- Evidence: pending
