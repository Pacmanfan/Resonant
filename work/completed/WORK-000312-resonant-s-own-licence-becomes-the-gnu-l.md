# WORK-000312: Resonant's own licence becomes the GNU LGPL, version 3: the decision, the texts and every place that names it

**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-07-change-resonant-s-own-licence--req-chat-20261207-001.md
**Requirements:** RES-REL-002
**Decision:** ADR-000229
**Evidence:** VER-000317
**Test-Suites:** core, app, lumaforge
**Test-Run:** 20261207T112110-2857818

## Scope

The owner changed Resonant's own licence on 2026-12-07: "we're going to make this LGPL license". It
replaces the MIT License, the owner's decision of 2026-11-28 (REQ-CHAT-20261128-181, WORK-000032).
The request asks for the decision, the licence texts and every place that names the licence.

**Resolution of what the owner did not state** (recorded in `docs/release/LICENSING_DECISION.md` and
the ADR; either can be changed with a word):
- The version: **version 3**, the current version of the LGPL and the one Qt itself is under.
- Later versions: **version 3 only** (`LGPL-3.0-only`). It is the narrower grant: it can be widened
  to "or any later version" at any time, and the wider grant, once published, cannot be taken back.

**What a licence change cannot do, stated in the records:** versions published before 2026-12-07
were under the MIT License and stay under it for whoever received them.

**Open point, the owner's to decide (stated in the decision document, the ADR and the audit):** the
CUDA runtime is NVIDIA's and is linked statically into the programs. The owner may publish that
combination, because a licence binds those who receive the work. Someone who passes the package on
is bound by the LGPL's conditions for it, which the CUDA runtime's own licence may keep them from
meeting. Ways to close it: an additional permission beside the licence, a release without CUDA, or
the runtime as a shared library. Nothing was changed in the build for it.

## Implementation

- **The licence in the repository.**
  - `LICENSE`: the text of the GNU Lesser General Public License, version 3, and nothing else, so
    that it is recognized as what it is (it was the MIT text).
  - `licenses/GPL-3.0.txt` (new): the text of the GNU General Public License, version 3, which the
    LGPL incorporates and asks to be passed on with it.
  - `NOTICE` (new): the notice that applies the licence: the copyright line, the version, no
    warranty, where the two texts are, what it covers (every file except `third_party/` and a file
    that states another origin for itself), and that earlier versions were under the MIT License.
  - Both texts are byte for byte the system's copies (`/usr/share/common-licenses/LGPL-3`, `GPL-3`),
    which are the Free Software Foundation's.
- **The licence in the package.** `tools/release/LICENSE.txt` (the template of the package's
  `LICENSE` and `licenses/application/LICENSE`): the notice, where the source of the version is,
  and the whole LGPL text; the GPL is the package's `licenses/common/GPL-3`, which was already
  shipped for Qt. `tools/release/README.txt` names the licence.
- **The package check.** `tools/release/validate_licenses.py`: a new `application_license_errors`,
  run by the package lane, refuses a package whose licence lacks the copyright line, the name and
  version, or passages of the text (its title, the clause incorporating the GPL, its last section);
  whose two copies differ; that still states the MIT License; or that has no GPL text beside it.
- **The programs.** `src/app/AboutDialog.cpp` and `src/lumaforge/app/LumaAboutDialog.cpp` name the
  licence, the copyright holder, that there is no warranty and where the texts are.
- **Demonstration packages.** `src/core/demo/Package.cpp`: the licence a package states for
  Resonant's own files is the LGPL, version 3. A package written earlier keeps what it states.

## Tests

- `python/tests/test_release_tools.py`:
  - `test_the_repository_states_the_lgpl_with_both_gnu_texts`: `LICENSE` is the LGPL's text from
    its title to its last section and no longer the MIT text; `licenses/GPL-3.0.txt` is the GPL's
    whole text; `NOTICE` names the holder, the version, the identifier, the two files, the
    third-party exception and the earlier licence; the package template ends with the very text of
    `LICENSE` and names the GPL's place in the package.
  - `test_a_package_must_carry_the_whole_lgpl_and_the_gpl_it_incorporates`: the check accepts a
    package staged from the template and refuses one without the GPL, with the notice alone, with
    the text cut short, with the text and no copyright line, with the MIT text, and with two
    copies that differ.
- `tests/app/test_mainwindow.cpp`, new `AboutDialogTest.NamesTheLicenceItsHolderAndWhereTheTextsAre`.
- `tests/lumaforge/test_lumaforge_gui.cpp`, `LumaForgeGui.TheGuideAndTheAboutDialogShowWhatLumaForgeIs`:
  LumaForge's About dialog names the licence, the holder and the file.
- `tests/core/test_demo_package.cpp`: every asset of a bundled demonstration's package states the
  LGPL, version 3, and no longer the MIT License.
- Run: `python3 scripts/run_tests.py --tier t2 --request <request> --build --build-dir build/req003-debug --jobs 5`,
  run 20261207T112110-2857818: PASS (27 jobs; core 2304 cases, app 390, LumaForge 184; the audits; layering).
  The Python release-tool tests are not a group of the tiers: `python3 -W error -m unittest
  python/tests/test_release_tools.py` was run by itself, 15 tests, OK (3 skipped: no built package).
  Linked as **Test-Run:**.
- The package lane's licence check runs on a built ZIP; the next one is REQ-CHAT-20261207-002's
  (the Ubuntu release), whose verification covers it.

## Regression impact and documentation

- No behaviour of the programs changes except the About dialogs' text and the `licence` a
  demonstration package states for Resonant's own files.
- A package built from here on must carry the new licence: the package lane fails otherwise.
- Requirement RES-REL-002 (`docs/requirements/release_readiness.md`): the decision, where the
  licence is stated and how each place is verified.
- `docs/release/LICENSING_DECISION.md`: the decision, what was filled in, what the licence allows and
  requires, what it means for a release (the source of a release must now be available with its
  binaries), compatibility, the open point, and the MIT decision kept as the record of the earlier
  versions.
- `docs/decisions/ADR-000229-milestone-27-plan-and-release-governance.md`: a second addendum;
  `DECISIONS.md`, `docs/decisions/decisions.txt`.
- `docs/release/LICENSE_AUDIT.md`, `DEPLOYMENT.md`, `RELEASE_REPORT.md`, `CHANGELOG.md`;
  `docs/demos/DEMO_PACKAGES.md`, `docs/decisions/ADR-000310-demonstration-versioning-and-packages.md`;
  `docs/architecture/MILESTONE_27_GAP_ANALYSIS.md`; `IMPLEMENTATION_STATUS.md`; `README.md`; the
  help page `help/src/troubleshooting/dependencies.md`.

## Traceability

REQ-CHAT-20261207-001 -> RES-REL-002 -> ADR-000229 (second addendum) -> WORK-000312 -> evidence (pending)

## Transitions

- 2026-12-07T16:15:50.595608+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-07T16:47:10.066341+00:00 active -> completed by agent-dev-20261204224355-fd84e4
