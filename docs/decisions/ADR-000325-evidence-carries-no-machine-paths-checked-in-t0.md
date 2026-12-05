# ADR-000325: Evidence carries no machine paths, checked in the static tier

**Status:** ACCEPTED (process change; the owner's instruction of 2026-12-05 to process every ticket to completion is recorded as the human review in the work record)
**Date:** 2026-12-05
**Request:** REQ-CHAT-20261202-004 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-048 (work and evidence tools), amended
**Builds on:** ADR-000284 (portable run record copies), ADR-000285 (repository-content checks run on every run)

## Context

`evidence.py create` writes run record copies without machine paths
(ADR-000284). `redact-runs` made the 22 older copies portable
(REQ-AUTO-20261130-001). ADR-000284 left the preventive check to a separate
process change: the repository Identity scan (`test_workers.Identity`) skips
`evidence/`. So a copy made some other way, or an evidence note written by
hand with a machine path in it, would land unnoticed.

## Decision

- `evidence.py check-paths` applies the rules of `portable()`, the same ones
  `redact-runs` uses, to every file of `evidence/` that git would commit
  (tracked, or new and not ignored). Run record copies are compared as their
  portable copy would be written; any other text file is compared as text.
  It lists each file that carries a path of this machine and exits 1.
- `evidence.py create` redacts the command, result and notes it writes into
  a record by the same rules. The usual way a machine path got in was a
  command naming the request by its absolute path; the check's first run
  found two such records (VER-000245, VER-000246), which were corrected.
- The static tier runs it on every run, as the group `audits/evidence_paths`
  of `scripts/test_manifest.json` (t0, no inputs, so never CACHED).

## Consequences

- A machine path in evidence fails the next t2 of any request, with the file
  named and the way to fix it.
- The check reads the evidence files: a fraction of a second for about 800
  files.
- Covered by
  `test_devsys_tooling.Orchestrator.test_check_paths_finds_machine_paths_in_any_file_git_would_commit_under_evidence`.
