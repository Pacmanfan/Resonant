# Request: A Living Wave Engine GUI test depends on wall-clock timing and fails under load:

**Request ID:** REQ-CHAT-20261202-005
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-02T14:48:06-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> A Living Wave Engine GUI test depends on wall-clock timing and fails under load: LivingWaveEngineUi.ThePlaybackLineStatesTheTrueRateAndARecordingFollowsTheVideoClock (tests/app/test_living_wave_engine_ui.cpp, from commit 5780902) waits 250 ms and then watches for a playback segment; when that wait takes longer than about 1 s on a loaded machine, the segment has already finished before the test starts watching, and the case fails. It was reported FLAKY in t2 runs 20261130T192548 (p39-lwe) and 20261202T123058-42631 (p31) at load 45 and above, and passed when run alone each time. Expected: the test waits for the segment by an event or by the engine's own clock, not by wall-clock sleeps, so it passes under any load.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: fails
  - evidence: 'fails' [head]; 'fails' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.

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
- Work: WORK-000195
- Evidence: pending
