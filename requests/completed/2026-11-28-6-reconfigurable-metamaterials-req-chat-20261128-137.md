# Request: # 6. Reconfigurable metamaterials

Extend the metamaterial infrastructure from M

**Request ID:** REQ-CHAT-20261128-137
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:53:35-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 6. Reconfigurable metamaterials

Extend the metamaterial infrastructure from Milestone 31.

The objective is to support metamaterials whose effective behavior can be changed through physical reconfiguration.

Prioritize acoustic and mechanical metamaterials.

Potential architectures include:

- Switchable resonant inclusions.
- Rotating unit cells.
- Repositionable internal masses.
- Variable unit-cell geometry.
- Adjustable internal stiffness.
- Switchable mechanical coupling.
- Reconfigurable lattice orientation.
- Adjustable resonator spacing.
- Variable boundary conditions.
- Reconfigurable defect structures.

## 6.1 Unit-cell state model

A metamaterial unit cell must have a defined configuration state.

Its state should include:

- Geometry.
- Internal resonators.
- Material assignments.
- Connection topology.
- Boundary conditions.
- Actuator positions.
- Dynamic properties.

Allow multiple validated configurations of the same unit-cell design.

## 6.2 Configuration-dependent dispersion

Where the underlying periodic solver supports it, calculate dispersion relations for each configuration.

Compare:

- Band structures.
- Bandgap locations.
- Bandgap widths.
- Propagation modes.
- Group velocity.
- Direction-dependent behavior.
- Defect modes.

Show how a physical configuration change alters the calculated dispersion.

Do not infer dispersion changes from visual geometry alone.

## 6.3 Finite-structure validation

A change in unit-cell dispersion does not automatically establish how a finite device behaves.

Where feasible, validate reconfigured metamaterial designs using finite structures.

Calculate:

- Transmission.
- Reflection.
- Scattering.
- Localization.
- Wave redirection.
- Focusing.
- Energy distribution.

Explicitly report when a result is based on an infinite periodic approximation rather than a finite structure.

---

# 7. Programmable waveguides and wave-field routing

Create a reusable framework for physically reconfigurable wave propagation paths.

The initial implementation should focus on acoustic and mechanical waves.

Support structures whose physical configuration can alter the propagation path.

Examples include:

- Adjustable acoustic channels.
- Switchable waveguide branches.
- Reconfigurable resonant paths.
- Variable-aperture structures.
- Mechanically redirected waveguides.
- Switchable reflective boundaries.
- Reconfigurable acoustic cavities.
- Networks of coupled resonant channels.

The system should allow the user to define a desired propagation configuration and calculate the resulting physical response.

## 7.1 Wave routing

Support a routing graph where branches can be enabled, disabled, or physically reconfigured.

The application must calculate:

- Input and output fields.
- Transmission through each route.
- Reflection at interfaces.
- Energy distribution.
- Attenuation.
- Cross-coupling.
- Interference between paths.

Do not represent wave routing as a purely logical switch when the actual mechanism changes geometry or boundary conditions.

## 7.2 Reconfiguration comparison

Provide side-by-side comparisons of the same structure in different configurations.

Display the actual calculated field and transmission behavior.

A user should be able to see how one physical system performs multiple functions through different configurations.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Extend, Milestone
  - evidence: 'Extend' [head]; 'Milestone' [head]; 'objective' [body]; 'should include' [body]; 'Allow' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 5 of 10 of Prompt 35 (REQ-CHAT-20261128-133, programmable matter and reconfigurable wave structures): Reconfigurable wave structures. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 5 of 10 of Prompt 35 (REQ-CHAT-20261128-133, programmable matter and reconfigurable wave structures): Reconfigurable wave structures. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000113
- Evidence: pending
