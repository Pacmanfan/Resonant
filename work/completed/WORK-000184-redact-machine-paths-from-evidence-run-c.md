# WORK-000184: Redact machine paths from evidence run copies written before the evidence-paths fix

**Test-Run:** 20261202T122013-4178305
**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-11-30-evidence-run-copies-written-be-req-auto-20261130-001.md
**Requirements:** REQ-DEVOPS-048
**Decision:** ADR-000284
**Evidence:** VER-000180

## Scope

Redact machine paths from evidence run copies written before the evidence-paths fix

Root cause: the run-record copies under `evidence/<VER>/run-<id>.json` were
written by tracks whose worktree had not yet merged the portable-copy change of
`scripts/evidence.py` (REQ-CHAT-20261130-003, ADR-000284); they landed on master
after the one-time redaction of that request, carrying each track's build tree,
GUI test command lines and job logs as absolute home-directory paths. ADR-000284
("Consequences") names this case and its remedy: `redact-runs --check` finds
such a copy and `redact-runs --request` rewrites it under a request. The tool
and the requirement (REQ-DEVOPS-048) are correct and unchanged; this is a data
repair. No requirement text, ADR or script changes.

## Implementation

- `python3 scripts/evidence.py redact-runs --request <this request>` rewrote the
  20 run-record copies that still carried machine paths (each registered in
  this request's claim by the tool first): VER-000151 (3 copies), 152, 153, 154,
  155, 158, 159, 160, 161, 162, 163, 167, 168, 169 (2), 170 (2) and 171. Each
  copy changes only on its path lines (60 lines in all: `build_dir`, the GUI
  program's `command`, job `log` paths), now repository-relative.
- The request listed 16 VER directories; at claim time `--check` listed 22
  copies (VER-000167 and VER-000171 had landed since). The two copies under
  VER-000156 and VER-000164 were registered to REQ-CHAT-20261128-163, which
  redacted them with the same tool and published them (master 5ffee56) before
  this request ran; `redact-runs` rewrites as a whole and refuses while another
  request owns a listed copy, so this request waited for that publish.

## Tests

- No code changed, so no test was added; the behaviour is covered by the
  existing `scripts/tests/test_devsys_tooling.py`
  `Orchestrator.test_the_evidence_copy_of_a_run_record_carries_no_machine_paths`
  (REQ-DEVOPS-048).
- `python3 scripts/evidence.py redact-runs --check`: 22 copies before, 0 after
  (exit 0); no file under `evidence/` contains a home-directory path.
- Content check of every changed copy against a snapshot taken before (scratch
  script, not committed): each copy is exactly the tool's portable form of its
  old record, holds no home-directory path, and keeps run_id, classification,
  tier, scope, started_at, request_fingerprint, allow_stale and every job's
  status and case counts: 22 changed (20 here, 2 under REQ-163), 0 mismatches.
- Completion gate (`completion_gate.py --work W --json`, no record) on the 18
  completed work items whose evidence holds these copies (WORK-000132, 133,
  134, 146, 149, 151, 152, 153, 154, 155, 156, 157, 160, 164, 165, 169, 178,
  179), run in a worktree without a build tree so each run is read from its
  evidence copy: PASS before and PASS after, with identical FAIL lists and
  identical findings for every linked test run.
- t2 for this request (static groups only: evidence and work records are not
  code) linked below as **Test-Run:**.

## Regression impact and documentation

- Only committed evidence files change; the completion gate reads the same
  verdict-bearing fields from them (verified above). No code, test or
  configuration is touched.
- Documentation: none changed. `docs/process/build-contract.md` and ADR-000284
  already describe the portable copy and `redact-runs`, including this
  late-landing case.
- Left open (outside this request's scope): nothing fails a test run when a
  copy with machine paths lands again (the `Identity` scan skips `evidence/`);
  ADR-000284 leaves enforcing the rule by a scan to a separate, process-change
  request.

## Traceability

REQ-AUTO-20261130-001 -> REQ-DEVOPS-048 (ADR-000284) -> WORK-000184 -> VER-000180 (t2 run 20261202T122013-4178305)

## Transitions

- 2026-12-01T00:54:42.332339+00:00 created in active by agent-dev-20261130195356-b7f10a
- 2026-12-02T17:23:19.908207+00:00 active -> completed by agent-dev-20261130195356-b7f10a
