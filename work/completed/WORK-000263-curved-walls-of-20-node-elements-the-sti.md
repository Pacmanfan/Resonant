# WORK-000263: Curved walls of 20-node elements: the stiffening measured and stated

**Status:** completed
**Type:** investigation
**Request:** requests/processing/2026-11-30-thin-walls-of-20-node-solid-el-req-chat-20261130-022.md
**Requirements:** RES-MECH-025
**Evidence:** VER-000269
**Test-Suites:** core
**Test-Run:** 20261205T103232-3998624

## Scope

The request: with one 20-node element through a curved wall, elements much longer than the wall is
thick make the structure too stiff without a warning (a free cylinder, R 0.1 m, 2 mm, 32 around:
+12 %; 64 around: -0.24 %). Investigate the limit (element length against thickness, one or two
elements through) across the layered-solid users (hand bell, electric bell resonator, bowl), state it
where results are shown, and warn in the layered solid and the structure study.

## Findings (the investigation)

- The request's cylinder reproduced: 32 around +11.68 % (n = 2), +12.89 % (n = 3); 64 around -0.23 %.
- **The limit is not L / t.** Varying R, t and the elements around independently (16 runs) shows the
  stiffening follows beta = L^2 / (R t) = 8 s / t (the membrane locking of curved quadratic elements):
  at L / t 10, beta 3.9 / 1.95 / 0.97 / 0.48 give +45 / +12 / +2.6 / +0.5 %; at beta about 1, L / t 5
  and 10 give the same. It grows as about 3 beta^2 % (n = 2; n = 4 a third more).
- **Elements through the wall do not help:** one, two and three through at 32 around give +11.68,
  +11.65, +11.64 %; on the bowl one and two through differ by under 0.6 of a point at 8 x 16 and 0.1 at
  12 x 32. The bowl's refusal of one element through ("one element through a thin wall locks") was
  wrong and is corrected (one accepted).
- **Elements along a straight generator do not matter** (3, 6, 12 along: +12.2, +11.7, +11.6 %).
- **A flat wall does not lock:** a clamped strip of four elements along is 1.13 % and 1.20 % above
  Euler-Bernoulli at 12.5 and 25 thicknesses per element - the discretization's error, not growing with
  L / t. The electric bell's resonator (flat) is unaffected.
- **Where beta varies**, the rise follows 3 % of the volume-weighted mean of each element's largest
  beta^2 (the worst edge alone overstates a bell): the bowl at 16 x 32 1.6 % estimated against 1.0 to
  2.1 % solved, at 12 x 32 1.6 % against 1.25 to 2.32 %, at 8 x 16 26 % against 13.6 to 26.7 %; the hand
  bell's first mesh (10 x 24 x 1) 3.3 % against 2.7 % (prime) and 3.6 % ((3, 0)); a hemisphere (R 0.1 m,
  3 mm, 32 x 8) 5.2 % against 4.2 to 5.8 %. The estimate lies between the rises of the lowest and the
  higher modes.
- The users' default meshes: the hand bell's reference (20 x 48 x 2, graded) beta 0.40, 0.17 %; the
  bowl's and the Studio's default (24 x 64 x 2) 0.21, 0.10 %; the electric bell's resonator flat, 0.
  The bowl water's reference (12 x 32) is 1.6 % estimated and is now warned. The request's hemisphere
  figure (2.4 % at 32 around) depends on its unstated radius and meridian mesh; the one measured here
  agrees with the check.
- The structure study (`mechanics/Study`) builds trilinear hexahedra only (its warning for them is
  unchanged); 20-node elements are built by the layered solid alone, so the check lives there and
  reaches every user, the project's layered-body analysis (`MatterAnalyses`) included.

## Implementation

- `src/core/mechanics/LayeredSolid.{h,cpp}`: `checkCurvedWall` (every element edge's bow from its three
  nodes, beta = 8 s / t with t the wall it bends with - its layer and those perfectly bonded to it -,
  the largest with its place and direction, the volume-weighted mean of beta^2, the estimate, the
  refinement that brings it below 1 %, a statement always and a warning from 1 %);
  `LayeredModalResult::curvedWall`; the static and modal results carry the warning.
- `src/core/coupling/HandBell.{h,cpp}`: the modes' `curvedWall`, stated in their assumptions (and the
  warning), in their JSON.
- `src/core/coupling/SingingBowl.{h,cpp}`: the L / t `elementAspect` (and its warning above 5) replaced
  by the check (`curvedWall` in the modes and their JSON, the statement and warning in the
  assumptions); one element through the wall accepted, the false reason removed.
- `src/core/mechanics/PiezoelectricSolid.cpp`: the warning in its results' assumptions (a curved
  piezoelectric body; the flat resonator says nothing).

## Tests

- `LayeredSolid.ACurvedWallOfLongElementsIsStatedTooStiff` (new): the free cylinder at 32 around is
  11.68 % above Love's modes, estimated 11.58 % and warned (around, 1.84 times as many); 64 around
  -0.23 %, not warned; two through +11.65 %, the same beta.
- `LayeredSolid.AFlatWallOfLongElementsDoesNotLock` (new): the strip at 2 and 1 mm, the same rise, beta
  0, no warning.
- `SingingBowl.TheSingingFrequenciesChangeLittleWithTheMesh`: 12 x 32 and 8 x 16 warned, their
  estimates between the (2, 0) and the (4, 0) rises (the elementAspect check replaced);
  `-TheBowlsModesAreClassifiedAndItsSingingModesComeInPairs`: the default mesh stated at 0.10 %, not
  warned, in the JSON; `-WhatCannotBeABowlIsRefusedAndABowlIsWrittenAndRead`: none through refused, one
  accepted.
- `HandBell.TheReferenceBellsModesAreClassifiedAndConverge`: the first mesh estimated 3.3 % and warned
  along the meridian; the reference mesh 0.17 %, not warned.
- Measurements: scratch probes in `tmp/` (the cylinder, the strip, the hemisphere, the bowl with one and
  two through), their numbers in `docs/mechanics/LAYERED_SOLIDS.md`.

## Regression impact and documentation

- Layered static and modal results on curved walls of long elements gain a warning; the bowl's JSON
  replaces `elementAspect` with `curvedWall`; the bowl accepts one element through. Tests and
  demonstrations on coarse meshes (the bell's unit-test mesh, the water's 12 x 32 bowl) now carry the
  warning in their assumptions.
- Documentation: `docs/mechanics/LAYERED_SOLIDS.md` (the section with every measurement, the users'
  meshes), `docs/physics/SINGING_BOWL.md` (its mesh and refusals), `docs/physics/BOWL_WATER.md` (the
  12 x 32 bowl), `docs/physics/ELECTRIC_BELL.md` (why the first bell mesh was high),
  `help/src/simulation/accuracy.md`, `docs/requirements/mechanics.md` (RES-MECH-025) and
  `requirements.txt`, `IMPLEMENTATION_STATUS.md`.

## Traceability

REQ-CHAT-20261130-022 -> RES-MECH-025 -> WORK-000263 -> evidence (pending)

## Transitions

- 2026-12-05T15:15:36.199630+00:00 created in active by agent-dev-20261204224355-fd84e4
- 2026-12-05T15:44:38.420344+00:00 active -> completed by agent-dev-20261204224355-fd84e4
