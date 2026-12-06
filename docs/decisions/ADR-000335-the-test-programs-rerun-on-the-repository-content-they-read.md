# ADR-000335: The core and GUI test programs rerun on the repository content they read

**Status:** ACCEPTED (process change; the owner's instruction to process every ticket to completion is recorded as the human review in the work record, as for ADR-000324)
**Date:** 2026-12-06
**Request:** REQ-AUTO-20261206-008 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-046 (tiered tests, item 4: no redundant execution), amended
**Builds on:** ADR-000186 (tiered tests), ADR-000285 (cached results never hide repository-content failures), ADR-000324 (a command suite's inputs are everything its command reads)

## Context

`scripts/run_tests.py` reports a group CACHED when its binary, the binaries it
runs, its inputs and its arguments equal those of its last passing run. A
binary suite's inputs are the tracked files its test program reads that are
not compiled into it.

The core and GUI test programs read much of the repository at run time. A
full run of each was traced (`strace -f --seccomp-bpf -e trace=openat`, the
paths under the source tree kept):

- core: `demos/` (2004 opens: profiles, sequences, assets, components,
  cameras, tours, presenter notes, scenarios, the coverage registry),
  `examples/` (1464), `help/` (552: the help sources and the screenshot
  manifest), `python/` (377: the package, its tests, examples and templates),
  `tests/` (the test sources, read by a check, and `tests/data/`), `plugins/`
  (62), `proto/` (56), `tools/` (the help, release, demo and automation
  scripts) and four generated documents (`docs/demos/DEMO_CATALOG.md`,
  `docs/demos/DEMONSTRATION_COVERAGE.md`, `docs/help/DOCUMENTATION_COVERAGE.md`,
  `docs/reference/PROTOBUF_API.md`);
- GUI: `demos/` (19399), `plugins/` (1568), `examples/` (914), `python/`
  (197), `tests/data/` (45) and help images (6).

The core suite declared `examples/**` and three `.pri` files; the GUI suite
declared nothing. A change to a demonstration's sequence alone (no code)
therefore left both CACHED. With code changed beside it, only the program
whose binary changed ran: in the t2 runs of REQ-AUTO-20261206-005 and
REQ-AUTO-20261206-007 the core suite was CACHED, so
`DemoNarration.EveryBundledDemonstrationIsNarratedHonestly` never ran on
their new narration. Both were committed with narration over 240 characters
and a number in an uncaptioned pause; the t2 of REQ-AUTO-20261206-006 found
it.

Neither program writes a tracked file (the same trace: every write is under
`tmp/` or the private directories of REQ-DEVOPS-046 item 5).

## Decision

- **core** inputs: `examples/**`, `demos/**`, `help/**`, `python/**`,
  `plugins/**`, `proto/**`, `tests/data/**`, `tools/demo/**`,
  `tools/help/**`, `tools/release/**`, `tools/automation/**`, the four
  generated documents, and the three `.pri` files as before.
- **app** (GUI) inputs: `examples/**`, `demos/**`, `help/**`, `python/**`,
  `plugins/**`, `tests/data/**`.
- The test sources (`tests/core/**`) are not inputs: they are compiled into
  the binary, whose build id already decides.

`test_run_tests.ManifestTest.test_the_test_programs_rerun_on_the_repository_content_they_read`
checks that files each program opened in the traced run match its suite's
inputs. It is part of `ManifestTest`, which runs on every run (ADR-000285).
A new kind of repository content a test reads at run time is added to both.

## Consequences

- A change to a demonstration, an example, the help, the Python package, a
  plugin or test data reruns the core and GUI programs (about 13 and 10
  minutes of wall time in a t2) instead of being reported CACHED.
- Affected selection narrows for those paths: a changed path that no suite
  claimed selected every suite; `demos/**`, `help/**`, `python/**`,
  `plugins/**` and `tests/data/**` now select the core and GUI suites (and
  any other suite that declares them).
- The inputs are a measured list, not a derived one: a test that starts
  reading another part of the repository must add it (the manifest test is
  the place).
