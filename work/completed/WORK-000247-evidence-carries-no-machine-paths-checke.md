# WORK-000247: Evidence carries no machine paths, checked in the static tier

**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-12-02-evidence-run-copies-with-machi-req-chat-20261202-004.md
**Requirements:** REQ-DEVOPS-048
**Test-Run:** 20261204T232202-1021835
**Decision:** ADR-000325
**Evidence:** VER-000248

## Scope

A process change (`scripts/evidence.py`, `scripts/test_manifest.json` and
`scripts/tests` are protected). The repository Identity scan skips
`evidence/`, so a run record copy or an evidence note holding a machine path
could land unnoticed. ADR-000284 left the preventive check to this request.

## Resolution (human review of this process change)

On 2026-12-05 (about 03:40 UTC) the owner ordered every ticket processed in
order: "you are going to work on all these tickets one by one", "you will not
ask me any question", and "you will not stop until all tickets are processed
and work is completed". This request is one of those tickets. That
instruction is recorded as the human review of this process-change work
(`docs/process/escalation.md`).

## Implementation

- `scripts/evidence.py`:
  - `evidence_files_with_machine_paths()`: every file of `evidence/` that git
    would commit (tracked, or new and not ignored), compared with its
    portable form by the `portable()` rules of `redact-runs`. A run record
    copy is compared as JSON; any other text file as text.
  - `check-paths` lists the files and exits 1.
  - `create()` redacts the command, result and notes it writes into the
    record by the same rules.
- `scripts/test_manifest.json`: the t0 group `audits/evidence_paths` runs
  `scripts/evidence.py check-paths` on every run. It has no inputs, so it is
  never CACHED.
- `docs/requirements/development_operations.md`: REQ-DEVOPS-048 amended.
- `docs/decisions/ADR-000325-evidence-carries-no-machine-paths-checked-in-t0.md`.

## Tests

`scripts/tests/test_devsys_tooling.py`:
`Orchestrator.test_check_paths_finds_machine_paths_in_any_file_git_would_commit_under_evidence`.
It covers:
- a tracked note and a new run record copy that each carry a machine path
  (the checkout and the home directory) are both listed, with exit 1;
- once portable, and with paths that are not this machine's
  (`/opt/tool`, a sibling directory of the checkout), the check passes.

Its first t2 run found two real cases: the evidence records VER-000245 and
VER-000246, written earlier the same day, named their request by its
absolute path in the Command line. So:
- `evidence.py create` now redacts the command, result and notes with the
  same rules. Test:
  `test_devsys_tooling.Orchestrator.test_an_evidence_record_names_the_request_without_a_machine_path`,
  which fails without the redaction (checked).
- The two records were corrected here: the request path is now
  repository-relative.

## Regression impact and documentation

One new t0 group, a fraction of a second. Nothing else changes.
Documentation: REQ-DEVOPS-048, ADR-000325, and the `evidence.py` module
documentation.

## Traceability

REQ-CHAT-20261202-004 -> REQ-DEVOPS-048 -> WORK-000247 -> evidence (pending)

## Transitions

- 2026-12-05T04:09:27.172423+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T04:30:01.080128+00:00 active -> completed by agent-dev-20261204224355-fd84e4
