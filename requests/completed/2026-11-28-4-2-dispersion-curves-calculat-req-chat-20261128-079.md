# Request: ## 4.2 Dispersion curves

Calculate frequency versus wavevector.

Support:

- On

**Request ID:** REQ-CHAT-20261128-079
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:03-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 4.2 Dispersion curves

Calculate frequency versus wavevector.

Support:

- One-dimensional dispersion.
- Two-dimensional reciprocal-space paths.
- Selected three-dimensional paths where feasible.

Provide common high-symmetry paths for supported lattice types.

Allow custom reciprocal-space paths.

## 4.3 Band gaps

Identify frequency intervals with no propagating modes in the modeled periodic system.

Display:

- Lower band edge.
- Upper band edge.
- Band-gap width.
- Relative band-gap width.
- Mode information near the gap.
- Relevant eigenvalue convergence.

Distinguish complete band gaps from directional or partial gaps.

## 4.4 Band visualization

Provide:

- Dispersion diagrams.
- Band diagrams.
- Mode shapes.
- Eigenfrequency lists.
- Mode classification.
- Band-gap highlighting.

Allow selection of a point on the dispersion curve to inspect the corresponding mode.

## 4.5 Mode analysis

Where supported, identify:

- Extended modes.
- Localized modes.
- Resonant modes.
- Symmetry-related modes.
- Modes near band edges.

Do not overstate automated classification when the evidence is ambiguous.

## 4.6 Numerical validation

Validate dispersion calculations against suitable analytical cases.

Examples include:

- Homogeneous periodic media.
- Simple layered acoustic media.
- One-dimensional periodic mass-spring systems.
- Known resonant inclusion models.

Test mesh and eigenvalue convergence.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Allow, Provide, Support
  - evidence: 'Support' [body]; 'Provide' [body]; 'Allow' [body]; 'Provide' [body]; 'Allow' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 6 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Dispersion and band-structure analysis. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 6 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Dispersion and band-structure analysis. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000055
- Evidence: pending
