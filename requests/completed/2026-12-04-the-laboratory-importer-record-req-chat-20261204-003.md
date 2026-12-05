# Request: The laboratory importer records S11 data as strain: examples/laboratory/data/d-s

**Request ID:** REQ-CHAT-20261204-003
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-04T02:14:07-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The laboratory importer records S11 data as strain: examples/laboratory/data/d-s11.csv and d-s11-repeat.csv declare '# quantity: ScatteringParameter', but byName() in src/core/laboratory/LabImport.cpp (around line 93) only maps the words s11, s21 and reflection to Quantity::ScatteringParameter, not the enum's own name, so the import falls back to the unit '1' and stores the data as strain [m/m]. A laboratory response comparison of that data with the em.layered-reflection model then fails with 'cannot compare strain [m/m] with s-parameter [1]: the quantities differ'; calibration and validation still work because they compare values. Found 2026-12-04 by the p30-demo track while upgrading Demo G (REQ-CHAT-20261128-047), which uses calibrate and validate only and states the limitation. Expected: a declared quantity is recognised by its canonical name (every Quantity value), an unknown declared quantity is refused with the reason instead of silently falling back, and Demo G can show the response comparison.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: INVESTIGATION (confidence high)
  - validation: PASS
  - classifier_reason: override BUG accepted (text alone suggests INVESTIGATION: request statement is framed as investigation: compare, comparison)
  - evidence: 'fails' [head]; 'cannot' [head]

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
- Work: WORK-000219
- Evidence: pending
