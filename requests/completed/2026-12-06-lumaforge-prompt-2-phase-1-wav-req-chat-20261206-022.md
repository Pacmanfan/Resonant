# Request: LumaForge Prompt 2 phase 1 - wave optics foundation: wave fields, FFT, Fresnel a

**Request ID:** REQ-CHAT-20261206-022
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T17:24:17-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> LumaForge Prompt 2 phase 1 - wave optics foundation: wave fields, FFT, Fresnel and angular spectrum propagation, basic gratings and zone plates, numerical validation; demonstrations A Rainbow Signature, B Light Splitter, C Flat Lens.

It is one phase of LumaForge Prompt 2 (REQ-CHAT-20261206-021, recorded whole there, whose Phase 0 - the audit, the architecture, the ADRs, the subsystem boundaries, the data models and the plan - comes first). Prompt 2 follows LumaForge Prompt 1 (REQ-CHAT-20261206-012..020) and builds on the application it delivers. LumaForge consumes the shared optical engine src/core/optics (ADR-000336) and never implements a competing geometric tracer, material catalogue or source model; Phase 0 decides where the wave-optics engine lives. Each phase exposes its operations through the automation API and the GUI as they arrive (sections 25, 27, 28), keeps existing projects, demonstrations and geometric optics working (section 29.9), and passes its own completion gate with tests, evidence and documentation (section 32).

The prompt's text for this phase and the sections it implements:

Phase 1 - Wave Optics Foundation: wave-field representation; FFT infrastructure; Fresnel propagation; angular spectrum propagation; basic grating simulation; basic zone plate simulation; numerical validation. Deliver working A, B and C demonstrations. Sections: 6 (wave optics engine: physical models, numerical requirements, CPU reference first), 7.2 (the grating equation and phase-relief calculation with documented angle conventions), 18 (Demos A, B, C and their acceptance), 29.1-29.3 (grating, zone plate and propagation tests).

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: phase 1
  - evidence: 'phase 1' [head]; 'Phase 0' [body]; 'delivers' [body]; 'implements' [body]; 'Phase 0' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase of LumaForge Prompt 2 (REQ-CHAT-20261206-021), split as LumaForge Prompt 1 was.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase of LumaForge Prompt 2 (REQ-CHAT-20261206-021), split as LumaForge Prompt 1 was.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000300
- Evidence: pending
