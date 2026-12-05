# ADR-000324: The layering suite reruns on everything its check reads

**Status:** ACCEPTED (process change; the owner's instruction of 2026-12-05 to process every ticket to completion is recorded as the human review in the work record)
**Date:** 2026-12-05
**Request:** REQ-CHAT-20261203-001 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-046 (tiered tests, item 4: no redundant execution), amended
**Builds on:** ADR-000186 (tiered tests), ADR-000285 (cached results never hide repository-content failures)

## Context

`scripts/run_tests.py` reports a group CACHED when its inputs equal those of
its last passing run. The `layering` suite (`tools/check_layering.py`, one
second) declared only `tools/check_layering.py` and `src/**` as inputs.

The script reads more than that:
- the qmake projects: `project.pro` and every sub-project's `.pro` (and the
  `.pri` files they include). These feed the build-order rule added with
  REQ-CHAT-20261202-001.
- the `.proto` files and the test sources, for the rule that no two sources
  of one target share a file name.

A t2 after a qmake project change reported the suite CACHED, and the
build-order rule did not run on that change until a t3 or a `--no-cache` run.

## Decision

The `layering` suite's inputs are `tools/check_layering.py`, `src/**`,
`*.pro`, `*.pri` (the patterns match at any depth), `proto/**` and `tests/**`.

`test_run_tests.ManifestTest.test_the_layering_suite_reruns_on_everything_its_check_reads`
checks that representative paths of each kind match. It is part of
`ManifestTest`, which runs on every run (ADR-000285).

## Consequences

The one-second check reruns whenever a test source, a qmake project or a
`.proto` file changes. No other suite changes.
