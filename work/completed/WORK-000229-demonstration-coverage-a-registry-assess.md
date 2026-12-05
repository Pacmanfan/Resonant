# WORK-000229: Demonstration coverage: a registry assessed against the demonstrations, its report and new screenshots

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-part-xi-coverage-tracking-the--req-chat-20261128-054.md
**Requirements:** RES-DEMO-031
**Decision:** ADR-000317
**Evidence:** VER-000231
**Test-Suites:** core, app

## Scope

Prompt 29 step 22 (Part XI, coverage tracking): a persistent demonstration coverage system - each
major capability with its demonstration, the demonstration's status, scientific objective,
visualization techniques, verification status and documentation (11.1); the categories
demonstrated, partially demonstrated, demonstration prepared, not demonstrated, not currently
supported (11.2); a generated report of existing and new features with demonstration references,
screenshot availability and scientific verification status, never calling a feature demonstrated
because its panel is visible in a screenshot (11.3); expanded help and catalog with genuine new
screenshots for major capabilities (11.4).

### Audit: what existed and what was added

| Item | Before | Now |
|---|---|---|
| Coverage report | `docs/help/DOCUMENTATION_COVERAGE.md` from `tools/help/coverage.py`: 41 features, help topics, screenshots, examples, a hand-kept demonstration column, Python API | kept for help, screenshots, examples and the API; demonstrations now in `docs/demos/DEMONSTRATION_COVERAGE.md` |
| Coverage model (11.1) | a feature's demonstrations by hand; no status, objective, techniques or verification | `demos/coverage.json` (`resonant.demo-coverage` v1) + `src/core/demo/Coverage`: demonstrations with the steps that show the capability, their status and objectives, techniques read from the sequences, verification from the criteria, help topic and document |
| Categories (11.2) | none | the five categories, worked out from the demonstrations |
| Report (11.3) | partly (the help report) | `resonant --demo-coverage`, checked current by a core test; a listed demonstration without a showing step is a problem; screenshots reported, never evidence (the earlier report credited Materials to Demo C, which shows no material: now partial through Demo L's calibrated revision) |
| Screenshots (11.4) | 25 captured; 19 of 41 features illustrated | six new captures (laboratory, accounting, adaptive systems, physical computing, programmable structures, forced response) in the manifest and their help topics |
| Readiness and catalog | `DEMONSTRATION_READINESS.md`, `DEMO_CATALOG.md` (hand-written) | the catalog points to the coverage report; generating the catalog is REQ-CHAT-20261128-055 |

## Implementation

- `src/core/demo/Coverage.{h,cpp}` (new): registry, evidence matching, help topics read from `help/src`, assessment, techniques, the Markdown report.
- `demos/coverage.json` (new): 59 capabilities (41 existing, 18 new); Demo S (REQ-CHAT-20261128-162, landed during this request) listed for the field-programmable materials. The report: demonstrated 31, partially 9, prepared 0, not demonstrated 18, not supported 1 (scientific animation, REQ-CHAT-20261128-039, not on master).
- `src/core/demo/Versioning.cpp`: the coverage format in the registry of formats.
- `src/main/main.cpp`: `--demo-coverage <file>`.
- `help/screenshots/manifest.json`, `help/src/images/screenshots/*.png` (6 new), six help pages.
- `docs/demos/DEMONSTRATION_COVERAGE.md` (generated), `docs/demos/DEMO_COVERAGE_SYSTEM.md` (new).

## Tests

- `tests/core/test_demo_coverage.cpp` (`DemoCoverage.*`): the registry and its refusals, a demonstration shows a capability only through a showing step (a panel on screen does not count), the categories, the techniques read from a sequence, the bundled coverage with no problem and its report current.
- `tests/core/test_demo_versioning.cpp`: the coverage format in the registry of formats.
- The new screenshots: captured by `resonant --capture-screenshots help/screenshots/manifest.json --only ...`; the help build checks each page's screenshots against the manifest.

**Test-Run:** 20261204T064345-1548584 (t2 PASS after merging master with REQ-CHAT-20261128-162 and -166: core 1878 cases, app/gui 265, app/gui-demos 38, audits, layering)

## Regression impact and documentation

- No engine change; the help pages gain one image each.
- Documentation: RES-DEMO-031, ADR-000317, `DEMO_COVERAGE_SYSTEM.md`, the report, `DEMO_VERSIONING.md`, the gap report, the architecture, the catalog, `demos/README.md`, `IMPLEMENTATION_STATUS.md`, `docs/README.md`, `DECISIONS.md`.

## Limitations

- The evidence is a step kind: a step that runs a capability counts as showing it.
- Partial scopes are stated in words by the registry.
- The help's documentation coverage report keeps its hand-kept demonstration column.
- About half of the major capabilities still have no captured screenshot; six were added here.

## Traceability

REQ-CHAT-20261128-054 -> RES-DEMO-031 -> WORK-000229 -> evidence (pending)

## Transitions

- 2026-12-04T11:06:03.079657+00:00 created in active by agent-dev-20261204004408-103135
- 2026-12-04T12:07:57.518958+00:00 active -> completed by agent-dev-20261204004408-103135
