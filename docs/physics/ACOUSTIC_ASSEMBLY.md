# Acoustic assembly and the VMA-1 reference study

**Status:** current (REQ-CHAT-20261130-015, Prompt 40 stage 5, RES-VMF-040..044, ADR-000293).
Code: `src/core/coupling/AcousticAssembly.h`, built on the trapping fields and particle dynamics of
`PARTICLE_DYNAMICS.md` (`coupling/TrappingField`, `coupling/ParticleDynamics`). Tests:
`tests/core/test_acoustic_assembly.cpp`. Every number below is printed by those tests.

Particles are **assembled through the physical model, never placed**. A field program is computed, the
particles are integrated through it under the radiation force, drag, their weight and contact, and every
metric is measured from the trajectories. This is the Level 2 reduced-order model of stage 4b; its limits
apply (section 7).

## 1. Targets (RES-VMF-040)

A target is a set of positions with one tolerance (`AssemblyTarget`):

| Kind | Generator | Positions |
|---|---|---|
| line | `lineTarget(from, to, count)` | evenly spaced from one end to the other |
| ring | `ringTarget(centre, radius, normal, count)` | evenly spaced on a circle in the plane of the normal |
| square lattice | `squareLatticeTarget(centre, spacing, columns, rows, normal)` | a planar grid centred on the point |
| grid | `gridTarget(centre, spacing, nx, ny, nz)` | a three-dimensional grid |
| object | `objectTarget(name, positions)` | any positions (a user-defined object) |

`transformedTarget` turns a target about its centroid, scales it and shifts it. A target is written
and read as `resonant.assembly-target` version 1.

Refused:
- a target without positions or without a positive tolerance;
- two positions closer than a particle's diameter.

Checks: a ring lies on its circle, in its plane, and a six-position ring is a hexagon whose side is its
radius. A grid is centred where asked. A rigid turn keeps every distance and a scale multiplies them.

## 2. The field program (RES-VMF-041)

The program is the one phased arrays use as holographic acoustic tweezers: one trap per particle,
moved by reprogramming the array.

1. **Start and capture.** A trap is formed at each particle's starting position. A drawn
   start (a stated seed, particles a stated distance apart) is redrawn, up to a stated number of times,
   until every capture trap forms within an eighth of a wavelength of its particle, inside the trap's
   basin (about a quarter wavelength wide). This gives a disordered start the field can capture; the
   number of draws is reported.
2. **Assignment.** Each particle is given the target of least total squared travel. This is the
   Hungarian method (Kuhn-Munkres with potentials). It is checked against every permutation for six
   particles and six or seven targets.
3. **Move.** The traps move along straight lines to the targets.
4. **Hold.**
5. **Reconfigure** (optional). The traps move to a second arrangement with the same number of
   positions, assigned from the targets reached, then hold.
6. **Ramp down, then off.** The amplitude falls to zero and the run continues with the field off
   (section 5).

**The drive at every update.** Several traps share one phase-only drive. Superposing a node trap per
particle lets the neighbours displace each trap, or remove it. Moving the programmed points to
compensate does not converge: in exploratory runs during development (not tests), eight traps in
disorder stayed 0.7 to 1.4 mm from their points and the error oscillated between 1 and 2.4 mm. So the
drive is **designed** from the radiation force for the traps' positions at each update (`designDrive`,
holographic acoustic elements: Marzo et al., Nature Communications 6, 8661, 2015). The element phases
minimise

  J = sum_t [ |F(x_t) + W|^2 / (k_ref d_eq)^2 + sum_m exp(-lambda_m(x_t) / k_ref) ]

- F = -grad U is Gor'kov's force, from the radiation model's own coefficients, and W the buoyant weight.
- lambda_m are the eigenvalues of the trap's stiffness matrix: central differences of the exact force
  over a hundredth of a wavelength, symmetrised.
- k_ref is the starting drive's mean stiffness and d_eq = 0.02 mm.

So every trap sits at equilibrium, with gravity, and is stable in every direction. The amplitudes stay
at the arrays'. The gradient over the phases is analytic. Limited-memory BFGS (memory 8, Armijo
backtracking) starts from the balanced superposition at the first update and from the update before
afterwards, so the drive stays continuous.

The check: eight traps in disorder between the opposed 16 x 16 arrays of VMA-1 (section 6), at least
three quarters of a wavelength apart.

| Drive | The traps found near the points |
|---|---|
| balanced superposition of node traps | a trap missing: the worst is further than a bead's radius from its point |
| designed | every trap within 0.0002 mm of its point; equilibrium offset at most 0.0002 mm; weakest stiffness eigenvalue 4.9e-3 N/m |

The objective fell from 2.1e4 to 6.6 in 1000 iterations (2.4 s with the trap search). The design's force
agrees with the radiation model's to 1e-14 (relative).

The traps of the drives at the start, the targets and the reconfigured targets are found
(`findTrapsNear`), and their distances are reported in the run's `placement`.

