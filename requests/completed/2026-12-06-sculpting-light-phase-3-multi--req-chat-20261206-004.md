# Request: # SCULPTING LIGHT PHASE 3 — MULTI-CONDITION AND SPECTRAL OPTICS, DEMONSTRATIONS 

**Request ID:** REQ-CHAT-20261206-004
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T11:52:15-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # SCULPTING LIGHT PHASE 3 — MULTI-CONDITION AND SPECTRAL OPTICS, DEMONSTRATIONS D AND E

## Project: RESONANT — Wave Field Engineering Studio

## Initiative: Sculpting Light — Computational Optics & Caustic Engineering

### Phase 3 — Multi-condition and spectral optics

Implement:
- Multiple source configurations.
- Multi-condition inverse optimization.
- Wavelength-dependent materials.
- Multispectral simulation.

Complete demonstrations D and E.

---

# DEMONSTRATION D — ANGULARLY MULTIPLEXED OPTICAL IMAGES

## 8. Different images from different illumination directions

### Objective

Demonstrate an optical structure whose output changes depending on incoming light direction.

This is a more advanced inverse-design problem.

### Example

One optical structure produces:

- RESONANT at illumination angle A.
- A geometric symbol at illumination angle B.
- A different word or pattern at illumination angle C.

### Required implementation

Create a multi-condition inverse-design solver.

The optimization must evaluate the same optical geometry under several illumination configurations.

Each illumination condition has its own target distribution.

The optimization objective should combine errors across all configured conditions.

Support:
- Multiple source directions.
- Different source positions.
- Different target images.
- Weighted optimization.
- Angular transitions.

### Visualization

Show a single optical object while the incoming light direction changes.

The projection should transition between the independently optimized target conditions.

Show the source angle and current target condition.

### Acceptance criteria

The same calculated optical geometry must be evaluated under multiple incoming light directions and demonstrate distinguishable, physically calculated outputs.

Do not fake angle-dependent behavior by swapping target textures.

Document the degree of achievable separation between output images.

---

# DEMONSTRATION E — CHROMATIC AND MULTISPECTRAL CAUSTICS

## 9. Wavelength-dependent optical behavior

### Objective

Demonstrate how different wavelengths interact with optical materials and affect projected images.

### Required physics

Implement wavelength-dependent refractive indices.

Support:
- Monochromatic illumination.
- Red, green, and blue source components.
- Configurable spectral distributions.
- Wavelength-dependent ray tracing.
- Chromatic dispersion.

Use physically grounded spectral data.

### Experiments

1. Project the same target using red, green, and blue illumination.
2. Compare image positions and sharpness.
3. Demonstrate chromatic aberration.
4. Investigate surface geometries that reduce chromatic image separation.
5. Explore wavelength-selective target distributions.

### Visualization

Use distinguishable wavelength visualization.

Show:
- Individual wavelength ray paths.
- Combined spectral result.
- Separate irradiance maps.
- Chromatic displacement.
- Spectral comparison.

### Important distinction

The initial implementation may use geometric optics with wavelength-dependent refractive properties.

Do not claim that this models diffraction, interference, or coherent color mixing.

Those require separate wave-optics models.

### Acceptance criteria

The same optical geometry must produce wavelength-dependent forward simulation results consistent with its material dispersion model.

---

## 20. Demonstration-specific tests

D:
- Multiple illumination conditions.
- One shared geometry.
- Distinguishable output patterns.
- Multi-condition optimization.

E:
- Wavelength-dependent refractive behavior.
- Chromatic displacement.
- Spectral irradiance outputs.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: PHASE 3
  - evidence: 'PHASE 3' [head]; 'Implement' [body]; 'Create' [body]; 'objective' [body]; 'Support' [body]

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
- Work: WORK-000289
- Evidence: pending
