# Request: ## 9.2 Linux distribution

Produce a self-contained Linux distribution.

Target 

**Request ID:** REQ-CHAT-20261128-010
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-28T11:25:50-05:00
**Status:** processing
**Attachments:** - none

## Original User Statement

> ## 9.2 Linux distribution

Produce a self-contained Linux distribution.

Target a ZIP package that includes:

- Application executable.
- Required Qt runtime libraries.
- Required plugins.
- Resources.
- Supporting libraries.
- Offline HTML documentation.
- Example projects.
- Reference data.
- Demonstration scenarios.

Use linuxdeployqt or an appropriate alternative.

The package must not require root privileges, installation scripts, or manual environment configuration to launch.

Document the supported Linux compatibility baseline.

## 9.3 Clean-machine validation

Use the existing resonant-clean/* Docker images.

Test the distribution in a clean environment.

Verify:

- Startup.
- GUI rendering.
- Physics calculations.
- Example loading.
- Data import.
- Saving and reopening projects.
- Service availability.
- MCP integration where supported.
- Offline operation.
- Resource discovery.

Record all missing dependencies and failures.

Do not declare the distribution complete until the clean-machine tests pass.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: Produce
  - evidence: 'Produce' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Phase 9 of REQ-CHAT-20261128-001 (Prompt 27): the Linux distribution and clean-machine validation (after the process change of phase 1b is approved).

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Phase 9 of REQ-CHAT-20261128-001 (Prompt 27): the Linux distribution and clean-machine validation (after the process change of phase 1b is approved).

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000036
- Evidence: pending