**Balanced traps.** Equal phases can cancel: between opposed arrays a node trap already has a node half a
wavelength above it, so a second node trap programmed there arrives in antiphase at every element.
Iterative backpropagation (Marzo and Drinkwater, PNAS 116, 84, 2019), with the traps' signatures, sets
each trap's phase to that of its signature-corrected focus sum over the drive and its weight to equalise
those sums.

The check: two node traps on the axis of opposed 6 x 6 arrays, half a wavelength apart.

| | Each trap's share of the drive | Axial pressure minimum near each point |
|---|---|---|
| equal phases | 0.331 | 60 % of the peak, 1.08 mm from the centre: no node |
| balanced | 0.930 (phases pi apart, to 1e-4) | 5.6 % of the peak, at 2.69 mm: a node |

The balanced nodes lie 0.55 mm beyond the programmed points (2.15 mm). On arrays this wide, with
elements up to 46 degrees off the axis, the oblique waves' axial wavenumber k cos(theta) is below k. So
the nodes are further apart than half a wavelength: 5.39 mm, an effective cos(theta) of 0.80. A
superposed trap is therefore not where it is programmed; the designed drive (above) puts it there.

## 3. Metrics measured from the trajectories (RES-VMF-042)

| Metric | How it is measured |
|---|---|
| particles and size distribution | count, mean, spread, smallest and largest radius |
| target-position error | each particle's distance from its target at the end of the hold; mean and largest; placed = within the tolerance |
| assembly time and order | a particle arrives when it enters its tolerance for good (until the end of the hold); the order of arrival; the time of the last |
| collisions | particle-particle and particle-wall contacts begun |
| trapping stability | the traps of the holding field found at the targets: the weakest stiffness, the smallest holding ratio and depth |
| particle loss | particles that leave the region before the end of the last hold |
| field intensity | the largest pressure amplitude and acoustic energy density at the targets |
| radiation force | the largest on any particle while the field is on |
| control energy | the acoustic power the sources radiate over the program, mutual radiation included |
| dissipation | drag and contact, from the energy ledger |
| geometric deviation | the root-mean-square distance after the best rigid alignment (Kabsch) |
| reconfiguration | placed, the largest error and the deviation of the second arrangement |
| stability after removal | section 5 |

**Radiated power.** Point sources of strength A_i (P = A exp(-j k r) / r) radiate

  W = (2 pi / (rho c)) sum_i sum_j Re(A_i A_j*) sinc(k d_ij),

which includes their mutual radiation. A rigid wall halves it, since sources and images radiate into
the half space. The check: four sources of arbitrary strength; the formula against the intensity
integrated over a sphere of 20 m radius differs by 1.4e-8 (relative). One source gives 2 pi A^2 / (rho c)
exactly. This is the acoustic power, not the electrical input: transducer losses are not modelled.

**Rigid alignment.** A cube is moved rigidly and given noise of 1e-5 m per coordinate (1.58e-5 m RMS
displacement). The aligned deviation is 1.41e-5 m. The best rigid motion does at least as well as the true one, and cannot remove the noise. A
turned copy without noise gives zero, and its angle is recovered to 1e-12.

## 4. One bead carried and released

The air levitator of `PARTICLE_DYNAMICS.md` (1.5 Pa per element) carries one 1 mm expanded polystyrene
bead from (2, 1, -1) mm to (-1, 0, 1) mm, holds it and switches the field off at once:

| | |
|---|---|
| verdict | assembled: within 0.5 mm of its target after 261 ms |
| target-position error at the end of the hold | 0.014 mm |
| the holding field's trap at the target | stiffness 1.17e-3 N/m (lateral), holding ratio 63 |
| field at the target | 64 Pa (near a node), energy density 8.9 J/m^3 |
| largest radiation force | 2.3e-7 N |
| control energy | 0.94 J over the 0.42 s the field is on (peak radiated power 2.3 W, 72 elements) |
| dissipation (drag) | 1.5e-10 J |
| after the field is off | leaves its tolerance after 11.5 ms: temporary (held by the field) |

## 5. Assembled is not stable: the field removed (RES-VMF-043)

The stability after removal is **calculated**. The run continues with the field off and reports the
time at which the arrangement leaves its tolerance: a fall in air, sedimentation in a liquid. An
arrangement held by the field is labelled temporary. The decay is computed by `coupling/FieldRemoval`
(stage 6, `FABRICATION_RECORD.md` section 3), with each particle's time, the one-dimensional reference
and the shape's deviation. Each run is also written as a fabrication record (`fabricationRecord`).

The check: the bead of section 4 leaves its tolerance 11.5 ms after the field is switched off. The
one-dimensional fall from the same height and speed, with the same drag law and added mass, gives
11.08 ms. The frames are 0.5 ms apart.

## 6. VMA-1 — Vibrational Matter Assembly (RES-VMF-044)

**The object.** The request recommends a small open lattice. VMA-1 uses the eight corners of a cube:

