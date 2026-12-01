# Request: # PART XIV — VISUALIZATION PERSONALITIES AND PRESETS

Implement reusable present

**Request ID:** REQ-CHAT-20261128-027
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:34:13-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART XIV — VISUALIZATION PERSONALITIES AND PRESETS

Implement reusable presentation styles.

These are presets built on the same rendering infrastructure, not separate rendering engines.

## 14.1 Engineering

- Technical meshes.
- Dimensions.
- Units.
- Contours.
- Geometry.
- Numerical labels.
- Boundary conditions.
- Precise measurement overlays.

## 14.2 Cinematic

- Volumetric clouds.
- Luminous field lines.
- Animated particles.
- Dramatic but accurate color mapping.
- Smooth camera movement.
- High-quality transparency.
- Carefully controlled lighting.

## 14.3 Analytical

- Dense vector fields.
- Probe values.
- Cross-sections.
- Linked plots.
- Residual maps.
- Uncertainty overlays.

## 14.4 Material Science

- Microstructure.
- Layers.
- Grains.
- Defects.
- Interfaces.
- Anisotropy.
- Material property fields.

## 14.5 Custom

Allow users to save their own combinations.

---

# PART XV — COLOR AND MULTIDIMENSIONAL VISUAL ENCODING

Implement a configurable visual-encoding system.

Users must be able to map physical quantities to:

- Hue.
- Brightness.
- Opacity.
- Size.
- Orientation.
- Length.
- Texture.
- Animation speed.
- Trail persistence.
- Surface deformation.

Support multiple simultaneous encodings.

Example electromagnetic visualization:

- Electric field direction: vector orientation.
- Electric field magnitude: vector length.
- Electric field phase: hue.
- Magnetic field: separate glyph representation.
- Energy flux: animated streamlines.
- Field intensity: volume rendering.

Ensure legends explain every encoding.

Do not use misleading color maps.

Provide color-blind-friendly presets and scientifically appropriate cyclic maps for phase.

Color maps must never replace access to actual numerical data.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement, reusable
  - evidence: 'Implement' [head]; 'reusable' [head]; 'Allow' [body]; 'Implement' [body]; 'configurable' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 16 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Visualization presets and multidimensional encoding. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 16 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Visualization presets and multidimensional encoding. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000178
- Evidence: pending
