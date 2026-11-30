# Request: ## 4.2 Acoustic metamaterial integration

Reuse Milestone 31.

Permit an acousti

**Request ID:** REQ-CHAT-20261128-116
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:58-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 4.2 Acoustic metamaterial integration

Reuse Milestone 31.

Permit an acoustic metamaterial to be placed upstream of, around, or integrated with the mechanical resonator.

Support only the structures and physics actually implemented.

Potential configurations include:

- Periodic resonant inclusions.
- Locally resonant structures.
- Acoustic bandgap structures.
- Defect modes.
- Graded periodic structures.
- Waveguiding and focusing arrangements.

Calculate the effects on the incident field and the energy delivered to the mechanical interface.

Compare the metamaterial configuration with a geometrically and materially documented conventional reference.

Do not assume that a visually concentrated field necessarily produces increased useful electrical power. That must be demonstrated by the coupled model.

# 6. Architected material integration

Reuse Milestone 32 as the material architecture foundation.

The resonator must be constructible from architected material definitions rather than being limited to a single homogeneous material.

Support, where implemented:

- Cellular and lattice structures.
- Layered materials.
- Composite architectures.
- Functionally graded structures.
- Anisotropic materials.
- Local stiffness variation.
- Local density variation.
- Engineered damping distributions.
- Embedded or attached transducer regions.
- Interface and interphase properties.

The user should be able to explore how the architecture affects:

- Resonance frequency.
- Modal shape.
- Mechanical impedance.
- Stress concentration.
- Mechanical energy storage.
- Damping.
- Piezoelectric strain distribution.
- Electrical output.

Where a homogenized model is used, clearly identify its scale-separation assumptions and validity range.

Where an explicit microstructure model is available, preserve the relationship between its geometry, material properties, and resulting response.

Do not silently substitute homogenized properties for an explicit microstructure calculation.

## 6.1 Material design comparison

Create a reusable comparison workflow for:

1. Conventional homogeneous resonator.
2. Layered resonator.
3. Functionally graded resonator.
4. Cellular or lattice resonator.
5. Resonator with an engineered metamaterial interface.

Not every design must be supported by the same solver fidelity.

Each comparison must report the actual model fidelity and any excluded effects.

# 15. Design comparison: conventional versus engineered

Create a standard comparison workflow that demonstrates whether engineered structures actually improve the device.

The baseline comparison must include at least:

**Design A — Conventional resonator**

A straightforward resonant acoustic collector with a conventional mechanical structure and piezoelectric transducer.

**Design B — Architected resonator**

A resonator using an engineered material architecture.

**Design C — Metamaterial-assisted resonator**

A resonator incorporating a supported acoustic focusing or metamaterial structure.

**Design D — Integrated optimized design**

An optimized combination of acoustic geometry, material architecture, mechanical resonance, transducer placement, and electrical load.

The comparison must use equivalent incident conditions, consistent output definitions, and clearly documented model settings.

Report:

- Incident acoustic power.
- Captured mechanical power.
- Electrical output power.
- Overall efficiency.
- Operating bandwidth.
- Device mass.
- Peak stress.
- Useful energy over a defined interval.
- Model fidelity.
- Numerical energy residual.

The results should make it possible to identify whether a gain comes from:

- Better acoustic collection.
- Improved mechanical coupling.
- Higher electromechanical conversion.
- Better load matching.
- Reduced losses.
- A combination of these effects.

Do not attribute an improvement to a component unless the comparison isolates or otherwise supports that conclusion.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Milestone, Reuse, integration
  - evidence: 'integration' [head]; 'Reuse' [head]; 'Milestone' [head]; 'Support' [body]; 'Reuse' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 3 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Material and metamaterial integration. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 3 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Material and metamaterial integration. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000126
- Evidence: pending
