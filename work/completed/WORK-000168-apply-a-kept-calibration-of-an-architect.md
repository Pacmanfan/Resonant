# WORK-000168: Apply a kept calibration of an architecture as a derived revision, never in place

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-11-4-calibration-calibrate-sup-req-chat-20261128-109.md
**Requirements:** RES-FAM-053
**Decision:** ADR-000243
**Evidence:** VER-000187
**Test-Suites:** core, app, audits, layering
**Test-Run:** 20261202T125414-254577

## Scope

Apply a kept calibration of an architecture as a derived revision, never in place

## Implementation

- **Plan** (coupling/MatterCharacterization): calibratedRevisionPlan maps a
  kept calibration of matter.stack-metric or matter.cell-property onto layer
  thicknesses, interface parameters, region values and feature dimensions.
  Identified parameters get provenance calibrated, the standard error and the
  calibration as source. Unidentified ones keep the source's value and are
  listed. A calibration that is not identifiable or not converged is refused.
- **Evidence:** the revision's record lists the calibration datasets and the
  validation records separately. Without a validation the plan says that the
  revision is calibrated, not validated.
- **Apply** (LaboratoryService.ApplyCalibration): derives the revision beside
  the source in one undo step and records it on the calibration.
- **Repeatability** (laboratory/Validation): mean, sample standard deviation
  and standard uncertainty of the mean; fewer than two values are refused.
- **Service:** the `characterization` evaluation previews a calibration and
  gives repeatability.

## Tests

- **Tests:** MatterCalibration (3), with the whole path through the services
  on synthetic runs labelled synthetic.

## Regression impact and documentation

- **Docs:** RES-FAM-053, ARCHITECTED_MATTER_INTEGRATION.md, status.

## Traceability

REQ-CHAT-20261128-109 -> RES-FAM-053 -> WORK-000168 -> evidence (pending)

## Transitions

- 2026-12-01T00:03:33.732564+00:00 created in active by agent-dev-20261128213103-dd8d61
- 2026-12-02T17:56:40.580669+00:00 active -> completed by agent-dev-20261128213103-dd8d61
