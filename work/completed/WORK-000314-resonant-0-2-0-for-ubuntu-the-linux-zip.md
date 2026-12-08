# WORK-000314: Resonant 0.2.0 for Ubuntu: the Linux ZIP, verified by the package lane, published on GitHub with its checksum and the LGPL sources

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-07-build-a-release-of-resonant-fo-req-chat-20261207-002.md
**Requirements:** RES-REL-008, RES-REL-005
**Evidence:** VER-000320

## Scope

The owner said on 2026-12-07: "No one asked for Fedora - build a release to post on github for
Ubuntu". Nothing of Resonant had been published as a program: the 0.1.0 ZIP of November was built and
verified but stayed on the build machine, and the only release on GitHub holds the demonstration
videos. This work makes the first published release: the Linux ZIP built from a commit on Ubuntu
24.04, verified by the `package` lane on that exact file, and published on GitHub with its
checksum, the sources of its LGPL libraries, and notes that say what it was verified on.

**Decisions taken without the owner (the owner is not to be asked; each can be changed with a word):**
- **The version is 0.2.0.** The changelog's 0.1.0 is the ZIP of November; 837 commits and whole
  capabilities (optics, LumaForge, fifteen demonstrations) came after it. Publishing them under
  0.1.0 would make two different programs carry one version. LumaForge keeps its own 0.1.0: it is
  LumaForge's first published version, and its stored example projects name it.
- **The release is the tag `v0.2.0`** on the commit the ZIP is built from, on the public repository.
  That is what makes Resonant's own source available with the binaries, as the LGPL asks
  (`docs/release/LICENSING_DECISION.md`, "Source availability").
- **The LGPL libraries' sources are published on the same page**, as one archive
  (`RESONANT-Linux-x86_64-0.2.0-lgpl-sources.tar`) with `SOURCES.md` and `SHA256SUMS` beside it.
  The licence audit had left this open for a public release ("the pointer to Ubuntu's archive
  alone may not" suffice); publishing the sources themselves needs no judgement of that kind.
- **For Ubuntu.** The release is built on Ubuntu 24.04 and its notes name Ubuntu 24.04 as the system
  it is for. The `package` lane is run whole, because the deployment rule asks for it on the exact
  ZIP and has no shorter form; what it finds on other systems is recorded, and is not a claim of
  the release.
- **The open point of the licensing decision is stated, not closed.** The CUDA runtime is linked
  statically; the owner's record says the release is published as built with that point in its
  notes until the owner chooses one of the three ways to close it. The notes say so.
- **Two commits**, as for the videos: the release is built from the first (the version, the tools,
  the documents); the records of the build, the verification and the publication follow in the
  closing commit, which the tag does not need.

## Implementation

- **The version** (`CMakeLists.txt`, `src/core/foundation/Version.h`): 0.2.0. The first names the
  ZIP and its build record, the second is what the programs report.
- **The sources of the LGPL libraries** (`tools/release/fetch_corresponding_sources.py`, new):
  - reads the ZIP's own component list (`licenses/third_party/components.json`) and takes every
    component whose licence expression names the LGPL;
  - for a library from an Ubuntu package: asks `dpkg-query` which source package and version the
    installed package was built from, refuses when the installed version is no longer the bundled
    one, fetches the `.dsc` and the files it lists from Ubuntu's archive (Launchpad's permanent
    addresses) and checks each against the `.dsc`'s size and SHA-256;
  - for a library inside a Python wheel: fetches the source declared for it, and only while the
    file in the ZIP still has the declared GNU build ID (read from the ELF note by the tool itself);
  - writes `SOURCES.md` (library, licence, what is in the ZIP, source package and version, files)
    and `SHA256SUMS`; `--plan` lists without fetching; an LGPL component with no source stops it
    (exit 3) unless it is named in `--allow-unfetched`, which the manifest then states.
- **NumPy's bundled libraries** (`tools/release/third_party.json`): the wheel carries libquadmath
  (LGPL) and libgfortran (GPL with the GCC exception), which are from no Ubuntu package. Their GNU
  build IDs identify them as CentOS 7 builds (`libquadmath-4.8.5-44.el7`,
  `libgfortran5-8.3.1-2.1.1.el7`); the entry now declares each one's source (`.src.rpm` in
  CentOS's vault, with size and SHA-256).
- **The package says where the sources are** (`tools/release/package.py`): the component summary
  carries the declared sources, and the notices state that a published release has the source
  packages on the page that holds the ZIP.
- **A package that could not be published is refused** (`tools/release/validate_licenses.py`,
  `corresponding_source_errors`): an LGPL component with neither a distribution package nor a
  declared source covering the LGPL part, or with an incomplete declaration.

## Tests

- `scripts/tests/test_fetch_corresponding_sources.py` (new, 9 cases): the plan (only LGPL
  components, each by the source its packages were built from; a package no longer installed in
  the bundled version stops it; every LGPL component of the repository's own table has a source to
  fetch); every file fetched and checked against its `.dsc`, with the manifest and the checksum
  list written; a file that does not match its `.dsc` refused; the build ID read from a library's
  note; a library inside a Python package fetched from its declared source, and only for the build
  the declaration names (exit 1 otherwise); the command's refusal of what is not a ZIP with a
  component list (exit 2). No test reaches the network: the downloads are given by the test.
