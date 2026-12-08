# Request: Build a release of Resonant for Ubuntu and post it on GitHub: the owner said "No

**Request ID:** REQ-CHAT-20261207-002
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-07T11:08:01-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Build a release of Resonant for Ubuntu and post it on GitHub: the owner said "No one asked for Fedora - build a release to post on github for Ubuntu" (2026-12-07). The Linux ZIP built from a committed tree under the LGPL licence, verified by the package lane on Ubuntu, published as a GitHub release with its checksum and the LGPL corresponding sources.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Build a 
  - evidence: 'Build a ' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Fedora is not a target the owner asked for; the release is for Ubuntu (24.04, the clean-machine image that passes).

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Fedora is not a target the owner asked for; the release is for Ubuntu (24.04, the clean-machine image that passes).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000314
- Evidence: pending
