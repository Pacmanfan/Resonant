# Request: LumaForge phase 1 - the standalone application foundation: the lumaforge executa

**Request ID:** REQ-CHAT-20261206-013
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T13:29:34-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> LumaForge phase 1 - the standalone application foundation: the lumaforge executable, main window, identity, home screen, preferences, project management and the basic project package, the example gallery framework and the guided workflow framework.

It is one phase of the LumaForge prompt (REQ-CHAT-20261206-012, recorded whole there; ADR-000337; docs/requirements/lumaforge.md RES-LUMA-001..023; docs/architecture/LUMAFORGE_ARCHITECTURE.md, whose section 9 gives the plan by phase). LumaForge consumes the shared optical engine src/core/optics (ADR-000336) and never implements a competing tracer, material catalogue, source model, target reader or caustic solver. The phase passes its own completion gate with tests, evidence and documentation. It builds on phase 0 (REQ-CHAT-20261206-012: the audit, ADR-000337, RES-LUMA-001..023) and on master with the shared optical engine of REQ-CHAT-20261206-002 (commit 127b7a0f). It needs nothing of the engine's later requests. It adds src/lumaforge/{model,app,main}, src/core/archive (the stored ZIP container), the layering rules of ADR-000337, the test suite lumaforge with a launch test of the real executable, and docs/lumaforge/. At the end of this phase LumaForge must launch independently of the main RESONANT application.

The prompt's text for this phase and the sections it implements:

## Phase 1 — Standalone application foundation

Implement:

- LumaForge executable.
- Main window.
- Application identity.
- Home screen.
- Project management.
- Shared-library integration.
- Basic project format.
- Example gallery framework.
- Guided workflow framework.

At the end of this phase, LumaForge must launch independently of the main RESONANT application.

# 2. PRODUCT IDENTITY AND ARCHITECTURE

## 2.1 Application name

**LumaForge**

Full identity:

**LumaForge — Computational Optical Design by RESONANT**

Tagline:

**Shape Light. Create Form.**

The application should have its own visual identity consistent with the RESONANT ecosystem.

Do not make the application appear to be a generic RESONANT module or a dialog inside the existing application.

It must feel like a purpose-built product.

## 2.2 Standalone application requirement

LumaForge must be its own application.

It should have:

- Its own executable/application entry point.
- Its own main window.
- Its own application lifecycle.
- Its own user preferences.
- Its own project management.
- Its own guided workflow.
- Its own example library.
- Its own application documentation.
- Its own application branding.
- Its own independent launch experience.

It must be possible to launch LumaForge without opening the main RESONANT application.

However, LumaForge is part of the RESONANT ecosystem and should reuse appropriate existing RESONANT libraries.

## 2.3 Shared library architecture

Audit the existing RESONANT codebase before designing the integration.

Identify reusable capabilities including:

- Optical and electromagnetic simulation infrastructure.
- Geometry and mesh representations.
- Material definitions.
- Field and ray visualization.
- OpenGL rendering.
- Numerical optimization.
- Image processing.
- Scientific data structures.
- Project packaging.
- Serialization.
- Protobuf APIs.
- Automation interfaces.
- Logging and diagnostics.
- Existing GUI components and design systems.
- Demo Studio infrastructure where reusable.

Reuse existing libraries instead of creating competing implementations.

Do not fork or duplicate RESONANT functionality unnecessarily.

LumaForge should have a clear application layer that consumes shared scientific and engineering libraries through well-defined interfaces.

If existing RESONANT functionality is insufficient, extend it through reusable interfaces rather than introducing LumaForge-specific hacks into unrelated components.

The architecture should support future applications in the RESONANT ecosystem.

## 2.4 Independent application, shared ecosystem

Maintain clear boundaries:

**LumaForge owns:**
- User workflows.
- Optical design projects.
- Optical assembly editing.
- Guided design experiences.
- Optical-specific presets and examples.
- Application preferences.
- Optical project management.
- Optical geometry generation workflows.

**RESONANT shared libraries own:**
- Reusable simulation infrastructure.
- Common geometry and material infrastructure.
- Numerical and optimization services.
- Shared rendering infrastructure.
- Common serialization and messaging facilities.
- Reusable scientific algorithms.

Document the integration boundaries.

Avoid circular dependencies between LumaForge and RESONANT libraries.

# 3. PRODUCT DESIGN PHILOSOPHY

This section is critical.

