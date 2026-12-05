# Request: Two more listener registries can call a listener after it was removed, the same 

**Request ID:** REQ-AUTO-20261202-001
**Source:** automation
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-02T11:27:03-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Two more listener registries can call a listener after it was removed, the same lifetime defect that corrupted the heap of the core tests (fixed for job listeners in ADR-000295). EventBus::unsubscribe and Logger::removeSink erase the entry and return at once while another thread may already be calling a copy of that listener: publish() and log() copy their listener lists and call them with no lock held, and several threads may publish or log at the same time. Today's subscribers are safe by construction (the automation event stream captures a shared pointer; the GUI's event listener touches its owner only for material events, which are published on the owner's thread), but the Analysis panel's log sink posts to the panel from any thread: if the panel is destroyed while a worker thread logs (a job ending as the main window closes), the sink calls QMetaObject::invokeMethod on a destroyed object. Make unsubscribe and removeSink wait for calls in progress on other threads (allowing a listener to remove itself from inside its call), with tests that hold a listener inside its call so they fail every time against the old code.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: corrupted, defect, fixed
  - evidence: 'defect' [head]; 'corrupted' [head]; 'fixed' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found while fixing REQ-CRASH-20261130-001 (WORK-000177, ADR-000295) by the crash track; the claims were checked against src/core/services/EventBus.cpp, src/core/foundation/Log.cpp and src/app/AnalysisPanel.cpp on 2026-12-02.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found while fixing REQ-CRASH-20261130-001 (WORK-000177, ADR-000295) by the crash track; the claims were checked against src/core/services/EventBus.cpp, src/core/foundation/Log.cpp and src/app/AnalysisPanel.cpp on 2026-12-02.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000264
- Evidence: pending
