# WORK-000107: Information encoding and readout: encode, measure, decode

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-3-information-encoding-in-phys-req-chat-20261128-144.md
**Requirements:** RES-PHC-007, RES-PHC-008, RES-PHC-009, RES-PHC-010, RES-PHC-011, RES-PHC-012
**Decision:** ADR-000259
**Evidence:** VER-000112
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261130T010257-3863126

## Scope

Prompt 36, stage 2 of 10: sections 3 (information encoding) and 9 (readout, measurement and
calibration).

## Implementation

- **`src/core/computing/Encoding.{h,cpp}`** (new): encoders and decoders of the six encodings
  with their physical limits; decoded uncertainties; symbol decisions with margins and the
  noncoherent orthogonal M-ary error probability.
- **`src/core/computing/Readout.{h,cpp}`** (new): the readout chain on `control::Sensor`,
  calibration from a known reference, cross-channel ratios.
- `ComputingCatalog.cpp`: the encodings' parameters, the implemented statuses with their
  references; `ComputingDesign.cpp`: the readout's reference frequency.

## Tests

- `ComputingEncoding.*` (7) and `ComputingReadout.*` (4) in `tests/core/test_computing_encoding.cpp`:
  round trips, refusals, decoded uncertainty against seeded noise, error rates against the
  formula, the sensor chain's terms, calibration and cross-channel ratios.
- `ReferenceResults.*`: the registry entries of the implemented kinds.

## Regression impact and documentation

- **Regression impact.** New files; the catalog changes statuses and parameters of kinds that
  nothing executed before.
- **Limitations** (in `IMPLEMENTATION_STATUS.md` and the documents): steady carriers for
  amplitude and phase encoding; white Gaussian noise; sensor models act on simulated or
  synthetic signals only.
- **Documentation.** `docs/computing/INFORMATION_ENCODING.md`, `MEASUREMENT_AND_DECODING.md`
  (new); RES-PHC-007..012; `requirements.txt`, `REFERENCE_RESULTS.md`, `docs/README.md`.

## Traceability

REQ-CHAT-20261128-144 -> RES-PHC-007, RES-PHC-008, RES-PHC-009, RES-PHC-010, RES-PHC-011, RES-PHC-012 -> WORK-000107 -> evidence (pending)

## Transitions

- 2026-11-30T04:23:22.113546+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-30T06:41:30.317238+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
