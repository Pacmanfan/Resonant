# WORK-000040: Adaptive resonant systems: the nonlinear dynamics foundation

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-28-prompt-34-adaptive-resonant-sy-req-chat-20261128-123.md
**Requirements:** RES-ADS-001, RES-ADS-002, RES-ADS-003, RES-ADS-004, RES-ADS-005, RES-ADS-006
**Decision:** ADR-000244
**Evidence:** VER-000043
**Test-Suites:** core, gui, cmake, audits
**Test-Run:** 20261128T235923-3324862

## Scope

Prompt 34, "Adaptive Resonant Systems" (milestone 34). This request holds the
whole prompt; its parts are separate requests (REQ-CHAT-20261128-124..132).
This work item delivers the prompt's sections 1 to 3 (mission, audit,
nonlinear dynamics framework, Duffing reference model), 13 (numerical methods
and diagnostics) and the service of section 16. The other sections are
delivered by the parts, as mapped in
`docs/architecture/ADAPTIVE_SYSTEMS_ARCHITECTURE.md` section 4:
4 by -124; 5 by -125; 7 by -126; 8, 9 and 18 by -127; 6 and 11 by -128;
10 and 17 by -129; 12 by -130; 14 and 15 by -131; 19 to 24 by -132.

## Implementation

- **The audit** (`docs/architecture/ADAPTIVE_SYSTEMS_ARCHITECTURE.md`): read
  from the sources and their tests. Eight time integrators, each tied to its
  model and none with error control; constitutive nonlinear models for
  materials only; no state space, controller, estimator or tracker; sweeps,
  sensitivity and uncertainty in the optimization framework and the
  laboratory; the piezoelectric cantilever harvester as a steady harmonic
  model. No "REH-1" exists outside the requests of Prompt 33. The capability
  matrix names what is reused, extended, added and deferred.
- **`src/core/dynamics`** (new, no physics).
  - `SystemModel.{h,cpp}`: the state model dx/dt = f(x, u, p, t),
    y = g(x, u, p, t) with variables that carry a unit and a role; validation.
  - `Integrators.{h,cpp}`: Runge-Kutta 4 and Dormand-Prince 5(4), the
    diagnostics, a stiffness estimate from the last two stages, the
    step-convergence study.
  - `Excitation.{h,cpp}`: a carrier with piecewise-linear frequency and
    amplitude schedules and a continuous phase, tones, a seeded band of
    random-phase lines.
- **`src/core/oscillators/NonlinearNetwork.{h,cpp}`** (new): seven nonlinear
  components in a closed catalog, networks with elements, time integration
  with the ledger by mechanism and by element, the harmonic steady state with
  its convergence test, the network as a state model, the Duffing and
  pendulum networks.
- **`src/core/coupling/AdaptiveStudies.{h,cpp}`** (new): study kinds, JSON
  models, solver and excitation, the `nonlinear-transient` kind, the catalog.
- **`src/core/services/AdaptiveServices.cpp`**, `Services.h`,
  `ProjectServices.cpp`: `AdaptiveSystemsService` (describe, run).
- **`proto/resonant/v1/adaptive/adaptive_service.proto`**,
  `src/automation_api/Handlers.cpp`, `python/resonant_api/mcp.py`: the
  contract, its handlers and two MCP tools.
- **`tools/check_layering.py`**: `dynamics` and `control` include no physics
  domain, no coupling, no experiment framework.
- **`demos/scenarios/resonant-pendulum.json`**: the pendulum stage is
  available (the element exists).

## Tests

- `Dynamics.*` (5): state models, the fourth order of Runge-Kutta, the
  adaptive pair against a closed form, the convergence study, stiff and
  singular systems reported.
- `NonlinearNetwork.*` (11): the catalog; each law against its energy; the
  linear network recovered; the ledger by element; refusals; the Duffing
  period against the elliptic integral, hardening and softening; the
  pendulum period; the linear closed form; the harmonic-balance branches;
  escape from a softening well; the state model.
- `AdaptiveStudies.*` (6), `AdaptiveServices.*` (1); `python/tests/test_adaptive_api.py` (4).
- `ReferenceResults.*`: the registry gains the catalog `adaptive`.
- `DemoScenarios.*`: the pendulum scenario with its stage available.

## Regression impact and documentation

- **Regression impact.** New modules and a new service; `oscillators::integrate`
  for linear networks and the closed-form Duffing functions are unchanged.
  The contract gains one service (two methods).
- **Limitations, stated in `IMPLEMENTATION_STATUS.md`.** Explicit integrators
  only; lumped coordinates only; no hysteretic element with internal state;
  studies run synchronously and are not stored in the project; no panel
  before REQ-CHAT-20261128-131. `docs/demos/DEMO_SCENARIOS.md` still lists
  the pendulum element as needed: the file is held by REQ-CHAT-20261128-057,
  whose owner was asked to update the row.
- **Documentation.** ADR-000244; `docs/requirements/adaptive_systems.md`
  (new, RES-ADS-001..006); `docs/architecture/ADAPTIVE_SYSTEMS_ARCHITECTURE.md`
  and `docs/physics/NONLINEAR_DYNAMICS.md` (new); `resonance.md` RES-RSN-010;
  `docs/verification/REFERENCE_RESULTS.md`; `docs/reference/PROTOBUF_API.md`;
  `docs/demos/DEMONSTRATION_READINESS.md`; `IMPLEMENTATION_STATUS.md`;
  `docs/README.md`, `docs/architecture/README.md`, `requirements.txt`,
  `decisions.txt`, `DECISIONS.md`.

## Traceability

REQ-CHAT-20261128-123 -> RES-ADS-001, RES-ADS-002, RES-ADS-003, RES-ADS-004, RES-ADS-005, RES-ADS-006 -> WORK-000040 -> evidence (pending)

## Transitions

- 2026-11-29T02:33:38.494100+00:00 created in active by agent-dev-20261128212947-2eb3fe
- 2026-11-29T05:22:01.120345+00:00 active -> completed by agent-dev-20261128212947-2eb3fe
