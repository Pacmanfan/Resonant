# ADR-000322: The completion gate does not count the work item's own earlier verdict

**Status:** ACCEPTED (process change; the owner's instruction of 2026-12-05 to process every ticket to completion is recorded as the human review in the work record)
**Date:** 2026-12-05
**Request:** REQ-CHAT-20261204-008 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-019 (completion gate), REQ-DEVOPS-020 (drift detection), amended
**Builds on:** ADR-000199 (completion verified through the tooling)

## Context

`scripts/completion_gate.py` fails a work item when `scripts/drift_detect.py`
reports any FAIL finding. One of drift's lifecycle findings is
UNVERIFIED_COMPLETION for a completed work item whose latest gate-record
verdict is not PASS. The gate evaluates exactly that verdict: it is the check
that writes it.

So once a FAIL verdict has been appended for a completed work item, every
later `completion_gate.py --record` finds that FAIL through drift, fails
because of it and appends another FAIL. The work item can never pass again,
and `completed` is terminal, so it cannot go back to `active` either. On
2026-12-04 this held WORK-000230 (REQ-CHAT-20261128-169): its tests had
passed on the current code (fingerprint match) and every other check passed,
but its gate record had a FAIL from an evaluation made while its notes named
another request's crashed run. The finished ticket could not be committed or
published.

## Decision

When the gate evaluates a work item, the drift check skips **that work item's
own gate-record verdict** (`drift_detect.check(exclude_gate_of=...)`). Every
other drift check still applies to it, including whether its evidence is
passing. Every other work item's verdict is still checked. A fresh
evaluation that passes every other check therefore records PASS. Every
earlier verdict stays in `evidence/gates/<WORK-ID>.json`: the record is
append-only and nothing is removed.

`drift_detect.py` on its own (the drift audit) is unchanged. It still reports
UNVERIFIED_COMPLETION for a completed work item whose latest verdict is FAIL,
until a new gate evaluation records PASS.

## Alternatives considered

- **Drift reads the newest PASS for the current fingerprint.** This also
  breaks the loop, but it hides a later FAIL from the standalone audit while
  that FAIL is still the newest verdict. Rejected: the audit should show the
  latest verdict.
- **Remove the FAIL entries from the gate record by hand.** This rewrites
  recorded verification history. Rejected: gate records are evidence and are
  append-only.
- **`--waive-gate`.** This is a human override for untested changes, not a
  way to recover tested work. Rejected.

## Consequences

- A completed work item whose latest verdict is FAIL can be evaluated again
  and recover on its merits. Its earlier FAIL verdicts stay recorded.
- The gate cannot pass a work item that fails any other check. The drift
  exclusion covers only the verdict the gate itself is about to replace.
- Covered by `scripts/tests/test_lifecycle_hardening.py`
  (`GateAndCommit.test_completed_work_recovers_from_its_own_earlier_fail`).
