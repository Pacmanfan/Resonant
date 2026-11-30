# Request: On master the CMake suite's CTest app run fails PythonUiTest.TheScriptEditorRuns

**Request ID:** REQ-CHAT-20261129-015
**Source:** chat
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-11-29T23:59:12-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> On master the CMake suite's CTest app run fails PythonUiTest.TheScriptEditorRunsScriptsAndSelectionsAndPointsAtErrors when run from the main checkout: test_python_console.cpp:170 expects ScriptEditor::userScriptDirectory() not to contain the source directory, and it does (Actual: true).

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
Conversational context: Seen in the lead's t2 run 20261129T232225-2709120 (main checkout, master after REQ-CHAT-20261129-012, 143e892): cmake/build_and_ctest exit 8, the single failure above; core/unit (1306) and the rest pass. REQ-012 moved the CTest profile out of the source tree with mktemp in TMPDIR; run_tests.py's isolated_env sets TMPDIR per job. Check what userScriptDirectory() resolves to under tools/verify_cmake_build.sh in the main checkout (source dir /home/dev/Resonant is also a string prefix of /home/dev/R

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Seen in the lead's t2 run 20261129T232225-2709120 (main checkout, master after REQ-CHAT-20261129-012, 143e892): cmake/build_and_ctest exit 8, the single failure above; core/unit (1306) and the rest pass. REQ-012 moved the CTest profile out of the source tree with mktemp in TMPDIR; run_tests.py's isolated_env sets TMPDIR per job. Check what userScriptDirectory() resolves to under tools/verify_cmake_build.sh in the main checkout (source dir /home/dev/Resonant is also a string prefix of /home/dev/Resonant-worktrees/... and other sibling folders; the CTest working directory is inside the source tree), fix the cause, and add a check. With REQ-CHAT-20261129-013 the cmake group moves to t3 and a periodic master run, which must pass.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000112
- Evidence: pending
