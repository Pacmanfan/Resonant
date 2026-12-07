# Request: The packaged RESONANT refuses every demonstration on Fedora 41 and Fedora 42: in

**Request ID:** REQ-AUTO-20261207-001
**Source:** automation
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-12-07T09:20:44-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The packaged RESONANT refuses every demonstration on Fedora 41 and Fedora 42: in the package lane's clean-machine desktop images (run as root), 'resonant --run-demo <id> --demo-output /root/demo-run' stops before the run with 'output: the output folder is not writable', so the lane's clean-machine group fails at step 15 (demonstrations) on both. The readiness check in src/core/demo/DemoValidation.cpp (added in a7689f5e, 2026-12-04) judges the nearest existing folder above the output by its permission bits (owner, group or others write). On the Fedora images /root has mode 0550, which root can write to, so a writable location is refused. Ubuntu 24.04 (/root 0700) passes all 32 of 32 demonstrations. Found by tools/release/package_lane.sh clean-machine on the ZIP built from commit 408503bd (REQ-CHAT-20261206-029); logs: Resonant-worktrees/lf-release29/tmp/clean-machine/fedora-41/demo.txt and fedora-42/demo.txt.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: fails, is not
  - evidence: 'is not' [head]; 'fails' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found while verifying LumaForge Prompt 2 phase 8 packaging; the check is outside LumaForge (src/core/demo), not changed by that request.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found while verifying LumaForge Prompt 2 phase 8 packaging; the check is outside LumaForge (src/core/demo), not changed by that request.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000311
- Evidence: pending
