# WORK-000159: Requests created in a git worktree reach the shared inbox

**Test-Run:** 20261130T190012-4026255
**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-11-30-scripts-create-request-py-run--req-chat-20261130-004.md
**Requirements:** REQ-DEVOPS-014
**Decision:** ADR-000282
**Evidence:** VER-000150

## Scope

A process change (scripts/ is a protected part of the development system). The
request intake run inside a linked git worktree wrote the new request into that
worktree's own, untracked `requests/inbox`, invisible to every other agent;
its duplicate check and `--review-all` read only that private store. The intake
now resolves `requests/` through the main worktree, as the claims do. The
request was reclassified BUG -> PROCESS-CHANGE with
`scripts/create_request.py --reclassify` (the validator's own reading of its
text) before the protected tools were changed.

## Resolution (human review of this process change)

The lead (Cody) assigned the request on 2026-11-30 and relayed the owner's
approval of three process changes in these words: approved 'Evidence paths
(003), Request intake (004), Scripts cache (002)'. "Request intake (004)" is
this request. This approval, as relayed by the lead, is the human review of
this process-change work (`docs/process/escalation.md`).

## Implementation

- `scripts/agent_process.py` `create_request_files`: the inbox is
  `main_root(root)/requests/inbox` (was `root/requests/inbox`); the collision
  message names the holders with `rel()` (repository paths of either
  checkout) instead of a `relative_to` that failed for a worktree path.
- `scripts/create_request.py`: `STORE = proc.main_root(ROOT)`; the inbox,
  processing, the duplicate check (`open_duplicate`), `--review-all` and a
  relative `--file` use it; printed paths go through `shown()` (relative to
  the store or the checkout). Follow-ups already located their request
  through `locate_request` (the main worktree). The allocator, the intake
  lock and the classification are unchanged.
- `docs/requirements/development_operations.md` REQ-DEVOPS-014 amended: the
  request store is shared by every worktree; the intake writes to and reads
  from the main worktree's `requests/`.
- ADR-000282; rows in `DECISIONS.md` and `docs/decisions/decisions.txt`;
  `docs/process/chat-intake.md` says where a worktree's request lands.

## Tests

- `scripts/tests/test_submit_without_processing.py` `WorktreeIntake` (new,
  2 cases), each in a throw-away repository with a linked worktree:
  - a request created inside the worktree is written only to the main
    worktree's inbox (sidecar `file` is the repository path), and the main
    worktree claims it;
  - the duplicate check refuses, from the worktree, a statement submitted in
    the main worktree and vice versa; a follow-up given in the worktree
    reaches the shared file; `--review-all` and a relative `--file` from the
    worktree read the shared store.
- Both cases fail against the unfixed scripts (run on a scratch copy of
  `scripts/` with the HEAD versions of the two files: "0 != 1 : ['README.md']"
  - nothing in the shared inbox - and "0 != 7" - no duplicate seen).
- Run directly: `test_submit_without_processing` 11 cases OK;
  `test_process_concurrency.RequestIdAllocation` and
  `test_request_classification` 44 cases OK.

## Regression impact and documentation

- Affects only where intake writes and reads. In the main checkout
  `main_root` is the checkout itself, so nothing changes there; outside git it
  is the root, as before.
- Not changed (stated in ADR-000282): tools that only list `requests/`
  relative to their own root (`process_next_request.py`, `status_report.py`,
  `crash_evidence.py`, the inbox counts of `devsys.py`).
- The brief's workaround (create requests only from the main checkout) is no
  longer needed; the lead owns the brief.

## Traceability

REQ-CHAT-20261130-004 -> REQ-DEVOPS-014 -> WORK-000159 -> evidence (pending)

## Transitions

- 2026-11-30T16:52:15.418535+00:00 created in active by agent-dev-20261128230635-217366
- 2026-12-01T00:00:42.528613+00:00 active -> completed by agent-dev-20261128230635-217366
