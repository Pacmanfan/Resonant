# Test Coverage

**Status:** the audit of REQ-CHAT-20261128-011 (Prompt 27, Part VIII.3), RES-REL-006, ADR-000240, 2026-11-28.

What the automated tests cover, by the areas the milestone names, and the checks added
across all of them:
- an independent reference for every solver;
- dimensional consistency;
- conservation.

The counts are of `TEST`/`TEST_F` cases in the sources when this audit was written:
- 853 core cases in `tests/core`;
- 145 GUI cases in `tests/app`, run in the real main window under a virtual display;
- 95 Python cases in `python/tests`.

The tiers and suites are in `scripts/test_manifest.json`; t2 runs before any work is completed.

## By area

| Area | Cases | Where | What the cases establish |
|---|---|---|---|
| Physics unit tests | about 270 | acoustics, FDTD, mechanics, electromagnetics, layered media, Helmholtz, horn, plasticity, damage, phase change, hysteresis, thermoelectric, conversion, piezoelectric solid, split ring, resonator duct, atomistic, layered solid | each solver against closed forms, benchmarks or a second method (`REFERENCE_RESULTS.md`) |
| Analytical benchmarks | about 50 | the examples' tests (acoustics, manipulators, resonance, metamaterials, functional structures), coupled validation, `test_reference_results.cpp` | every example's physics against its closed form, so the example files cannot go stale |
| Coupled-system integration | about 40 | coupled validation, multiphysics, state evolution, cavity heating, matter coupling, coupled accounting | the coupled engine against independent fixed points, quadrature and closed forms; ledgers per run |
| Material architecture | about 90 | `test_matter_*`, the Matter panel and editor | analyses against series, lamination, Lamé, Timoshenko and piezoelectric closed forms; fields; manufacturing; optimization; the 3D view; CAD export |
| Interface models | about 35 | layered solid, matter analyses | contact resistances in conduction (jumps q R), bonded and sliding interfaces, cohesive laws; unsupported models refused |
| Measurement ingestion | about 50 | experiments, laboratory import, experimental resonance, the Experiments panel | formats, units and conversions, metadata, sweeps, invalid files reported by row and column, raw data immutable |
| Calibration | 7 | laboratory calibration, parameter estimation, example h | known parameters recovered from labelled synthetic data; identifiability; validation only on other data; mismatched quantities refused |
| Optimization | about 70 | optimization, its domains and examples, matter optimization, the Optimization panel | algorithms on known optima, constraints, robust design, required constraints |
| Manufacturing constraints | 5 (and the optimization cases) | matter manufacturing | process windows, thickness, aspect ratio, tolerances and substrates as violations; required in design runs |
| GUI workflows | 145 | `tests/app` | every panel through its widgets in the real main window: import, compare, calibrate, design, view, export, demonstrations; the essential operations (`EssentialChecks.*`) |
| Service interfaces | about 60 | services, automation API and server, each domain's services | one dispatch path for every caller; permissions; sessions, streams and cancellation; errors |
| MCP tools | 10 Python cases, and in the package lane | `python/tests` (automation API, laboratory), `--check-essentials` | tools offered by permission level, schemas, refusals, dry runs; MCP's tools listed through the built-in server on clean machines |
| Serialization | about 30 | round trips per domain (project, experiments, functional structures, acoustics, matter fields, laboratory studies), save and reopen in the GUI, migrations | every extension survives save and reopen; migrations refuse unknown or newer versions |
| Reproducibility | about 20 | seeded generators, thread counts giving bit-identical fields, processing archives, demonstrations from a clean state, run manifests | the same inputs give the same results; a run records what it needs to be repeated |

## Checks added across the areas

- **An independent reference for every solver.** This is
  `ReferenceResults.EverySolverAnalysisModelAndCouplingHasAnIndependentReference`.
  - Its registry covers all 71 solvers, analyses, models and couplings the application
    offers, and is checked against the live catalogs: a new one without a reference
    fails the test.
  - The audit found seven without one and added their tests (`REFERENCE_RESULTS.md`).
  - One stated gap remains: an experimental coupling.
- **Dimensional consistency.** These checks are in `test_dimensional_consistency.cpp`.
  - `DimensionalConsistency.EveryDeclaredUnitParsesIntoSiDimensions` parses every unit
    the catalogs declare into SI dimensions, over 300 of them: measured quantities,
    the engine's quantity registry, laboratory parameters, matter metrics and
    functional metrics.
  - It found the split-ring analysis declaring its ring resistance in "Ohm", which no
    unit parser reads; this is now "ohm". Nepers and decibels are accepted as
    logarithmic ratios.
  - `DimensionalConsistency.ModelsThatStateTheirQuantityPredictInItsDimension` checks the
    unit and axis of each model that states its quantity.
- **Conservation.** `Conservation.EveryEnergyConverterClosesItsOwnBalance` checks:
  - the thermoelectric couple: the heats against the power, and non-negative entropy
    production;
  - the magnetostrictive harvester: base work equals load, coil and damping;
  - the photovoltaic cell: the light budget and the circuit's own check.

  The coupled engine's ledgers, the accounting module and the piezoelectric solid are
  checked in their own suites (`docs/physics/CONSERVATION_MONITORING.md`).

## Known gaps

- **Thermal conductivity as a function of temperature in the coupled engine** is
  experimental, with no independent reference.
- **Partial references** check only part of a model against an independent value:
  - the damaged cantilever: only the undamaged modes;
  - the Preisach model: only the uniform density;
  - the split-ring array: circuit formulas, no full-wave comparison.
- **Hardware.** Hardware outputs, real GPU drivers and native Wayland are not exercised:
  - the hardware cases belong to the live lane;
  - the containers use Mesa's software renderer.
- **Bayesian calibration** (sampling posteriors) does not exist, so it is not tested.
