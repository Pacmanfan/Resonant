# Request: # SCULPTING LIGHT PHASE 4 — SPATIAL DISTRIBUTIONS AND BEAM SHAPING, DEMONSTRATIO

**Request ID:** REQ-CHAT-20261206-005
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T11:52:15-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # SCULPTING LIGHT PHASE 4 — SPATIAL DISTRIBUTIONS AND BEAM SHAPING, DEMONSTRATIONS F, G AND H

## Project: RESONANT — Wave Field Engineering Studio

## Initiative: Sculpting Light — Computational Optics & Caustic Engineering

### Phase 4 — Spatial distributions and beam shaping

Implement:
- Multiple focal targets.
- Arbitrary intensity distributions.
- Three-dimensional spatial representation.
- Beam uniformity analysis.

Complete demonstrations F, G, and H.

---

# DEMONSTRATION F — MULTIPLE FOCAL POINTS AND ILLUMINATION PATTERNS

## 10. Engineering spatial light distributions

### Objective

Demonstrate that RESONANT can calculate optical structures for arbitrary illumination distributions rather than only recognizable images.

### Required targets

Provide selectable targets:

- Single focal point.
- Multiple focal points.
- Circular ring.
- Rectangular illumination.
- Linear illumination.
- Grid of illuminated points.
- Multiple separated illumination regions.

### Required implementation

Extend the inverse-design solver to support target intensity maps without requiring image or text preprocessing.

Support:
- Multiple target regions.
- Configurable target intensities.
- Independent focal locations.
- Weighted intensity distributions.
- Spatial target masks.

### Visualization

Show:
- Incoming light.
- Optical element.
- Calculated focal distribution.
- Ray paths.
- Target irradiance heatmap.
- Three-dimensional spatial representation.

### Acceptance criteria

At least three distinct target distributions must be generated through inverse design and validated through forward simulation.

---

# DEMONSTRATION G — THREE-DIMENSIONAL CAUSTIC FORMATION

## 11. Optical energy distributions in three-dimensional space

### Objective

Extend the optical simulation beyond a single projection plane.

Investigate how optical surfaces can produce controlled light concentrations at different positions in space.

### Required implementation

Represent target distributions in three dimensions.

Support:
- Multiple spatial target regions.
- Volumetric sampling.
- Three-dimensional ray density.
- Spatial irradiance estimation.
- Configurable target volumes.

Implement a suitable volumetric representation.

Investigate voxel grids, spatial density fields, and adaptive sampling.

Distinguish optical energy density from irradiance at a surface. Use physically appropriate quantities for each visualization.

### Example targets

1. Multiple spatially separated focal regions.
2. A line of concentrated illumination.
3. A curved spatial arrangement of focal points.
4. Multiple depth planes with separate target distributions.

### Visualization

Provide:
- Three-dimensional ray paths.
- Spatial energy distribution.
- Volumetric density rendering.
- Slices through the calculated distribution.
- Target-versus-result comparison.

### Scientific limitations

A ray-density concentration in a volume is not automatically a stable three-dimensional image.

Clearly document the physical meaning of the modeled distribution.

Do not claim volumetric image formation where the model only demonstrates ray concentration.

### Acceptance criteria

At least one non-planar spatial target must be represented and evaluated using the three-dimensional optical simulation.

---

# DEMONSTRATION H — PRECISION BEAM SHAPING

## 12. Transforming light into engineered illumination fields

### Objective

Demonstrate that RESONANT can calculate optical elements that transform an incoming beam into prescribed illumination distributions.

This demonstration should emphasize practical engineering applications.

### Target configurations

Provide:
- Uniform rectangular illumination.
- Uniform circular illumination.
- Ring-shaped illumination.
- Line illumination.
- Multiple uniform illumination regions.
- Custom intensity distributions.

### Required implementation

Support:
- Beam geometry.
- Beam divergence.
- Source intensity distribution.
- Optical surface optimization.
- Target uniformity analysis.
- Energy efficiency analysis.

Allow the user to compare an unmodified beam against the optimized output.

### Quantitative metrics

Calculate:
- Mean target irradiance.
- Irradiance uniformity.
- RMS deviation.
- Maximum deviation.
- Optical efficiency.
- Power outside the target region.

### Visualization

Show:
- Incoming beam.
- Optical element.
- Output beam.
- Target illumination.
- Two-dimensional intensity map.
- Three-dimensional ray visualization.

### Acceptance criteria

At least three different illumination distributions must be generated and evaluated using actual forward simulation.

---

### Image analysis

Where appropriate, calculate:
- Normalized image similarity.
- RMS error.
- Contrast ratio.
- Spatial resolution.
- Target uniformity.
- Peak intensity.
- Mean intensity.

Use metrics appropriate to the particular demonstration rather than forcing every phenomenon into an image-comparison metric.

### Sensitivity analysis

Allow users to investigate the effects of:

- Source direction.
- Source angular extent.
- Source position.
- Projection distance.
- Optical geometry.
- Refractive index.
- Wavelength.
- Ray sampling density.

### Comparative analysis

Where applicable, compare:
- Refractive versus reflective.
- Binary versus grayscale.
- Single-condition versus multi-condition.
- Monochromatic versus multispectral.
- Initial versus optimized geometry.

Use consistent visual scales when comparing intensity maps.

---

## 20. Demonstration-specific tests

F:
- Multiple focal locations.
- Ring distribution.
- Rectangular or linear distribution.

G:
- Three-dimensional ray distribution.
- Volumetric sampling.
- Spatial target evaluation.

H:
- Uniform rectangular beam.
- Circular or ring beam.
- Multiple illumination patterns.
- Uniformity analysis.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: PHASE 4
  - evidence: 'PHASE 4' [head]; 'Implement' [body]; 'Provide' [body]; 'Extend' [body]; 'Support' [body]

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
- Work: WORK-000293
- Evidence: pending
