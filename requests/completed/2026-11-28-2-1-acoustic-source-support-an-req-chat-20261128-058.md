# Request: ## 2.1 Acoustic source

Support an acoustic excitation source with configurable:

**Request ID:** REQ-CHAT-20261128-058
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:37:20-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 2.1 Acoustic source

Support an acoustic excitation source with configurable:

- Frequency.
- Amplitude.
- Phase.
- Waveform.
- Source position.
- Direction.
- Duration.
- Spatial distribution.

Support at least:

- Harmonic excitation.
- Transient excitation.
- Frequency sweep.

Where supported by the acoustic engine, expose monopole, dipole, and distributed source models.

Clearly distinguish prescribed acoustic excitation from a source whose dynamics are themselves modeled.

## 2.2 Acoustic environment

Support configurable:

- Fluid density.
- Speed of sound.
- Acoustic impedance.
- Damping or attenuation.
- Boundary conditions.
- Ambient pressure.

Provide a reference air configuration.

Allow alternative fluid properties where the acoustic solver supports them.

## 3.1 Acoustic-to-mechanical coupling

Acoustic pressure must produce the appropriate mechanical loading on the resonator.

Support the applicable pressure distribution and surface loading.

Where the mechanical model uses modal coordinates, calculate generalized forces consistently from the pressure field and mode shapes.

Do not replace spatially varying loading with an arbitrary scalar force unless the approximation is explicitly declared.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Support, configurable
  - evidence: 'Support' [head]; 'configurable' [head]; 'Support' [body]; 'expose' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 2 of 17 of Prompt 30 (REQ-CHAT-20261128-057, the Electric Bell): Acoustic excitation and boundary coupling. Extends the existing coupled engine, energy ledger, laboratory, visualization engine and Demo Studio; no second ledger or framework.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 2 of 17 of Prompt 30 (REQ-CHAT-20261128-057, the Electric Bell): Acoustic excitation and boundary coupling. Extends the existing coupled engine, energy ledger, laboratory, visualization engine and Demo Studio; no second ledger or framework.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000053
- Evidence: pending
