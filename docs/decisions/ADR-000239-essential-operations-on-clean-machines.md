# ADR-000239: The essential operations, checked in the package and on clean machines

**Status:** ACCEPTED
**Date:** 2026-11-28
**Request:** REQ-CHAT-20261128-010 (Prompt 27, Parts IX.2 and IX.3)
**Requirements:** `docs/requirements/distribution.md` RES-DIST-016 (refines RES-DIST-012, -013)
**Builds on:**
- ADR-000218 (the self-contained Linux ZIP);
- ADR-000230 (one deployment mechanism, the `package` lane);
- ADR-000235 (the built-in automation server).

## Context

Part IX.2 asks for a self-contained Linux ZIP with:
- the executable, the Qt runtime and plugins;
- resources and supporting libraries;
- offline help, examples, reference data and demonstrations;
- no root, installer or environment set-up, and a documented baseline.

The ZIP, its launcher and its bundling policy existed (ADR-000218, ADR-000230).

Part IX.3 asks the clean-machine test to verify, offline:
- start-up and GUI rendering;
- physics calculations;
- example loading and data import;
- saving and reopening;
- service availability and MCP;
- resource discovery.

The test checked start-up, rendering, the examples, the demonstrations,
restart and relocation. It did **not** run a physics calculation against an
expected value, import data, save and reopen a project, reach the
automation server from a client, or reach MCP. `DEPLOYMENT.md` already
described those checks as done. The last ZIP also predated the built-in
automation server.

## Decision

1. **`--check-essentials <folder>`.** The application exercises each
   operation in its real main window and prints `essential: PASS|FAIL|SKIP`
   lines:

   | Check | What it does |
   |---|---|
   | resources | finds help, examples, demonstrations, the API descriptors, `resonant-automation` and Python relative to the executable; in a package, all inside it |
   | physics: closed forms | four solvers against closed forms: a lumped resonator's receptance, a thermoelectric couple's voltage, a Helmholtz resonance and layered conduction |
   | physics: field job | the focused-array example's field through the job system. Every sample is finite; at the target's depth the beam peaks at the target (within half a wavelength) with a clear gain. The overall peak's axial shift towards the array is reported, since it is the physics of a finite aperture, not an error |
   | data import | a laboratory CSV imported into a copy of an example; the original's SHA-256 is unchanged and matches the import report |
   | save and reopen | the project saved and reopened identical (except its modification time), the imported dataset still readable |
   | automation server | the built-in server on a private socket, answering the package's Python client |
   | MCP | the MCP adapter listing its tools through that server |
   | command line | `resonant-automation` listing the contract and answering a call |

   A missing Python is a failure in a package and a skip in a build tree.
2. **Where it runs.** `validate_bundle.py` runs it on the extracted ZIP in
   a sanitized environment, and `clean_machine_test.sh` runs it in every
   desktop container without network. A GUI test runs it in the build
   tree.
3. **The ZIP is built in a clean worktree.** It is built at a commit in a
   separate git worktree, so it is never marked `-dirty`. The shared
   worktree always holds other people's uncommitted files, such as an IDE's
   settings. Both package-lane groups run on that exact ZIP before the
   request completes.

## Consequences

- The clean-machine claim in `DEPLOYMENT.md` is now backed by checks.
- A broken physics library, a missing Python package, a broken socket or
  descriptor set, a store that does not survive saving, or a resource found
  outside the package fails the lane by name.
- The checks need a display and take about a minute. They are not a
  substitute for the development suites, nor those for them.
- Publishing the LGPL corresponding sources next to a release is still a
  release step for the owner. It is not automated here.
