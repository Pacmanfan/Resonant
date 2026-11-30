# Request: The Living Wave Engine demo shows its captions on screen twice: once smaller in 

**Request ID:** REQ-CHAT-20261129-003
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-11-29T11:58:52-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The Living Wave Engine demo shows its captions on screen twice: once smaller in the provenance (Explanatory/Computed) box, and again much larger, overlaid on the screen in a bigger font. Remove the larger text and leave the text in the explanatory box. Re-render the Living Wave demo with only the smaller caption text in the box near the bottom.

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

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000115
- Evidence: pending
