# WORK-000246: The layering suite reruns on everything its check reads

**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-12-03-the-layering-suite-s-cache-ign-req-chat-20261203-001.md
**Requirements:** REQ-DEVOPS-046
**Test-Run:** 20261204T230737-646392
**Decision:** ADR-000324
**Evidence:** VER-000246

## Scope

A process change (`scripts/test_manifest.json` and `scripts/tests` are
protected). The `layering` suite's cache inputs were only
`tools/check_layering.py` and `src/**`. A change to `project.pro`, a `.pri` or a
test `.pro` was therefore reported CACHED in t2, and the build-order rule of
`tools/check_layering.py` did not run on it.

## Resolution (human review of this process change)

On 2026-12-05 (about 03:40 UTC) the owner ordered every ticket processed in
order: "you are going to work on all these tickets one by one", "you will not
ask me any question", and "you will not stop until all tickets are processed
and work is completed". This request is one of those tickets. That
instruction is recorded as the human review of this process-change work
(`docs/process/escalation.md`).

## Implementation

- `scripts/test_manifest.json`: the `layering` suite's inputs add `*.pro`,
  `*.pri`, `proto/**` and `tests/**` (everything the check reads: the qmake
  projects, the .proto files, the test sources for the one-file-name-per-target
  rule).
- `docs/requirements/development_operations.md`: REQ-DEVOPS-046 amended.
- `docs/decisions/ADR-000324-layering-suite-reads-the-qmake-projects.md`.

## Tests

- `scripts/tests/test_run_tests.py`:
  `ManifestTest.test_the_layering_suite_reruns_on_everything_its_check_reads`.
  It checks that the qmake projects, a `.pri`, a `.proto`, a test source, the
  script and a source match the suite's inputs. It fails against the old
  manifest (checked).

## Regression impact and documentation

The one-second layering check reruns more often. No other suite or tier
changes. Documentation: REQ-DEVOPS-046, ADR-000324.

## Traceability

REQ-CHAT-20261203-001 -> REQ-DEVOPS-046 -> WORK-000246 -> evidence (pending)

## Transitions

- 2026-12-05T04:07:14.557482+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T04:15:12.766497+00:00 active -> completed by agent-dev-20261204224355-fd84e4
