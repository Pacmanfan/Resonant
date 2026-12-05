# Particles in acoustic fields: trapping fields, traps and dynamics

**Status:** current (REQ-CHAT-20261130-014, Prompt 40 stage 4b, RES-VMF-034..039, ADR-000293).
Code: `src/core/coupling/TrappingField.h` and `src/core/coupling/ParticleDynamics.h`, built on the
radiation force (`ACOUSTIC_RADIATION_FORCE.md`). Tests: `tests/core/test_particle_dynamics.cpp`. Every
number below is printed by those tests.

This is a **Level 2 reduced-order model**. Small spheres move under Gor'kov's radiation force of a
computed field, drag, their buoyant weight and contact. The model gives:
- the fields that phased arrays program;
- the traps in those fields;
- the particles' trajectories and the energy ledger that closes over them.

## 1. Trapping fields (RES-VMF-034)

**Sources.** A planar phased array is a grid of omnidirectional point sources at one frequency, each
with its own amplitude and phase. The radiation force needs the field's exact second derivatives,
which point sources give. A real transducer is a piston; this stated idealization puts its source at
its centre. The field is the free-field superposition of the elements, with the medium's absorption.

**A rigid wall.** A rigid wall adds each element's mirror image. This is exact for an infinite rigid
plane and a stated idealization of a finite reflector. An element behind the wall is refused.

The reference: one element 30 mm above the plane.
- the normal particle velocity on the plane vanishes (below 1e-12 of the tangential);
- directly below the element the pressure is exactly twice the free field's.

**Programs.** A trap is a point and a phase signature, with the outgoing wave exp(-j k r) / r:

| Signature | Element phase | Result |
|---|---|---|
| focus | k r | every wave arrives in phase |
| node | k r, plus pi for the elements on the positive side of a plane through the point | between opposed arrays, a pressure node |

- **Several traps:** the drives of the traps are summed, and each element keeps the phase of the sum at
  its full amplitude (phase-only superposition). Each trap has its own phase.
- **Balanced traps** (`balanceTraps`, REQ-CHAT-20261130-015). Equal phases can cancel. Between opposed
  arrays a node trap already has a node half a wavelength above it, so a second node trap programmed
  there arrives in antiphase at every element. Iterative backpropagation (Marzo and Drinkwater, PNAS
  116, 84, 2019) fixes this, with the signatures:
  - each trap's phase becomes that of its signature-corrected focus sum over the drive;
  - its weight equalises those sums.

  A symmetric arrangement can stay at equal phases, which is a fixed point of the iteration. So the
  iteration also starts from three deterministic phase spreads and keeps the start whose weakest trap
  is strongest. The figures and the check are in `ACOUSTIC_ASSEMBLY.md`.
- **A program:** a sequence of steps over which the traps move linearly (their phases the shorter way
  round) and the amplitude changes.
- **Designed drives** (`designDrive`, REQ-CHAT-20261130-015). Superposed traps displace one another, so
  the drive can instead be designed from the radiation force. The phases minimise the net force
  (Gor'kov's plus the buoyant weight) at every trap and maximise the eigenvalues of its stiffness. The
  figures are in `ACOUSTIC_ASSEMBLY.md`.
- **Updates:** the array updates at a stated rate (default 1 kHz), and the field is constant between
  updates.

The reference levitator, `airLevitatorSetup()`, is illustrative:

| | |
|---|---|
| arrays | two arrays of 6 x 6 elements at 10.5 mm pitch, facing each other 60 mm apart |
| frequency | 40 kHz, in air at 20 degrees C |
| drive | 1.5 Pa at 1 m per element: a low drive of a 10 mm transducer, stated and not measured |

Checks on the levitator:
- **Focus.** A focus programmed at (3, -2, 4) mm arrives in phase: |P| = 2827.8 Pa, the sum of the
  amplitudes over the distances, to 1e-12.
- **Node.** A node at the centre leaves 3e-13 Pa there.
- **Twin traps.** Two node traps programmed 8 mm apart by phase-only superposition are found 0.30 mm
  from their points (lambda / 29). The superposition pulls them towards each other.

