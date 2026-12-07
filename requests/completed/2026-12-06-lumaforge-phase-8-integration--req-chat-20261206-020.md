# Request: LumaForge phase 8 - integration and release readiness: API integration, document

**Request ID:** REQ-CHAT-20261206-020
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-12-06T13:29:36-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> LumaForge phase 8 - integration and release readiness: API integration, documentation, the full regression suite, the usability, performance and architecture audits, example verification, packaging and installation, independent launch verification.

It is one phase of the LumaForge prompt (REQ-CHAT-20261206-012, recorded whole there; ADR-000337; docs/requirements/lumaforge.md RES-LUMA-001..023; docs/architecture/LUMAFORGE_ARCHITECTURE.md, whose section 9 gives the plan by phase). LumaForge consumes the shared optical engine src/core/optics (ADR-000336) and never implements a competing tracer, material catalogue, source model, target reader or caustic solver. The phase passes its own completion gate with tests, evidence and documentation. It builds on phases 1 to 7. The automation transport exposes LumaForgeService through proto/resonant/v1/lumaforge with Struct payloads (ADR-000337 decision 4); the Linux bundle (ADR-000230) gains the lumaforge executable; the prompt's acceptance criteria (section 25) are checked one by one, each with its evidence or its stated limitation.

The prompt's text for this phase and the sections it implements:

## Phase 8 — Integration and release readiness

Complete:

- API integration.
- Documentation.
- Full regression suite.
- Application usability audit.
- Performance audit.
- Architecture audit.
- Example verification.
- Packaging and installation.
- Independent launch verification.

# 17. AUTOMATION AND PROTOBUF API

LumaForge must integrate with the RESONANT automation architecture.

Every meaningful application operation should be accessible through a well-defined API.

This includes:

- Create project.
- Load project.
- Import target.
- Process target.
- Configure source.
- Configure material.
- Configure projection.
- Create optical assembly.
- Run forward simulation.
- Run inverse optimization.
- Retrieve results.
- Analyze results.
- Export geometry.
- Save project.
- Compare revisions.
- Run examples.

GUI operations should invoke the same underlying services used by automation.

Do not implement a separate GUI-only optical engine.

Support programmatic creation and modification of designs.

Maintain API versioning and document the available operations.

The application should eventually be usable by other RESONANT tools and autonomous engineering agents.

# 20. DOCUMENTATION AND SCIENTIFIC REFERENCES

Create application-specific documentation.

Include:

- Getting started.
- Guided workflow.
- Source guide.
- Projection guide.
- Material guide.
- Optical design concepts.
- Simulation limitations.
- Inverse-design methodology.
- Physical geometry export.
- Project format.
- API documentation.
- Example documentation.

Include scientific references for implemented optical methods.

Distinguish:

- Established physics.
- Numerical approximations.
- Engineering assumptions.
- Unimplemented future capabilities.

Document how the software calculates its results.

Do not make unsupported claims about the physical accuracy of an optical design.

# 21. TESTING AND VALIDATION

Testing is mandatory.

## Unit tests

Test:

- Refraction.
- Reflection.
- Fresnel behavior.
- Total internal reflection.
- Absorption.
- Material dispersion.
- Source distributions.
- Ray intersections.
- Coordinate transforms.
- Target processing.
- Irradiance accumulation.
- Geometry generation.
- Project serialization.

## Optical regression tests

Use analytical or independently established expected results wherever possible.

Test:

- Flat-interface refraction.
- Reflection from known surfaces.
- Simple focusing geometries.
- Energy accounting.
- Known material behavior.
- Source angular distributions.

## Inverse-design tests

For each supported problem class:

1. Define a target.
2. Calculate an optical geometry.
3. Run independent forward simulation.
4. Calculate quality metrics.
5. Verify that the design improves over its initial state.

Do not accept a solver simply because it returns a geometry.

## Application tests

Verify:

- Standalone launch.
- Project creation.
- Project loading.
- Target import.
- Source selection.
- Guided workflow.
- Optical optimization.
- Simulation visualization.
- Example exploration.
- Example modification.
- Geometry export.
- Both mold workflows.
- Save and reload.
- Automation operations.

