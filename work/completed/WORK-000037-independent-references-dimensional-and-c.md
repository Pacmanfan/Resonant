# WORK-000037: Independent references, dimensional and conservation checks, flagship scenarios and recording

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-8-3-test-coverage-expand-testi-req-chat-20261128-011.md
**Requirements:** RES-REL-006, RES-REL-007, RES-DEMO-011, RES-DEMO-012
**Decision:** ADR-000240
**Evidence:** VER-000039
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261128T210206-1523474

## Scope

Prompt 27, Parts VIII.3, XI and XII:
- **VIII.3:** test coverage across the milestone's areas; an independently
  calculated reference for every solver; conservation and
  dimensional-consistency checks.
- **XI:** demonstration readiness for the electric bell, the energy-focusing
  metamaterial and the resonant pendulum (the infrastructure for 60-90 second
  videos; application output kept apart from post-production; no synthetic data
  passed off as measured; no missing physics bypassed).
- **XII:** documentation, and every capability in five categories.

## Implementation

- **The reference registry** (`tests/core/test_reference_results.cpp`).
  - 71 entries (solvers, analyses, models, couplings), each naming a test and
    the kind of reference, checked against the live catalogs and the test
    binary.
  - Three read-only searches mapped the existing tests. Seven entries had no
    independent reference, and the file adds them:
    - the through-thickness electrical series sums;
    - layered RVEs: electrical conductivity and permittivity in series and in
      parallel;
    - exponential and power-law damage, and the work to failure;
    - `functional.metric` against the Helmholtz closed form;
    - `matter.stack-metric` against the series resistance;
    - the magnetostrictive harvester against an RK4 integration of its
      equations, with its lumped parameters rebuilt from the rod's data.
  - One stated gap: the experimental k(T) coupling.
- **`tests/core/test_dimensional_consistency.cpp`.**
  - Every declared unit parses, over 300 of them.
  - Models that state a quantity predict in its dimension, on their axis.
  - Each converter's balance closes: thermoelectric, magnetostrictive and
    photovoltaic.
- **`src/core/coupling/MetamaterialAnalyses.cpp`:** the split-ring resistance's
  unit is "ohm"; it was "Ohm", which no unit parser reads.
- **`src/core/demo/Demo.{h,cpp}`.**
  - Step captions with a provenance (computed, idealized, synthetic, measured,
    explanatory), validated.
  - The `export` action.
  - The manifest's exports, frames and application-output statement.
- **`src/core/demo/Scenario.{h,cpp}`** (new) and **`demos/scenarios/*.json`**:
  the three flagship scenarios, with stages, capabilities, supports and rules.
- **`src/app/DemoController.{h,cpp}` and `src/main/main.cpp`.**
  - Captions in the status bar.
  - Exports through the dispatcher, read-only methods only.
  - `--demo-frames`: fixed-rate frames, all at the window size at the start,
    with `frames/frames.json`.

## Tests

- `ReferenceResults.*` (7);
- `DimensionalConsistency.*` (2) and `Conservation.*` (1);
- `DemoScenarios.*` (2);
- `Demo.CaptionsStateTheirProvenanceAndExportsStayInTheRunFolder`;
- `DemoStudioTest.CaptionsExportsAndFramesAreRecordedWithTheRun`, with
  captions, an export and its SHA-256, a refused mutating export, frames and
  their steps.

A dangling-else warning in `test_demo.cpp` is fixed.

## Regression impact and documentation

- **Regression impact.**
  - Sequences without captions or exports are unchanged.
  - Frames are off unless asked for.
  - The split-ring unit label changed from "Ohm" to "ohm".
- **Documentation.**
  - ADR-000240;
  - RES-REL-006 and -007 (`release_readiness.md`); RES-DEMO-011 and -012
    (`automation.md`);
  - `docs/verification/TEST_COVERAGE.md` and `REFERENCE_RESULTS.md` (new);
  - `docs/demos/DEMO_SCENARIOS.md` (new), `DEMONSTRATION_READINESS.md`,
    `DEMO_SEQUENCE_FORMAT.md`, `VIDEO_PRODUCTION_GUIDE.md` and
    `DEMO_SYSTEM_ARCHITECTURE.md`;
  - `IMPLEMENTATION_STATUS.md` (five categories and the milestone 27 table);
  - `MCP_INTEGRATION.md`, the architecture overview and the gap analysis;
  - `docs/README.md`, `requirements.txt`, `decisions.txt` and `DECISIONS.md`.

## Traceability

REQ-CHAT-20261128-011 -> RES-REL-006, RES-REL-007, RES-DEMO-011, RES-DEMO-012 -> WORK-000037 -> evidence (pending)

## Transitions

- 2026-11-29T02:00:40.364815+00:00 created in active by agent-dev-20261126151713-76f632
- 2026-11-29T02:09:48.589507+00:00 active -> completed by agent-dev-20261126151713-76f632
