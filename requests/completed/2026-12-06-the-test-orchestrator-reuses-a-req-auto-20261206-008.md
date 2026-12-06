# Request: The test orchestrator reuses a cached core/unit run after a demonstration's sequ

**Request ID:** REQ-AUTO-20261206-008
**Source:** automation
**Type:** PROCESS-CHANGE
**Priority:** NORMAL
**Created:** 2026-12-06T06:18:30-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The test orchestrator reuses a cached core/unit run after a demonstration's sequence changed: scripts/test_manifest.json lists the core suite's inputs as examples/** and the .pri files, but the core tests also load demos/** at run time (DemoNarration, the demo library). In the t2 runs of REQ-AUTO-20261206-005 and REQ-AUTO-20261206-007 core/unit was CACHED, so DemoNarration.EveryBundledDemonstrationIsNarratedHonestly never ran against their new narration, and both were committed with narration over 240 characters and a number in an uncaptioned pause text; REQ-AUTO-20261206-006's t2 found it. The core suite's inputs should include demos/** (and any other directory its tests read).

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: override PROCESS-CHANGE accepted (text alone suggests FEATURE: request statement is framed as feature: should include)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate process-change per classification; derive requirement and verify.
Conversational context: Found by the agent in t2 run 20261206T055450-428107 of REQ-AUTO-20261206-006; the narration itself is corrected in that request. test_manifest.json is a protected artifact: a PROCESS-CHANGE request.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the agent in t2 run 20261206T055450-428107 of REQ-AUTO-20261206-006; the narration itself is corrected in that request. test_manifest.json is a protected artifact: a PROCESS-CHANGE request.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000278
- Evidence: pending
