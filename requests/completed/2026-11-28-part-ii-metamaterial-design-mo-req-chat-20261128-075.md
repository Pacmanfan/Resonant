# Request: # PART II — METAMATERIAL DESIGN MODEL

Introduce a reusable engineered-wave-stru

**Request ID:** REQ-CHAT-20261128-075
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:03-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART II — METAMATERIAL DESIGN MODEL

Introduce a reusable engineered-wave-structure representation.

The model must describe both the physical structure and the intended wave behavior.

## 2.1 Structure definition

Support:

- Unit cells.
- Periodic arrays.
- Finite periodic structures.
- Non-periodic engineered structures.
- Layered structures.
- Graded structures.
- Resonant inclusions.
- Embedded resonators.
- Cavities.
- Channels.
- Lattices.
- Perforated structures.
- Composite material arrangements.

A structure must be representable as a combination of geometry, material regions, interfaces, and physical boundary conditions.

## 2.2 Unit-cell representation

Implement a first-class unit-cell model.

Support:

- Unit-cell dimensions.
- Lattice vectors.
- Cell topology.
- Material regions.
- Internal voids.
- Embedded resonators.
- Interfaces.
- Periodic boundary relationships.
- Orientation.
- Symmetry information.

Support common lattice types where appropriate:

- Square.
- Rectangular.
- Triangular.
- Hexagonal.
- Custom.

Do not assume that a unit cell is always rectangular.

## 2.3 Periodic structures

Allow unit cells to be assembled into finite structures.

Support:

- One-dimensional periodic arrangements.
- Two-dimensional periodic arrangements.
- Three-dimensional periodic arrangements where the geometry and solver support them.
- Variable cell counts.
- Defects.
- Missing cells.
- Modified cells.
- Graded periodicity.
- Spatially varying cell dimensions.

Preserve the distinction between an infinite periodic approximation and a finite physical structure.

## 2.4 Geometry parameters

Expose geometry as editable design parameters.

Examples:

- Lattice spacing.
- Inclusion diameter.
- Cavity dimensions.
- Neck width.
- Channel width.
- Resonator mass.
- Resonator stiffness.
- Membrane thickness.
- Structural thickness.
- Void fraction.
- Material-region dimensions.

Allow parameter constraints and manufacturing bounds.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Introduce, reusable
  - evidence: 'Introduce' [head]; 'reusable' [head]; 'Support' [body]; 'Implement' [body]; 'first-class' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 2 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Unit-cell and periodic geometry model. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 2 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Unit-cell and periodic geometry model. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000042
- Evidence: pending
