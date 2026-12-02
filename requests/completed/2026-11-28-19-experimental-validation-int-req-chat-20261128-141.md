# Request: # 19. Experimental validation

Integrate with the Experimental Laboratory.

The 

**Request ID:** REQ-CHAT-20261128-141
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:53:36-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 19. Experimental validation

Integrate with the Experimental Laboratory.

The capability should be experimentally testable using appropriate physical measurements.

Potential measurements include:

- Component position.
- Joint angle.
- Actuator displacement.
- Actuator force.
- Structural vibration.
- Acoustic pressure.
- Wave transmission.
- Resonant frequency.
- Electrical power.
- Transition time.
- Energy consumption.

Record:

- Measurement source.
- Sensor calibration.
- Units.
- Sampling rate.
- Time synchronization.
- Sensor placement.
- Environmental conditions.
- Measurement uncertainty.
- Configuration state during acquisition.

Support comparison of measured and predicted responses for each configuration.

Where a physical transition is measured, preserve its time history rather than reducing it to only initial and final configurations.

Maintain strict separation between:

- Calibration measurements.
- Independent validation measurements.
- Synthetic examples.
- Simulated data.
- Actual experimental data.

Do not describe a structure as experimentally validated without appropriate measurements.

---

# 20. Flagship engineering application

Create a complete reference application:

**PWS-1 — Programmable Acoustic Wave Structure**

The reference design should demonstrate a physical structure that can change its acoustic response through mechanical reconfiguration.

The design should use supported existing acoustic, mechanical, metamaterial, and control capabilities.

A suitable reference architecture is a reconfigurable lattice or waveguide containing movable resonant elements and switchable connections.

The structure should have at least three meaningfully different configurations.

For example:

**Configuration A — Direct transmission**

A relatively unobstructed propagation path.

**Configuration B — Resonant attenuation**

A configuration that introduces resonant interaction and reduces transmission over a defined frequency range.

**Configuration C — Redirected propagation**

A physically reconfigured geometry that changes the propagation path.

These are engineering objectives, not predetermined results.

The application must calculate the actual behavior of each configuration.

For every state, report:

- Geometry.
- Connectivity.
- Material assignments.
- Boundary conditions.
- Resonance characteristics.
- Wave transmission.
- Reflection.
- Energy distribution.
- Structural response.
- Configuration limitations.
- Model fidelity.

## 20.1 Reconfiguration study

Run a reproducible study comparing the three configurations.

Where supported, include the transition between them.

Calculate:

- Transition duration.
- Actuator work.
- Energy consumption.
- Transient structural response.
- Wave-field changes.
- Final operating performance.

The study must establish whether the structure can physically reach the intended configurations under the modeled constraints.

---

# 21. Flagship demonstration

Create a Demo Studio demonstration:

**Demo Q — Matter That Reconfigures**

The demonstration should communicate the difference between a static material, an adaptive resonator, and a physically reconfigurable structure.

Suggested sequence:

**Scene 1 — Static structure**

Introduce a conventional fixed acoustic structure and its wave response.

**Scene 2 — Architected matter**

Show how internal geometry changes its physical response.

**Scene 3 — Adaptive resonator**

Introduce a resonator whose dynamic properties can be controlled.

**Scene 4 — Programmable structure**

Reveal the reconfigurable components, joints, and connection topology.

**Scene 5 — Configuration A**

Calculate and display the first wave-propagation state.

**Scene 6 — Physical transition**

Show the modeled actuators and mechanical transition.

Display the actual transition energy and time.

**Scene 7 — Configuration B**

Calculate the new wave response.

**Scene 8 — Configuration C**

Show a different physical configuration and its resulting wave behavior.

**Scene 9 — Configuration comparison**

Compare transmission, reflection, resonance, structural response, and energy consumption.

**Scene 10 — Engineering conclusion**

Demonstrate how one physical structure can perform different functions through deliberate reconfiguration.

The demonstration must use actual outputs from the application.

Do not hardcode numerical performance claims or generate fictional field behavior.

Use the existing Demo Studio timeline, camera system, visualization sequencing, and video export.

Clearly identify simulated results and model limitations.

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
  - evidence: 'Integrate' [head]; 'capability' [body]; 'Support' [body]; 'Create' [body]; 'should use' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 9 of 10 of Prompt 35 (REQ-CHAT-20261128-133, programmable matter and reconfigurable wave structures): Experimental validation, PWS-1 reference study and Demo Q. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 9 of 10 of Prompt 35 (REQ-CHAT-20261128-133, programmable matter and reconfigurable wave structures): Experimental validation, PWS-1 reference study and Demo Q. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000183
- Evidence: pending