## 2. Traps (RES-VMF-035)

The particle's total potential is U + U_g:
- U is Gor'kov's potential of the field;
- U_g = -W . x, where W = (m - rho_f V) g is the buoyant weight.

**Finding traps.** The traps are the local minima of U + U_g over a region. The region is a box, and
an axis of zero extent is not searched, so a region may have one, two or three dimensions. The minima
are found on a grid and refined by Newton's method with the Hessian. Minima on the region's edge, flat
directions and points that do not converge are left out and counted.

**What each trap reports:**

| Quantity | How it is computed |
|---|---|
| stiffness | the Hessian's eigenvalues and axes |
| natural frequencies | sqrt(k / (m + m_a)) / (2 pi), with m_a = rho_f V / 2 the added mass |
| damping ratios | from the Stokes drag |
| depth | the lowest barrier out of the trap's basin, either over a saddle inside the region or through its edge: a watershed on the grid, to the grid's resolution |
| holding force | the largest upward radiation force within half a wavelength below the trap, and its ratio to the weight |
| escape flow speed | the uniform carrier flow whose drag equals the largest restoring force along the weakest axis |
| thermal ratio | the depth over k_B T, and the thermal spread sqrt(k_B T / k) |

**Reference: the one-dimensional standing wave with gravity.** The field is p = P0 cos(k z) along the
vertical, P0 = 600 Pa at 40 kHz, and the particle is an expanded polystyrene bead 1 mm across:
- U + U_g = V E_ac (f1 cos^2 kz - 3/2 f2 sin^2 kz) + w z, so F = F0 sin(2 k z) - w;
- F0 = 4 pi a^3 Phi k E_ac = 5.658e-7 N against w = 1.222e-7 N;
- the traps sit below the nodes, where sin(2 k z) = w / F0 (to 1e-6), with stiffness -2 k F0 cos(2 k z)
  (to 1e-4): 8.09e-4 N/m, 39.10 Hz;
- the holding force is F0, a ratio of 4.63;
- the depth, the barrier to the trap below, is 5.2862e-10 J. Dense sampling of the closed form gives
  the same value to 2e-3.

This reference is registered as `coupling.trapping-field` (RES-REL-006).

**The air levitator** (node at the centre, a box of 4 mm around it):

| | Lateral | Axial |
|---|---|---|
| stiffness | 1.167e-3 N/m | 9.255e-3 N/m |
| natural frequency | 47.0 Hz | 132.2 Hz |
| damping ratio | 0.022 | 0.008 |

- **Sag:** the weight pulls the trap 13.2 µm down, matching w / k_z.
- **Holding:** the trap holds 63 times the bead's weight.
- **Depth:** 2.05e-9 J, a lower bound because the box limits the escape. That is 5e11 k_B T.
- **Escape flow:** a uniform air flow of 2.0 m/s would push the bead out.
- **A moved node:** programmed at (2, -1, 3) mm, the trap lies 13 µm from the point without gravity.

## 3. The force balance (RES-VMF-036)

  (m + m_a) dv/dt = F_rad + F_drag + (m - m_f) g + F_contact

| Term | Model |
|---|---|
| F_rad | -grad U of the field acting at the time (`ACOUSTIC_RADIATION_FORCE.md`) |
| F_drag | -6 pi mu a v (1 + 0.15 Re^0.687), Schiller and Naumann's correction, with Re = 2 rho_f \|v\| a / mu; within about 5 % of the standard drag curve, and refused above Re = 800 |
| added mass | m_a = rho_f V / 2 |
| weight | the buoyant weight (m - m_f) g |

The carrier is at rest. Acoustic streaming, the flows the particles make (hydrodynamic interaction)
and the history (Basset) force are neglected.

**Integration.** The integration is adaptive (Dormand-Prince 5(4), on scaled states). It runs in
sub-intervals, none longer than:
- the time a particle takes to move a twentieth of its radius;
- an eighth of the fastest trap period;
- an eighth of the Hertz time of any approaching or touching pair.

