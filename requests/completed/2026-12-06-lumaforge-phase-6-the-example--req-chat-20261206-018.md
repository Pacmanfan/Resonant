# Request: LumaForge phase 6 - the example library: at least five complete, functional, rep

**Request ID:** REQ-CHAT-20261206-018
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T13:29:36-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> LumaForge phase 6 - the example library: at least five complete, functional, reproducible example projects (preferably all eight of the prompt), editable and protected, each an automated regression test.

It is one phase of the LumaForge prompt (REQ-CHAT-20261206-012, recorded whole there; ADR-000337; docs/requirements/lumaforge.md RES-LUMA-001..023; docs/architecture/LUMAFORGE_ARCHITECTURE.md, whose section 9 gives the plan by phase). LumaForge consumes the shared optical engine src/core/optics (ADR-000336) and never implements a competing tracer, material catalogue, source model, target reader or caustic solver. The phase passes its own completion gate with tests, evidence and documentation. It builds on phases 4 and 5; examples 6 to 8 (angle-dependent projection, chromatic light, many places at once) need the shared engine's multi-condition, spectral and point-target work (REQ-CHAT-20261206-004, -005). The examples ship as folder-form projects under examples/lumaforge/ with a catalogue and open as untitled copies.

The prompt's text for this phase and the sections it implements:

## Phase 6 — Example library

Complete at least five functional examples.

Preferably deliver all eight specified examples.

Ensure each is editable and reproducible.

# 11. INCLUDED EXAMPLE LIBRARY

The application must ship with at least FIVE complete, pre-generated optical design examples.

These are not screenshots or static illustrations.

Each example must contain:

- A saved optical project.
- A target definition.
- A source definition.
- Material definitions.
- Optical assembly geometry.
- Projection configuration.
- Simulation results.
- Quality metrics.
- A descriptive explanation.
- Instructions for exploring and modifying it.

Examples should be immediately openable and reproducible.

Provide an Explore Examples gallery on the home screen.

Each example should have:

- Thumbnail.
- Name.
- Description.
- Difficulty.
- Light source.
- Optical type.
- What the user can learn.

Include the following eight examples if feasible. At minimum, complete the first five.

## Example 1 — Light Writes a Word

**Category:** Refractive image projection.

Create a transparent freeform optical object that projects a bold word onto a flat screen.

Use a simple, high-contrast text target.

Demonstrate:

- Text-to-target conversion.
- Inverse optical design.
- Forward simulation.
- Projection distance.
- Image quality.
- Geometry inspection.

Allow users to change the text and recalculate the design.

This is the flagship introductory example.

## Example 2 — A Picture Made of Light

**Category:** Grayscale projection.

Create an optical assembly designed to reproduce a grayscale image.

Demonstrate:

- Grayscale target processing.
- Irradiance redistribution.
- Energy constraints.
- Image similarity.
- Contrast and sharpness.
- Limitations of passive optics.

Allow the user to replace the image and explore how target complexity affects the solution.

## Example 3 — The Solar Signature

**Category:** Sunlight and refractive caustics.

Create an optic that produces a recognizable image or symbol when illuminated by sunlight.

Demonstrate:

- Extended solar source modeling.
- Source direction.
- Projection distance.
- Angular source effects.
- Image blur and contrast.
- Sensitivity to sun position.

Allow the user to change solar incidence and observe the projection.

## Example 4 — Laser Light Sculptor

**Category:** Laser beam shaping.

Create an optical assembly that shapes a laser beam into a ring, rectangle, or other geometric distribution.

Demonstrate:

- Wavelength selection.
- Beam diameter.
- Divergence.
- Optical surfaces.
- Irradiance distribution.
- Beam-shaping objectives.

Clearly indicate that the initial geometric-optics simulation does not calculate diffraction or interference patterns.

## Example 5 — The Reflective Signature

**Category:** Reflective optical design.

Create a reflective surface that redistributes incident light into a recognizable pattern on a target surface.

Demonstrate:

- Reflective surface modeling.
- Surface geometry.
- Incident direction.
- Ray reflection.
- Target irradiance.
- Inverse design.

Allow users to change the target and source direction.

## Example 6 — One Object, Two Images

**Category:** Angle-dependent projection.

Create one optical assembly that produces different patterns under different illumination directions.

The same geometry must be used for every illumination condition.

Demonstrate multi-condition optimization.

Do not substitute separate geometry or textures for the different projections.

## Example 7 — Chromatic Light

**Category:** Spectral behavior.

Create an optic demonstrating wavelength-dependent refraction.

Show how different wavelengths produce different spatial distributions.

Demonstrate dispersion and spectral sampling.

Clearly distinguish geometric spectral dispersion from diffraction and interference.

## Example 8 — Many Places at Once

**Category:** Multiple focal regions.

Create an optical assembly that produces several separate illuminated regions or focal patterns.

Demonstrate multi-target optimization and energy distribution.

Include a visualization of the spatial optical distribution.

Do not claim a stable volumetric image where the simulation only establishes ray density or focal concentration.

## Example library requirements

Users must be able to:

- Open an example.
- Inspect its parameters.
- Inspect the optical assembly.
- Run its simulation.
- Change the source.
- Change the target.
- Change projection distance.
- Change material.
- Recalculate.
- Save a modified copy.

Protect the original examples from accidental modification.

Examples should also serve as automated regression tests for the optical engine.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: BUG (confidence medium)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests BUG: request statement is framed as bug: reproducible)
  - evidence: 'phase 6' [head]; 'implements' [body]; 'implements' [body]; 'Phase 6' [body]; 'deliver' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase 6 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase 6 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000294
- Evidence: pending
