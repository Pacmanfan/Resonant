# WORK-000167: Connect the laboratory to architectures: specimen records, cell-property model, as-built plans

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xi-experimental-material--req-chat-20261128-108.md
**Requirements:** RES-FAM-052
**Decision:** ADR-000243
**Evidence:** VER-000186
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261202T125402-252353

## Scope

Connect the laboratory to architectures: specimen records, cell-property model, as-built plans

## Implementation

- **Specimen** (laboratory/Laboratory): a study's optional specimenRecord with
  revision, process, build orientation, method, instrument, calibration
  status, environment, temperature, frequency, loading and uncertainty. It is
  validated, written only when present, and lists what it does not state.
- **Assessment** (coupling/MatterCharacterization): the specimen against each
  linked architecture's current revision and processes, and what a missing
  statement costs.
- **Measurement kinds:** the twelve kinds of the request with the model and
  metric each is compared with; partial and not modeled are said.
- **Model:** matter.cell-property predicts an effective property of a
  feature's cell by homogenization, with the feature's dimensions as
  parameters.
- **As-built:** deviations that name a dimension give the plan of an as-built
  revision with measured provenance; other units are not converted.
- **Service:** the `characterization` evaluation.

## Tests

- **Tests:** MatterCharacterization (5), MatterServices (+1). Measured values
  in the tests are synthetic and labelled so.

## Regression impact and documentation

- **Docs:** RES-FAM-052, ARCHITECTED_MATTER_INTEGRATION.md, status.

## Traceability

REQ-CHAT-20261128-108 -> RES-FAM-052 -> WORK-000167 -> evidence (pending)

## Transitions

- 2026-12-01T00:03:03.603927+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-12-02T17:56:05.471022+00:00 active -> completed by agent-dev-20261128213103-dd8d61
