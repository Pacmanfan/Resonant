# Request: # SCULPTING LIGHT PHASE 2 — REFRACTIVE AND REFLECTIVE INVERSE DESIGN, DEMONSTRAT

**Request ID:** REQ-CHAT-20261206-003
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T11:52:15-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # SCULPTING LIGHT PHASE 2 — REFRACTIVE AND REFLECTIVE INVERSE DESIGN, DEMONSTRATIONS A, B AND C

## Project: RESONANT — Wave Field Engineering Studio

## Initiative: Sculpting Light — Computational Optics & Caustic Engineering

### Phase 2 — Refractive and reflective inverse design

Implement:
- General target representation.
- Refractive caustic solver.
- Reflective caustic solver.
- Forward validation.
- Optimization reporting.

Complete demonstrations A, B, and C.

---

# PART II — INVERSE OPTICAL DESIGN

## 4. General-purpose inverse-design solver

Implement an inverse optical design capability.

The user should be able to define a desired optical outcome and ask RESONANT to calculate an optical surface that produces it.

Support targets represented as:

- Text.
- Binary images.
- Grayscale images.
- Color images.
- Vector geometry.
- Geometric distributions.
- Multiple focal points.
- Spatial intensity maps.
- Three-dimensional target distributions where supported.

The solver should support both refractive and reflective designs.

### General optimization workflow

1. Define the target optical distribution.
2. Define the source.
3. Define the optical material.
4. Define the initial optical geometry.
5. Generate an initial ray distribution.
6. Establish the mapping between optical surface and target.
7. Calculate the forward optical result.
8. Measure the difference from the desired result.
9. Update the optical geometry.
10. Repeat until convergence or a stopping condition.
11. Run a final forward simulation.
12. Produce a quantitative optimization report.

Investigate established computational methods including:
- Optimal transport.
- Mass transport.
- Gradient-based optimization.
- Surface reconstruction.
- Numerical ray mapping.
- Regularized inverse problems.

Use conservation of optical energy as a fundamental constraint.

The optimizer must not generate arbitrary geometry merely because it produces a visually attractive result.

### Optimization objectives

Support configurable weighting of:

- Image similarity.
- Intensity distribution.
- Contrast.
- Optical efficiency.
- Surface smoothness.
- Maximum surface slope.
- Maximum deformation.
- Numerical stability.

For this initiative, establish the software interfaces for manufacturing constraints but do not implement a full fabrication-planning system.

### Optimization reporting

Every inverse-design operation should provide:

- Target image or distribution.
- Initial optical geometry.
- Final optical geometry.
- Initial forward-simulation result.
- Final forward-simulation result.
- Error metrics.
- Convergence history.
- Ray count.
- Sampling resolution.
- Energy accounting.
- Known limitations.

---

# DEMONSTRATION A — REFRACTIVE TYPOGRAPHY

## 5. Sculpting words with transparent optical surfaces

### Objective

Demonstrate that RESONANT can calculate a transparent optical surface that redirects light into readable text on a projection surface.

This is the foundational Rayform-inspired demonstration.

### Scene configuration

Optical element:
- Material: PMMA.
- Rectangular transparent plate.
- Approximately 100 × 100 mm.
- Approximately 5 mm base thickness.
- One freeform refractive surface.

Light source:
- Directional sunlight approximation.
- Representative wavelength: 550 nm.
- Finite angular extent.
- Configurable direction.

Projection:
- Matte white planar screen.
- Approximately 300 × 300 mm.
- Approximately 500 mm from the optical element.

Target:
- Text: RESONANT.
- Bold sans-serif font.
- High-contrast target mask.

### Required implementation

1. Convert target text into an intensity map.
2. Initialize a transparent optical plate.
3. Generate incoming ray bundles.
4. Simulate refraction through the plate.
5. Calculate the resulting irradiance distribution.
6. Run inverse optimization.
7. Generate a freeform surface.
8. Run forward validation.
9. Compare the calculated image with the intended text.

