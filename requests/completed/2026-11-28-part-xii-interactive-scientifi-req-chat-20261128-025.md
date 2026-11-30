# Request: # PART XII — INTERACTIVE SCIENTIFIC EXPLORATION

The visualization engine must b

**Request ID:** REQ-CHAT-20261128-025
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:34:12-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PART XII — INTERACTIVE SCIENTIFIC EXPLORATION

The visualization engine must be interactive.

## 12.1 Field probes

Implement a universal field probe.

Selecting a location must display all available physical quantities at that point.

Include:

- Coordinates.
- Units.
- Scalar values.
- Vector components.
- Tensor components.
- Complex magnitude and phase.
- Time.
- Uncertainty.
- Data source.

## 12.2 Probe trajectories

Allow users to define a path through a field.

Generate plots of physical quantities along that path.

Support:

- Straight lines.
- Arbitrary paths.
- Polyline paths.
- Surface paths where appropriate.
- Time-dependent sampling.

## 12.3 Linked views

Implement coordinated views.

Examples:

- 3D viewport linked to 2D slices.
- Field probe linked to numerical plots.
- Geometry selection linked to material properties.
- Simulation time linked to all visible views.
- Frequency selection linked to field visualization.
- Measurement selection linked to residual maps.

## 12.4 Comparison

Support:

- Two simulation runs.
- Multiple simulation runs.
- Before and after optimization.
- Before and after calibration.
- Simulation versus measurement.

Provide overlay and difference modes.

## 12.5 Time controls

Provide a universal timeline.

Support:

- Play.
- Pause.
- Stop.
- Reverse where supported.
- Step forward.
- Step backward.
- Time scrubbing.
- Playback speed.
- Loop.
- Time bookmarks.

All linked visualizations must remain temporally synchronized.

## 12.6 Measurement tools

Support:

- Distance.
- Angle.
- Area.
- Volume.
- Coordinate measurement.
- Field magnitude.
- Line integral where mathematically appropriate.
- Surface integral where mathematically appropriate.
- Volume integral where mathematically appropriate.

Use physical units.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Allow, Generate, Implement, Provide
  - evidence: 'Implement' [body]; 'must display' [body]; 'Allow' [body]; 'Generate' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 14 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Interactive probes and linked views. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 14 of 21 of Prompt 28 (REQ-CHAT-20261128-012, the universal scientific visualization engine): Interactive probes and linked views. Builds on the unified data model of step 1; the common data model is not redesigned here.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000148
- Evidence: pending
