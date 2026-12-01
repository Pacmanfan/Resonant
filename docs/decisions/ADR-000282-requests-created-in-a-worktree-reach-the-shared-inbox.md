# ADR-000282: Requests created in a git worktree reach the shared inbox

**Status:** ACCEPTED (process change; the owner's approval of 2026-11-30, relayed by the lead, is recorded in the work record)
**Date:** 2026-11-30
**Request:** REQ-CHAT-20261130-004 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-014 (unified request intake), amended
**Builds on:** ADR-000090 (concurrent agents: shared claims, ids and locks),
ADR-000150 (submit without processing), ADR-000173 (request classification)

## Context

Each track works in its own git worktree of the repository. The claims, the
id allocator, the locks and the roster are shared by every worktree: they live
under the main worktree, found with `git rev-parse --git-common-dir`
(`scripts/agent_process.py` `main_root`). The request store `requests/` is
shared state of the same kind. `scripts/claim.py` already looks requests up
there (`locate_request`), but the intake did not:

- `scripts/create_request.py` named its inbox `<root>/requests/inbox`, where
  `<root>` is the worktree it runs in;
- `scripts/agent_process.py` `create_request_files` wrote the new files there.

So a request created inside a worktree was written to that worktree's own
`requests/inbox`, untracked and invisible to every other agent. On 2026-11-29
a request created in a track's worktree was deleted with the worktree's
scratch, which led to a duplicate request and a mistaken rejection. The
workaround since then has been to create requests only from the main checkout.

The duplicate check (`open_duplicate`) and `--review-all` read the worktree's
`requests/` too, so from a worktree they missed every open request.

## Decision

The intake resolves `requests/` the way the claims are resolved: through the
main worktree of the clone (`agent_process.main_root`).

- `create_request_files` creates the files in the main worktree's
  `requests/inbox` (in a plain checkout that is the checkout itself; outside
  git it is the root, as before).
- `create_request.py` takes its inbox, the duplicate check, `--review-all` and
  a relative `--file` from the same store, and prints paths relative to it.
  Follow-ups already found their request through `locate_request` and are
  unchanged.
- The id allocator, the intake lock and the classification are unchanged.

## Consequences

- A request submitted from any worktree is at once in the shared inbox, where
  `scripts/claim.py` and every other agent see it; the duplicate check covers
  every open request whatever worktree it runs in.
- The rule "create requests only from the main checkout" is no longer needed.
- Other tools that list `requests/` relative to their own root
  (`process_next_request.py`, `status_report.py`, `crash_evidence.py`,
  `devsys.py` inbox counts) are not changed by this decision. They read and
  do not create requests; they remain to be aligned by a separate request if
  a worktree needs them.

## Verification

`scripts/tests/test_submit_without_processing.py` `WorktreeIntake`: a request
created inside a linked worktree is written only to the main worktree's inbox,
is claimed from the main worktree, is refused as a duplicate when submitted
again from either worktree, and takes a follow-up from the worktree.
