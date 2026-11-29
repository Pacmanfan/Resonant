# Request: # PART X — USER INTERFACE

Integrate the Electric Bell into the existing Resonan

**Request ID:** REQ-CHAT-20261128-069
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:37:22-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART X — USER INTERFACE

Integrate the Electric Bell into the existing Resonant interface.

Do not create an isolated application or duplicate the existing modeling controls.

Provide an Electric Bell workspace or example project with:

- Geometry.
- Material configuration.
- Acoustic source.
- Mechanical model.
- Piezoelectric configuration.
- Electrical load.
- Solver controls.
- Visualization controls.
- Energy ledger.
- Results.
- Validation status.

Provide a guided setup for the reference system.

Allow users to modify parameters and rerun the model.

Expose advanced solver and physical configuration controls without overwhelming the initial workflow.

Preserve existing application navigation conventions.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Integrate
  - evidence: 'Integrate' [head]; 'create' [body]; 'Provide' [body]; 'Provide' [body]; 'Allow' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 13 of 17 of Prompt 30 (REQ-CHAT-20261128-057, the Electric Bell): Electric Bell workspace. Extends the existing coupled engine, energy ledger, laboratory, visualization engine and Demo Studio; no second ledger or framework.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 13 of 17 of Prompt 30 (REQ-CHAT-20261128-057, the Electric Bell): Electric Bell workspace. Extends the existing coupled engine, energy ledger, laboratory, visualization engine and Demo Studio; no second ledger or framework.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000090
- Evidence: pending