So nothing tunnels through a contact or teleports.

**Lost particles.** A particle that leaves the region, or enters a source's near-source limit, is
lost. It is reported with the reason and the time, and frozen where it was lost.

**The fields.** Each update of the field is checked by the radiation model over the region
(RES-VMF-032): a travelling-wave field, a source in the region, or an inexact field is refused.

**Reference: a trapped bead.** The bead is released 2 µm above its trap in the 600 Pa standing wave:
- it oscillates at 39.086 Hz, the damped frequency sqrt(k / m_eff - beta^2) of the trap's stiffness;
- it decays at 6.404 /s, against beta = 6 pi mu a / (2 m_eff) = 6.374 /s;
- the decay is 0.5 % faster because of the finite-Reynolds correction at Re up to 0.03.

## 4. The overdamped limit (RES-VMF-037)

**When it is used.** In the limit, v = F / (6 pi mu a f(Re)), solved for |v|. It is used only when the
particle's response time tau = (m + m_a) / (6 pi mu a) is at most 0.05 of the time over which the force
on it changes. That time is the drag over the field's stiffness (the larger of the Hessian's norm and
2 k |F|), the field's update interval, or the run's duration, whichever is shortest. The run states the
numbers. A run asked to be overdamped where the limit does not hold is refused; a bead in air is.

