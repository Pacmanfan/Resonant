# Request: The Lanczos eigensolver misses members of degenerate mode clusters: mechanics lo

**Request ID:** REQ-CHAT-20261130-021
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-11-30T17:09:18-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The Lanczos eigensolver misses members of degenerate mode clusters: mechanics lowestEigenpairs (shift-invert Lanczos, used by solveModal and solveLayeredModal) can return fewer eigenpairs of a degenerate cluster than the model has, so modes are silently missing from the lowest-count result. Reproductions with existing APIs (bronze E 105 GPa, nu 0.34, rho 8800, one Solid20 layer, no supports): (1) a free hemispherical shell - LayeredBody with a Revolution surface whose profile is a quarter circle of radius 0.1 m from the pole (r = 0) to the equator, sweep 2 pi, wall 3 mm or 1.5 mm, 12 elements along, 64 around, 1 through - solveLayeredModal with count 12 returns 4 rigid-body modes (all below 0.01 Hz) instead of 6, then the n = 2 pair; the same body at 16 along x 32 around with count 18 returns all 6. (2) a free open cylinder - profile r = 0.1 m from z = 0 to 0.1 m, wall 2 mm, 12 along, 96 around, 1 through, count 18 - returns one mode of each circumferential pair (n = 2..7) instead of both. Expected: every member of a degenerate cluster within the requested count (6 rigid modes for a free body; both members of each n-pair of an axisymmetric body), or a stated warning when a cluster may be incomplete. Found while drafting Prompt 40 stage 3a (the singing bowl wall).

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: INVESTIGATION (confidence low)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests INVESTIGATION: no classifiable statement; recorded for investigation)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by the p40-fabricator track while drafting REQ-CHAT-20261130-011 (Prompt 40, REQ-CHAT-20261129-004); the bowl draft states the rigid-mode count it found instead of assuming six.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the p40-fabricator track while drafting REQ-CHAT-20261130-011 (Prompt 40, REQ-CHAT-20261129-004); the bowl draft states the rigid-mode count it found instead of assuming six.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000188
- Evidence: pending
