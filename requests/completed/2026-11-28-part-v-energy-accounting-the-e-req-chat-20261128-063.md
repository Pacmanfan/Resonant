# Request: # PART V — ENERGY ACCOUNTING

The Electric Bell must become a reference demonstr

**Request ID:** REQ-CHAT-20261128-063
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:37:21-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART V — ENERGY ACCOUNTING

The Electric Bell must become a reference demonstration of RESONANT's energy-accounting system.

## 5.1 Energy pathways

Account for:

**Acoustic domain**
- Incident acoustic energy.
- Reflected acoustic energy.
- Transmitted acoustic energy.
- Acoustic absorption.
- Acoustic energy transferred into mechanical motion.

**Mechanical domain**
- Kinetic energy.
- Elastic strain energy.
- Mechanical damping.
- Energy transferred into piezoelectric coupling.

**Electrical domain**
- Electrical field energy.
- Capacitive storage.
- Resistive dissipation.
- Load power.
- Energy delivered to storage.

Where a pathway is not represented by the selected model, identify it as outside the accounting boundary.

## 5.2 Conservation equation

Implement an appropriate energy balance.

For the complete modeled system:

\[
E_{\mathrm{in}} =
E_{\mathrm{stored}} +
E_{\mathrm{useful}} +
E_{\mathrm{dissipated}} +
E_{\mathrm{outgoing}} +
E_{\mathrm{residual}}
\]

Define each term carefully.

Do not count energy transferred between internal domains as both an input and an output of the complete system.

Track internal transfers separately from external energy flows.

## 5.3 Energy ledger

Integrate directly with the existing energy ledger.

Provide:

- Total input energy.
- Acoustic energy.
- Mechanical energy.
- Electrical energy.
- Useful output energy.
- Dissipated energy.
- Stored energy.
- Residual energy.
- Conversion efficiency.

Provide time-dependent values for transient simulations.

## 5.4 Conversion efficiency

Define the measurement boundary and efficiency metric.

For example:

\[
\eta =
\frac{E_{\mathrm{useful\ electrical}}}
{E_{\mathrm{acoustic\ input}}}
\]

Do not use this definition if the actual system boundary differs.

Distinguish:

- Instantaneous power.
- Average power.
- Energy integrated over a defined interval.
- Peak output.
- Conversion efficiency.

Never report an efficiency without specifying its denominator, measurement interval, and system boundary.

## 5.5 Energy-balance diagnostics

Report:

- Absolute energy residual.
- Relative energy residual.
- Maximum energy imbalance.
- Time-dependent energy balance.
- Coupling transfer residuals.

Define tolerances based on the numerical formulation.

An energy balance that fails tolerance must be reported as a failed verification, not hidden by renormalizing the outputs.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: must become
  - evidence: 'must become' [head]; 'Implement' [body]; 'Integrate' [body]; 'Provide' [body]; 'Provide' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 7 of 17 of Prompt 30 (REQ-CHAT-20261128-057, the Electric Bell): Energy accounting. Extends the existing coupled engine, energy ledger, laboratory, visualization engine and Demo Studio; no second ledger or framework.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 7 of 17 of Prompt 30 (REQ-CHAT-20261128-057, the Electric Bell): Energy accounting. Extends the existing coupled engine, energy ledger, laboratory, visualization engine and Demo Studio; no second ledger or framework.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000066
- Evidence: pending
