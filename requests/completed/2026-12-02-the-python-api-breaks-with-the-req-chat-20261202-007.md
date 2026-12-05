# Request: The Python API breaks with the distribution's protobuf: python/resonant_api/cont

**Request ID:** REQ-CHAT-20261202-007
**Source:** chat
**Type:** BUG
**Priority:** NORMAL
**Created:** 2026-12-02T15:46:54-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> The Python API breaks with the distribution's protobuf: python/resonant_api/contract.py line 162 calls google.protobuf.message_factory.GetMessageClass, which protobuf 4.21.12 (Ubuntu's python3-protobuf 3.21.12) does not have, so EssentialChecks.EveryEssentialOperationPassesInTheBuildTree fails in the CMake build's CTest run with AttributeError (MCP: exit 1). Reproduced 2026-12-02 on master ac74830 in build/cmake-verify: it fails under tools/verify_cmake_build.sh's private profile (HOME hidden, so the system protobuf 4.21.12 loads) and passes with the real HOME (protobuf 6.33.5 from ~/.local); the qmake test groups keep the real HOME and pass. The last passing CMake check was 9e2d0e4 (2026-11-30 16:47 UTC); the programmable-structures API and MCP commit 8717ed9 (2026-12-01) is the likely first to reach that call, not yet bisected. The wrapper's guard only checks that google.protobuf imports, not that it has the API the client needs. Expected: the Python API works with every protobuf version the build accepts (a fallback to MessageFactory.GetPrototype on older releases, or a declared and checked minimum version), and the CMake check fails with a clear reason when the private profile's protobuf is too old.

## Classification

- Type: BUG (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: BUG (override)
  - final_type: BUG
  - heuristic_type: BUG (confidence high)
  - validation: PASS
  - classifier_reason: request statement is framed as bug: does not, fails
  - evidence: 'does not' [head]; 'fails' [head]; 'fails' [head]

## Inferred Intent (agent interpretation — not user statement)

Intent: investigate bug, identify root cause, implement correct behavior per requirement, add regression test.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000196
- Evidence: pending
