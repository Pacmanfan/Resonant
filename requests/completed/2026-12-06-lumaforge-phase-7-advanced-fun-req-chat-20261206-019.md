# Request: LumaForge phase 7 - advanced functionality: custom sources, reflective designs, 

**Request ID:** REQ-CHAT-20261206-019
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T13:29:36-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> LumaForge phase 7 - advanced functionality: custom sources, reflective designs, curved projection surfaces, multi-condition optimization, advanced material definitions, the experimental workspace, robustness analysis and extension points for wave optics.

It is one phase of the LumaForge prompt (REQ-CHAT-20261206-012, recorded whole there; ADR-000337; docs/requirements/lumaforge.md RES-LUMA-001..023; docs/architecture/LUMAFORGE_ARCHITECTURE.md, whose section 9 gives the plan by phase). LumaForge consumes the shared optical engine src/core/optics (ADR-000336) and never implements a competing tracer, material catalogue, source model, target reader or caustic solver. The phase passes its own completion gate with tests, evidence and documentation. It builds on phases 4 to 6 and on the shared engine's REQ-CHAT-20261206-004 and -005.

The prompt's text for this phase and the sections it implements:

## Phase 7 — Advanced functionality

Implement the highest-value advanced capabilities that fit the project scope:

- Custom sources.
- Reflective designs.
- Curved projection surfaces.
- Multi-condition optimization.
- Advanced material definitions.
- Experimental workspace.
- Robustness analysis.

Provide extension points for future wave optics.

# 10. ADVANCED SETTINGS AND EXPERT CONTROLS

All advanced controls should be accessible without cluttering the default workflow.

Create dedicated expandable sections.

Potential sections:

**Source Settings**
- Detailed source geometry.
- Angular distribution.
- Spectral distribution.
- Divergence.
- Polarization.
- Coherence metadata.

**Material Settings**
- Refractive index.
- Dispersion model.
- Absorption.
- Transmission.
- Custom material data.

**Solver Settings**
- Algorithm.
- Iteration limits.
- Convergence tolerance.
- Optimization weights.
- Regularization.
- Ray count.
- Sampling strategy.

**Geometry Settings**
- Surface representation.
- Mesh density.
- Boundary constraints.
- Thickness.
- Curvature constraints.
- Component count.

**Simulation Settings**
- Resolution.
- Ray count.
- Spectral sampling.
- Source sampling.
- Accuracy level.
- CPU/GPU selection.

**Fabrication Geometry**
- Mold workflow.
- Geometry resolution.
- Offsets.
- Registration features.
- Export formats.

Provide sensible defaults for every section.

Remember that an advanced feature being implemented does not mean it should be visible by default.

# 14. EXPERIMENTAL WORKSPACE

Although LumaForge is primarily a guided design tool, it should support serious experimentation.

Provide an optional Experiment workspace.

Features:

- Design variants.
- Parameter sweeps.
- Side-by-side comparisons.
- Optimization history.
- Source variation studies.
- Material variation studies.
- Projection-distance sweeps.
- Sensitivity analysis.
- User notes.
- Experimental observations.

Allow a design to be duplicated into a new experimental branch.

Preserve the original design.

The experimental workspace should remain hidden or secondary for new users.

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

## 5.3 Physics model transparency

Establish a documented capability matrix.

Initial implementation should include geometric optics.

Clearly distinguish the following:

| Capability | Initial status |
|---|---|
| Geometric ray tracing | Required |
| Refraction | Required |
| Reflection | Required |
| Fresnel effects | Required |
| Total internal reflection | Required |
| Absorption/transmission | Required |
| Extended sources | Required |
| Wavelength-dependent material properties | Required |
| Polarization | Extensible, implementation as appropriate |
| Diffraction | Future wave-optics capability |
| Interference | Future wave-optics capability |
| Coherence effects | Future wave-optics capability |
| Thermal effects | Future coupled-physics capability |

Do not claim diffraction, interference, or laser coherence effects are simulated when only ray optics is being used.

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
  - evidence: 'phase 7' [head]; 'implements' [body]; 'implements' [body]; 'Phase 7' [body]; 'Implement' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase 7 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase 7 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000296
- Evidence: pending
