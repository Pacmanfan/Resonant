# Request: # SCULPTING LIGHT PHASE 1 — CORE OPTICAL ENGINE

## Project: RESONANT — Wave Fie

**Request ID:** REQ-CHAT-20261206-002
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T11:52:15-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # SCULPTING LIGHT PHASE 1 — CORE OPTICAL ENGINE

## Project: RESONANT — Wave Field Engineering Studio

## Initiative: Sculpting Light — Computational Optics & Caustic Engineering

### Phase 1 — Core optical engine

Implement:
- Materials.
- Sources.
- Rays.
- Reflection.
- Refraction.
- Target surfaces.
- Irradiance.
- Energy accounting.

Validate fundamental physics.

---

## 2. Establish a unified computational optics architecture

Create a reusable computational optics subsystem integrated into the existing RESONANT architecture.

Adapt names and interfaces to existing project conventions.

Potential abstractions include:

- OpticalMaterial
- OpticalSource
- OpticalRay
- OpticalRayBundle
- OpticalSurface
- OpticalElement
- OpticalScene
- OpticalTarget
- OpticalSimulation
- OpticalDistribution
- OpticalField
- CausticSolver
- InverseOpticalDesigner
- OpticalOptimizationResult
- OpticalAnalysisResult

The architecture must distinguish between:

**Forward simulation:** Given a source, optical geometry, material properties, and target, calculate the resulting optical behavior.

**Inverse design:** Given a desired optical outcome, calculate geometry that produces that outcome.

**Analysis:** Quantify the physical and numerical properties of the result.

**Visualization:** Display the calculated physics without substituting visual approximations for actual simulation results.

These must be reusable capabilities rather than demonstration-specific implementations.

## 3. Core physics engine

Implement the geometric-optics foundation required by all eight demonstrations.

Support:

- Ray position and direction.
- Wavelength.
- Optical power and intensity.
- Ray bundles.
- Ray-surface intersection.
- Reflection.
- Refraction.
- Snell's law.
- Fresnel reflection and transmission.
- Total internal reflection.
- Absorption.
- Optical path length.
- Material interfaces.
- Target-surface intersection.
- Irradiance accumulation.
- Energy accounting.
- Spatial intensity distributions.

Support transparent, reflective, and mixed optical scenes.

### Material system

Provide scientifically grounded optical properties for:

- Air.
- Water.
- Fused silica.
- Borosilicate glass.
- Optical glass.
- PMMA.
- Polycarbonate.
- Sapphire.
- Aluminum.
- Polished stainless steel.
- Gold.

Support wavelength-dependent refractive indices where relevant.

Document the provenance and applicable wavelength conditions of material data.

Allow configurable material properties.

### Light sources

Implement:

1. Directional illumination.
2. Sunlight with finite angular extent.
3. Point sources.
4. Extended sources.
5. Spotlights.
6. LEDs.
7. Monochromatic laser sources.
8. Configurable multispectral sources.

Represent source angular extent and spectral characteristics.

Do not assume that all sources are monochromatic, perfectly coherent, or infinitely small.

### Target surfaces

Support:

- Planar targets.
- Curved targets.
- Arbitrarily oriented surfaces.
- Existing RESONANT geometry as projection targets.

Calculate irradiance on the actual target geometry.

### Numerical methods

Use physically appropriate ray sampling and energy accumulation.

Investigate suitable approaches for:
- Ray-density estimation.
- Irradiance reconstruction.
- Adaptive sampling.
- Mesh-based surface mapping.
- Numerical optimization.
- GPU acceleration where beneficial.

Document numerical limitations and convergence behavior.

Do not represent ray tracing as a complete substitute for wave optics.

---

# PART IV — CROSS-DEMONSTRATION PHYSICS AND ANALYSIS

## 13. Shared quantitative analysis

All eight demonstrations must share common analysis capabilities.

Implement:

### Energy analysis

Track:
- Incident optical power.
- Reflected power.
- Transmitted power.
- Absorbed power.
- Power reaching the target.
- Power outside the target.

Account for numerical sampling and modeled losses.

---

## 19. Fundamental optical physics tests

Test:
- Snell's law.
- Reflection angles.
- Total internal reflection.
- Fresnel coefficients.
- Energy accounting.
- Flat-plate transmission.
- Material dispersion.
- Ray-surface intersection.
- Target irradiance accumulation.

---

# PART XI — PERFORMANCE

## 21. Progressive simulation fidelity

Implement configurable simulation fidelity.

Provide:

**Preview**
- Low ray count.
- Fast feedback.
- Reduced target resolution.

**Standard**
- Moderate ray count.
- Interactive experimentation.
- Normal optimization.

**High fidelity**
- Higher ray count.
- Improved irradiance reconstruction.
- Final optimization and validation.

Support:
- Cancellation.
- Progress reporting.
- Background execution.
- Parallel processing where practical.
- GPU acceleration where justified.

Do not silently compromise physics to obtain a faster result.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: PHASE 1
  - evidence: 'PHASE 1' [head]; 'Implement' [body]; 'Create' [body]; 'reusable' [body]; 'reusable' [body]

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
- Work: WORK-000281
- Evidence: pending
