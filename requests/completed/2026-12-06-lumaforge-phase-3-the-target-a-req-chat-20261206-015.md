# Request: LumaForge phase 3 - the target and the guided design workflow: image import, tex

**Request ID:** REQ-CHAT-20261206-015
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T13:29:35-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> LumaForge phase 3 - the target and the guided design workflow: image import, text targets, binary and grayscale targets, source selection, projection configuration and material selection in the guided workflow.

It is one phase of the LumaForge prompt (REQ-CHAT-20261206-012, recorded whole there; ADR-000337; docs/requirements/lumaforge.md RES-LUMA-001..023; docs/architecture/LUMAFORGE_ARCHITECTURE.md, whose section 9 gives the plan by phase). LumaForge consumes the shared optical engine src/core/optics (ADR-000336) and never implements a competing tracer, material catalogue, source model, target reader or caustic solver. The phase passes its own completion gate with tests, evidence and documentation. It builds on phase 2. Text, SVG, PNG and JPEG are read by the shared engine's target distributions of REQ-CHAT-20261206-003 (vendored stb_truetype, stb_image, nanosvg; ADR-000336 decision 6); LumaForge's processing pipeline (crop, resize, rotate, invert, brightness, contrast, gamma, threshold, grayscale, aspect ratio, dimensions) is its own Qt-free code. The user must be able to complete the configuration without accessing advanced controls.

The prompt's text for this phase and the sections it implements:

## Phase 3 — Target and guided design workflow

Implement:

- Image import.
- Text targets.
- Binary targets.
- Grayscale targets.
- Source selection.
- Projection configuration.
- Material selection.
- Guided user workflow.

The user must be able to complete the configuration without accessing advanced controls.

### Stage 1 — Create your target

The user can:

- Upload PNG.
- Upload JPEG.
- Upload SVG.
- Enter text.
- Choose a predefined pattern.
- Create a simple geometric target.
- Import an existing grayscale image.

Image processing controls:

- Crop.
- Resize.
- Rotate.
- Invert.
- Brightness.
- Contrast.
- Gamma.
- Threshold.
- Grayscale conversion.
- Aspect ratio.
- Target dimensions.

Support two principal target types:

**Black-and-white**

Binary target with dark and bright regions.

**Grayscale**

Continuous intensity target representing desired relative irradiance.

Do not limit targets to photographs.

Support logos, symbols, typography, geometric patterns, gradients, and custom target definitions.

Provide a clear preview of the processed target.

### Stage 2 — Choose your light source

Provide simple source presets:

- Sunlight.
- Laser.
- Flashlight.
- White LED.
- Ambient light.
- Custom source.

Each preset should provide reasonable defaults.

The user should be able to change simple properties such as:

- Light color.
- Brightness or power.
- Direction.
- Distance.
- Beam size or spread.

Advanced controls should expose:

- Source emitting area.
- Angular distribution.
- Spectral distribution.
- Wavelength.
- Bandwidth.
- Divergence.
- Coherence metadata.
- Polarization metadata.
- Source geometry.
- Spatial and angular intensity distribution.

The application must model the physical distinctions between sources.

Do not assume that all light sources can produce equivalent optical results.

Support multiple sources in the underlying data model, even if the initial guided workflow defaults to one source.

### Stage 3 — Choose the projection

Provide intuitive projection presets:

- Image onto a flat screen.
- Image onto a curved surface.
- Image onto a custom 3D surface.
- Circular or rectangular beam.
- Ring or line.
- Multiple focal regions.
- Custom illumination pattern.
- Reflective projection.

The user should define:

- Projection distance.
- Desired image size.
- Projection surface.
- Target orientation.
- Target position.

For a simple first-time workflow, offer a distance and projected-size control with sensible defaults.

Advanced mode should allow full projection-plane geometry, surface meshes, orientation, and spatial positioning.

The same target should be reusable with different projection configurations.

### Stage 4 — Choose the optical design

Default users should not have to select an optical architecture manually.

LumaForge should recommend an appropriate configuration.

Initial supported designs:

- Single-surface freeform refractive optic.
- Two-sided freeform refractive optic.
- Compound optical assembly.
- Reflective optic.
- Multi-component optical assembly.

Start with a single optical element as the default, but make the design data model capable of representing complete optical assemblies.

An assembly can contain:

- Multiple components.
- Multiple surfaces per component.
- Different materials.
- Relative positioning.
- Reflective surfaces.
- Refractive surfaces.
- Apertures and stops.
- Future coatings and optical structures.

Advanced users should be able to expand the assembly and inspect individual components.

# 7. TARGET PROCESSING AND IMAGE QUALITY

Implement a dedicated target-processing subsystem.

A target should be represented as a desired optical distribution, not simply a bitmap.

Support:

- Binary target.
- Grayscale target.
- Multiple target regions.
- Image masks.
- Geometric patterns.
- Text outlines.
- Custom mathematical distributions.
- Spatial targets.

Support image normalization and configurable intensity mapping.

For grayscale targets, account for energy conservation and physically achievable irradiance distributions.

Do not assume arbitrary grayscale values can be reproduced perfectly by a passive optic.

Provide an achievable-target assessment.

When a target is physically unrealistic, explain why and offer reasonable adjustments.

Possible adjustments include:

- Increasing optical aperture.
- Changing projection distance.
- Changing source.
- Changing material.
- Simplifying the target.
- Reducing target resolution.
- Changing contrast.

## 3.3 Explain technical decisions

When the application makes an automatic decision, it should be possible to understand why.

Examples:

- "We selected a refractive optical element because your target is a projected image."
- "Your selected flashlight has a relatively wide beam. This may reduce image contrast."
- "The current projection distance is likely to produce a slightly blurred result with sunlight."
- "This design requires a more complex surface to reproduce the grayscale target."
- "Your selected material has no measured dispersion data. Published or estimated values are being used."

Provide short explanations, with optional expandable technical details.

Never silently substitute an approximate physical model for a more accurate one without indicating the limitation.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: phase 3
  - evidence: 'phase 3' [head]; 'implements' [body]; 'phase 2' [body]; 'must be able' [body]; 'implements' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase 3 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase 3 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000288
- Evidence: pending
