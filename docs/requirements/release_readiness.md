# Release Readiness and Milestone Governance

**Owner of:** `RES-REL-001..`
**Source:** REQ-CHAT-20261128-001 (Prompt 27, "Scientific Completeness, Multiscale Physics, and Release Readiness") and its phase requests REQ-CHAT-20261128-002..011
**Refines:** `distribution.md` RES-DIST-* (the Linux ZIP), `automation.md` RES-DEMO-* (Demo Studio)
**Decisions:** ADR-000229 (builds on ADR-000218, ADR-000215); ADR-000240 (independent references, scenarios, recording)
**Documents:** `docs/architecture/MILESTONE_27_GAP_ANALYSIS.md`, `docs/release/LICENSING_DECISION.md`, `docs/demos/DEMONSTRATION_READINESS.md`, `docs/verification/TEST_COVERAGE.md`, `docs/verification/REFERENCE_RESULTS.md`
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

### RES-REL-001 — Baseline audit and phase plan

Before a milestone that spans the application changes anything, a gap analysis
is recorded. It covers:
- scientific capabilities and multiphysics integration;
- material representation, interfaces and boundary conditions;
- atomistic and multiscale integration;
- GUI and visualization;
- testing and reliability, packaging and deployment;
- demonstration automation and video production.

Each gap names its evidence (the implementation status, a decision, a test). The
milestone is processed as phase requests, each with its own requirement, work
record, test run and gate. The plan maps every part of the milestone to a request.
*Verification:* `docs/architecture/MILESTONE_27_GAP_ANALYSIS.md`; the phase requests in `requests/`.

### RES-REL-002 — Licensing decision record

Resonant's own license is the owner's decision. Until it is recorded, the
package grants nothing beyond what the law allows. The licensing decision
document lists:
- the choices and their consequences for commercial distribution;
- compatibility with the bundled components;
- the LGPL source obligations and the notices and source availability a
  release requires.

The owner's decision is recorded in the document and in its ADR before a public
release. The release tooling keeps the LGPL obligations whatever the choice is.

**Decided 2026-12-07: the GNU Lesser General Public License, version 3**
(`LGPL-3.0-only`; REQ-CHAT-20261207-001, ADR-000229 second addendum). It
replaces the MIT License, decided 2026-11-28 (REQ-CHAT-20261128-181), which
stays the licence of the versions published before.

The licence is stated wherever Resonant is passed on:
- **The repository:** `NOTICE` applies it (copyright line, version, no
  warranty, what it covers); `LICENSE` is the LGPL's text and
  `licenses/GPL-3.0.txt` the text of the GPL, which it incorporates.
- **The package:** `LICENSE` and `licenses/application/LICENSE` are the notice
  followed by the whole text (from `tools/release/LICENSE.txt`), with the GPL
  in `licenses/common/GPL-3`. A package whose licence is incomplete, differs
  between the two places, is still the MIT text, or lacks the GPL is refused.
- **The programs:** the About dialogs of Resonant and LumaForge name the
  licence, the copyright holder and where the texts are.
