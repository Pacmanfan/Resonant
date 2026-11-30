# Request: The Helmholtz resonator in the struck hand bell's chain (REQ-CHAT-20261129-009, 

**Request ID:** REQ-CHAT-20261129-010
**Source:** chat
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-11-29T15:06:45-05:00
**Status:** rejected
**Attachments:** - none

## Original User Statement

> The Helmholtz resonator in the struck hand bell's chain (REQ-CHAT-20261129-009, commit 23c8ea9) creates energy: with the reference bell the cantilever receives about 843 nJ while the bell's sound delivers only about 117 nJ at the resonator's mouth. The cavity drives the beam one-way; near their common 793 Hz resonance the beam loads the cavity strongly, so the coupling must be two-way, and a junction energy check is needed.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests FEATURE: request statement is framed as feature: creates)

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by the bell demo track (Pine) while integrating 009 (reference bell, 2 partials, 8 mm cells, 0.3 s): mouthWork 117 nJ (re-radiated 47 + viscous 67 + stored 2 + residual 0.1), chain work on the cantilever 843 nJ, load 401 nJ. Each stage's own ledger closes, so per-stage closure did not catch it. 009 published at 20:06:02 UTC, seconds before the lead's hold reached its track. Required: two-way cavity-beam coupling (cavity pressure from the neck's volume flow minus the beam's swept volume vel

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the bell demo track (Pine) while integrating 009 (reference bell, 2 partials, 8 mm cells, 0.3 s): mouthWork 117 nJ (re-radiated 47 + viscous 67 + stored 2 + residual 0.1), chain work on the cantilever 843 nJ, load 401 nJ. Each stage's own ledger closes, so per-stage closure did not catch it. 009 published at 20:06:02 UTC, seconds before the lead's hold reached its track. Required: two-way cavity-beam coupling (cavity pressure from the neck's volume flow minus the beam's swept volume velocity; the beam driven by the cavity pressure; the neck driven by mouth minus cavity pressure with its radiation and viscous losses); a test that energy entering each stage equals what leaves the previous one; corrected gain, load numbers and docs. Demonstration I (REQ-CHAT-20261128-048) may not land on the uncorrected numbers.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: pending
- Evidence: pending
