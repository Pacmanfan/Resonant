# Request: Change Resonant's own licence to the LGPL: the owner said "we're going to make t

**Request ID:** REQ-CHAT-20261207-001
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-07T11:08:00-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Change Resonant's own licence to the LGPL: the owner said "we're going to make this LGPL license" (2026-12-07), replacing the MIT decision of 2026-11-28. Record the decision, the licence texts and every place that names the licence.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests INVESTIGATION: no classifiable statement; recorded for investigation)

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Owner decision in chat on 2026-12-07 together with: No one asked for Fedora - build a release to post on github for Ubuntu.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner decision in chat on 2026-12-07 together with: No one asked for Fedora - build a release to post on github for Ubuntu.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000312
- Evidence: pending