- **Demonstration packages:** files from Resonant's resources are passed on
  under it (RES-DEMO-023's `licence` of each asset).

The source of a published version is available where its binaries are: a
release is made from a tag of the public repository, and the package names
the commit it was built from.

*Verification:* `docs/release/LICENSING_DECISION.md`;
`python/tests/test_release_tools.py`
(`test_the_repository_states_the_lgpl_with_both_gnu_texts`,
`test_a_package_must_carry_the_whole_lgpl_and_the_gpl_it_incorporates`);
`tools/release/validate_licenses.py` (the package lane);
`AboutDialogTest.NamesTheLicenceItsHolderAndWhereTheTextsAre`,
`LumaForgeGui.TheGuideAndTheAboutDialogShowWhatLumaForgeIs`;
`DemoPackage` in `tests/core/test_demo_package.cpp`.

### RES-REL-003 — Decision-number integrity

Every allocated decision number is either a decision record or recorded as
unused, with why. A number is never reused or reassigned.
*Verification:* `docs/decisions/decisions.txt` (ADR-000217); `scripts/drift_detect.py` (every record exists).

### RES-REL-004 — Demonstration readiness

The demonstration system is audited against what flagship demonstrations need:
- reproducible setup and deterministic configuration;
- controlled excitation and observable quantities;
- synchronized visualization and comparison with measurements;
- energy accounting and exported numbers;
- screenshots, interaction traces and video recording.

Each planned scenario names the physics it depends on and the requests that
provide it. A demonstration distinguishes application output from
post-production graphics, and never presents synthetic data as measured.
*Verification:* `docs/demos/DEMONSTRATION_READINESS.md`.

### RES-REL-005 — The deployment process

Resonant is deployed by one mechanism: the self-contained Linux ZIP built by
`tools/release/build_linux_zip.sh` from a committed tree. Its runtime closure
(Qt libraries and plugins, C++ and Python dependencies) is discovered from the
built files under the bundle policy, and it carries:
- the offline help, the examples and the demonstrations;
- the reference data and the licences.

The artifact is verified once per deployment by the `package` lane
(`validate`, `clean-machine`), which never builds and never re-runs the
development suites. A missing tool fails the lane instead of weakening it.
Publication also requires the owner's licensing decision and the LGPL
corresponding sources. The process is recorded in AGENTS.md (Deployment), a
protected artifact changed only through a reviewed process change.
*Verification:* `python3 scripts/run_tests.py --plan --tier package`; `docs/release/DEPLOYMENT.md`; the package lane's run on a built ZIP (REQ-CHAT-20261128-010).

### RES-REL-006 — An independent reference for every solver, with dimensional and conservation checks

Every solver, analysis, model and coupling the application offers names at least
one test that compares its result with an independently calculated value:
- a closed form;
- a published benchmark;
- an independent implementation.

A laboratory model that passes a solver through names that solver's reference;
a model reading a stored record calculates nothing. Only an experimental coupling
may be a stated gap. The registry is checked against the live catalogs.

Every declared unit parses into SI dimensions, every model that states its
quantity predicts in its dimension, and every energy converter closes its own
balance. The coverage of the milestone's areas is audited.
*Verification:* `ReferenceResults.*`, `DimensionalConsistency.*`, `Conservation.*`; `docs/verification/TEST_COVERAGE.md`,
`docs/verification/REFERENCE_RESULTS.md`.

### RES-REL-007 — Capabilities in five categories

`IMPLEMENTATION_STATUS.md` classifies capabilities in five categories:
1. implemented and verified;
2. implemented with limitations;
3. architecturally prepared but not implemented;
4. dependent on unavailable external software;
5. not supported.

It never describes preparation as completed scientific functionality.
*Verification:* `IMPLEMENTATION_STATUS.md` (the milestone 27 table); `scripts/doc_integrity.py`.

### RES-REL-008 — A published release carries the sources of its LGPL libraries

A published release carries, on the page that holds the ZIP, the corresponding
source of every library in the ZIP that is under the GNU LGPL, and names where
Resonant's own source is: the release is a tag of the public repository.

`tools/release/fetch_corresponding_sources.py <zip> --output <folder>` collects
them from the ZIP's own component list (`licenses/third_party/components.json`):
- **A library from an Ubuntu package:** the source package and version that
  package was built from, looked up on the machine that built the ZIP, fetched
  from Ubuntu's archive, and every file checked against the size and SHA-256
  its `.dsc` states. A package that is no longer installed in the bundled
  version is refused: the sources would not be those of the ZIP.
- **A library inside a Python package** (the GCC runtime libraries in NumPy's
  wheel) has no distribution source package. `tools/release/third_party.json`
  declares its source: the file in the ZIP, the GNU build ID that identifies
  the build it is, and the source file with its address, size and SHA-256.
  The tool fetches the declared file only while the file in the ZIP still has
  the declared build ID; a wheel with other libraries is refused until its
  libraries are identified again.

The folder gains `SOURCES.md` (library, licence, what is in the ZIP, the source
package and version, its files) and `SHA256SUMS`, which are published with the
sources. A component under the LGPL with neither a package nor a declared
source stops the tool, and the package lane's licence validation fails such a
package, so a release cannot be assembled without noticing it.

A release states the system it was built and verified on. Resonant is built on
Ubuntu 24.04 and its package lane must pass on the exact ZIP that is published.

A release has a version of its own. It is stated in two places, which agree:
the build (`CMakeLists.txt`, which names the ZIP and its build record) and the
programs (`src/core/foundation/Version.h`). `CHANGELOG.md` has a section of
that version, or of what is not released yet.
*Verification:* `scripts/tests/test_fetch_corresponding_sources.py`; `python/tests/test_release_tools.py` (`test_an_lgpl_component_must_have_a_source_that_can_be_published`, `test_the_build_and_the_program_state_one_version`); the published release's `SOURCES.md` (REQ-CHAT-20261207-002).