### Visualization

Show:
- The transparent plate.
- Incoming sunlight.
- Optical surface mesh.
- Refracted ray paths.
- Projection screen.
- Emerging text.
- Irradiance heatmap.
- Target-versus-result comparison.

### Interactive experiments

Allow the user to:
- Change the projected word.
- Change font and size.
- Change plate dimensions.
- Change source direction.
- Change projection distance.
- Change source angular extent.
- Recalculate the optical surface.

### Acceptance criteria

The calculated surface must produce a recognizable projection of RESONANT through actual simulated refraction.

Moving the light source must change the projection in a physically consistent way.

---

# DEMONSTRATION B — FULL GRAYSCALE IMAGE CAUSTICS

## 6. Sculpting photographs and images with light

### Objective

Demonstrate that an optical surface can reproduce more complex intensity distributions than simple text.

### Target images

Provide three selectable example targets:

1. A human portrait.
2. A RESONANT logo.
3. An abstract geometric image.

Use appropriately licensed or generated demonstration assets.

### Required physics

Implement intensity-aware inverse design.

A grayscale target must be represented as a desired spatial irradiance distribution.

The solver must redistribute incoming optical energy to reproduce the target brightness levels.

Address the physical distinction between:

- Bright target regions requiring concentrated optical power.
- Dark target regions requiring reduced optical power.
- Optical power that is diverted outside the target.

Do not assume that every target pixel can receive arbitrary independent brightness.

Respect conservation of energy and the available incoming optical power.

### Optimization

Compare:
- Binary target representation.
- Grayscale target representation.
- Different target resolutions.
- Different ray sampling densities.

Report image reconstruction accuracy.

### Visualization

Show the target image transforming into a calculated optical surface.

Then show the resulting image forming through actual simulated light redistribution.

Display:
- Target.
- Calculated irradiance.
- Difference map.
- Surface geometry.
- Ray density.
- Optimization convergence.

### Acceptance criteria

At least one complex grayscale target must be optimized and reproduced with measurable improvement over the initial geometry.

---

# DEMONSTRATION C — REFLECTIVE CAUSTIC SCULPTURE

## 7. Engineering images with reflected light

### Objective

Implement the reflective counterpart to refractive caustic design.

Use a freeform reflective surface to redistribute incoming light onto a target surface.

### Scene configuration

Create a polished metallic optical surface.

Support:
- Aluminum.
- Stainless steel.
- Gold.

Start with monochromatic illumination and then demonstrate broadband or colored illumination where the model supports it.

### Required physics

Implement:
- Surface intersection.
- Specular reflection.
- Reflection direction.
- Reflective ray redistribution.
- Reflectivity losses.
- Irradiance reconstruction.

Use the same general inverse-design architecture where applicable, but implement the appropriate reflective surface reconstruction and boundary conditions.

### Target patterns

Provide:
- A simple word.
- A geometric symbol.
- A grayscale pattern.

### Visualization

Show:
- Reflective surface geometry.
- Incoming rays.
- Reflected ray paths.
- Projection surface.
- Calculated caustic.
- Irradiance distribution.

Include a comparison between reflective and refractive approaches to the same target where practical.

### Acceptance criteria

At least one reflective geometry must produce a recognizable target pattern through forward optical simulation.

---

## 20. Demonstration-specific tests

A:
- Recognizable text target.
- Successful inverse optimization.
- Forward validation.
- Illumination-angle sensitivity.

B:
- Grayscale target.
- Multiple intensity levels.
- Image reconstruction improvement.
- Energy conservation.

C:
- Reflective geometry.
- Specular reflection.
- Recognizable projected pattern.
- Energy accounting.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: PHASE 2
  - evidence: 'PHASE 2' [head]; 'Implement' [body]; 'Implement' [body]; 'capability' [body]; 'should be able to' [body]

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
- Work: WORK-000285
- Evidence: pending
