# Request: # 4. Reconfigurable geometry

Implement infrastructure for geometry that can cha

**Request ID:** REQ-CHAT-20261128-134
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:53:35-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 4. Reconfigurable geometry

Implement infrastructure for geometry that can change during operation.

The first implementation should prioritize geometries and mechanisms compatible with existing RESONANT structural and mesh systems.

Support, where feasible:

- Hinged components.
- Sliding components.
- Rotating elements.
- Telescoping structures.
- Adjustable linkages.
- Foldable structures.
- Deployable lattices.
- Variable-angle members.
- Repositionable resonators.
- Reconfigurable boundaries.
- Mechanically adjustable apertures.

The geometry system must maintain:

- Component identity.
- Local and global coordinate systems.
- Geometric constraints.
- Joint relationships.
- Connection integrity.
- Collision information.
- Material assignments.
- Configuration history.

## 4.1 Geometry continuity

Configuration changes must preserve component identity and provenance.

Do not treat every new configuration as an unrelated replacement geometry.

The application should understand that a particular beam, resonator, hinge, or unit cell remains the same physical component as it moves.

## 4.2 Geometric constraints

Support appropriate constraints such as:

- Fixed joints.
- Revolute joints.
- Prismatic joints.
- Slider constraints.
- Distance constraints.
- Angular constraints.
- Linkage constraints.
- Contact constraints where supported.

A constraint must be represented mathematically and enforced by the relevant solver.

Do not merely draw connection symbols.

## 4.3 Collision and interference

Implement geometric interference checks for configuration transitions.

Detect:

- Component intersections.
- Invalid joint movement.
- Self-collision.
- Boundary violations.
- Impossible configurations.

Where continuous collision detection is unavailable, identify the limitations of discrete checks.

An invalid intermediate configuration must not be silently accepted as a valid physical transition.

---

# 5. Reconfigurable connectivity and topology

Physical structure is defined not only by geometry, but also by how components connect.

Implement a general connectivity model for reconfigurable structures.

Support:

- Fixed connections.
- Switchable connections.
- Mechanical couplings.
- Contact-dependent connections.
- Locking mechanisms.
- Releasable connections.
- Variable coupling strength where physically supported.
- Reconfigurable resonator networks.

Represent the connection network explicitly.

The system must distinguish between:

- A component that exists but is disconnected.
- A component that is mechanically connected.
- A component that is in contact but not bonded.
- A component with a compliant connection.
- A component with a rigid connection.
- A component with an actively controlled connection.

## 5.1 Switchable coupling

Allow selected connections to change between supported states.

Examples include:

- Locked and unlocked.
- Coupled and uncoupled.
- High stiffness and low stiffness.
- Contact and separation.
- Mechanically engaged and disengaged.

The physical meaning of every state must be defined.

For example, changing a coupling spring coefficient is valid only if the model identifies the mechanism responsible for that change.

Where a connection changes discontinuously, define how the solver handles the transition and any associated energy or momentum effects.

## 5.2 Topology analysis

Provide tools to inspect the connectivity graph.

Display:

- Nodes.
- Components.
- Connections.
- Active and inactive edges.
- Connected components.
- Paths through the structure.
- Changes between configurations.

Calculate topology-related metrics where meaningful.

Potential metrics include:

- Number of connected components.
- Connectivity degree.
- Path availability.
- Network redundancy.
- Effective connectivity.
- Coupling distribution.

Do not confuse graph connectivity with mechanical stiffness or wave transmission. Those require the appropriate physical analysis.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Implement
  - evidence: 'Implement' [head]; 'Support' [body]; 'Support' [body]; 'Implement' [body]; 'Implement' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Stage 2 of 10 of Prompt 35 (REQ-CHAT-20261128-133, programmable matter and reconfigurable wave structures): Geometry and connectivity: joints, switchable connections, constraints, validation, collisions. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Stage 2 of 10 of Prompt 35 (REQ-CHAT-20261128-133, programmable matter and reconfigurable wave structures): Geometry and connectivity: joints, switchable connections, constraints, validation, collisions. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000098
- Evidence: pending
