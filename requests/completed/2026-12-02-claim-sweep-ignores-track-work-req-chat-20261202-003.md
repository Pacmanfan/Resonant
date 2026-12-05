# Request: Claim sweep ignores track worktrees and can orphan a dead owner's work: devsys.p

**Request ID:** REQ-CHAT-20261202-003
**Source:** chat
**Type:** PROCESS-CHANGE
**Priority:** HIGH
**Created:** 2026-12-02T12:24:52-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> Claim sweep ignores track worktrees and can orphan a dead owner's work: devsys.py status and claim.py --sweep report 'owner DEAD; nothing uncommitted: safe to requeue' for claims whose uncommitted work sits in a separate git worktree, and --sweep --apply would then requeue the request, archive the claim and free its paths. Cause (confirmed 2026-12-02 by the sweep track): scripts/agent_process.py sweep() computes pending = uncommitted_owned_paths(root, c, ...) (line ~1504), which runs git status only in the checkout the sweep is invoked from (path_is_modified -> git() with cwd=checkout_root(root)); the claim's worktree field is set only by claim.py --create-worktree and is ignored by uncommitted_owned_paths anyway. The interrupted-claim branch (lines ~1515-1524) has the same flaw, and commits on an unmerged track branch also count as nothing pending. Demonstrated on a live claim with 31 owned paths: 0 uncommitted seen from the main checkout, 26 from its worktree. On 2026-12-02 the sweep reported all 24 claims of the stopped pipeline as safe to requeue while about 5000 lines of their work were uncommitted in 12 worktrees. Expected: the sweep and status check every worktree of the repository (git worktree list, or the claim's recorded worktree) and count unmerged commits on the owner's branch before calling a claim safe to requeue or dropping it; claim.py records the worktree a claim works in; tests cover a DEAD owner whose work is only in another worktree.

## Classification

- Type: PROCESS-CHANGE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: PROCESS-CHANGE (override)
  - final_type: PROCESS-CHANGE
  - heuristic_type: PROCESS-CHANGE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as process-change: claim.py, scripts/agent_process.py
  - evidence: 'scripts/agent_process.py' [head]; 'claim.py' [head]; 'claim.py' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate process-change per classification; derive requirement and verify.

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
- Work: WORK-000245
- Evidence: pending
