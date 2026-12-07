# Request: # SCULPTING LIGHT PHASE 7 — VERIFICATION AND COMPLETION

## Project: RESONANT — 

**Request ID:** REQ-CHAT-20261206-010
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T11:52:16-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # SCULPTING LIGHT PHASE 7 — VERIFICATION AND COMPLETION

## Project: RESONANT — Wave Field Engineering Studio

## Initiative: Sculpting Light — Computational Optics & Caustic Engineering

### Phase 7 — Verification and completion

Complete:
- Regression tests.
- Numerical validation.
- Performance testing.
- Documentation.
- API verification.
- Demo verification.
- Video verification.

---

Test performance and numerical convergence.

Include regression tests for existing RESONANT capabilities.

---

Maintain working functionality throughout implementation.

Do not leave the project in a state where a later phase invalidates earlier demonstrations.

---

# PART XIII — COMPLETION CRITERIA

## 23. Definition of done

The initiative is complete when:

1. A reusable computational optics engine is integrated into RESONANT.
2. Refractive ray tracing works.
3. Reflective ray tracing works.
4. Optical materials are implemented.
5. Source models are implemented.
6. Target irradiance calculation works.
7. Inverse optical design works for supported target types.
8. All eight demonstration configurations exist.
9. All eight demonstrations are independently executable.
10. Demonstrations A, B, and C have validated inverse-design workflows.
11. Demonstration D evaluates one shared geometry under multiple illumination conditions.
12. Demonstration E models wavelength-dependent optical behavior.
13. Demonstration F calculates multiple focal and illumination distributions.
14. Demonstration G evaluates three-dimensional spatial optical distributions.
15. Demonstration H calculates and evaluates beam-shaping distributions.
16. The Optical Engineering workspace is operational.
17. Protobuf operations support the implemented capabilities.
18. GUI and automation use the same underlying services.
19. Quantitative analysis is available.
20. The flagship video is generated from real simulation output.
21. Scientific documentation is complete.
22. Automated tests pass.
23. Existing functionality remains intact.
24. All applicable project audit and completion gates pass.

For any capability that cannot be implemented to the required physical standard, document the limitation explicitly. Do not substitute a fake simulation merely to satisfy a demonstration checklist.

Record architectural decisions in appropriate ADRs.

Create the appropriate work items and verification evidence.

Follow existing repository conventions for commits, pushes, and completion records.

---

# FINAL DESIGN PRINCIPLE

The eight demonstrations are not eight unrelated graphics experiments.

They are eight different tests of one underlying engineering philosophy:

**Geometry can be deliberately engineered to control the behavior and spatial distribution of energy.**

RESONANT should allow us to specify what light should do, calculate the geometry that makes it happen, simulate the result, and understand the physical limitations of the design.

The result should be a reusable computational optics capability, not a collection of impressive visual effects.

**RESONANT — Engineering the Geometry of Light.**

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: PHASE 7
  - evidence: 'PHASE 7' [head]; 'capabilities' [body]; 'reusable' [body]; 'capabilities' [body]; 'capability' [body]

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
- Work: WORK-000307
- Evidence: pending
