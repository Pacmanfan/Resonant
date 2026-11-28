# Request: # PART VI — GEOMETRY AND VISUALIZATION

## 6.1 Three-dimensional material visual

**Request ID:** REQ-CHAT-20261128-008
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:25:50-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART VI — GEOMETRY AND VISUALIZATION

## 6.1 Three-dimensional material visualization

Implement the missing 3D visualization foundations.

Visualize:

- Material regions.
- Layer boundaries.
- Interfaces.
- Graded property fields.
- Directional properties.
- Stress fields.
- Strain fields.
- Temperature fields.
- Electric fields.
- Magnetic fields.
- Energy density.

Provide independent controls for each visualization layer.

Support color scales with explicit units and numerical ranges.

Do not use visual interpolation to imply physical resolution that the underlying solver does not possess.

## 6.2 CAD integration

Establish CAD export capabilities.

Support appropriate exchange formats, prioritizing STEP and STL where suitable.

Preserve material-region boundaries where the target format permits.

Document information that cannot survive export.

## 6.3 Matter editor

Expand the existing Matter panel.

Provide editing capabilities for:

- Material regions.
- Layer stacks.
- Interface properties.
- Graded material fields.
- Functional assignments.
- Manufacturing processes.

All edits must create traceable revisions.

Never silently modify an existing material record.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Implement, Provide, Support, capabilities
  - evidence: 'Implement' [body]; 'Provide' [body]; 'Support' [body]; 'capabilities' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase 7 of REQ-CHAT-20261128-001 (Prompt 27): three-dimensional visualization, CAD export and the Matter editor.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase 7 of REQ-CHAT-20261128-001 (Prompt 27): three-dimensional visualization, CAD export and the Matter editor.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000034
- Evidence: pending
