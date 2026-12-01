# ADR-000284: Run-record copies in evidence carry no machine paths

**Status:** ACCEPTED (process change; the owner's approval of 2026-11-30, relayed by the lead, is recorded in the work record)
**Date:** 2026-11-30
**Request:** REQ-CHAT-20261130-003 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-048 (work and evidence tooling), amended
**Builds on:** ADR-000186 (tiered tests and run records), ADR-000199 (work and
evidence tooling)

## Context

`scripts/run_tests.py` writes a run record to the build tree
(`<build>/test-results/runs/<run id>.json`). `scripts/evidence.py` copies it
into `evidence/<VER>/run-<run id>.json` so that the committed evidence can be
checked after the build tree is gone (the completion gate reads either copy).

The copy was a byte copy. The run record names the machine it ran on: its
`build_dir` (an absolute path in the checkout or in a track's worktree), the
command line of a GUI test program (`xvfb-run ... <absolute path>/tests/app/...`)
and the log of every job (`<checkout>/tmp/...`). So all 177 copies committed
under `evidence/` carried the user's home directory and the layout of the
machine's worktrees, against the owner's rule that no machine paths appear in
evidence. The identity test that looks for such paths
(`scripts/tests/test_workers.py` `Identity`) skips `evidence/`, because run and
gate records state what ran where, so nothing caught it.

## Decision

The evidence copy of a run record is portable; the record in the build tree is
unchanged.

- `evidence.py` writes the copy from the parsed record with every string made
  portable: a path inside any worktree of this clone (this checkout, the main
  worktree and every linked worktree, from `git worktree list`) becomes
  repository-relative (`<worktree>/build/debug` -> `build/debug`, the worktree
  itself -> `.`), and any other path in the user's home directory starts with
  `~`. A path is replaced only as a whole path, longest first, so the main
  worktree `/x/Repo` never cuts a sibling `/x/Repo-worktrees/...`. Paths
  outside the home (`/tmp/...`, `/usr/...`) and every other field are kept.
  The copy keeps the run record's own JSON layout, so a copy differs from the
  original only on the lines that named the machine.
- `evidence.py redact-runs --check` lists the copies that still carry such
  paths (exit 1) and changes nothing; `evidence.py redact-runs --request <file>`
  rewrites them, registering each file in the request's claim first, like
  every file the tool writes. The copies already committed are rewritten once
  with it under this request.

The fields the completion gate reads (classification, tier, scope, jobs and
their statuses, the request fingerprint) are not paths and are unchanged, so a
run is verified from its portable copy exactly as before.

## Consequences

- New evidence carries no machine paths; the existing copies are redacted.
- A copy made by a track before it merged this change still carries its paths
  when it lands. `redact-runs --check` finds it and `redact-runs --request`
  fixes it in that track's request.
- The `Identity` scan still skips `evidence/` (gate records may legitimately
  name a command); enforcing the rule on evidence by a scan is left to a
  separate request.
- The host name in a run record is not a path and is kept.

## Verification

`scripts/tests/test_devsys_tooling.py`
`Orchestrator.test_the_evidence_copy_of_a_run_record_carries_no_machine_paths`:
a run record holding the forms seen in real records (build tree, a GUI
program's command line, a job log, a linked worktree's build tree, the home
directory, a sibling path that must stay, a path outside the home) is copied
by `evidence.py create`; the copy has none of the machine's paths, the expected
relative and `~` forms, and otherwise the same fields; the gate verifies the run
from the copy alone; a copy made before is found by `--check`, rewritten under
the request and then clean. The case fails against the previous `evidence.py`.
