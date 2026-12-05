# ADR-000323: The sweep checks every worktree before it calls a claim safe

**Status:** ACCEPTED (process change; the owner's instruction of 2026-12-05 to process every ticket to completion is recorded as the human review in the work record)
**Date:** 2026-12-05
**Request:** REQ-CHAT-20261202-003 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-025 (failure recovery), amended
**Builds on:** ADR-000090 (concurrent agents, worktrees), ADR-000199 (liveness, the safe sweep)

## Context

`claim.py --sweep --apply` requeues the request of a verified-DEAD owner when
"nothing owned is uncommitted". `sweep()` asked `uncommitted_owned_paths()`,
which runs `git status` only in the checkout the sweep is invoked from. The
same flaw was in the interrupted-claim branch. Commits on an unmerged track
branch also counted as nothing pending.

Tracks work in their own git worktrees (a `Resonant-worktrees/<track>` directory beside the checkout).
On 2026-12-02 and again on 2026-12-05 the sweep from the main checkout called
every claim of the stopped pipeline "safe to requeue". About 5000 lines of
their work were uncommitted in the worktrees, and several finished tickets
existed only as commits on track branches. `--apply` would have requeued the
requests, archived the claims and freed their paths: the work would have
been orphaned.

## Decision

- `agent_process.pending_work(root, claim)` lists everything a requeue would
  lose:
  - owned paths uncommitted in the caller's checkout;
  - owned paths uncommitted in every other work tree: every tree
    `git worktree list` knows, plus the claim's `worktree` and recorded
    `checkouts`. A `shared` manifest counts only when its difference there
    names the request or one of its tokens, so another request's rows in that
    copy do not hold the claim;
  - the request's commits (`Request-Id:` trailer, written by
    `commit_request.py`) on a work tree's branch that the main checkout's HEAD
    does not contain.
- `sweep()` uses it for the DEAD-owner requeue and for dropping an
  interrupted claim. Each finding lists the pending items and where they are
  (`pending`).
- A claim records the checkouts its owner operations run in (`checkouts`:
  claim, `--own`, heartbeat).

## Alternatives considered

- **Only the claim's recorded worktree.** Claims made before this change
  record none, and a track worktree made by hand (`git worktree add`) is never
  recorded. Rejected as the only source; it is used in addition to
  `git worktree list`.
- **Refuse to sweep while linked worktrees exist.** Safe, but it removes the
  repair the sweep exists for. Rejected.

## Consequences

- A DEAD owner whose work is in a worktree, or committed on an unmerged
  branch, is left for explicit recovery (`--recover-request`) instead of being
  requeued.
- The sweep runs a `git status` and a `git log` per claim and work tree. That
  is a few hundred milliseconds with a dozen claims and worktrees.
- `devsys.py status` shows the same verdicts, because it reads the sweep.
- Covered by `scripts/tests/test_lifecycle_hardening.py` (`Sweep`): work only
  in another worktree, unmerged commits on a track branch, another request's
  manifest rows in a worktree, recorded checkouts.