## Example regression tests

All included examples must be reproducible.

Their expected outputs and tolerances should be versioned.

Avoid relying exclusively on exact floating-point image equality. Use physically meaningful numerical tolerances.

# 24. ENGINEERING PROCESS REQUIREMENTS

Follow the project's established engineering workflow.

Before modifying code:

1. Read AGENTS.md and applicable project instructions.
2. Audit the existing architecture.
3. Inspect related RESONANT libraries.
4. Identify existing implementations and reusable interfaces.
5. Establish the intended dependency boundaries.
6. Produce an implementation plan.
7. Identify risks and testing requirements.

Do not begin with broad speculative refactoring.

Prefer small, coherent, verifiable changes.

Do not replace existing infrastructure without demonstrating why it is inadequate.

Maintain compatibility with existing RESONANT functionality.

Use the established work-item, ADR, verification, and evidence conventions.

Create or update:

- Architecture decision records.
- Work items.
- Verification records.
- Test evidence.
- Scientific documentation.

Every completed phase must have an explicit completion gate.

Build and run tests after each meaningful implementation milestone.

Perform a final architecture and integration audit.

Commit changes using the project's established conventions.

Push only after all applicable completion gates pass.

Do not claim functionality is complete unless it is implemented and verified.

Clearly distinguish implemented functionality from placeholders and future extensions.

# 25. ACCEPTANCE CRITERIA

The project is not complete merely because the application window opens.

The following criteria must be satisfied.

## Application

- LumaForge is a standalone application.
- It launches without the main RESONANT application.
- It uses shared RESONANT libraries appropriately.
- It has its own identity and project management.
- It has a polished home screen and guided workflow.

## Ease of use

- A new user can create a basic design without understanding optical engineering.
- Advanced settings are hidden or minimized by default.
- The guided workflow provides understandable feedback.
- The application explains important physical limitations.

## Optical functionality

- Image and text targets work.
- Binary and grayscale targets work.
- Sunlight, laser, flashlight/LED, and ambient source models are available.
- Projection configuration is independent of the target.
- The optical engine performs actual forward simulation.
- Inverse design generates actual optical geometry.
- Forward simulation independently validates inverse-design results.

## Geometry

- Optical assemblies are represented independently of the GUI.
- Positive geometry can be generated.
- Negative mold geometry can be generated.
- Both fabrication workflows are available.
- Exported geometry passes applicable mesh validation.

## Examples

- At least five complete, reproducible examples ship with the application.
- Examples can be opened, inspected, simulated, modified, and saved as new projects.
- Examples use the actual optical engine.

## Engineering

- Core physics has unit tests.
- Inverse-design behavior has regression tests.
- Project serialization is tested.
- Automation interfaces are documented and tested.
- Documentation distinguishes modeled physics from future capabilities.
- Build, test, audit, and verification evidence is available.

# 26. FINAL PRODUCT PRINCIPLE

LumaForge should make a sophisticated scientific process feel approachable.

A user should be able to say:

"I want this image projected onto a wall, from this distance, using sunlight."

And LumaForge should help them turn that intention into:

- A defined optical target.
- A configured illumination system.
- A calculated optical assembly.
- A validated projection.
- A physical geometry.
- A reproducible engineering project.

The application should be simple on the surface and sophisticated underneath.

Do not build a simplified toy that sacrifices scientific correctness.

Do not build an intimidating professional optics application that requires the user to understand everything before they can create something.

Build a guided creative engineering application backed by a serious computational optics platform.

**LumaForge — Shape Light. Create Form.**

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: integration, phase 8
  - evidence: 'phase 8' [head]; 'integration' [head]; 'integration' [head]; 'implements' [body]; 'exposes' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase 8 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase 8 of the LumaForge prompt, split from REQ-CHAT-20261206-012 by its phase 0 (the audit and architecture, ADR-000337) as the owner's prompt asks (section 23). Worked by the LumaForge agent in the worktree track/lumaforge, in order, each claimed by explicit file.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000298
- Evidence: pending
