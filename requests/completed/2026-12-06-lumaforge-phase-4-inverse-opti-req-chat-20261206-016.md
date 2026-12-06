# Request: LumaForge phase 4 - inverse optical design: target mapping, surface generation, 

**Request ID:** REQ-CHAT-20261206-016
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T13:29:35-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> LumaForge phase 4 - inverse optical design: target mapping, surface generation, optimization, forward validation, quality analysis and design refinement, starting with the single-element refractive design.

It is one phase of the LumaForge prompt (REQ-CHAT-20261206-012, recorded whole there; ADR-000337; docs/requirements/lumaforge.md RES-LUMA-001..023; docs/architecture/LUMAFORGE_ARCHITECTURE.md, whose section 9 gives the plan by phase). LumaForge consumes the shared optical engine src/core/optics (ADR-000336) and never implements a competing tracer, material catalogue, source model, target reader or caustic solver. The phase passes its own completion gate with tests, evidence and documentation. It builds on phase 3 and consumes the shared engine's inverse design of REQ-CHAT-20261206-003 (TransportMap, SurfaceDesign, forward validation, DesignReport) and later its multi-condition and analysis work (REQ-CHAT-20261206-004, -005); LumaForge adds no caustic solver. Metrics the engine lacks (PSNR, SSIM, edge sharpness) are added as a shared file in src/core/optics if needed.

The prompt's text for this phase and the sections it implements:

## Phase 4 — Inverse optical design

Implement:

- Target mapping.
- Surface generation.
- Optimization.
- Forward validation.
- Quality analysis.
- Design refinement.

Start with the most tractable single-element refractive design.

Keep the architecture extensible for compound assemblies and additional optimization methods.

### Stage 5 — Calculate and preview

The application should guide the user through the calculation.

Show:

- Design progress.
- Current optimization stage.
- Estimated remaining work where meaningful.
- Preliminary geometry.
- Actual simulated projection.
- Target-versus-result comparison.

Do not display a decorative animation and claim that an optical calculation has completed.

The calculation must use the actual optical simulation and inverse-design infrastructure.

When optimization completes, display:

- The calculated optical object.
- The predicted projection.
- A quality summary.
- Any limitations.
- Suggested improvements.

## 5.2 Inverse optical design

The solver must calculate geometry from a target optical result.

Support:

- Target irradiance mapping.
- Ray mapping.
- Surface reconstruction.
- Surface regularization.
- Geometry constraints.
- Optimization objectives.
- Multiple target regions.
- Multiple source conditions.
- Forward validation after optimization.

Separate the inverse solver from the forward simulation engine.

The inverse solver must not simply generate a surface that visually resembles the target.

It must produce an optical geometry whose forward simulation reproduces the intended behavior.

# 8. DESIGN OPTIMIZATION

The inverse-design system must support multiple objectives.

Initial optimization objectives:

- Image similarity.
- Contrast.
- Edge sharpness.
- Irradiance accuracy.
- Energy efficiency.
- Target coverage.
- Surface smoothness.
- Geometric complexity.

Future objectives:

- Minimum thickness.
- Minimum number of components.
- Robustness to alignment.
- Robustness to source variation.
- Manufacturing tolerance.
- Multi-wavelength performance.
- Multi-source performance.

Allow optimization weights to be adjusted in advanced settings.

The normal user should see a few understandable choices:

- Best image quality.
- Best brightness.
- Simplest optical object.
- Balanced design.

Advanced users can control individual objective weights.

Do not force every design to use the same optimization algorithm.

Create an extensible optimizer interface supporting future gradient-based, evolutionary, stochastic, adjoint, and hybrid methods as appropriate.

The physics engine and optimization algorithms must remain separate.

# 15. QUANTITATIVE ANALYSIS

Implement an optical analysis subsystem.

Report:

- Image similarity.
- PSNR.
- SSIM.
- Contrast.
- Edge sharpness.
- Target coverage.
- Irradiance error.
- Energy efficiency.
- Energy conservation.
- Uniformity.
- Projection distortion.
- Geometric displacement.
- Sensitivity to source position.
- Sensitivity to projection distance.

Do not use any single metric as the sole indicator of optical quality.

Provide visual error maps and quantitative summaries.

For grayscale targets, report both global and regional intensity errors.

For binary targets, report contrast separation and edge transition quality.

Clearly explain metrics in plain language.

# 16. ROBUSTNESS AND FEASIBILITY

Include a basic feasibility assessment before expensive optimization.

Evaluate whether the requested target is plausible given:

- Source characteristics.
- Source power.
- Source angular extent.
- Optical aperture.
- Projection distance.
- Target size.
- Material properties.
- Optical configuration.

Identify impossible or poorly conditioned designs.

Provide helpful recommendations.

Examples:

- Increase the optical aperture.
- Reduce the projection distance.
- Simplify the image.
- Change the source.
- Change the material.
- Reduce target resolution.
- Accept lower contrast.

Build the architecture for uncertainty and tolerance analysis.

Future robustness variables should include:

- Alignment errors.
- Source-angle variation.
- Material variation.
- Geometry errors.
- Projection-surface position.
- Surface quality.

Do not silently present an ideal result as a robust physical prediction.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: PERFORMANCE (confidence high)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests PERFORMANCE: performance/resource problem in the request statement: optimization)
  - evidence: 'phase 4' [head]; 'implements' [body]; 'phase 3' [body]; 'adds' [body]; 'added' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase 4 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase 4 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000290
- Evidence: pending
