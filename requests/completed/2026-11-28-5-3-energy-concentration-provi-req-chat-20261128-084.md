# Request: ## 5.3 Energy concentration

Provide quantitative measures of focusing.

Example

**Request ID:** REQ-CHAT-20261128-084
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:39:04-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> ## 5.3 Energy concentration

Provide quantitative measures of focusing.

Examples:

- Peak energy density.
- Average energy density in the target region.
- Integrated target-region energy.
- Background energy density.
- Concentration ratio.
- Focal spot dimensions.
- Spatial distribution.
- Frequency sensitivity.

Define every metric mathematically.

For example, a concentration metric may compare the average energy density within a specified target region to the average energy density in a reference region.

The user must be able to inspect the regions and measurement definitions.

## 5.6 Localization

Support physically justified localization analysis.

Examples:

- Defect states.
- Local resonances.
- Standing-wave localization.
- Spatially concentrated modal energy.

Quantify the localization region.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Provide
  - evidence: 'Provide' [head]; 'must be able' [body]; 'Support' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Step 11 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Focusing and localization metrics. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Step 11 of 20 of Prompt 31 (REQ-CHAT-20261128-074, energy-focusing metamaterials): Focusing and localization metrics. Uses the one periodic-geometry, dispersion and data architecture of this milestone; reuses the existing geometry, material, optimization and visualization systems.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000109
- Evidence: pending
