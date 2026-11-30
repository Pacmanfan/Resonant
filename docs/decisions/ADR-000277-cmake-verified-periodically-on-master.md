# ADR-000277: CMake verified periodically on master, not in each ticket's t2

**Status:** ACCEPTED (process change, decided by the owner on 2026-11-30)
**Date:** 2026-11-30
**Request:** REQ-CHAT-20261129-013 (PROCESS-CHANGE)
**Requirements:** REQ-DEVOPS-046 (the tiered test orchestrator)
**Amends:** ADR-000204 (dual build system: "the CMake build is verified by the
`cmake` suite of the gate's t2 run")
**Builds on:** ADR-000186 (tiered tests), ADR-000249 (time limits for parallel
tracks)

## Context

Several track agents work in parallel, and each finished ticket needs one t2
run before its completion gate. The runs share the machine through two slots,
taken first come first served.

A t2 run takes about 25 minutes. About 17 of those are the
`cmake/build_and_ctest` group: `tools/verify_cmake_build.sh` builds a separate
CMake tree and runs CTest. The group is `exclusive`, so it is never reused from
an earlier run. It repeats a full CMake build for every ticket, although the
qmake build, the core suite and the GUI suite already exercise the same sources.

Two slots of 25-minute runs cap the project at about 4-5 tickets an hour, which
leaves about 30 hours for the open backlog. Most of the agents' time was spent
waiting for a slot.

The CMake build exists so that the project builds with CMake as well as qmake
(ADR-000204). What it checks changes rarely: the CMake files, the source lists,
and compiler differences between the two builds.

## Decision

The owner chose "Periodic on master":

1. **Per ticket (t2):** the qmake build, the core suite, the GUI suite and the
   static checks, as before. The `cmake/build_and_ctest` group moves from tier
   `t2` to tier `t3` in `scripts/test_manifest.json`.
2. **Periodically on master:** the CMake build and its CTest run on the current
   master at least every 2 hours while tracks are publishing
   (`run_tests.py --tier t3 --suite cmake` on a checkout of master). The lead runs
   it through the shared t2 slots.
3. **Before any release:** t3, which includes the CMake group, runs on the
   release commit (ADR-000186; the package lane is unchanged).
4. **A CMake-only break** found by the periodic run is filed at once as a BUG
   request with the failing commit range, and the track that caused it fixes it
   first.

The same decision lets a track verify up to three consecutive small tickets with
one t2 run, when their code is applied together:

- the first ticket's run executes every group;
- each further ticket gets its own run record (`--request` that ticket), whose
  heavy groups are reused from that run because neither the binaries nor the
  inputs changed;
- each ticket is committed, recorded and gated separately;
- if the run fails, none of them lands until it is fixed and passes.

## Consequences

- A t2 run takes about 8-10 minutes instead of about 25, which roughly doubles
  throughput with the same two slots.
- A change that breaks only the CMake build is found within about 2 hours rather
  than before it lands. It costs a bug request instead of a refused gate. qmake
  remains fully verified per ticket.
- The CMake build stays verified: periodically, in t3, and before every release.
  ADR-000204's dual build system is unchanged.
- Batched tickets still have one passing run record each, with a matching
  fingerprint. `completion_gate.py` is not changed.

## Alternatives

- **Keep CMake in every t2:** the safest option, at about 30 hours for the
  backlog. Not chosen.
- **CMake only when build files change:** a smaller gain, and source-list changes
  are easy to miss. Not chosen.
