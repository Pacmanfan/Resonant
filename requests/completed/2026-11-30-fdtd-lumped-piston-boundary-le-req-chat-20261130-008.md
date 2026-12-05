# Request: FDTD lumped-piston boundary: let the acoustic FDTD solver (CPU and CUDA backends

**Request ID:** REQ-CHAT-20261130-008
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-30T13:53:57-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> FDTD lumped-piston boundary: let the acoustic FDTD solver (CPU and CUDA backends) carry a rigid piston face on a mass-spring-damper suspension, driven by the pressure difference across it, so that a network with a programmable piston path (PAPN-1 of Prompt 37) can be computed full-wave. Validate it before anything uses it: (a) against a closed form (a piston-in-duct transmission or a piston-backed cavity against the lumped model); (b) the boundary's energy balance (the work of the pressure equals the kinetic and spring energy plus the damper loss); (c) CPU against CUDA agreement; (d) the change with the grid resolution stated as the uncertainty. Demo T (REQ-CHAT-20261128-172) then shows PAPN-1's own full-wave field in both material states, with recorded runs, labelled, for machines without CUDA.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: REFACTOR (confidence high)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests REFACTOR: request statement is framed as refactor: boundary)

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Prompt 37 Demo T (REQ-CHAT-20261128-172) needs PAPN-1's own full-wave field; PAPN-1 (REQ-CHAT-20261128-171) has a resonant piston path on programmable PZT-5A strips; the FDTD solver has rigid walls only. Directed by Cody (lead), MSG-47767f5cc3: a reusable solver capability filed as its own request, validated before Demo T uses it.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Prompt 37 Demo T (REQ-CHAT-20261128-172) needs PAPN-1's own full-wave field; PAPN-1 (REQ-CHAT-20261128-171) has a resonant piston path on programmable PZT-5A strips; the FDTD solver has rigid walls only. Directed by Cody (lead), MSG-47767f5cc3: a reusable solver capability filed as its own request, validated before Demo T uses it.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000254
- Evidence: pending
