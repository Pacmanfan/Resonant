# Request: The hand bell reference mesh is not converged around the circumference: with Han

**Request ID:** REQ-CHAT-20261130-020
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-11-30T17:08:37-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The hand bell reference mesh is not converged around the circumference: with HandBell::reference() (24 elements around, 1 through the wall) handBellModes gives the prime (n=2, m=0) at 793.24 Hz against 772.51 Hz with 64 around (+2.7 %), n=3 at 2178.69 against 2102.28 Hz (+3.6 %) and n=4 at 4090.93 against 3903.53 Hz (+4.8 %); 48 around is within 0.25 % of 64. Two elements through the wall move n=1 by 2.5 % (325.10 -> 316.95 Hz) and the others by at most 0.3 %. Every degenerate n-pair is present (no member missed). Fix: refine the reference mesh (48 around and 2 through, or what a convergence study shows), add a mesh-convergence test that fails when the reference mesh is more than 0.5 % from a finer one, and re-derive every quoted partial (demos/manifest.json, the demonstration's narration, the documents) from the solver. Found in a scratch check asked for by the lead (probe: tmp/p30/bellcheck/probe.cpp).

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: Fix, fails, is not
  - evidence: 'is not' [head]; 'Fix' [head]; 'fails' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000185
- Evidence: pending
