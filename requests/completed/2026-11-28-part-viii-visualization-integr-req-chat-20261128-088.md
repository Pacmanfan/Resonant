# Request: # PART VIII — VISUALIZATION

Integrate deeply with the Milestone 28 visualizatio

**Request ID:** REQ-CHAT-20261128-088
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:05-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART VIII — VISUALIZATION

Integrate deeply with the Milestone 28 visualization engine.

The objective is to make metamaterial behavior visually understandable without sacrificing scientific accuracy.

## 8.1 Geometry visualization

Show:

- Unit-cell boundaries.
- Material regions.
- Resonant inclusions.
- Voids and channels.
- Periodic arrangements.
- Defects.
- Graded structures.
- Interfaces.

Allow the user to inspect individual cells and the full assembly.

## 8.2 Acoustic field visualization

Support:

- Volumetric pressure.
- Pressure magnitude.
- Pressure phase.
- Wavefronts.
- Isosurfaces.
- Cross-sectional maps.
- Acoustic intensity vectors.
- Energy density.
- Animated propagation.

## 8.3 Dispersion visualization

Provide:

- Band diagrams.
- Band-gap regions.
- Selected mode shapes.
- Frequency markers.
- Wavevector path indicators.
- Interactive mode inspection.

## 8.4 Particle visualization

Use particle tracers only when their interpretation is scientifically appropriate.

For example, acoustic particle velocity tracers may illustrate the modeled oscillatory motion of fluid particles.

Do not present arbitrary moving particles as literal representations of acoustic energy.

Provide legends explaining what the particles represent.

## 8.5 Energy visualization

Show:

- Incident energy.
- Reflected energy.
- Transmitted energy.
- Absorbed energy.
- Localized energy.
- Target-region concentration.

Where supported, visualize acoustic intensity vectors and energy flow.

## 8.6 Focal-region inspection

Allow interactive placement of a target region.

Display:

- Peak field value.
- Average field value.
- Integrated energy.
- Concentration ratio.
- Focal position.
- Focal dimensions.
- Frequency response.

Update these values from actual simulation data.

## 8.7 Comparison mode

Support synchronized comparisons between:

- Reference material.
- Engineered material.
- Different unit cells.
- Different frequencies.
- Different geometry revisions.
- Optimized and unoptimized designs.

Provide difference maps and quantitative comparison.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Integrate, Milestone
  - evidence: 'Integrate' [head]; 'Milestone' [head]; 'objective' [body]; 'Allow' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 15 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Visualization integration. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 15 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Visualization integration. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000165
- Evidence: pending
