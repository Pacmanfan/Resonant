# Request: # PART X — FLAGSHIP DEMONSTRATION J: ENERGY-FOCUSING METAMATERIAL

Implement a c

**Request ID:** REQ-CHAT-20261128-091
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:05-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART X — FLAGSHIP DEMONSTRATION J: ENERGY-FOCUSING METAMATERIAL

Implement a complete demonstration through the existing Demo Studio.

## 10.1 Demonstration identity

Name: **Energy-Focusing Metamaterial**

Category: Engineered Wave Propagation.

Scientific objective:

Show how a deliberately engineered structure changes acoustic propagation and concentrates energy in a specified region.

## 10.2 Demonstration sequence

### Scene 1 — The problem

Show a conventional acoustic source and a reference structure.

Display the initial wave field.

Identify the target region.

### Scene 2 — Introducing the engineered structure

Reveal the metamaterial geometry.

Show the unit-cell architecture.

Highlight resonant inclusions and material regions.

### Scene 3 — The incoming wave

Introduce the acoustic excitation.

Display wave propagation through the structure.

Use volumetric pressure visualization and wavefronts.

### Scene 4 — Wave interaction

Show reflection, transmission, scattering, and interference.

Reveal relevant local resonances where modeled.

### Scene 5 — Energy focusing

Move the camera toward the target region.

Show the actual computed field concentration.

Display focal position, peak energy density, average target-region energy density, and concentration ratio.

### Scene 6 — Reference comparison

Compare the engineered structure with the reference structure.

Use synchronized views and difference maps.

Show numerical performance differences.

### Scene 7 — Frequency exploration

Change excitation frequency.

Show how focusing behavior changes.

Identify operating range and frequency sensitivity.

### Scene 8 — Engineering optimization

Show the effect of modifying a geometry parameter.

Display the resulting change in physical performance.

### Scene 9 — Conclusion

Present:

- Structure geometry.
- Operating frequency.
- Focal position.
- Concentration metric.
- Bandwidth or operating range.
- Energy accounting.
- Numerical validation.
- Model limitations.

The demonstration must be driven by actual solver results.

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
  - evidence: 'Implement' [head]; 'objective' [body]; 'Introduce' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 18 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Energy-Focusing Metamaterial demonstration. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 18 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Energy-Focusing Metamaterial demonstration. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000227
- Evidence: pending
