# WORK-000162: The scripts tests that read repository content run on every run

**Test-Run:** 20261130T190018-4028959
**Status:** completed
**Type:** process-change
**Request:** requests/processing/2026-11-30-the-scripts-suite-can-report-a-req-chat-20261130-002.md
**Requirements:** REQ-DEVOPS-046
**Decision:** ADR-000285
**Evidence:** VER-000165

## Scope

A process change (scripts/test_manifest.json and scripts/tests are protected
parts of the development system). The `scripts` suite is reported CACHED when
its inputs (`scripts/**`, `devsys.json`, a process doc, `tools/panel/**`) are
unchanged, but some of its tests read the repository's own content, which is
not among those inputs: a machine path in a landed work record failed
`test_workers.Identity` on master while every run reported the suite CACHED
(REQ-CHAT-20261130-001). Those tests now run by name in a t0 group without
inputs, on every run. The request was reclassified BUG -> PROCESS-CHANGE with
`scripts/create_request.py --reclassify` before the protected files were
changed.

## Resolution (human review of this process change)

The lead (Cody) assigned the request on 2026-11-30 and relayed the owner's
approval of three process changes in these words: approved 'Evidence paths
(003), Request intake (004), Scripts cache (002)'. "Scripts cache (002)" is this request.
This approval, as relayed by the lead, is the human review of this
process-change work (`docs/process/escalation.md`).

## Implementation

- Inventory (every scripts test module read for what it opens; all others build
  their own repository under `tmp/`):
  - `test_workers.Identity`: every file outside the records, `tmp/`, `build/`;
  - `test_root_readme.RootReadme`: `README.md` and the paths and commands it names;
  - `test_run_tests.ManifestTest`: the qmake projects against the manifest;
  - `test_drift_id_collisions...test_a_repository_historical_collisions_are_accepted`:
    the records and manifests;
  - `test_doc_integrity_scope...test_this_repository_never_reports_node_modules_or_scratch`:
    the documentation files;
  - `test_devsys_tooling.NoShellNeeded.test_registered_commands_use_the_running_interpreter_and_no_shell`:
    `.audit/manifest.json` and the test manifests;
  - not listed: `test_request_classification.RealRecords` reads `requests/` but
    its records are not in this repository (every case skips).
- `scripts/test_manifest.json`: group `audits/repository` (t0,
  `python3 -m unittest <the six names>`, expected 15 s). The `audits` suite has
  no inputs and only t0 groups, so `run_tests.py` selects it on every run and
  never caches it (no runner change was needed).
- `docs/requirements/development_operations.md` REQ-DEVOPS-046 amended;
  `docs/verification/tests.md` lists the group; ADR-000285 and its rows in
  `DECISIONS.md` and `docs/decisions/decisions.txt`.

## Tests

- `scripts/tests/test_run_tests.py`:
  - `ManifestTest.test_the_repository_content_tests_run_on_every_run_and_are_never_cached`
    (new): the group is t0 in a command suite without inputs whose groups are
    all t0; its command names exactly `ManifestTest.REPOSITORY_CONTENT`; every
    name is an existing test class or method (a rename cannot empty the group);
  - `AlwaysRunGroups.test_a_content_check_without_inputs_fails_although_the_suite_with_inputs_is_cached`
    (new): in a throw-away project a t0 content check without inputs runs on
    every run (PASS, PASS) while a suite with inputs is reused (PASS, CACHED);
    a change to a file no suite declares fails the check while that suite stays
    CACHED, and the run fails.
- Run directly: `test_run_tests` 44 cases OK; the group's command 15 cases OK
  in about 3 s (about 25 s at load 40).

## Regression impact and documentation

- Every run of every tier takes the group's few seconds longer; the 5-8 minute
  `scripts` suite is still selected only when scripts change.
- A content failure (a machine path or a vendor name in any file, a README
  path, an unregistered test project) now fails every track's run until it is
  fixed, as `audits/drift` does for manifest drift.

## Traceability

REQ-CHAT-20261130-002 -> REQ-DEVOPS-046 -> WORK-000162 -> evidence (pending)

## Transitions

- 2026-11-30T17:11:41.238259+00:00 created in active by agent-dev-20261128230635-217366
- 2026-12-01T00:04:59.821005+00:00 active -> completed by agent-dev-20261128230635-217366
