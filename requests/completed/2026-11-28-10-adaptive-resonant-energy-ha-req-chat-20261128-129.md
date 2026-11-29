# Request: # 10. Adaptive resonant energy harvester

Integrate the new dynamics and control

**Request ID:** REQ-CHAT-20261128-129
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:52:00-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 10. Adaptive resonant energy harvester

Integrate the new dynamics and control capabilities into the REH-1 design from Milestone 33.

Create a new configuration:

**REH-1A — Adaptive Resonant Energy Harvester**

The device must build on the existing acoustic-to-mechanical-to-piezoelectric-to-electrical energy pathway.

Its additional capability is to adapt its resonant operating condition when the environment changes.

## 10.1 Operating modes

Support the following modes where the required physics and controls are implemented.

**Fixed resonance**

A conventional fixed-parameter baseline.

**Passive nonlinear resonance**

A resonator whose response changes naturally with excitation amplitude.

**Actively tuned resonance**

A controller adjusts a physical parameter to track a target operating frequency.

**Multi-resonator operation**

Multiple resonators operate across different frequency ranges.

**Adaptive multi-resonator operation**

A supervisory controller coordinates resonator tuning or electrical loading.

Each mode must use the appropriate underlying physical model.

## 10.2 Net useful energy

This is a mandatory requirement.

Active tuning consumes energy.

The application must account for:

- Useful electrical energy generated.
- Energy consumed by sensors.
- Energy consumed by control electronics.
- Actuator energy.
- Energy consumed during retuning.
- Energy consumed in standby.
- Any modeled conversion or conditioning losses.

Define:

\[
E_{\mathrm{net}} =
E_{\mathrm{useful\ output}}-
E_{\mathrm{control\ consumption}}
\]

The exact boundary must be configurable and documented.

Also calculate net average power over a defined operating interval.

An adaptive harvester must not be declared better than a passive design merely because it generates more gross electrical power.

Its control overhead must be included.

Compare:

- Fixed passive design.
- Passive nonlinear design.
- Actively tuned design.
- Multi-resonator design.

Use equivalent environmental conditions and consistent measurement boundaries.

## 10.3 Changing environmental conditions

Demonstrate adaptation under realistic changes, such as:

- Gradual excitation-frequency drift.
- Abrupt frequency changes.
- Varying excitation amplitude.
- Multiple frequency components.
- Changing damping.
- Material-property drift.
- Environmental variation where supported.

The system should report whether adaptation improves net energy capture, operating bandwidth, or another explicitly selected objective.

If adaptation does not improve the selected objective, report that result honestly.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Integrate, Milestone, capabilities
  - evidence: 'Integrate' [head]; 'capabilities' [head]; 'Milestone' [head]; 'Create' [body]; 'capability' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 7 of 10 of Prompt 34 (REQ-CHAT-20261128-123, adaptive resonant systems: nonlinear dynamics, resonance tracking, feedback control): Adaptive energy harvester REH-1A. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 7 of 10 of Prompt 34 (REQ-CHAT-20261128-123, adaptive resonant systems: nonlinear dynamics, resonance tracking, feedback control): Adaptive energy harvester REH-1A. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000073
- Evidence: pending
