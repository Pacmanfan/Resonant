# Request: ## 9.2 Example library

Provide a set of scientifically meaningful starter struc

**Request ID:** REQ-CHAT-20261128-090
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:05-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 9.2 Example library

Provide a set of scientifically meaningful starter structures:

- Simple periodic acoustic medium.
- Layered acoustic structure.
- Helmholtz-resonator array.
- Membrane-resonator array.
- Graded acoustic structure.
- Defect-containing periodic structure.
- Acoustic focusing structure.
- Waveguide structure.

Each example must identify:

- Physical principle.
- Model fidelity.
- Applicable frequency range.
- Assumptions.
- Expected behavior.
- Validation reference.

Do not label an example a metamaterial if it does not demonstrate a defensible engineered-wave phenomenon.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Provide
  - evidence: 'Provide' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 17 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Starter structure library. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 17 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Starter structure library. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000223
- Evidence: pending
