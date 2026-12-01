# WORK-000161: Run-record copies in evidence carry no machine paths

**Test-Run:** 20261130T190015-4027582
**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-11-30-the-test-run-records-that-scri-req-chat-20261130-003.md
**Requirements:** REQ-DEVOPS-048
**Decision:** ADR-000284
**Evidence:** VER-000157

## Scope

A process change (scripts/ is a protected part of the development system). The
run records that `scripts/evidence.py` copied into `evidence/<VER>/run-<id>.json`
were byte copies of the build tree's record, which names the machine: its build
tree, the GUI test program's command line and every job's log, all absolute
paths under the user's home and the worktrees' layout. Every one of the 177
committed copies carried them. The copy is now portable and the committed
copies are redacted. The request was reclassified BUG -> PROCESS-CHANGE with
`scripts/create_request.py --reclassify` before the protected tools were
changed.

## Resolution (human review of this process change)

The lead (Cody) assigned the request on 2026-11-30 and relayed the owner's
approval of three process changes in these words: approved 'Evidence paths
(003), Request intake (004), Scripts cache (002)'. "Evidence paths (003)" is this request.
This approval, as relayed by the lead, is the human review of this
process-change work (`docs/process/escalation.md`).

## Implementation

- `scripts/evidence.py`:
  - `machine_prefixes(root)`: every worktree of the clone (this checkout,
    `main_checkout`, `git worktree list`), as given and resolved, maps to the
    repository-relative form; the home directory maps to `~`; longest first.
  - `portable(value, prefixes)`: every string of the record (keys too); a
    prefix is replaced only as a whole path (not preceded by a path character,
    `<prefix>/rest` -> `rest`, the prefix alone -> `.`), so `/x/Repo` never cuts
    `/x/Repo-worktrees`.
  - `attach_run` writes the portable JSON in the layout `run_tests.py` uses
    (`indent=1`); a record that is not JSON is still copied as before.
  - `redact-runs --check` lists copies with machine paths (exit 1, writes
    nothing); `redact-runs --request <file>` registers each changed copy in the
    request's claim and rewrites it.
- The 177 copies under `evidence/*/run-*.json` were rewritten with
  `redact-runs --request` under this request: 711 lines, each a `build_dir`, a
  GUI command line or a job log; `--check` then reports 0 and a search of
  `evidence/` for home-directory paths finds none. Every copy round-trips through
  `json.dumps(..., indent=1)` byte for byte before the change, so no other line
  moved.
- `docs/requirements/development_operations.md` REQ-DEVOPS-048 amended;
  `docs/process/build-contract.md` says the copy is portable; ADR-000284 and
  its rows in `DECISIONS.md` and `docs/decisions/decisions.txt`.

## Tests

- `scripts/tests/test_devsys_tooling.py`
  `Orchestrator.test_the_evidence_copy_of_a_run_record_carries_no_machine_paths`
  (new): a real run in a throw-away project whose build-tree record is given
  the forms seen in real records (a GUI command line, a job log in the main
  worktree, a linked worktree's build tree, a profile in the home directory, a
  sibling path and a path outside the home that must stay); the copy made by
  `evidence.py create` has none of the machine's paths, the expected
  repository-relative and `~` forms, and every other field equal; the gate
  passes from the copy alone after the build tree's record is deleted; a copy
  committed by the old tool is listed by `redact-runs --check` (exit 1), is not
  rewritten without `--request`, is rewritten and registered with it, and
  `--check` is then clean.
- The case fails against the previous `evidence.py` (run on a scratch copy of
  `scripts/` with the HEAD version: the copy contained the project's absolute
  path).
- Run directly: `test_devsys_tooling.Orchestrator` 8 cases OK.

## Regression impact and documentation

- The gate reads classification, tier, scope, job statuses and the request
  fingerprint from a run record; none is a path, so verification from a copy is
  unchanged (the test's gate run shows it).
- Copies a track made before merging this change still carry its paths when
  that track lands; `redact-runs --check` finds them (announced to all).
- `Identity` still skips `evidence/`; enforcing the rule there by a scan is
  left to a separate request (ADR-000284).

## Traceability

REQ-CHAT-20261130-003 -> REQ-DEVOPS-048 -> WORK-000161 -> evidence (pending)

## Transitions

- 2026-11-30T17:11:04.335742+00:00 created in active by agent-dev-20261128230635-217366
- 2026-12-01T00:01:39.517427+00:00 active -> completed by agent-dev-20261128230635-217366