The application must be designed around ease of use, not around exposing every available engineering parameter.

A novice should be able to create a basic optical design without understanding:

- Refractive index.
- Snell's law.
- Fresnel equations.
- Ray mapping.
- Caustics.
- Optimization algorithms.
- Mesh topology.
- Irradiance distributions.

The application should handle these concepts automatically where possible.

## 3.1 Progressive disclosure

Use progressive disclosure throughout the application.

Default experience:

- Simple language.
- Guided workflow.
- Sensible defaults.
- Visual previews.
- Minimal technical controls.
- Clear next steps.
- Helpful explanations.
- Automatic parameter selection where appropriate.

Advanced experience:

- Detailed optical properties.
- Custom source distributions.
- Material dispersion.
- Ray counts.
- Solver selection.
- Optimization weights.
- Mesh resolution.
- Surface constraints.
- Numerical convergence.
- Energy analysis.
- Sensitivity analysis.
- Advanced export settings.

Advanced controls should be hidden behind clearly labeled expandable sections, settings panels, or an Advanced Mode.

Do not clutter the initial workspace with dozens of controls.

## 3.2 Avoid unnecessary modes

The user should not have to choose between numerous engineering modes just to begin.

The application should present a straightforward primary workflow:

1. What do you want to create?
2. What should illuminate it?
3. Where should the light go?
4. Calculate the optical design.
5. Preview and refine.
6. Prepare the physical geometry.

Advanced functionality should be accessible within these steps.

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

## 4.1 Home screen

The home screen should provide three primary actions:

**Create a design**

Start a new optical design from text, an image, a pattern, or a custom target.

**Explore examples**

Browse included, fully functional optical designs that users can inspect, simulate, modify, and save as their own projects.

**Open a project**

Continue an existing optical design.

Also provide:

- Recent projects.
- Example gallery.
- Short introduction.
- Application version.
- Access to settings.
- Access to documentation.

Use a visually attractive optical theme.

The interface should demonstrate the relationship between light, geometry, and projected patterns.

Avoid making the home screen look like an engineering control panel.

## 4.2 Guided workflow

The primary workflow should be organized into six stages.



# 13. DESIGN HISTORY, PROJECTS, AND REPRODUCIBILITY

LumaForge projects must be first-class, self-contained design artifacts.

A project should preserve:

- Target image.
- Processed target.
- Source definitions.
- Material definitions.
- Optical assembly.
- Projection configuration.
- Solver settings.
- Optimization history.
- Simulation results.
- Quality metrics.
- Geometry exports.
- Design revisions.
- Notes and observations.

Use a versioned project schema.

Support project migration where the schema evolves.

Provide:

- Save.
- Save As.
- Duplicate.
- Import.
- Export.
- Revert to prior revision.
- Compare revisions.

Use a self-contained package format consistent with RESONANT's existing ZIP packaging conventions where appropriate.

A project must be reproducible.

Record relevant software, algorithm, solver, and material-data versions.

Allow a user to rerun an old design and compare its new result with the stored result.

Do not make the GUI session state the sole source of design information.

# 19. APPLICATION SETTINGS

Create a dedicated preferences interface.

Include:

- Theme.
- Recent projects.
- Default units.
- Default source.
- Default material.
- Default projection.
- Default simulation quality.
- CPU/GPU preferences.
- Advanced-mode visibility.
- Example library management.
- Project storage.
- Logging and diagnostics.

The default application experience should remain simple regardless of the number of available settings.

Advanced settings must not overwhelm the normal workflow.

# 22. VISUAL DESIGN AND INTERACTION QUALITY

The application should feel like a polished creative engineering tool.

Visual characteristics:

- Modern.
- Clean.
- Optical and scientific.
- Strong visual hierarchy.
- Generous visualization space.
- Clear workflow progression.
- Minimal clutter.
- Intuitive controls.

The optical preview should be a central feature, not a tiny panel.

Use accessible terminology.

Technical terminology should appear when needed, accompanied by concise explanations.

Make the application usable on different desktop window sizes.

Use the existing RESONANT design language where appropriate, but establish a distinct LumaForge identity.

Do not compromise scientific visualization for decorative effects.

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
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: framework, phase 1
  - evidence: 'phase 1' [head]; 'framework' [head]; 'framework' [head]; 'implements' [body]; 'phase 0' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase 1 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase 1 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000284
- Evidence: pending
