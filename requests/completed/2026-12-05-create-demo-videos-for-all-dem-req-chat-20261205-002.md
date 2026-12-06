# Request: Create demo videos for all demos

**Request ID:** REQ-CHAT-20261205-002
**Source:** chat
**Type:** DOCUMENTATION
**Priority:** HIGH
**Created:** 2026-12-05T22:08:56-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Create demo videos for all demos

## Classification

- Type: DOCUMENTATION (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: DOCUMENTATION (override)
  - final_type: DOCUMENTATION
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: override DOCUMENTATION accepted (text alone suggests FEATURE: request statement is framed as feature: Create)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate documentation per classification; derive requirement and verify.
Conversational context: Owner (chat, 2026-12-06 UTC): "rebuild and update all documentation to cover all new features and demonstrations. Create demo videos for all demos. Update the github main page and text for Resonant to include new features." Every demonstration (23, A-W) recorded with the application's own recorder (resonant --run-demo <id> --demo-video, VIDEO_PRODUCTION_GUIDE.md): narrated, checked by ffprobe, with its presentation package. The videos are too large to commit (about 1.5 h of 1080p video); they ar

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner (chat, 2026-12-06 UTC): "rebuild and update all documentation to cover all new features and demonstrations. Create demo videos for all demos. Update the github main page and text for Resonant to include new features." Every demonstration (23, A-W) recorded with the application's own recorder (resonant --run-demo <id> --demo-video, VIDEO_PRODUCTION_GUIDE.md): narrated, checked by ffprobe, with its presentation package. The videos are too large to commit (about 1.5 h of 1080p video); they are written outside the repository.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000268
- Evidence: pending
