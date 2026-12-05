# Request: # PART X — EXPAND THE DEMONSTRATION CATALOG

Preserve demonstrations A–H.

Audit

**Request ID:** REQ-CHAT-20261128-047
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:36:01-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART X — EXPAND THE DEMONSTRATION CATALOG

Preserve demonstrations A–H.

Audit them against the new visualization system.

Update them where appropriate without changing their scientific objectives.

The existing catalog is:

A. Resonant overview.

B. Acoustic focusing.

C. Passive acoustic focusing.

D. Mechanical resonance.

E. RF antenna engineering.

F. Inverse design.

G. Experimental correlation.

H. Python automation.

Demo G is currently partial. Its synthetic measurement data can now support a more complete laboratory calibration and independent validation sequence.

Implement this where the available laboratory capabilities support it.

Never use the calibration dataset as its own independent validation dataset.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Implement, capabilities, objectives
  - evidence: 'objectives' [body]; 'Implement' [body]; 'capabilities' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 15 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Upgrade demos A-H. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 15 of 24 of Prompt 29 (REQ-CHAT-20261128-033, Demo Studio evolution and scientific video production): Upgrade demos A-H. Extends Demo Studio (commit 5e62735) and builds on Prompt 28's visualization engine; the demonstration schema and timeline are owned by one request at a time.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000226
- Evidence: pending
