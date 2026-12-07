# Deployment

**Status:** the deployment process (RES-REL-005, ADR-000230; a process change,
REQ-CHAT-20261128-002, approved by the owner on 2026-11-28). The ZIP itself is described in
`LINUX_ZIP_DISTRIBUTION.md`, its decisions in `PACKAGING_DECISIONS.md` and
ADR-000218, its licences in `LICENSE_AUDIT.md` and `LICENSING_DECISION.md`.

## The one mechanism

Resonant is deployed as one self-contained Linux ZIP. It is built from a clean
Release tree by:

```bash
tools/release/build_linux_zip.sh            # -> dist/RESONANT-Linux-x86_64-<version>.zip and .sha256
```

The build:
1. configures `build/release` with the bundle layout (no tests);
2. builds it;
3. installs into `tmp/release` and bundles the runtime by the policy in
   `tools/release/bundle_policy.json`:
   - **Bundled:** Qt libraries and the plugins the application loads
     (platforms, image formats, XCB integration), the C++ dependencies, the
     Python interpreter and packages.
   - **Left to the system:** the C library, the GPU driver, X11 and Wayland.
4. writes the offline HTML help, the example projects, the demonstration
   profiles and sequences, the reference data, the licences and the manifests;
5. checks the tree and writes the ZIP and its checksum.

LumaForge, the computational optical design application (ADR-000337, RES-LUMA-023), ships in the
same ZIP as its own program: `bin/lumaforge` with its examples and guide in `share/lumaforge/`,
started by the `./lumaforge` launcher. It shares the bundle's Qt and libraries and never starts
Resonant; `validate_bundle.py` checks that it starts (`--version`, `--smoke-test`) and that its
automation server (`./lumaforge --serve`) answers the bundled Python client, opens an example and
checks it against its versioned expectation.

Runtime dependencies are discovered from the built ELF files
(`tools/release/inspect_dependencies.sh`), never listed by hand. A library the
policy neither bundles nor leaves to the system fails the build.

## Verification, once per deployment

The `package` lane of `scripts/test_manifest.json` verifies the artifact. It
never builds and never re-runs the development suites (ADR-000186):

```bash
python3 scripts/run_tests.py --tier package
```

| Group | What it checks | Needs |
|---|---|---|
| `validate` | the checksum; the bundle's layout and closure, licences and notices, help, launcher; start-up, the essential operations (`--check-essentials`) and every demonstration under a virtual display (`tools/release/validate_bundle.py`) | unzip, sha256sum, xvfb-run |
| `clean-machine` | the ZIP on clean containers (`resonant-clean/*` images, built once): on bare images the launcher names what is missing and never crashes; on desktop images with only the declared system packages it starts, renders, loads every example and runs every demonstration, then `--check-essentials` calculates against closed forms and a field job, imports data, saves and reopens, and serves the automation server to the bundled Python client, the command line and MCP, all offline (`tools/release/clean_machine_test.sh`, RES-DIST-016) | docker |

Both groups must pass, and their run record is kept as evidence (`evidence/VER-*`).

Build the ZIP from a commit in a clean worktree, so that files other people
have left uncommitted in the shared worktree cannot mark it `-dirty`:

```bash
git worktree add ../resonant-release HEAD
(cd ../resonant-release && tools/release/build_linux_zip.sh)
RESONANT_PACKAGE_ZIP=../resonant-release/dist/RESONANT-Linux-x86_64-<version>.zip python3 scripts/run_tests.py --tier package
```
A missing tool fails its group; the lane never substitutes a weaker check.

## Before a release is published

1. The `package` lane passed on the exact ZIP, and its checksum is published
   with it.
2. The owner's licensing decision is recorded (`LICENSING_DECISION.md`; the GNU
   LGPL, version 3, decided 2026-12-07). Under it the source of the release
   has to be available with the ZIP: the release is made from a tag of the
   public repository, on the page that holds the ZIP.
3. The LGPL corresponding sources are published next to the ZIP, one per name
   and version in `THIRD_PARTY_NOTICES.txt` (RES-REL-008). They are collected on
   the machine that built the ZIP, from the ZIP's own component list:

   ```bash
   python3 tools/release/fetch_corresponding_sources.py dist/RESONANT-Linux-x86_64-<version>.zip --output dist/sources-<version>
   ```

   - It fetches each Ubuntu source package in the version the bundled library
     was built from and checks every file against its `.dsc`; for the GCC
     runtime libraries inside NumPy's wheel it fetches the source declared in
     `tools/release/third_party.json`, while the file in the ZIP has the
     declared build ID.
   - It writes `SOURCES.md` and `SHA256SUMS`, which are published with the files.
   - `--plan` lists what would be fetched. An LGPL library with no source stops it.
4. The version is the release's own, in `CMakeLists.txt` and
   `src/core/foundation/Version.h` alike, and the release is a tag of that
   name (`v<version>`) on the commit the ZIP was built from.
5. `CHANGELOG.md` and `RELEASE_REPORT.md` describe the release, and the
   release's notes state the system it was built and verified on.

## What is not done instead

- **No hand-copying.** Libraries and plugins are never copied by hand, and
  the bundle is never edited after `package.py` wrote it. Rebuild instead.
- **No uncommitted builds.** A ZIP is never published from a tree with
  uncommitted changes: `resonant-runtime.json` marks such a build `-dirty`.
- **No system-wide installer.** There is no installer that needs root, and no
  environment configuration is required. The launcher sets everything
  relative to itself.
- **No substitute validation.** Development test runs are not a substitute
  for the package lane, and the package lane is not a substitute for the
  development tests.

## Reproducibility

The archive is deterministic for a given build:
- **Entries:** sorted, with one timestamp (`SOURCE_DATE_EPOCH`, by default the
  commit's time) and normalized permissions.
- **Repeat packaging:** packaging the same build twice gave byte-identical
  ZIPs (`RELEASE_REPORT.md`).
- **Provenance:** `resonant-runtime.json` records the commit (`-dirty` for
  uncommitted changes), the toolchain and library versions, and the minimum
  glibc.
- **Remaining nondeterminism:** the compiled programs (no reproducible-build
  flags beyond `-ffile-prefix-map`), and the distribution packages present on
  the build machine (`PACKAGING_DECISIONS.md`).

## Compatibility baseline

| Item | Baseline |
|---|---|
| Architecture | x86-64 Linux |
| C library | glibc 2.38 or newer (built on Ubuntu 24.04) |
| Display | X11, or Wayland with XWayland (native Wayland untested) |
| Graphics | OpenGL 4.5 core through the system's driver (libglvnd) |

The tested distributions are listed in `LINUX_COMPATIBILITY.md`.
