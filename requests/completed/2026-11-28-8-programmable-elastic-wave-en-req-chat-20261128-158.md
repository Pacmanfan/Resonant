# Request: # 8. Programmable Elastic-Wave Engineering

Use the new material architecture to

**Request ID:** REQ-CHAT-20261128-158
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T12:40:34-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 8. Programmable Elastic-Wave Engineering

Use the new material architecture to implement a first major application:

**Electrically Programmable Elastic-Wave Structures**

Design a parameterized structure containing independently addressable material regions.

The structure should support:

- Controlled local stiffness or effective stiffness.
- Spatially varying anisotropy.
- Adjustable prestress.
- Local electromechanical coupling.
- Programmable damping where supported.
- Configurable electrode layouts.
- Time-dependent electrical control.

Use existing elastic and mechanical wave solvers.

Investigate how local property changes affect:

- Wave speed.
- Mechanical impedance.
- Reflection.
- Transmission.
- Refraction.
- Scattering.
- Interference.
- Resonance.
- Mode shapes.
- Energy concentration.
- Energy routing.

Distinguish changes in material properties from changes in geometry and boundary conditions.

Do not assume a change in stiffness necessarily produces a particular focusing effect. Calculate the resulting field.

---

# 9. Programmable Wave Focusing and Routing

Implement the ability to design a material configuration that produces a specified wave-field objective.

Support objectives such as:

- Focus energy at a specified location.
- Move a focal point.
- Create multiple focal regions.
- Suppress energy in a selected region.
- Route energy around an obstruction.
- Create a temporary waveguide.
- Concentrate energy along a line or surface.
- Reduce transmission through a selected region.
- Change the preferred propagation direction.

Define quantitative objective functions.

Examples include:

Focal concentration:

\[
G_f =
\frac{
\text{energy in target region}
}{
\text{incident energy or defined reference energy}
}
\]

Energy suppression:

\[
S =
1-
\frac{
E_{\mathrm{target,configured}}
}{
E_{\mathrm{target,baseline}}
}
\]

The precise definitions must be appropriate to the simulated system and its energy boundaries.

Do not use undefined or misleading terms such as focusing efficiency.

Support:

- Target location.
- Target size.
- Desired frequency range.
- Desired bandwidth.
- Permitted field strength.
- Material operating limits.
- Electrical power limits.
- Switching-time constraints.

The optimizer must search for physically achievable material-state and control-field configurations.

It must not directly assign the desired wave field as its solution.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: implement
  - evidence: 'implement' [head]; 'Design' [body]; 'should support' [body]; 'Configurable' [body]; 'Implement' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 6 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): Elastic-wave integration: programmable wave engineering, focusing and routing. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 6 of 10 of the second Prompt 36 (REQ-CHAT-20261128-153, field-programmable constitutive materials): Elastic-wave integration: programmable wave engineering, focusing and routing. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000152
- Evidence: pending
