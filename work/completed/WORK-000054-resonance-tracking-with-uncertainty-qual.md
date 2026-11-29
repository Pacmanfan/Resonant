# WORK-000054: Resonance tracking with uncertainty, quality, latency and lock state

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-7-resonance-tracking-implement-req-chat-20261128-126.md
**Requirements:** RES-ADS-012, RES-ADS-013, RES-ADS-014
**Decision:** ADR-000244
**Evidence:** VER-000054
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261129T035749-1170758

## Scope

Prompt 34, section 7 (resonance tracking): a reusable tracker that estimates
the operating frequency from signals with its uncertainty, quality, latency,
drift and lock state, tested under drift, amplitude changes, noise, several
components, abrupt changes and interrupted excitation, and that tells a change
of the excitation from a change of the system's resonance. The retuning loop
of section 7.2 is delivered with REQ-CHAT-20261128-128.

## Implementation

- **`src/core/control/ResonanceTracker.{h,cpp}`** (new; the first file of the
  control module): four methods (spectral peak, phase, response fit,
  ring-down), each stating which frequency it estimates; the Cramér-Rao bound
  as the spectral peak's uncertainty; invalid estimates with reasons; lock
  logic; a summary against a known truth.
- **`src/core/coupling/AdaptiveTrackingStudies.cpp`** (new): the study kind
  `resonance-tracking` on a supplied signal or on a simulated one (labelled
  synthetic) with its tracking error.
- `AdaptiveStudies.cpp`, `AdaptiveStudySupport.h`: the kind's registration.

## Tests

- `ResonanceTracker.*` (6): a stationary tone at the Cramér-Rao bound with the
  stated coverage; drift, an amplitude step and noise alone; an abrupt change
  and two tones; the response frequency against the natural frequency (phase
  method, a moving resonance); a broadband excitation with the response fit;
  an interrupted excitation with the ring-down, and streaming in blocks.
- `AdaptiveTrackingStudies.*` (2): a simulated signal with its truth and a
  supplied one without; refusals.
- `ReferenceResults.*`: the entry `adaptive/resonance-tracking`.

## Regression impact and documentation

- **Regression impact.** New files only; the signal-processing functions of
  `src/core/dsp` are used unchanged.
- **Limitations, stated in `IMPLEMENTATION_STATUS.md` and the document.** One
  frequency per tracker; no recursive adaptive filter; state estimation is the
  control module's (REQ-CHAT-20261128-127); verified on simulated signals
  only: no tracker has been run on a measured signal.
- **Documentation.** `docs/physics/RESONANCE_TRACKING.md` (new);
  `adaptive_systems.md` RES-ADS-012..014; `REFERENCE_RESULTS.md`;
  `IMPLEMENTATION_STATUS.md`; `docs/README.md`; `requirements.txt`.

## Traceability

REQ-CHAT-20261128-126 -> RES-ADS-012, RES-ADS-013, RES-ADS-014 -> WORK-000054 -> evidence (pending)

## Transitions

- 2026-11-29T07:36:14.255831+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-29T09:07:27.524572+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
