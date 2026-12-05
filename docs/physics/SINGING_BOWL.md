# The singing bowl's wall

**Status:** current (REQ-CHAT-20261130-011, Prompt 40 stage 3a, RES-VMF-020..024, ADR-000293).
Code: `src/core/coupling/SingingBowl.h`, on the layered solid (`src/core/mechanics/LayeredSolid.h`,
`../mechanics/LAYERED_SOLIDS.md`). Tests: `tests/core/test_singing_bowl.cpp`. Every number below
is printed by those tests.

A bowl of revolution with a closed bottom, at fidelity Level 1: the linear elasticity of the wall
in 20-node solid elements (`../architecture/MATTER_FABRICATOR_ARCHITECTURE.md` section 4.3). This
stage computes the wall only. The water in the bowl is stage 3b (REQ-CHAT-20261130-012,
`BOWL_WATER.md`), and the sound in air is not computed here.

## The bowl

| Input | Meaning |
|---|---|
| `rimRadius`, `height`, `baseRadius` | the inner surface: a flat base of `baseRadius`, joined smoothly to a quarter ellipse that rises `height` to the rim at `rimRadius` |
| `profile` | instead of the three above: the inner meridian `(r, z)` point by point, from the bottom's centre (r = 0) to the rim |
| `bottomThickness`, `rimThickness` | the wall's thickness, linear along the meridian; the wall is built outwards from the inner surface |
| `material`, `lossFactor` | isotropic elasticity and density; the wall's structural loss factor (assumed, and stated) |
| `support` | `free`, or `cushion`: `cushionStiffness` (N/m along the axis in all), `cushionRadius`, `cushionLateralRatio` |
| `elementsAlong`, `elementsAround`, `elementsThrough` | the mesh (default 24 x 64 x 2) |

The meridian starts on the axis, so the bottom is closed. The layered solid's surface of revolution
collapses the elements around the bottom's centre into wedges and merges their nodes, as it does at
a sphere's pole. The generated meridian has 41 points evenly spaced along it, and the mesh follows
it by arc length.

The bowl is refused, with the reason, when:
- the base is as wide as the rim;
- the bottom is open;
- the wall is thicker than a quarter of the rim radius;
- the loss factor is negative or above 0.1;
- the support is unknown;
- the cushion has no stiffness or reaches past the rim;
- there is no element through the wall (one is enough: see "Mesh and its uncertainty");
- the number of elements around is not a multiple of 8 (16 or more).

A bowl is written and read as `resonant.singing-bowl` version 1.

The reference bowl, `SingingBowl::reference()`, is illustrative and not a particular bowl:

| | |
|---|---|
| rim | 180 mm across, 75 mm deep, with a flat base 50 mm across |
| wall | 3.5 mm thick at the bottom, 4.5 mm at the rim |
| material | bell bronze, typical values: E 100 GPa, nu 0.34, rho 8600 kg/m^3 |
| loss factor | 0.001 |
| mass | 1.811 kg from the mesh (1.810 kg by Pappus's theorem on the wall's section) |
| mesh | 24 x 64 x 2: 3072 elements, 16 901 nodes |

## Modes and their classification

The modes come from the finite-element eigenproblem (`mechanics::solveModal`). Each mode is
classified by the motion of the rim's outer edge:
- **kind:** bending when the rim moves mostly radially, torsional when it moves around the axis,
  axial when it moves along the axis;
- **nodal diameters n:** the circumferential harmonic of the rim's motion with the most power;
- **nodal circles m** (bending modes): the sign changes of the wall's normal displacement along the
  meridian, at the angle of the rim's largest motion, from the rim to the centre.

A mode whose kinetic energy lies more than 90 % in the six rigid motions is a **body** mode: rigid
when the bowl is free, or rocking and bouncing when it rests on a cushion. Modes of the same kind
and n > 0 within 0.1 % of each other are reported as a degenerate pair. The **singing modes** are
the lowest (n, 0) bending mode of each n >= 2.

The free reference bowl, 24 modes:

| Mode | Frequency (Hz) | Ratio to (2, 0) |
|---|---|---|
| six body modes | 0 | |
| (2, 0), a pair | 346.0 | 1 |
| (3, 0), a pair | 915.8 | 2.647 |
| (4, 0), a pair | 1669.5 | 4.825 |
| (5, 0), a pair | 2575.0 | 7.442 |
| axial (0, 0): the base flexing, the rim moving along the axis | 2937.5 | |
| (6, 0), a pair | 3617.2 | 10.454 |
| (1, 1), a pair | 4351.3 | |
| (7, 0), a pair | 4790.9 | 13.846 |
| (1, 2), a pair | 5313.4 | |
| (0, 2) | 5376.1 | |

## Mesh and its uncertainty

20-node elements on a curved wall are too stiff in bending when their edges along the curve are
long against the wall: the stiffening is governed by `beta = L^2 / (R t)` - an edge's length
squared over its radius of curvature and the wall's thickness - and grows as about `3 beta^2` per
cent (REQ-CHAT-20261130-022, RES-MECH-025, `../mechanics/LAYERED_SOLIDS.md`). Around the bowl
`beta` is largest at the rim. The default mesh (24 x 64 x 2) has `beta` 0.21 at most and an
estimated stiffening of 0.10 %: a mesh half as fine again (32 x 96) lowers the singing frequencies
by 0.095 % (2, 0), 0.132 % (3, 0) and 0.173 % (4, 0). Coarser meshes against the default:

