# WORK-000255: The singing bowl's wall: a closed bowl of revolution, its modes, support and rim response

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-30-singing-bowl-wall-prompt-40-st-req-chat-20261130-011.md
**Requirements:** RES-VMF-020, RES-VMF-021, RES-VMF-022, RES-VMF-023, RES-VMF-024
**Decision:** ADR-000293
**Evidence:** VER-000260
**Test-Suites:** core
**Test-Run:** 20261205T042938-2765595 (t2, affected suites, PASS)

## Scope

Prompt 40 stage 3a (MATTER_FABRICATOR_ARCHITECTURE.md section 4.3, ADR-000293): a configurable bowl of
revolution with a closed bottom on the layered 20-node solid; its modes classified by nodal diameters and
circles; free or resting on a soft cushion; its steady response to a harmonic force at the rim. Validated
against independent references: the closed revolved bottom against the clamped circular plate, the thin-ring
and the shell-cylinder limits. The water (stage 3b, REQ-CHAT-20261130-012) and the general thin-wall locking
warning across the layered-solid users (REQ-CHAT-20261130-022) are out of scope; the bowl carries its own
element-aspect warning and a default mesh inside the limit.

## Implementation

- `src/core/coupling/SingingBowl.h/.cpp` (new): the bowl (validate, generated meridian, JSON
  `resonant.singing-bowl` v1, `reference()`, `elementAspect()`), `revolvedWallBody` (any wall of
  revolution with linear thickness), `classifyRevolvedModes` (kind, n, m, body share by mass-weighted
  projection on the six rigid motions, degenerate pairs), `singingBowlModes` (free or on a cushion,
  mass, bounce frequency, assumptions with the element-aspect warning above 5), `singingBowlResponse`
  (radial or tangential rim force, direct or modal, rim at 0/45/90 degrees, input and dissipated power).
- `src/core/mechanics/StructuralModel.h/.cpp`: discrete springs allowed on Solid and Solid20 models on the
  translations only (validation, assembly and internal forces loop over the node's dofs); a rotational
  stiffness on a solid is refused. Frame behaviour unchanged.

## Tests

- `tests/core/test_singing_bowl.cpp` (new, 8 tests): `TheClosedRevolvedBottomIsTheClampedCircularPlate`
  (Bessel roots by bisection, within 0.3 %), `AShortRingIsTheThinRingAndALongCylinderTheShell` (E I ring and
  D shell, each within 0.5 % and distinct from the other), `TheBowlsModesAreClassifiedAndItsSingingModesComeInPairs`
  (six rigid modes, (n, 0) pairs rising, (1, 1) circles, mass against Pappus), `TheSingingFrequenciesChangeLittleWithTheMesh`
  (24 x 64 against 32 x 96 within 0.3 %, the aspect warning), `OnASoftCushionTheBowlBouncesSlowlyAndSingsAsWhenFree`,
  `TheRimResponsePeaksAtTheSingingModeAndItsPowerBalances` (peak, (2, 0) shape, power balance, modal against direct,
  on the cushion), `ASolidModelsSpringsActOnItsTranslationsOnly`, `WhatCannotBeABowlIsRefusedAndABowlIsWrittenAndRead`.
- A mesh study (removed scratch test) set the default mesh: 16 x 32 was 1 to 4 % high on the singing modes;
  the cylinder at 32 around reproduced REQ-CHAT-20261130-022's 12 to 14 % locking.

## Regression impact and documentation

- The structural model's spring validation and assembly: frame models unchanged (the existing frame, spring,
  lumped-network and layered-solid tests pass: 70 tests); Plate, Membrane and PlateTriangle still refuse springs.
- Documentation: `docs/physics/SINGING_BOWL.md` (new), `docs/requirements/matter_fabricator.md` (RES-VMF-020..024),
  `docs/requirements/requirements.txt`, `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` (audit row 3, status),
  `IMPLEMENTATION_STATUS.md`, `docs/mechanics/STRUCTURAL_MECHANICS.md` (discrete springs), `docs/mechanics/LAYERED_SOLIDS.md`
  (a meridian on the axis closes the surface), `docs/README.md`.

## Traceability

REQ-CHAT-20261130-011 -> RES-VMF-020, RES-VMF-021, RES-VMF-022, RES-VMF-023, RES-VMF-024 -> WORK-000255 -> evidence (pending)

## Transitions

- 2026-12-05T09:25:11.395109+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T09:42:13.764133+00:00 active -> completed by agent-dev-20261204224355-fd84e4