| | |
|---|---|
| beads | expanded polystyrene, 1 mm diameter, 0.5 mm tolerance (a bead's radius) |
| arrays | two opposed arrays of 16 x 16 omnidirectional 40 kHz elements, 10.5 mm pitch, 60 mm apart, 3 Pa at 1 m per element |
| cube | side one wavelength (8.6 mm), centred between the arrays |
| reconfiguration | an eighth of a turn about the vertical |
| start | random positions in an 18 x 18 mm cloud between the cube's node planes, at least three quarters of a wavelength apart (seed 1): closer traps merge |
| program | capture 20 ms, move 300 ms, hold 100 ms, reconfigure 200 ms, hold 100 ms, ramp down 20 ms, field off 50 ms; the drive designed at every 1 ms update |

The side is a wavelength so that the top and bottom corners lie on node planes of one column: a
node trap's column has nodes every half wavelength. The arrays are large because, in exploratory runs, superposed
traps on 6 x 6 arrays formed 0.8 to 1.4 mm from the corners, beyond a bead's radius. The 16 x 16 arrays
are about the size used for holographic acoustic tweezers.

**The attempts.** If the cube cannot be assembled, the count is reduced: a regular tetrahedron of
alternate corners (four), a pair of opposite corners, one bead. Every attempt is run and reported with
its verdict. The first that assembles ends the study, and a failed attempt is never reported as
assembled.

**The result: the full cube is assembled** at the first attempt, with no reduction.

| | |
|---|---|
| start | the first draw is captured: every capture trap within 0.0003 mm of its bead |
| designs | 501 drives, the largest equilibrium offset 0.0032 mm |
| movement | largest speed 0.056 m/s; no collision, no bead lost |
| assembly | all eight within 0.5 mm of their corners after 290 ms (the first after 150 ms); order of the corners reached: 7, 4, 0, 6, 1, 2, 3, 5 |
| target-position error | mean 0.0041 mm, largest 0.0066 mm; deviation after rigid alignment 0.0040 mm |
| trapping at the corners | eight traps found; weakest stiffness 9.5e-3 N/m, smallest holding ratio 110, smallest depth 4.7e-9 J |
| field at the corners | largest pressure amplitude 1874 Pa, energy density 67 J/m^3; largest radiation force 1.1e-6 N |
| control energy | 60 J over the program (peak radiated power 86 W from 512 elements) |
| dissipation | 5.7e-9 J (drag) |
| reconfiguration | all eight within 0.5 mm of the turned cube's corners, largest error 0.0079 mm, deviation 0.0056 mm |
| after the field is off | the cube leaves its tolerance at the first frame after the field is switched off (frames 5 ms apart; the one-dimensional reference 4.44 ms): a fall in air |

**The ten steps** of the request are reported from the run in the study's JSON (`steps`):

| Step | Content |
|---|---|
| 1. initial disordered distribution | the starting positions and the seed |
| 2. acoustic field generation | the drive designed for the traps at the beads, and the arrays |
| 3. stable trapping locations | the traps of the first field near each particle: position, stiffness, holding ratio, depth |
| 4. movement toward the targets | the duration and the largest speed |
| 5. progressive assembly | the arrival times and the order |
| 6. reconfiguration | the second arrangement: placed and the largest error |
| 7. final geometry | the deviation after the best rigid alignment |
| 8. removal of the field | the ramp and the time computed with the field off |
| 9. stability assessment | when the arrangement leaves its tolerance, and the label |
| 10. consolidation | **not performed**: no consolidation mechanism has a validated model (research-only in the frame of Prompt 41) |

**The answer.** The beads form a cube held by the field: a visually assembled pattern. It is **not a
stable material structure**. It falls apart within 5 ms of the field's removal.

## 7. Limits

- **Stage 4b model.** Point-source elements without piston directivity; a free field; the carrier at
  rest (no acoustic streaming, no hydrodynamic interaction between particles); no secondary radiation
  forces between particles; frictionless contact.
- **Drives.** Phase-only, at the arrays' amplitudes, designed for the traps' intended positions at each
  update. The arrays' amplitudes, the frequency and the assembly itself as an objective are designed
  by the optimization adapter of stage 7 (`TRAPPING_INVERSE_DESIGN.md`).
- **Control energy.** The radiated acoustic power, not the electrical input.
- **Consolidation.** None: no model of fusing, bonding or sintering beads is validated.
- **No measurement.** No measured assembly is compared; the study is a computation.
- **Example document.** `examples/fabricator/vma-1.resonant` holds VMA-1's cube attempt as a Matter
  Fabricator Studio experiment (stage 8, REQ-CHAT-20261130-018, `MATTER_FABRICATOR_STUDIO.md`); its
  settings are `vma1CubeSettings`, the study's, checked by `MatterFabricator.TheVma1ExampleIsTheReferenceStudysCube`.
  The study with its fallbacks (tetrahedron, pair, one) is run by `runVma1Study` and its test.
