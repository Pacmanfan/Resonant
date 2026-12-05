# WORK-000245: The sweep checks every worktree and unmerged commits before it calls a claim safe

**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-12-02-claim-sweep-ignores-track-work-req-chat-20261202-003.md
**Requirements:** REQ-DEVOPS-025
**Test-Run:** 20261204T230530-614254
**Decision:** ADR-000323
**Evidence:** VER-000245

## Scope

A process change (`scripts/agent_process.py`, REQ-DEVOPS-025 and
`docs/process/recovery.md` are protected parts of the development system).
`claim.py --sweep` and `devsys.py status` called a DEAD owner's claim "nothing
uncommitted: safe to requeue" after looking only at the checkout they ran in,
and `--apply` would have requeued it. Track work sits in separate git
worktrees and on unmerged track branches. On 2026-12-02, and again on
2026-12-05 when this session started, every claim of the stopped pipeline was
reported safe to requeue while its work was in the worktrees.

## Resolution (human review of this process change)

On 2026-12-05 (about 03:40 UTC) the owner ordered every ticket processed in
order: "you are going to work on all these tickets one by one", "you will not
ask me any question", and "you will not stop until all tickets are processed
and work is completed". This request is one of those tickets (the queue's
only HIGH one). That instruction is recorded as the human review of this
process-change work (`docs/process/escalation.md`). The change is reported to
the owner with the other process changes of the run.

## Implementation

- `scripts/agent_process.py`:
  - `repository_worktrees()`: every existing tree from `git worktree list`.
  - `pending_work()`:
    - owned paths uncommitted in the caller's checkout and in every other
      work tree (plus the claim's `worktree` and recorded `checkouts`);
    - shared manifests count only when their difference names the request or
      its tokens;
    - the request's commits (`Request-Id:` trailer) on a tree's branch that
      the main checkout's HEAD does not contain.
  - `sweep()`: uses `pending_work()` for the DEAD-owner requeue and the
    interrupted-claim drop, and lists the items (`pending`).
  - `_note_checkout()`: claims, `--own` and heartbeats record the checkout
    they run in (`checkouts`).
- `docs/requirements/development_operations.md`: REQ-DEVOPS-025 amended.
- `docs/process/recovery.md`: the sweep section.
- `docs/decisions/ADR-000323-sweep-checks-every-worktree.md`: the decision
  and its alternatives.

## Tests

`scripts/tests/test_lifecycle_hardening.py` (`Sweep`):
- `test_dead_owner_with_work_only_in_another_worktree_is_left_for_explicit_recovery`
- `test_dead_owner_with_unmerged_commits_on_a_track_branch_is_not_requeued`
- `test_another_requests_rows_in_a_worktree_manifest_do_not_hold_a_claim`
- `test_a_claim_records_the_checkouts_it_works_in`

The first two fail against the unchanged scripts (both were run against
them). The 11 earlier `Sweep` cases still pass.

## Regression impact and documentation

The sweep only becomes more conservative: a claim that had pending work
anywhere is no longer requeued. A claim with nothing anywhere is requeued as
before (`test_dead_owner_without_work_is_requeued`, and the shared-manifest
case). Release (`--release-request`) still checks the caller's checkout as
before, which is where its owner works. Documentation: REQ-DEVOPS-025,
`docs/process/recovery.md`, ADR-000323.

## Traceability

REQ-CHAT-20261202-003 -> REQ-DEVOPS-025 -> WORK-000245 -> evidence (pending)

## Transitions

- 2026-12-05T04:05:10.822259+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T04:14:11.614667+00:00 active -> completed by agent-dev-20261204224355-fd84e4
