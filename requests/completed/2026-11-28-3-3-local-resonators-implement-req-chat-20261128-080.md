# Request: ## 3.3 Local resonators

Implement resonant inclusions where appropriate.

Examp

**Request ID:** REQ-CHAT-20261128-080
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:04-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 3.3 Local resonators

Implement resonant inclusions where appropriate.

Examples:

- Mass-spring resonators.
- Membrane resonators.
- Helmholtz-type cavities.
- Side-branch resonators.
- Embedded mechanical resonators.

Allow coupling between the acoustic field and the resonator.

Calculate resonant response from the physical model.

Do not simply insert an attenuation notch into the frequency response.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement
  - evidence: 'Implement' [head]; 'Allow' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 7 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Resonant inclusion models. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 7 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Resonant inclusion models. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000063
- Evidence: pending
