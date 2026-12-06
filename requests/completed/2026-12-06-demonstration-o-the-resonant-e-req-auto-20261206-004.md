# Request: Demonstration O (The Resonant Energy Harvester) does not show the fields and mot

**Request ID:** REQ-AUTO-20261206-004
**Source:** automation
**Type:** BUG
**Priority:** HIGH
**Created:** 2026-12-06T02:58:18-05:00
**Status:** completed
**Attachments:** - `tmp/review2/demo-o-beam-step.png`

## Original User Statement

> Demonstration O (The Resonant Energy Harvester) does not show the fields and motion its narration names: in its re-recorded video every frame shows only the grey Helmholtz cavity cylinder from below, with the cantilever as a thin line on its face. The panel lists the scene's datasets (Compute Scene, engineering and cinematic styles: device cells, sound pressure, particle velocity, intensity, the beam's deflection), but none is seen in the viewport: not the standing wave in front of the wall ('The incident and reflected waves form a standing wave'), not the beam bending in its first mode ('the picture magnifies the deflection'), not the strain in the ceramic. Found reviewing the demonstration videos (REQ-CHAT-20261205-002); frame of step 16 attached.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: automation
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: does not
  - evidence: 'does not' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.
Conversational context: Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002, after O's camera was changed (RES-REH-045) to open on the device. The numbers are computed; the viewport does not show the datasets.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Found by the agent while reviewing the recorded demonstration videos for REQ-CHAT-20261205-002, after O's camera was changed (RES-REH-045) to open on the device. The numbers are computed; the viewport does not show the datasets.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000271
- Evidence: pending
