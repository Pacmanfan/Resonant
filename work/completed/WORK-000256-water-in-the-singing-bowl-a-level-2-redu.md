# WORK-000256: Water in the singing bowl: a Level 2 reduced model of the waves, added mass, damping and the onset of nonlinearity

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-30-water-in-the-singing-bowl-prom-req-chat-20261130-012.md
**Requirements:** RES-VMF-025, RES-VMF-026, RES-VMF-027, RES-VMF-028, RES-VMF-029
**Decision:** ADR-000293
**Evidence:** VER-000261
**Test-Suites:** core
**Test-Run:** 20261205T045019-2852292 (t2, affected suites, PASS)

## Scope

Prompt 40 stage 3b (MATTER_FABRICATOR_ARCHITECTURE.md section 4.3, ADR-000293): a Level 2 reduced-order
model of the water in the singing bowl driven by the computed wall (REQ-CHAT-20261130-011): linear
capillary-gravity waves with viscous damping, the added mass and frequency drop, the direct waves and the
water's share of the energy, and the model's own onset criteria (steepness, Faraday). The literature was
checked before use (Terwagne and Bush 2011 read in full; Lamb; Benjamin and Ursell; Havelock), each formula
verified by an independent computation. Droplets are Level 3 and stated not calculated.

## Implementation

- `src/core/coupling/BowlWater.h/.cpp` (new): `WaterProperties` (surface inextensible by default, clean as the
  lower bound); the dispersion relation, its inverse and group velocity; `viscousSurfaceWave` (the exact linear
  viscous dispersion relations of a deep free surface, clean and inextensible, complex Newton; overdamped
  refused); `pistonWaveFactor` (Havelock); `besselJ` of complex argument (Miller / Hankel);
  `solveWaterPotential` (axisymmetric harmonic-n potential flow in the water's section, bilinear fan mesh from
  the free surface's centre, zero potential on the surface and the axis, the added mass and the wall's
  potential and slip); `bowlWater` (the wall's computed harmonic motion per singing mode from the FE mode
  rings, the wet frequencies, French's relation for comparison, the direct waves in the idealized cylinder,
  their power and the wall flux, the Stokes boundary layer, the loss factors, the Faraday thresholds for both
  surfaces and Terwagne and Bush's measured fit, the onsets as rim amplitudes, the regime and the ledger at a
  drive, the assumptions; JSON `resonant.bowl-water` v1).

## Tests

- `tests/core/test_bowl_water.cpp` (new, 10 tests): the dispersion relation's closed-form limits (minimum
  phase speed), the viscous damping against Lamb's limits and the next term, the complex Bessel function, the
  added mass against the analytic cylinder flow and the 2-D limit, the wall slip against the analytic series,
  Havelock's piston, the damped Mathieu threshold by Floquet integration, the Faraday onset against Terwagne and
  Bush's measured fit, the water in the reference bowl (frequency drop, waves, ledger, onsets, labels), refusals.

## Regression impact and documentation

- New module only; no existing code changed. `docs/physics/BOWL_WATER.md` (new), `docs/requirements/matter_fabricator.md`
  (RES-VMF-025..029), `docs/requirements/requirements.txt`, `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md`
  (audit row 5, status), `IMPLEMENTATION_STATUS.md`, `docs/physics/SINGING_BOWL.md` (link), `docs/README.md`.

## Traceability

REQ-CHAT-20261130-012 -> RES-VMF-025, RES-VMF-026, RES-VMF-027, RES-VMF-028, RES-VMF-029 -> WORK-000256 -> evidence (pending)

## Transitions

- 2026-12-05T09:48:33.386879+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T10:03:28.531736+00:00 active -> completed by agent-dev-20261204224355-fd84e4
