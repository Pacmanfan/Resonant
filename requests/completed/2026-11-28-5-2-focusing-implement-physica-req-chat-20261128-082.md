# Request: ## 5.2 Focusing

Implement physically based wave-focusing structures.

Support:


**Request ID:** REQ-CHAT-20261128-082
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:04-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 5.2 Focusing

Implement physically based wave-focusing structures.

Support:

- Geometric focusing.
- Phase-gradient focusing.
- Graded-index focusing.
- Resonant focusing where justified.
- Engineered scattering structures.

Allow the engineer to specify:

- Source location.
- Target location.
- Operating frequency.
- Target region.
- Desired focus size.
- Working distance.

Calculate the resulting field rather than assuming that the target receives the desired energy.

## 5.4 Wave redirection

Support structures that redirect wave propagation.

Calculate:

- Incident direction.
- Reflected direction.
- Transmitted direction.
- Local energy flow.
- Angular distribution.

Distinguish wavefront direction from energy-flow direction when the physics requires it.

## 5.5 Waveguiding

Support engineered structures that confine or guide waves along selected paths.

Where supported, analyze:

- Guided modes.
- Leakage.
- Propagation loss.
- Dispersion.
- Coupling between adjacent guides.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement
  - evidence: 'Implement' [head]; 'Support' [body]; 'Allow' [body]; 'Support' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 9 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Wave propagation through engineered structures. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 9 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Wave propagation through engineered structures. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000097
- Evidence: pending