| Mesh | beta at most | estimated | (2, 0) | (3, 0) | (4, 0) |
|---|---|---|---|---|---|
| 16 x 32 x 2 | 0.82 | +1.6 % | +1.0 % | +1.5 % | +2.1 % |
| 12 x 32 x 2 | 0.83 | +1.6 % | +1.25 % | +1.73 % | +2.32 % |
| 12 x 32 x 1 | 0.83 | +1.6 % | +1.33 % | +1.85 % | +2.48 % |
| 8 x 16 x 2 | 3.30 | +26 % | +13.6 % | +19.8 % | +26.7 % |
| 8 x 16 x 1 | 3.30 | +26 % | +13.8 % | +20.0 % | +27.2 % |

Elements through the wall barely matter: three through change the default's frequencies by under
0.02 %, and one through is within 0.6 of a point of two even on the coarsest mesh, so one is
accepted. The modes' `curvedWall` (`beta`, its mean square, the estimate) and their assumptions
state the check; from an estimated 1 % the assumptions carry a warning with the edge, its place
and how many times as many elements around (or along) bring it below 1 %.

Each modal solve of the default mesh takes about a minute on one core.

## References

Each reference is computed independently of the solver, in the test.

| Case | Reference | Mesh | Agreement |
|---|---|---|---|
| a flat disk revolved from its centre (the closed bottom), clamped at its rim: radius 0.1 m, 2 mm, bronze | the clamped circular plate, lambda^2 from the roots of J_n(l) I_n'(l) - I_n(l) J_n'(l) = 0 by bisection on the standard library's Bessel functions: (0,1), (1,1) twice, (2,1) twice, (0,2) | 40 x 24 x 2 | +0.143 %, +0.039 %, +0.071 %, -0.115 % |
| a short ring of square section, 4 mm x 4 mm, radius 0.1 m, free | the thin ring's in-plane bending with E I: omega^2 = B n^2 (n^2 - 1)^2 / (m R^4 (n^2 + 1)) | 2 x 64 x 2 | +0.20 %, +0.15 %, +0.08 % (n = 2, 3, 4); the plate stiffness D would be 5.8 % off |
| a free open cylinder, radius 0.1 m, length 0.1 m, wall 2 mm | Love's inextensional shell modes, the same formula with the plate stiffness D = E t^3 / (12 (1 - nu^2)) | 6 x 64 x 2 | -0.25 %, -0.12 %, +0.06 % (n = 2, 3, 4); E I would be 6.1 to 6.4 % off |

The ring and the cylinder are the two limits of a wall of revolution. A ring's hoop stress is
uniaxial. A long cylinder's sections deform alike, in plane strain. The solid lands on the right one
in each case, and they differ by 1 / sqrt(1 - nu^2), which is 6.4 % for bronze.

At 32 elements around (ten wall thicknesses), the same cylinder is 11.7 %, 12.8 % and 14.4 % high.
This is the locking that REQ-CHAT-20261130-022 investigates.

## On a cushion

The cushion is a set of grounded springs under the outer face of the bottom, within the cushion's
radius:
- they act along the axis, and a stated fraction of their stiffness acts sideways;
- each node's share of the total stiffness is in proportion to its radius, which makes a uniform
  cushion;
- they have no mass and no damping.

The structural model carries such springs on Solid and Solid20 models, on the translations only. A
rotational stiffness on a solid's node, which has no rotation, is refused.

On a 12 x 32 bowl tuned so that it would bounce at 20 Hz (a cushion 30 mm in radius, a lateral ratio
of 0.3):
- the body modes are 3.04, 4.20 (twice), 13.26 (twice) and 19.99 Hz;
- the bounce matches sqrt(k / M);
- the (2, 0) mode stays at 350.32 Hz, as when free (+0.0001 %).

## The steady response to a force at the rim

A harmonic force of 1 N at one point of the rim's outer edge drives the bowl. It is radial and
inwards (a strike), or tangential (along the rim, as a rubbing stick drags it). The wall's loss
factor damps the response, and it is solved directly (sparse LU) or by modal superposition. The
response reports the rim's radial displacement at the drive point and at 45 and 90 degrees round. A
direct solution also reports the force's mean input power and the damping's dissipation
(`mechanics/HarmonicPower`).

On the free 12 x 32 bowl, whose (2, 0) mode is at 350.32 Hz:

| Frequency | Rim at the drive point | Input power | Modal (40 modes) against direct |
|---|---|---|---|
| 348.57 Hz (-0.5 %) | 5.17e-5 m | 5.63e-3 W | -0.074 % |
| 350.32 Hz | 5.17e-4 m | 0.569 W | 0.000 % |
| 352.07 Hz (+0.5 %) | 5.12e-5 m | 5.63e-3 W | +0.075 % |

- **Mode shape:** at the (2, 0) frequency the rim is still 45 degrees round from the drive point
  (under 5 % of the drive point's motion) and moves the opposite way 90 degrees round.
- **Power:** input and dissipation agree to 1e-6 at every frequency.
- **On the cushion:** the rim's response matches the free bowl's to four digits.

## Limits

- Linear elasticity of the wall alone. There is no air and no water, and no sound radiated or
  loading the wall.
- Striking and rubbing are a force of one frequency at one point. The contact of a striker and the
  stick-slip of a rubbing stick, which pumps the singing mode in a real bowl, are not modelled.
- Illustrative shape and typical material constants: the frequencies are those of this bowl, not of
  a particular one, and nothing here is compared with a measurement.
- The cushion is massless and undamped, and the wall's damping is one assumed loss factor.
- Simulated: every result carries the label "simulated", the fidelity level and the assumptions.
