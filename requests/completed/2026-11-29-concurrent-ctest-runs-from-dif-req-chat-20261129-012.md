# Request: Concurrent CTest runs from different tracks share one QStandardPaths test-mode s

**Request ID:** REQ-CHAT-20261129-012
**Source:** chat
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-11-29T15:48:26-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Concurrent CTest runs from different tracks share one QStandardPaths test-mode settings file (~/.qttest), so overlapping runs overwrite each other's saved settings and MainWindowTest.WorkspaceLayoutPersistsBetweenSessions fails in the cmake/build_and_ctest group for reasons unrelated to the change under test.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: fails
  - evidence: 'fails' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by Birch (REQ-CHAT-20261128-015 t2, 2026-11-29 20:32-20:46 UTC): the same case passed in the run's private-profile app/gui group. tools/verify_cmake_build.sh runs ctest --test-dir <tree> with the user's own HOME; agents' CMake pre-builds outside t2 run it too, so they overlap with another track's t2 cmake group. Fix: give the CTest run a private, per-run settings location (HOME / XDG_CONFIG_HOME under the build tree, as the app/gui group's private profiles do), with a test or check that tw

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by Birch (REQ-CHAT-20261128-015 t2, 2026-11-29 20:32-20:46 UTC): the same case passed in the run's private-profile app/gui group. tools/verify_cmake_build.sh runs ctest --test-dir <tree> with the user's own HOME; agents' CMake pre-builds outside t2 run it too, so they overlap with another track's t2 cmake group. Fix: give the CTest run a private, per-run settings location (HOME / XDG_CONFIG_HOME under the build tree, as the app/gui group's private profiles do), with a test or check that two concurrent runs do not share it.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000093
- Evidence: pending
