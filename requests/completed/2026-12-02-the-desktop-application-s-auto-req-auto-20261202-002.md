# Request: The desktop application's automation test fails in every t2 run from the crash t

**Request ID:** REQ-AUTO-20261202-002
**Source:** automation
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-02T14:28:08-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The desktop application's automation test fails in every t2 run from the crash track's worktree. test_the_desktop_application_serves_the_same_protocol_and_cleans_up_on_a_signal (python/tests/test_automation_api.py, run by the core test PythonApi.ThePackageTestsPassAgainstThisBuildsModule) makes the application's XDG_RUNTIME_DIR with tempfile.mkdtemp() under the test runner's TMPDIR. scripts/run_tests.py keeps its scratch inside the checkout while <checkout>/tmp/tr/<id> plus 8 characters fits its 60-character socket budget; the worktree Resonant-worktrees/crash meets that budget exactly (longer worktree names fall back to /tmp/art-...), so the runtime directory is 86 characters long and $XDG_RUNTIME_DIR/resonant/automation.sock no longer fits the 107 bytes of sun_path. The application prints 'automation server: the socket path is too long' and exits with status 1 before it reports its server, and the test fails with 'the application did not report its automation server' (t2 runs 20261202T134609-603558 and 20261202T141722-856809 of REQ-CRASH-20261130-001; reproduced by hand with the same 86-character path; with a short TMPDIR the test passes in 7 s). The test also discards the application's stderr, which hid the reason. Make the test choose a runtime directory whose socket path fits (TMPDIR when it fits, else a short directory under /tmp, as run_tests' own fallback does), assert that it fits, and keep the application's output for the failure message.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: failure
  - evidence: 'failure' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Diagnosed by the crash track (Sage) while verifying REQ-CRASH-20261130-001; the lead (Cody) asked for this request and authorised its claim (MSG-a354de27e0).

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Diagnosed by the crash track (Sage) while verifying REQ-CRASH-20261130-001; the lead (Cody) asked for this request and authorised its claim (MSG-a354de27e0).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000244
- Evidence: pending
