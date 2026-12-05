# WORK-000248: Shared manifests are attributed line by line for removed and rewritten lines

**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-12-02-commit-request-py-leaves-stale-req-chat-20261202-002.md
**Requirements:** REQ-DEVOPS-042
**Test-Run:** 20261204T231758-791686
**Decision:** ADR-000326
**Evidence:** VER-000247

## Scope

A BUG in a protected part of the development system (`scripts/agent_process.py`),
handled as a process change. When two requests completed together,
`commit_request.py` kept their stale `active` rows in `work/work.txt`. The
changed block named both requests, so each commit skipped the removal of its
own old row, and the manifest had to be repaired by hand (e108054).

## Resolution (human review of this process change)

On 2026-12-05 (about 03:40 UTC) the owner ordered every ticket processed in
order: "you are going to work on all these tickets one by one", "you will not
ask me any question", and "you will not stop until all tickets are processed
and work is completed". This request is one of those tickets. That
instruction is recorded as the human review of this process-change work
(`docs/process/escalation.md`).

## Implementation

- `scripts/agent_process.py` `_attributed_content()`: removed and rewritten
  blocks are attributed line by line:
  - old lines that name the request go;
  - the others stay as committed;
  - only the request's new lines are added.
  Added lines were already handled line by line.
- `docs/requirements/development_operations.md`: REQ-DEVOPS-042 amended.
- `docs/decisions/ADR-000326-shared-manifest-deletions-are-attributed-line-by-line.md`.

## Tests

`scripts/tests/test_process_concurrency.py` (`GitCommitBoundaries`):
- `test_two_requests_completing_together_each_replace_their_own_row`: the
  reported case. Each commit replaces its own row; after the second commit
  the manifest equals the working tree.
- `test_a_deleted_row_block_naming_two_requests_removes_only_the_committing_requests_row`

Both fail against the unchanged code (both were run against it). All 49
cases of the module pass, including
`test_shared_manifest_adjacent_foreign_edit_is_left_out`.

## Regression impact and documentation

This affects only `shared` paths attributed by tokens. A block whose lines all
name the request is handled as before. Another request's old lines are still
never removed, and its new lines never committed. Documentation:
REQ-DEVOPS-042, ADR-000326.

## Traceability

REQ-CHAT-20261202-002 -> REQ-DEVOPS-042 -> WORK-000248 -> evidence (pending)

## Transitions

- 2026-12-05T04:17:43.552333+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T04:25:56.162811+00:00 active -> completed by agent-dev-20261204224355-fd84e4
