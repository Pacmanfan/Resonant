# Request: # SCULPTING LIGHT PHASE 5 — OPTICAL ENGINEERING WORKSPACE AND DEMO STUDIO

## Pr

**Request ID:** REQ-CHAT-20261206-007
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T11:52:16-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # SCULPTING LIGHT PHASE 5 — OPTICAL ENGINEERING WORKSPACE AND DEMO STUDIO

## Project: RESONANT — Wave Field Engineering Studio

## Initiative: Sculpting Light — Computational Optics & Caustic Engineering

### Phase 5 — GUI and Demo Studio

Integrate all eight demonstrations.

Implement interactive scene editing and reproducible configurations.

---

# PART V — VISUALIZATION AND GUI

## 14. Optical Engineering workspace

Integrate an Optical Engineering workspace into the existing RESONANT GUI.

It must provide:

### Scene editor

- Optical objects.
- Light sources.
- Target surfaces.
- Ray bundles.
- Materials.
- Scene configuration.

### Target editor

- Text entry.
- Image import.
- SVG import.
- Geometric target generation.
- Intensity editing.
- Multiple target conditions.
- Spatial target definitions.

### Optical design editor

- Surface geometry.
- Optical material.
- Source configuration.
- Target distance.
- Target orientation.
- Sampling resolution.

### Solver controls

- Start optimization.
- Cancel optimization.
- Configure iterations.
- Configure resolution.
- Display progress.
- Show convergence.
- Run forward validation.

### Visualization modes

Provide:
1. Engineering view.
2. Ray-path view.
3. Surface geometry view.
4. Irradiance heatmap.
5. Volumetric view.
6. Cinematic presentation view.

The GUI must operate through the existing application service architecture.

Do not put optical physics calculations directly into GUI classes.

---

# PART VI — DEMO STUDIO INTEGRATION

## 15. Create eight independent, reproducible demonstrations

Each demonstration must be available as a separate Demo Studio entry.

Each entry must contain:

- Demo description.
- Scientific objective.
- Scene configuration.
- Initial geometry.
- Light-source configuration.
- Target configuration.
- Material configuration.
- Simulation settings.
- Expected outputs.
- Analysis metrics.
- Interactive controls.

Each demonstration must be independently executable.

Use reproducible configurations rather than hidden state or hardcoded results.

Allow the user to restore the original demonstration configuration.

Where inverse optimization is required, preserve the ability to rerun it.

Cache results only when the cache can be reliably invalidated by configuration changes.

The same demonstration should be runnable through the GUI and supported automation/API pathways.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: PHASE 5
  - evidence: 'PHASE 5' [head]; 'Integrate' [body]; 'Implement' [body]; 'Integrate' [body]; 'must provide' [body]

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
- Work: WORK-000297
- Evidence: pending
