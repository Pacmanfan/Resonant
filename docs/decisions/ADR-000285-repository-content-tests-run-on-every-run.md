# ADR-000285: The scripts tests that read repository content run on every run

**Status:** ACCEPTED (process change; the owner's approval of 2026-11-30, relayed by the lead, is recorded in the work record)
**Date:** 2026-11-30
**Request:** REQ-CHAT-20261130-002 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-046 (tiered, affected, recorded test execution), amended
**Builds on:** ADR-000186 (tiered tests), ADR-000277 (CMake verified
periodically), ADR-000278 (parallel shards)

## Context

`scripts/run_tests.py` reports a group CACHED, and does not run it, when its
inputs equal those of its last passing run. The `scripts` suite (the whole
`scripts/tests` directory, 5 to 8 minutes) declares the inputs `scripts/**`,
`devsys.json`, `docs/process/historical-id-collisions.md` and `tools/panel/**`.
Most of its tests build a throw-away repository under `tmp/`, so those inputs
are what they depend on. A few tests read the repository's own content
instead, and that content is not among the inputs:

| Test | What it reads |
|---|---|
| `test_workers.Identity` | every file outside the records, `tmp/` and `build/`: vendor names, machine paths |
| `test_root_readme.RootReadme` | `README.md` and the paths and commands it names |
| `test_run_tests.ManifestTest` | the qmake projects against `scripts/test_manifest.json` |
| `test_drift_id_collisions.HistoricalCollisionTests.test_a_repository_historical_collisions_are_accepted` | the records and manifests (drift) |
| `test_doc_integrity_scope.DocIntegrityScope.test_this_repository_never_reports_node_modules_or_scratch` | the repository's documentation files |
| `test_devsys_tooling.NoShellNeeded.test_registered_commands_use_the_running_interpreter_and_no_shell` | `.audit/manifest.json` and the test manifests |

`test_request_classification.RealRecords` reads `requests/`, but the records it
looks for are not in this repository, so every case skips; it is not listed.

On 2026-11-30 a machine path in a landed work record failed
`Identity.test_no_machine_specific_paths` on master while every ticket's run
reported the `scripts` suite CACHED (REQ-CHAT-20261130-001). Declaring every
scanned file an input would pull the whole suite into nearly every ticket's t2
(REQ-CHAT-20261129-014, WORK-000108).

## Decision

The listed tests run again, by name, in a new group `audits/repository`
(`python3 -m unittest <names>`, about 15 s). The `audits` suite declares no
inputs and all its groups are t0, so `run_tests.py` selects it on every run of
every tier and never reports it CACHED. The `scripts` suite is unchanged: it
still runs these tests too, whenever a script changes.

The list is kept in two places that a test holds equal:
`scripts/test_manifest.json` (`audits/repository` command) and
`scripts/tests/test_run_tests.py` `ManifestTest.REPOSITORY_CONTENT` (the
inventory, with what each test reads). A new scripts test that reads the
repository's content is added to both.

## Consequences

- A cached `scripts` PASS can no longer hide a failure caused by repository
  content: every t0, t1, t2 and t3 run executes those checks.
- Each run takes about 15 s longer (a little more under heavy load); the
  5-8 minute suite is not pulled into tickets that do not change scripts.
- A content failure now fails every track's run until it is fixed, as
  `audits/drift` already does for manifest drift.

## Verification

`scripts/tests/test_run_tests.py`:
- `ManifestTest.test_the_repository_content_tests_run_on_every_run_and_are_never_cached`:
  the group is t0 in a suite without inputs whose groups are all t0, its
  command names exactly the inventory, and every name is an existing test class
  or method;
- `AlwaysRunGroups.test_a_content_check_without_inputs_fails_although_the_suite_with_inputs_is_cached`:
  in a throw-away project, a t0 check without inputs runs on every run, and a
  change to a file no suite declares fails it while the suite with inputs stays
  CACHED.
