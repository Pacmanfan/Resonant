# ADR-000326: Shared manifests are attributed line by line for removed and rewritten lines too

**Status:** ACCEPTED (process change; the owner's instruction of 2026-12-05 to process every ticket to completion is recorded as the human review in the work record)
**Date:** 2026-12-05
**Request:** REQ-CHAT-20261202-002
**Requirements:** REQ-DEVOPS-042 (change attribution from repository state), amended
**Builds on:** ADR-000090 (concurrent agents), ADR-000199

## Context

`commit_request.py` commits a `shared` manifest (`work/work.txt`,
`evidence/evidence.txt`, `docs/decisions/decisions.txt`) by id tokens:
`agent_process._attributed_content()` diffs HEAD against the working tree and
keeps the changed lines that name the request.

Added lines were already handled line by line. Removed and rewritten blocks
were all-or-nothing: unless every old line named the request, the old lines
were kept. `work.py transition` rewrites a row in place (`active` ->
`completed`). When WORK-000170 and WORK-000171, two adjacent rows of
requests 20261130-009 and -010, completed before either committed, the
changed block named both requests. Each commit added its completed row but
kept both old active rows. The track agent had to repair the manifest by
hand (`claim.py --snapshot --from-head` and a one-path commit, e108054).

## Decision

Removed and rewritten blocks are attributed line by line, as added lines are:
- an old line that names the request is removed (or replaced);
- an old line that does not is kept as committed;
- only the request's new lines are added.

Each of the two requests therefore replaces its own row, whatever else shares
the block. The second commit leaves the manifest equal to the working tree.

## Alternatives considered

- **Re-read the row by id and rebuild the manifest.** This needs knowledge of
  every manifest's format inside the commit tool. Rejected: the token rule
  already says which lines are whose.
- **Commit both requests' rows together.** This publishes another request's
  uncommitted work. Rejected (REQ-DEVOPS-042).

## Consequences

- No stale `active` row is left behind when requests complete together.
- A line that names this request is treated as this request's even when
  another request rewrote it. That was already true for single-line blocks;
  manifest rows name their own work item.
- Covered by `scripts/tests/test_process_concurrency.py`
  (`GitCommitBoundaries.test_two_requests_completing_together_each_replace_their_own_row`,
  `test_a_deleted_row_block_naming_two_requests_removes_only_the_committing_requests_row`).
  The adjacent foreign edit case (`test_shared_manifest_adjacent_foreign_edit_is_left_out`)
  still passes.
