# Request: # SCULPTING LIGHT PART VIII — API AND AUTOMATION OF THE OPTICAL ENGINE

## Proje

**Request ID:** REQ-CHAT-20261206-006
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T11:52:15-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # SCULPTING LIGHT PART VIII — API AND AUTOMATION OF THE OPTICAL ENGINE

## Project: RESONANT — Wave Field Engineering Studio

## Initiative: Sculpting Light — Computational Optics & Caustic Engineering

# PART VIII — API AND AUTOMATION

## 17. Protobuf integration

Expose the optical engine through the existing protobuf service architecture.

Support appropriate operations for:

- Creating optical scenes.
- Configuring sources.
- Configuring materials.
- Creating optical surfaces.
- Defining target distributions.
- Running forward simulations.
- Running inverse optimization.
- Retrieving solver progress.
- Retrieving optical results.
- Retrieving irradiance maps.
- Retrieving calculated geometry.
- Running sensitivity analysis.
- Running comparative analysis.
- Exporting simulation data.

All eight demonstration configurations should be accessible through the same application-level service architecture.

GUI operations should use the same underlying services.

Ensure all major operations can be automated through the existing RESONANT automation architecture.

Do not create separate demonstration-only computation pathways.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Creating, Expose, Support, create
  - evidence: 'Expose' [body]; 'Support' [body]; 'Creating' [body]; 'Creating' [body]; 'should use' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Part of the Sculpting Light prompt the owner pasted on 2026-12-06 at about 16:49 UTC ("add this prompt and execute"); the whole prompt is the umbrella request REQ-CHAT-20261206-001, which records the audit, the architecture and the plan. Processed in the prompt's PART XII order. The prompt's demonstrations A-H are new optics demonstrations, not the existing Demo Studio demonstrations A-H.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Part of the Sculpting Light prompt the owner pasted on 2026-12-06 at about 16:49 UTC ("add this prompt and execute"); the whole prompt is the umbrella request REQ-CHAT-20261206-001, which records the audit, the architecture and the plan. Processed in the prompt's PART XII order. The prompt's demonstrations A-H are new optics demonstrations, not the existing Demo Studio demonstrations A-H.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000295
- Evidence: pending