**Reference: Bruus's acoustophoresis** (Lab Chip 12 (2012) 1014). The particle is polystyrene, 10 µm
in radius, in water in a 2 MHz standing wave:
- **the regime:** tau = 3.4e-5 s, against 0.66 s and 0.026 s for the force at 100 and 500 kPa;
- **the closed form:** with Stokes drag, tan(k z) = tan(k z0) exp(2 k F0 t / (6 pi mu a));
- **at 100 kPa** (Re 0.002) the trajectory follows it within 1.5e-3 in k z;
- **at 500 kPa** (Re 0.05) it differs by 1.3e-2, the size of the drag correction;
- **the corrected drag:** against the time integral of dz / v(z) with the correction (Simpson's rule),
  the run agrees within 2e-12 at both amplitudes;
- **the inertial integration** of the same particle agrees within 5e-5 in k z, so the limit holds.

## 5. Contact (RES-VMF-038)

**The law.** Particles touch each other and rigid planes by Hertz's law, F = (4/3) E* sqrt(R*)
delta^(3/2), with Tsuji's dashpot alpha sqrt(m* k) delta^(1/4) d(delta)/dt.
- alpha is the root of the dimensionless collision x'' = -x^(3/2) - alpha x^(1/4) x' that restores the
  stated coefficient of restitution e. The restitution then holds at every impact speed.
- A pair's restitution is the smaller of the two materials'.
- The contact never pulls, has no friction and no rolling resistance.
- Each collision is counted, and its dissipation enters the ledger.

**The nominal contact materials** are stated and not measured:

| Material | E | nu | e |
|---|---|---|---|
| expanded polystyrene | 5 MPa | 0.1 | 0.5 |
| polystyrene | 3.6 GPa | 0.35 | 0.8 |
| fused silica | 73 GPa | 0.17 | 0.9 |
| acrylic wall | 3.2 GPa | 0.35 | 0.8 |

**References.** Two expanded polystyrene beads collide head-on, with no field, drag or gravity (an
almost empty carrier):

| e | Impact | Contact duration (Hertz) | Largest overlap (Hertz) | Separation speed / impact speed |
|---|---|---|---|---|
| 1 | 0.05 m/s | 40.153 µs (40.148 µs) | 0.68205 µm (0.68205 µm) | 1.0000 |
| 1 | 0.40 m/s | 26.492 µs (26.488 µs) | 3.5999 µm (3.5999 µm) | 1.0000 |
| 0.5 | 0.05 m/s | 44.4 µs | 0.517 µm | 0.5000 |
| 0.5 | 0.40 m/s | 29.3 µs | 2.73 µm | 0.5000 |

- The energy lost in each damped collision is (1 - e^2) m* v^2 / 2, to 1e-4.
- A bead dropped 5 mm onto an acrylic wall (e = 0.7) rebounds to 2.4492 mm, against e^2 h = 2.4500 mm.
- Hertz's collision is registered as the reference of `coupling.particle-dynamics` (RES-REL-006).

**Contact in the overdamped limit.** An explicit Hertz contact in a viscous liquid would need steps of
nanoseconds. Instead:
- the contacts are elastic and resolved implicitly over each short sub-interval: a backward Euler step
  of the contact forces, with fixed normals, by nonlinear Gauss-Seidel;
- a particle moved by a contact step is charged the drag of its net motion over the sub-interval.

Two polystyrene particles either side of a node in water meet there. They rest in contact with an
overlap of 6e-7 of the radius (Hertz's equilibrium under the radiation force), 0.25 µm below the node
(their weight). The ledger closes to 7e-5, the error of the splitting.

## 6. The energy ledger and the trajectories (RES-VMF-039)

**The ledger.** The radiation force is conservative while the field is constant. At each update the
particles' potential changes by the field's work on them, where they are. Every run closes:

  change of (kinetic + radiation potential + gravitational + Hertz elastic)
    = field work - drag dissipation - contact dissipation + residual

- The residual is reported, relative to the largest term (a change, the work, a dissipation or an
  energy).
- In the overdamped limit the kinetic energy is neglected and stated so.
- A lost particle keeps the energy it had when it was lost.

**Reference: the air levitator's node moved.** The node moves 4 mm up in 0.2 s and is held for 0.1 s,
with 200 updates at 1 kHz. Two beads ride in two traps half a wavelength apart:

| | |
|---|---|
| distance moved | 4.006 and 4.030 mm |
| field work | 1.433e-9 J |
| gravitational energy gained | 9.82e-10 J |
| radiation potential gained | 4.07e-10 J |
| drag | 4.31e-11 J |
| residual | 1.2e-8 of the largest term |

The other runs close to 1e-5 or better, except the overdamped contacts (7e-5).

**The trajectories.** `particleTrajectories` writes the run as a `ParticleDataset`:
- simulated grains with persistent identity;
- the speed and the radiation force's magnitude per frame, and the radius;
- the fidelity and the assumptions as metadata;
- lost particles stay where they were lost.

The run's summary is JSON `resonant.particle-run` v1, labelled "simulated". The trap search's is
`resonant.trap-search` v1.

**The two regimes:**

| Regime | Setup | Behaviour |
|---|---|---|
| air | 40 kHz opposed arrays, expanded polystyrene beads 1 mm across | inertial and weakly damped (damping ratios about 0.01 to 0.02); the trap holds the weight, which is computed and reported |
| liquid | water, megahertz standing waves, 10 to 100 µm polystyrene or silica particles | overdamped, the limit stated with its numbers |

## Limits

- **Sources and boundaries.** Point-source arrays (no piston directivity), the free field and an infinite
  rigid plane. A closed chamber's reverberant field (an FDTD cross-check) is not modelled here.
- **Small spheres only.** Gor'kov's potential, within its stated validity (`ACOUSTIC_RADIATION_FORCE.md`).
- **Particles do not interact acoustically.** They do not scatter onto each other: no secondary (Bjerknes)
  forces, and no change of the field by the particles.
- **The carrier is at rest.** There is no acoustic streaming, no hydrodynamic interaction between
  particles and no history force.
- **Contacts and noise.** Contacts are frictionless, without adhesion, rolling or tangential stiffness.
  There is no Brownian motion; the thermal ratio of a trap is reported instead.
- **Trap depth.** The depth is resolved to the grid's spacing, and in a box it is a lower bound when the
  basin reaches the box's edge.
- **Twin traps.** Phase-only superposition of several traps places them approximately (0.3 mm off for
  twin traps 8 mm apart). Optimized fields are stage 7.
- **Illustrative values.** The setups, amplitudes and materials are illustrative and stated. Nothing here
  is compared with a measurement.
