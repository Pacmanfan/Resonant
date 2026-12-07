# Request: # SCULPTING LIGHT PHASE 6 — THE FLAGSHIP VIDEO

## Project: RESONANT — Wave Fiel

**Request ID:** REQ-CHAT-20261206-009
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T11:52:16-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # SCULPTING LIGHT PHASE 6 — THE FLAGSHIP VIDEO

## Project: RESONANT — Wave Field Engineering Studio

## Initiative: Sculpting Light — Computational Optics & Caustic Engineering

### Phase 6 — Flagship video

Produce the complete eight-demonstration presentation using actual simulation outputs.

---

# PART VII — MULTI-DEMONSTRATION VIDEO

## 16. Produce the flagship video

Create one cohesive presentation:

**SCULPTING LIGHT — Eight Optical Experiments in RESONANT**

Target specifications:
- 1920 × 1080.
- 16:9.
- 30 FPS.
- Approximately 3–4 minutes.
- MP4/H.264.

Use the actual RESONANT simulation output.

Do not create fake optical effects by compositing words or images onto screens.

### Storyboard

**Opening — 0:00–0:15**

Show a transparent plate illuminated by light.

The word RESONANT forms on a projection surface.

Title:

SCULPTING LIGHT

Subtitle:

Eight Computational Optics Experiments

**Experiment 1 — 0:15–0:40**

Refractive typography.

Show inverse optimization, surface deformation, ray paths, and projected text.

**Experiment 2 — 0:40–1:05**

Grayscale image projection.

Show a portrait or logo forming through redistributed light.

**Experiment 3 — 1:05–1:30**

Reflective caustics.

Show the reflective surface and projected pattern.

**Experiment 4 — 1:30–1:55**

Angularly multiplexed optical images.

Move the light source and show the same optical geometry producing different results.

**Experiment 5 — 1:55–2:20**

Chromatic caustics.

Show different wavelengths and their resulting optical distributions.

**Experiment 6 — 2:20–2:45**

Multiple focal points and illumination patterns.

Show the optical element creating several distinct light distributions.

**Experiment 7 — 2:45–3:10**

Three-dimensional caustics.

Show spatial ray concentration and volumetric visualization.

**Experiment 8 — 3:10–3:35**

Precision beam shaping.

Show a beam transformed into a uniform or custom illumination distribution.

**Closing — 3:35–3:50**

Show all eight phenomena in a short montage.

Conclude:

RESONANT

Engineering the Geometry of Light.

### Video requirements

The video must:
- Use actual simulation data.
- Use actual calculated optical geometry.
- Include camera animations.
- Include meaningful transitions.
- Include concise engineering labels.
- Display the intended target alongside calculated results where useful.
- Distinguish forward simulation from inverse design.
- Avoid unsupported claims about physical manufacturing.

For demonstrations that are not yet fully implemented, do not substitute a conceptual animation and present it as a completed simulation.

A partially implemented demonstration must be clearly identified as such.

The video-generation process must be reproducible.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: PHASE 6
  - evidence: 'PHASE 6' [head]; 'Produce' [body]; 'Create' [body]; 'create' [body]; 'creating' [body]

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
- Work: WORK-000304
- Evidence: pending
