# Release Report: Resonant for Linux (ZIP)

The record of the Linux ZIP (RES-DIST-001..016, RES-REL-005, RES-REL-008,
ADR-000218, ADR-000230): what was built, how it was validated, where it was
tested, what was published, and the status of every acceptance criterion. The
newest release is first. The evidence record of each work item holds the run
records and the validation report.

## Resonant 0.2.0, the first published release (REQ-CHAT-20261207-002)

The owner asked for a release for Ubuntu to post on GitHub. It is published as
<https://github.com/Pacmanfan/Resonant/releases/tag/v0.2.0>: the tag `v0.2.0` on
the commit the ZIP was built from, with the ZIP, its checksum and the sources of
its LGPL libraries on that page (RES-REL-008, `DEPLOYMENT.md` "Before a release
is published").

| | |
|---|---|
| Output | `RESONANT-Linux-x86_64-0.2.0.zip` and `.sha256` |
| Size | 215 748 548 bytes (215.7 MB); 526 MB extracted, 3 401 entries, 2 924 files |
| SHA-256 | `fdba6f7fd989ea08d4a693b9e35084104dce00e42d3e11b1e15b05697ae110f5` |
| Commit | `08e9e1a8`, built in a clean git worktree of that commit, so `resonant-runtime.json` names it without `-dirty` |
| Build | `tools/release/build_linux_zip.sh` on Ubuntu 24.04.5 LTS (x86_64, glibc 2.39): GCC 13.3.0, CMake 3.28.3, Qt 6.4.2, Python 3.12.3, CUDA 13.5 (static runtime) |
| Minimum glibc | 2.38 |
| Contents | Resonant 0.2.0 and LumaForge 0.1.0; 78 bundled libraries and 16 Qt plugins, 33 libraries left to the system; the help (150 topics); 121 example projects; 32 demonstrations; the licences of 61 components |

**The system it is for: Ubuntu 24.04.** The release was built on Ubuntu 24.04
and its notes name Ubuntu 24.04 as the system it was built and verified on. The
`package` lane has no shorter form, so it ran whole; what it found on the other
images is recorded below and is not a claim of the release.

**Verification: the `package` lane on the exact ZIP, run 20261207T173416-3744732, PASS**
(2026-12-07 22:34 UTC to 2026-12-08 00:26 UTC, in the development worktree at the
release commit, with `RESONANT_PACKAGE_ZIP` naming the ZIP).

`validate`: **71 checks passed, 0 failed** (1 688 s). The checks of the 0.1.0
ZIPs below, with this ZIP's numbers:
- 155 ELF files, 16 Qt plugins, the package's own file list (2 924 files);
- the help: 150 topics, 1 965 internal links, 56 images, no remote resources;
- the licences: 61 components, every bundled library, plugin and Python package
  accounted for;
- 121 of 121 example projects opened, 32 of 32 demonstrations completed,
  `--check-essentials` 8 passed, 0 failed, 0 skipped;
- LumaForge: its version (`LumaForge 0.1.0 (RESONANT core 0.2.0)`), a start on its
  own, and its automation server (111 operations, an example opened and checked
  against its expectation).

`clean-machine`: **8 of 8** (5 048 s). Without network, in the `resonant-clean/*`
desktop images, which have only the declared system packages, Mesa and Xvfb:

| Image | System | Result |
|---|---|---|
| ubuntu:24.04 | Ubuntu 24.04.5 LTS, glibc 2.39 | bare: refused, 19 missing system libraries named with their packages. Desktop, offline: `--check-runtime` 0 failed (llvmpipe, LLVM 20.1.2, OpenGL 4.5 core), help, main window, 121 of 121 projects, 32 of 32 demonstrations, essentials 8 of 8, restart, relocation |
| fedora:41 | Fedora 41, glibc 2.40 | bare: refused, 19 named. Desktop, offline: the same (LLVM 19.1.7) |
| fedora:42 | Fedora 42, glibc 2.41 | bare: refused, 19 named. Desktop, offline: the same (LLVM 20.1.8) |
| ubuntu:22.04 | Ubuntu 22.04.5 LTS, glibc 2.35 | refused: "this system has glibc 2.35; this package needs glibc 2.38 or newer" |
| debian:bookworm | Debian 12, glibc 2.36 | refused: "this system has glibc 2.36; this package needs glibc 2.38 or newer" |

The ZIP's SHA-256 was the same before and after the lane.

**The sources of the LGPL libraries.**
`tools/release/fetch_corresponding_sources.py` collected them from the ZIP's own
component list, on the machine that built the ZIP:
- 18 Ubuntu source packages (63 files, 100.2 MB) for the sixteen LGPL components
  that come from Ubuntu packages, each in the version the bundled library was
  built from, and every file checked against the size and SHA-256 its `.dsc` states;
- two source packages (216.7 MB) for the GCC runtime libraries inside NumPy's
  wheel, libquadmath (LGPL) and libgfortran, fetched because the files in the ZIP
  have the GNU build IDs that `tools/release/third_party.json` declares;
- `SOURCES.md` (library, licence, what is in the ZIP, source package, version,
  files) and `SHA256SUMS` (65 files), which `sha256sum -c` confirms.

**What was published** (the release `v0.2.0`, published 2026-12-08 00:39 UTC and marked as the latest release):

| File | Size (bytes) | SHA-256 |
|---|---:|---|
| `RESONANT-Linux-x86_64-0.2.0.zip` | 215 748 548 | `fdba6f7fd989ea08d4a693b9e35084104dce00e42d3e11b1e15b05697ae110f5` |
| `RESONANT-Linux-x86_64-0.2.0.sha256` | 98 | `933ebae415d61c900f9bcc89bc6e273bda3de97345e77efc4c483cac5a694b9c` |
| `RESONANT-Linux-x86_64-0.2.0-lgpl-sources.tar` | 316 907 520 | `7202c59c6b9571ef86d0c2d3c6a6f2c4a53358c254f401b64e90ac47d2608bc3` |
| `SOURCES.md` | 6 339 | `2bbc2d24922daef73064ba9810686d07e9b1fa73ba6a603e73650b4114592747` |
| `SHA256SUMS` | 6 499 | `5096f194ab3959be3d92f7a1b61c3650f6a4ca21078775911420496fc6aae7a6` |

Each file was downloaded again from the release page and compared with the file
that was uploaded: all five are identical in size and SHA-256, and GitHub's own digest of
each asset is the same. The page serves them without signing in.

**Open under the licence: the static CUDA runtime.** The release is published as
built, and its notes state the point (`LICENSING_DECISION.md`, "Open point").
The owner chooses how to close it.

**Not tested, as before:** a clean desktop with a real GPU, a native Wayland
session, AMD GPUs. The clean-machine containers use Mesa's software OpenGL.

The sections below record the 0.1.0 ZIPs, which were built and verified on the
build machine and not published.

## The refreshed 0.1.0 ZIP (REQ-CHAT-20261128-010)

The ZIP rebuilt for the current application (the built-in automation server,
architected matter, the laboratory's domains) and verified with the essential
operations (RES-DIST-016, ADR-000239).

| | |
|---|---|
| Output | `dist/RESONANT-Linux-x86_64-0.1.0.zip` and `.sha256` |
| Size | 111 275 513 bytes (111.3 MB); 302 MB extracted, 2 546 entries |
| SHA-256 | `56dd6db9479385d19b45b63a4078776a9e3ab93c001a2d65df069d1ef9096bfd` |
| Commit | `642f1cf`, built in a clean git worktree of that commit, so `resonant-runtime.json` names it without `-dirty` |
| Build | `tools/release/build_linux_zip.sh --jobs 6`: Release tree from scratch, 8 min 44 s, 1.9 GB peak memory |
| Minimum glibc | 2.38 |

**Validation (`package` lane, `validate`): 42 checks passed, 0 failed.**
These are the checks of the first release (below) plus
`essential operations (--check-essentials)`: 8 passed, 0 failed, 0 skipped.
The checks ran on the extracted ZIP in the sanitized environment:
- the resources, all inside the package;
- four solvers against closed forms (a lumped resonator's receptance, a
  thermoelectric couple's voltage, a Helmholtz resonance, layered
  conduction) agreeing to 1e-9 or better;
- the focused-array field job: 77 361 samples, all finite. At the target's
  depth the beam peaks at the target (0.00 mm laterally) with 4.7 times the
  plane's mean pressure. The overall peak lies 16.5 mm nearer the array,
  the focal shift of the finite aperture;
- a laboratory CSV imported, 161 points, the original's SHA-256 unchanged
  and equal to the report's;
- the project saved and reopened identical, the dataset readable;
- the built-in automation server answering the bundled Python client;
- the MCP adapter offering 98 tools through it;
- `resonant-automation` listing 183 methods and answering a call.

All 94 example projects opened, and all 8 demonstrations completed.

**Clean machines (`package` lane, `clean-machine`): 8 of 8.** Run without
network in the `resonant-clean/*` desktop images, which have only the declared
system packages, Mesa and Xvfb:

| Image | System | Result |
|---|---|---|
| ubuntu:24.04 | Ubuntu 24.04.5 LTS, glibc 2.39 | bare: refused, 19 missing system libraries named. Desktop, offline: `--check-runtime` 0 failed (llvmpipe, LLVM 20.1.2, OpenGL 4.5 core), help, main window, 94 of 94 projects, 8 of 8 demonstrations, essentials 8 of 8, restart, relocation |
| fedora:41 | Fedora 41, glibc 2.40 | bare: refused, 19 named. Desktop, offline: the same (LLVM 19.1.7) |
| fedora:42 | Fedora 42, glibc 2.41 | bare: refused, 19 named. Desktop, offline: the same (LLVM 20.1.8) |
| ubuntu:22.04 | Ubuntu 22.04.5 LTS, glibc 2.35 | refused: "this system has glibc 2.35; this package needs glibc 2.38 or newer" |
| debian:bookworm | Debian 12, glibc 2.36 | refused with the glibc versions |

**Missing dependencies and failures.** None on the supported systems. On a
bare image the launcher names the 19 system libraries the declared packages
provide (X11/xcb, fontconfig, OpenGL through libglvnd), as designed.

**During this work, and fixed:**
- `AutomationServer.CallsAndStreamsShareOneConnectionAndStreamsCanBeCancelled`
  failed once under load in the development suite. The test stopped
  listening before the event stream was live; the test was fixed, not the
  server.
- The clean-machine summary showed a log line instead of the essentials
  tally. The lane was rerun after the fix.

The sections below record the first ZIP, 0.1.0 (REQ-CHAT-20261126-013).

## The archive

| | |
|---|---|
| Output | `dist/RESONANT-Linux-x86_64-0.1.0.zip` and `dist/RESONANT-Linux-x86_64-0.1.0.sha256` |
| Size | 94 873 838 bytes (94.9 MB); 254 MB extracted, 2 454 entries, 2 159 files |
| SHA-256 (validated build) | `0e057fea6fd219d3e880ac0b020f0b3aff354a0bc0b067fcb1fced8e192a8083` |
| Application version | 0.1.0 |
| Commit | built from `4bc4168` plus this request's uncommitted changes (`resonant-runtime.json` says `-dirty`); a rebuild after the commit names the commit and has a different checksum |
| Reproducibility | packaging the same build twice (different staging folders) gave byte-identical ZIPs |

## Build environment and toolchain

Ubuntu 24.04.5 LTS (x86_64, glibc 2.39), GCC 13.3.0, CMake 3.28.3, Ninja,
Qt 6.4.2, Python 3.12.3, protobuf 3.21.12, CUDA 13.5 (static runtime),
pybind11 2.11.1, Eigen 3.4.0; packaging with `cmake --install --strip`,
`tools/release/package.py` (readelf, the loader's cache and trace mode,
patchelf 0.18, dpkg-query, Python's zipfile), validation with unzip,
sha256sum, xvfb-run and Node.js (browser search), clean machines with
Docker. Command: `tools/release/build_linux_zip.sh`.

## Contents

- **Bundled**: the application and the headless automation host; Qt 6.4.2
  (10 libraries, 16 plugins); 68 further libraries (ICU, GLib, HarfBuzz,
  image codecs, xkbcommon, xcb utilities, HDF5 and its network stack, VOLK,
  protobuf, SoapySDR, OpenMP and others); Python 3.12.3 with its standard
  library, NumPy 2.2.6, protobuf 6.33.5, grpcio 1.78.0, typing_extensions
  4.15.0; the help (122 topics, `help/index.html`), 43 example projects, 8
  demonstrations, 4 example plugins; licenses of 60 components.
- **From the system** (33 libraries in 8 families): the C library, the C++
  runtime, OpenGL/EGL (libglvnd) and the GPU driver, X11/xcb, Wayland
  (optional), fontconfig and FreeType, ALSA, zlib and expat. Minimum glibc 2.38.

## Validation of the final ZIP

`tools/release/validate_bundle.py` on the ZIP: **41 checks passed, 0
failed** (40 s). Static: checksum (also `sha256sum -c`); one top-level
folder, no absolute or escaping entries, no links; extraction with `unzip`
into a folder with spaces; executable bits of the launchers, both programs
and the Python interpreter; no development files; no private data (no home,
repository or staging path in any file, no key or token); 154 ELF files,
all ELF64 x86-64 with only `$ORIGIN`-relative DT_RPATH; every dependency
resolves inside the package or to a system library of the policy, in a
sanitized environment; all 16 Qt plugins; required resources and the native
module; the package's own file list (`sha256sum -c diagnostics/FILES.sha256`);
the help (122 topics, 1 661 internal links, 39 images, no remote resources,
browser search); the licenses (60 components, every library, plugin and
Python package accounted for).

Runtime, under Xvfb (Mesa llvmpipe, OpenGL 4.5 core) in a sanitized
environment (`env -i`, scratch HOME, `LD_LIBRARY_PATH` set to a probe
value): the launcher's `--check-runtime` (0 failed); `--diagnostics
--report` (home shown as `~`, the probe value not shown); `--check-help`;
the main window with the viewport (screenshot); all 43 example projects
open; all 8 demonstrations complete (H drives the bundled Python
interpreter); the bundled Python with NumPy drives the headless host over the
local socket and through the gRPC bridge, with `sys.path` inside the
package; relocated (renamed, another folder, through a symbolic link, from
another current directory); `resonant.sh`; the package read-only; nothing
written into the package by any of these runs; user data under the scratch
HOME; a ZIP extracted without permissions is refused with the reason.

## Clean machines

`tools/release/clean_machine_test.sh` (containers; the desktop images have
only the declared system packages, Mesa and Xvfb, and run **without
network**):

| Image | System | Test | Result |
|---|---|---|---|
| ubuntu:24.04 | Ubuntu 24.04.5 LTS, x86_64, glibc 2.39 | bare image (package mounted read-only) | PASS: refused, 19 missing system libraries named with their packages |
| ubuntu:24.04 | | desktop image, offline | PASS: unzip, `--check-runtime` 0 failed (llvmpipe, LLVM 20.1.2, OpenGL 4.5 core), help, main window, 43 of 43 projects, 8 of 8 demonstrations, restart, relocation |
| fedora:41 | Fedora Linux 41, x86_64, glibc 2.40 | bare image | PASS: refused, 19 libraries named |
| fedora:41 | | desktop image, offline | PASS: the same (llvmpipe, LLVM 19.1.7) |
| fedora:42 | Fedora Linux 42, x86_64, glibc 2.41 | bare image | PASS: refused, 19 libraries named |
| fedora:42 | | desktop image, offline | PASS: the same (llvmpipe, LLVM 20.1.8) |
| ubuntu:22.04 | Ubuntu 22.04.5 LTS, glibc 2.35 | bare image | PASS: refused, "this system has glibc 2.35; this package needs glibc 2.38 or newer" |
| debian:bookworm | Debian 12, glibc 2.36 | bare image | PASS: refused with the glibc versions |

None of the images had Qt; Python was absent from the Ubuntu images and the
bundled interpreter was used everywhere.

**Real desktop session.** On the build machine's X11 desktop (not a clean
system) `--check-runtime` obtained OpenGL 4.6 core from Mesa on the Intel
Arrow Lake GPU, 4.5 core from the NVIDIA 595 driver (PRIME offload) and 4.5
core from llvmpipe with `--software-gl`; no window was opened there. A
clean machine with a real desktop session and GPU (a VM or second computer)
was **not available**: containers with Xvfb stand in for it and do not
exercise GPU drivers, compositors or Wayland.

## Acceptance criteria

| ID | Criterion | Status | Evidence |
|---|---|---|---|
| PKG-001 | A versioned x86_64 Linux ZIP is generated | PASS | `dist/RESONANT-Linux-x86_64-0.1.0.zip` |
| PKG-002 | ZIP contains the runnable executable | PASS | validation: executables, main window |
| PKG-003 | Application shared libraries bundled | NOT APPLICABLE | Resonant has no shared libraries of its own (static libraries linked into the programs) |
| PKG-004 | Qt runtime libraries bundled | PASS | 10 Qt libraries; "Qt libraries" check of `--check-runtime` |
| PKG-005 | Qt plugins bundled | PASS | 16 plugins, all resolve |
| PKG-006 | Third-party dependencies resolved | PASS | "dependencies resolve", "nothing from the development environment" |
| PKG-007 | Runtime paths relocatable | PASS | relative DT_RPATH; relocation checks |
| PKG-008 | No development-directory paths | PASS | "no private data or machine paths" |
| PKG-009 | Launcher works without environment setup | PASS | sanitized-environment runs; clean containers |
| PKG-010 | OpenGL viewport starts on a supported system | PASS | screenshots under Mesa llvmpipe; OpenGL 4.5/4.6 contexts with Intel Mesa and NVIDIA drivers (no window there) |
| PKG-011 | Offline help fully included and functional | PASS | help validation, `--check-help`, containers without network |
| PKG-012 | Help navigation and search work offline | PASS | in-app search (`--check-help`), browser search (Node.js) |
| PKG-013 | Shaders, fonts, icons and resources included | PASS | shaders compiled in, fonts from the system (fontconfig), no icon files exist; resources check |
| PKG-014 | Example projects open | PASS | 43 of 43, also in three clean containers |
| PKG-015 | Demo projects and sequences work | PASS | all 8 demonstrations from the package (validation and three clean containers) |
| PKG-016 | Python works as documented | PASS | bundled interpreter, NumPy, the worker (demonstration H), client and bridge |
| PKG-017 | Solver and plugin discovery works | PASS | `--check-runtime` lists compute backends and 4 plugins from the package |
| PKG-018 | User data outside the bundle | PASS | "nothing written into the package", read-only package |
| PKG-019 | Runs from a different directory | PASS | relocation checks |
| PKG-020 | Runs from a path with spaces | PASS | every validation run |
| PKG-021 | Sanitized environment test | PASS | all runtime checks run under `env -i` |
| PKG-022 | Clean Linux environment test | PASS (containers) | three distributions offline; a clean machine with a real GPU desktop was not available |
| PKG-023 | Licensing and notices included | PASS | 60 components; Resonant's own license when this was recorded: the MIT License, the owner's decision of 2026-11-28; since 2026-12-07 the GNU LGPL, version 3 (`LICENSING_DECISION.md`) |
| PKG-024 | SHA-256 generated and verified | PASS | `.sha256`, `sha256sum -c` |
| PKG-025 | Release documentation complete | PASS | `docs/release/*`, `README.txt` |
| PKG-026 | Packaging pipeline automated | PASS | `build_linux_zip.sh`, `package_linux_zip` |
| PKG-027 | No private development data | PASS | private-data scan |
| PKG-028 | Final package passes automated validation | PASS | 41 of 41 |

## Known limitations and open items

1. **Application license**: the GNU Lesser General Public License, version 3,
   decided 2026-12-07 (`LICENSING_DECISION.md`); the MIT License from
   2026-11-28 until then. Open under it: the statically linked CUDA runtime.
2. **LGPL sources**: published with the release 0.2.0, on the page that holds
   the ZIP (the first section above). Every later release publishes its own,
   collected by `tools/release/fetch_corresponding_sources.py` ([license audit](LICENSE_AUDIT.md)).
3. **Baseline**: glibc 2.38+ only; older distributions need a build on an older baseline.
4. **Clean desktop with a real GPU** and **native Wayland** were not tested; AMD GPUs not available.
5. SoapySDR on the build machine is a source build; device modules are not bundled.
6. HTTPS from Python scripts may need `SSL_CERT_FILE` outside Debian/Ubuntu.
7. Closed: the framework's `package` test lane and `AGENTS.md`'s `Deployment` section describe this mechanism since the process change of ADR-000230 (`DEPLOYMENT.md`).