- `python/tests/test_release_tools.py`: `test_an_lgpl_component_must_have_a_source_that_can_be_published`
  (the validation's refusals, and that the repository's own table passes) and
  `test_the_build_and_the_program_state_one_version` (CMake's version, `Version.h` and the
  changelog's newest section agree).

- t2 run 20261207T142256-3424604 on the release commit's tree: PASS (`core/unit` 2304 cases,
  `app/gui` 335, `app/gui-demos` 55, the five LumaForge groups 195, the script tests, the audits and
  the layering rules).

**Test-Run:** 20261207T142256-3424604

## Regression impact and documentation

- The version is read from `Version.h` everywhere in the programs; project files, run manifests and
  build records written from now on name 0.2.0. Stored demonstration assets and LumaForge's example
  projects keep the version they were made with (0.1.0), which is their history. The example
  plugins accept 0.1.0 to 0.99.99.
- A ZIP built before this work has no declared sources in its component list; the fetch tool then
  reports NumPy's libraries as unfetched instead of guessing.
- Documentation: RES-REL-008 (`docs/requirements/release_readiness.md`, with its index line),
  `docs/release/DEPLOYMENT.md` ("Before a release is published": the sources' tool, the version, the
  tag), `docs/release/LICENSE_AUDIT.md` (the open point on LGPL sources closed for a published
  release), `docs/release/CHANGELOG.md` (the section 0.2.0, with light, LumaForge and the videos,
  which it had not introduced), `README.md` (light and LumaForge; the release's link),
  the help (`getting-started/linux-zip.md`, `installation.md`: the file names and the version).

## The release: build, verification, publication

- **Built** from the release commit `08e9e1a8` in a clean worktree of it
  (`tools/release/build_linux_zip.sh`): `RESONANT-Linux-x86_64-0.2.0.zip`, 215 748 548 bytes,
  SHA-256 `fdba6f7fd989ea08d4a693b9e35084104dce00e42d3e11b1e15b05697ae110f5`;
  `resonant-runtime.json` names the commit without `-dirty`.
- **The LGPL sources** collected from that ZIP by `tools/release/fetch_corresponding_sources.py`:
  18 Ubuntu source packages and the two declared source packages of NumPy's GCC runtime libraries,
  with `SOURCES.md` and `SHA256SUMS` (65 files, `sha256sum -c` passes), packed as
  `RESONANT-Linux-x86_64-0.2.0-lgpl-sources.tar` (316 907 520 bytes).
- **The package lane on that exact ZIP: run 20261207T173416-3744732, PASS.**
  - `package/validate`: 71 checks passed, 0 failed (121 of 121 example projects, 32 of 32
    demonstrations, essentials 8 of 8, the licences of 61 components, LumaForge's start and its
    automation server).
  - `package/clean-machine`: 8 of 8. The clean Ubuntu 24.04 image, without network: the runtime
    check with 0 failed, the help, the main window, 121 of 121 projects, 32 of 32 demonstrations,
    essentials 8 of 8, a restart and a relocation; the bare image refused with its 19 missing
    system libraries named. Ubuntu 22.04 and Debian 12 are refused for their C library, as designed.
  - The lane has no shorter form, so it also ran its Fedora 41 and 42 images. Both passed, and the
    release does not claim them.
  - The ZIP's SHA-256 was the same after the lane as before it.
- **Published:** <https://github.com/Pacmanfan/Resonant/releases/tag/v0.2.0>, 2026-12-08 00:39 UTC,
  the latest release of the repository.
  - The tag `v0.2.0` is an annotated tag on `08e9e1a8`, the commit the ZIP was built from.
  - Five files: the ZIP, its `.sha256`, the sources archive, `SOURCES.md` and `SHA256SUMS`.
  - The release was made as a draft, every file was downloaded again and compared with the
    uploaded one (size and SHA-256 identical, as is GitHub's own digest of each), and then it was
    published. The page serves the files without signing in.
  - Its notes say how to check, extract and start the ZIP, name Ubuntu 24.04 as the system it was
    built and verified on, state what it needs and what was not tested, name the licence and where
    the sources are, and state the open point of the static CUDA runtime.
- **Recorded** in `docs/release/RELEASE_REPORT.md` (the section of 0.2.0, first in the report; the
  report is now that of every Linux ZIP, the newest first, and two entries of its list of open
  items that this release and ADR-000230 closed say so).
- **How the work went:** the session that built the ZIP and collected the sources ended before it
  started the package lane. A new session took the claim up again under the same agent identity,
  found the ZIP and the sources complete and unchanged, and ran the lane, the publication and the
  records.

**Test-Run:** 20261207T173416-3744732

## Traceability

REQ-CHAT-20261207-002 -> RES-REL-008, RES-REL-005 -> WORK-000314 -> VER-000320

## Transitions

- 2026-12-07T19:18:32.144642+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-08T00:41:08.421324+00:00 active -> completed by agent-dev-20261204224355-fd84e4
