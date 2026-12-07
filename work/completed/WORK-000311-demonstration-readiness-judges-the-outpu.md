# WORK-000311: Demonstration readiness judges the output folder by what the user may write, not its permission bits

**Status:** completed
**Type:** BUG
**Request:** requests/processing/2026-12-07-the-packaged-resonant-refuses--req-auto-20261207-001.md
**Requirements:** RES-DEMO-028
**Evidence:** VER-000318
**Test-Suites:** core

## Scope

The package lane's clean-machine group failed on the Fedora 41 and 42 desktop images (found in
REQ-CHAT-20261206-029, evidence/VER-000316/clean-machine-fedora-41-demo.txt): the packaged
`resonant --run-demo <id> --demo-output /root/demo-run`, run as root, stopped before every
demonstration with "output: the output folder is not writable". The readiness check of RES-DEMO-028
(`src/core/demo/DemoValidation.cpp`, added in a7689f5e) judged the nearest existing folder above the
output by its permission bits: it refused a folder with no write bit for anyone. Fedora's `/root` is
mode 0550, and root writes there regardless of the bits, so a writable location was refused. Ubuntu's
`/root` is 0700, which is why Ubuntu 24.04 passed. The same test also accepted folders the user could
not write (write bits for the group or others only, or a read-only file system).

Root cause: the permission bits are not the answer to "may this process create a file here"; only
the operating system knows (the effective user, root's capabilities, access lists, read-only mounts).

## Implementation

- `src/core/demo/DemoValidation.cpp`: the output check asks the operating system,
  `faccessat(folder, W_OK | X_OK, AT_EACCESS)` (write and search, for the effective user), through a new
  helper `canCreateIn`, instead of testing whether any write bit is set. Nothing else in the check
  changed: the nearest existing folder above a folder the run will create is still the one judged,
  and a file in the folder's place is still refused.
- `work/completed/WORK-000310-lumaforge-prompt-2-phase-8-integration-a.md` (REQ-CHAT-20261206-029's
  record, committed in e6316c14 after that request's t2 run): it named the release worktree by an
  absolute home-directory path, which fails the repository audit
  (`scripts.tests.test_workers.Identity.test_no_machine_specific_paths`, t0) for every request on
  master. The path is now written relative to the repository ("`Resonant-worktrees/lf-release29`
  beside the repository"); nothing else in that record changed.
- `src/core/coupling/LaboratoryStudies.cpp` also reads write bits, but there the bits are the point
  (a kept original is preserved when its write bits were removed), so it is left as it is.

## Tests

- New `DemoValidation.TheOutputFolderIsJudgedByWhatThisUserMayWriteThere`
  (`tests/core/test_demo_authoring.cpp`): an ordinary folder and one under it are accepted; a 0550
  folder (Fedora's `/root`) and a folder to be created in it are refused for an ordinary user and
  accepted for root; a 0577 folder (write bits for the group and others only), which the old check
  accepted, is refused for its owner; a 0600 folder (no search) is refused. The tests run as an
  ordinary user, so the root branch is exercised by the clean-machine containers, which run as root.
- `python3 scripts/run_tests.py --tier t2 --request <request> --build --jobs 6`: the first run
  (20261207T093650-2636892) was a FAIL and is not the evidence: `audits/repository` failed on a path
  in WORK-000310 (corrected in this request, see below), and two `app/gui` cases timed out under the
  load of that run and passed alone (FLAKY). The run after the correction, 20261207T095709-2706068,
  is a PASS: the six audits and `app/gui` (334 cases) ran, the groups whose binary and inputs had not
  changed since the first run were taken from it (`core/unit`, `app/gui-demos`, the LumaForge groups,
  the layering rules).
- The package lane on the ZIP built from the fix's commit b0768a4e in a clean worktree
  (`RESONANT-Linux-x86_64-0.1.0.zip`, SHA-256 `1fc99da7...08f1`, its `resonant-runtime.json` names the
  commit): run 20261207T102844-2764157, PASS. `package/validate` 71 cases. `package/clean-machine`
  8 cases: ubuntu:24.04, fedora:41 and fedora:42 each as a bare image (refused, naming the 19 missing
  system libraries) and as a desktop image, offline, as root (runtime check 0 failed, 121 projects
  opened, 32 of 32 demonstrations completed, essentials 8 passed); ubuntu:22.04 and debian:bookworm
  refused for their glibc. On fedora:41 and fedora:42 every demonstration had been refused before
  the fix; that is the reported failure, and it is gone.

**Test-Run:** 20261207T095709-2706068
**Test-Run:** 20261207T102844-2764157

## Regression impact and documentation

- Affects only the readiness check's "output" part: Demo Studio's Check, Run, the workspace's Play,
  `--run-demo` and the manifest's `validation` report. A location that was accepted and is writable
  is still accepted; a location the user cannot actually write is now refused before the run instead
  of failing during it.
- Requirement RES-DEMO-028 (`docs/requirements/automation.md`): "writable" is defined as what the
  operating system allows this user, with the reasons; the new test is named in its verification.
- `docs/demos/DEMONSTRATION_AUTHORING.md`: the output row says the same.

## Traceability

REQ-AUTO-20261207-001 -> RES-DEMO-028 -> WORK-000311 -> evidence (pending)

## Transitions

- 2026-12-07T14:34:23.588998+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-07T17:33:27.607668+00:00 active -> completed by agent-dev-20261204224355-fd84e4
