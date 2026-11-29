# Request: The Living Wave Engine demo is good, but the pacing is too slow. Resonant should

**Request ID:** REQ-CHAT-20261129-001
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-11-29T10:41:44-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The Living Wave Engine demo is good, but the pacing is too slow. Resonant should run the calculation so the user does not have to wait for the progress bar. The animation playback of the demo should be roughly twice as fast. The visualizations, framing and cinematic mode are really good; keep them. Look for ways to pick up the pace and redo the demo at a faster pace. Keep the old video. Start a new folder for video demonstrations so they are kept.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: PERFORMANCE (confidence high)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests PERFORMANCE: performance/resource problem in the request statement: faster, too slow)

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
- Work: WORK-000070
- Evidence: pending
