# Request: # 8. Complete energy accounting

This is a mandatory core feature.

RESONANT mus

**Request ID:** REQ-CHAT-20261128-117
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:51:58-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # 8. Complete energy accounting

This is a mandatory core feature.

RESONANT must calculate a complete energy ledger across the device.

Define the control volume and its boundaries before calculating efficiency.

Track, where supported:

- Incident acoustic energy.
- Reflected acoustic energy.
- Transmitted acoustic energy.
- Absorbed acoustic energy.
- Mechanical energy transferred into the resonator.
- Stored mechanical energy.
- Mechanical dissipation.
- Piezoelectric conversion.
- Electrical energy delivered to the load.
- Electrical energy retained in modeled storage.
- Electrical losses.
- Residual numerical imbalance.

Internal energy transfers must not be double-counted as additional energy sources.

The application must distinguish:

- Energy.
- Power.
- Energy density.
- Power density.
- Instantaneous values.
- Time-averaged values.
- Integrated values over a defined interval.

For a transient simulation, calculate energy over a consistent time interval.

For harmonic steady-state simulations, calculate average power using the correct RMS or cycle-averaged quantities.

## 8.1 Efficiency definitions

Do not display a single unlabeled efficiency percentage.

Provide clearly defined metrics, including where calculable:

**Acoustic capture efficiency**

\[
\eta_{\mathrm{capture}} =
\frac{P_{\mathrm{mechanical\ input}}}
{P_{\mathrm{incident\ acoustic}}}
\]

**Electromechanical conversion efficiency**

\[
\eta_{\mathrm{conversion}} =
\frac{P_{\mathrm{electrical\ output}}}
{P_{\mathrm{mechanical\ input}}}
\]

**Overall useful efficiency**

\[
\eta_{\mathrm{overall}} =
\frac{P_{\mathrm{useful\ electrical}}}
{P_{\mathrm{incident\ acoustic}}}
\]

The precise numerator and denominator must correspond to the actual control-volume boundaries and modeled losses.

If a term cannot be calculated reliably, mark the metric unavailable rather than substituting an estimate without disclosure.

## 8.2 Conservation diagnostics

Implement automated checks for:

- Energy imbalance.
- Missing energy pathways.
- Double-counted transfers.
- Inconsistent simulation intervals.
- Unit mismatches.
- Unphysical negative dissipation.
- Numerical instability.

Display the residual as both an absolute quantity and a normalized quantity where meaningful.

Set acceptance tolerances based on the solver, discretization, and numerical method. Do not invent a universal tolerance that every model must satisfy.

A model that fails its conservation checks must not be presented as a validated design result.

# 10. Bandwidth and operating environment

A practical energy harvester must work under a defined operating environment.

Provide a frequency-response study covering the user-selected operating range.

Display:

- Incident acoustic power.
- Mechanical response.
- Piezoelectric output.
- Electrical load power.
- Overall efficiency.
- Resonant frequencies.
- Useful operating bandwidth.
- Performance degradation away from resonance.

Support comparison of:

1. A single tuned resonator.
2. Multiple tuned resonators.
3. Coupled resonators.
4. Metamaterial-assisted configurations.

Where a bandwidth metric is reported, define its threshold and measurement basis.

For example, a user-selected fraction of peak electrical output may define a useful operating band. Do not use a bandwidth number without identifying the threshold.

The application should help answer an important engineering question:

**Is the device a narrowband resonant collector, or has the architecture meaningfully expanded its useful operating range?**

---

# 11. Multi-device arrays

Extend the design to arrays of energy harvesters.

Support configurations such as:

- Linear arrays.
- Planar arrays.
- Repeated unit-cell arrays.
- Multiple resonators with different tuning frequencies.
- Spatially distributed harvesters.

Where the acoustic model supports it, calculate mutual acoustic interactions, interference, and shadowing.

Where mechanical or electrical coupling is modeled, include those interactions explicitly.

Do not assume independent outputs can always be added. The model must account for interactions that materially affect the result.

Provide array-level metrics:

- Total incident energy.
- Total useful electrical output.
- Per-element output.
- Spatial output distribution.
- Array efficiency.
- Mass and volume.
- Variation between elements.

This capability should be architecturally reusable for future engineered acoustic surfaces and distributed energy-capture structures.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: feature
  - evidence: 'feature' [head]; 'Provide' [body]; 'Implement' [body]; 'Provide' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 4 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Energy accounting and analysis. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 4 of 9 of Prompt 33 (REQ-CHAT-20261128-114, the Resonant Energy Harvester REH-1): Energy accounting and analysis. Extends the existing subsystems; one data model and one implementation per abstraction, no parallel systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000144
- Evidence: pending
