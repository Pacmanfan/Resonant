# The network operator of a distributed physical system

Prompt 38, stage 2 (REQ-CHAT-20261128-174; requirements RES-DPS-008..013 in
`docs/requirements/distributed_physical_systems.md`; decision ADR-000283). Code:
`src/core/coupling/DistributedNetwork.{h,cpp}` and `src/core/coupling/DistributedFullWave.{h,cpp}`.
Tests: `tests/core/test_distributed_network.cpp`.

## What it computes

The relation between the nodes' actuators and their sensors,

    y(w) = H(w) x(w),

assembled from the models of the interfaces (port models) and of the couplings (coupling
models). No entry of H is typed in: every one follows from densities, sound speeds, distances,
duct lengths, resonator dimensions, masses and stiffnesses.

- **Inputs** x: actuators of quantity *volume-velocity* (m^3/s) at acoustic interfaces and
  *force* (N) at mechanical ones.
- **Outputs** y: sensors of quantity *pressure* (Pa) at acoustic interfaces, *displacement*,
  *velocity* or *acceleration* at mechanical ones, and any field points asked for (pressure).

Conventions as in `acoustics/Conventions.h`: time factor e^{+jwt}, peak amplitudes, outgoing
waves e^{-jkr}.

## The acoustic network

Every acoustic interface that a coupling joins, an actuator drives or a sensor reads is an
**aperture** i at the position of the interface. It is *radiating* (opens into the medium)
unless every coupling it has is a duct.

The unknowns are the pressure p_i at every aperture and the volume flow U_i that each
radiating aperture sends into the medium. The equations are:

    flow conservation at aperture i:   U_i + sum_ducts (Y_d p)_i + Y_dev,i p_i = Q_i
    radiation at radiating aperture i: p_i - sum_j Z_ij U_j = 0

Q_i is the sum of the actuators' inflows at the aperture.

**Free field.** For a pair a free-field coupling joins, the mutual radiation impedance is the
monopole Green's function of `acoustics::FreeFieldModel`:

    Z_ij = j w rho / (4 pi) e^{-alpha r} e^{-j k r} / r ,   r = |x_i - x_j|

A one-way coupling sets only the term of its receiving end. The self term is

    Z_ii = rho c k^2 / (4 pi) + j X_i

The real part is the radiation resistance of a compact source in free space. X_i is the end
reactance of an unflanged opening of the interface's area S, (rho c / S) 0.6133 k a with
a = sqrt(S / pi). This is the reactive part of the open termination of
`acoustics::DuctNetwork`, whose resistance (rho c / S)(ka)^2 / 4 is the same rho c k^2 / 4 pi.
X_i is zero for a Helmholtz port, whose own inertance holds its end corrections, and when no
area is stated.

**Ducts.** A duct of length L and area S between apertures a and b adds its exact plane-wave
admittance to the flow equations:

    [U_a; U_b] = 1 / (j Z sin kL) [cos kL, -1; -1, cos kL] [p_a; p_b],   Z = rho w / (k S)

The wavenumber k includes the wall losses (`acoustics::ductWavenumber`, Kirchhoff's wide-tube
value).

**Devices (port models).**

| Port model | Flow into the device | Source |
|---|---|---|
| `acoustic.rigid` | 0 (a compact rigid body's own scattering, of order (ka)^3, is neglected) | — |
| `acoustic.impedance` | p / (R + jX) | the stated resistance and reactance |
| `acoustic.helmholtz` | p / Z_H, with Z_H = R_visc + j (w M - 1 / (w C)) | `manipulators::helmholtzImpedance`: M = rho L_eff / S_neck (unflanged outer and inner end corrections), C = V / (rho c^2), the neck's viscous resistance; its radiation is the network's |

Because the pressures and flows of all apertures are solved together, every passive aperture
re-radiates the field that reaches it, and that re-radiated field reaches the others. This is
Foldy-Lax multiple scattering, for point scatterers, with the actuators as velocity sources.

**The field anywhere** is the sum of the radiating apertures' monopole fields,
p(x) = sum_r j w rho G(x, x_r) U_r / (4 pi). The couplings decide which apertures act on each
other; a field point sees every radiating aperture.

### Orders of interaction

The matrix of the linear system is split into its local part A0 and the mutual free-field
terms A1. Then:

- **independent responses (order 0):** x0 = A0^{-1} b, each node alone in the medium;
- **single scattering (order 1):** x1 = -A0^{-1} A1 x0;
- **multiple scattering:** the rest, x - x0 - x1.

The answer is always the full solution x. The orders are reported, for two reasons:

- the *paths*: the direct, singly scattered and multiply scattered parts of every output;
- *how wrong it would be to add independent responses*: the error
  ||y - y0|| / ||y|| is reported as `independentResponseError`, and the error after single
  scattering as `singleScatteringError`.

Velocity sources with rigid apertures do not scatter. For them, adding the independent fields
is exact, and the test says so.

### Energy

With peak amplitudes, each aperture has four powers:

| Power | Formula |
|---|---|
| injected by its actuators | 1/2 Re(p_i conj Q_i) |
| radiated into the medium | 1/2 Re(p_i conj U_i) |
| absorbed by its device | 1/2 Re(Y_dev) \|p_i\|^2 |
| lost in a duct | 1/2 Re(p_a conj U_a + p_b conj U_b), the net power into its two ends |

Flow conservation makes **injected = radiated + absorbed + duct loss** an identity of the
solution; the residual is reported. The **independent check** is the field itself: the
intensity |p|^2 / (2 rho c) integrated over a large sphere (Gauss-Legendre in cos theta,
uniform in phi, `farFieldPower`) equals the radiated power. This holds when:

- every pair of radiating apertures is coupled;
- every coupling is reciprocal;
- the medium has no attenuation.

The result says when these conditions hold (`farFieldComparable`).

The power a free-field coupling carries from `from` to `to` is the work the field of `from`
does on the flow of `to`, -1/2 Re(Z_to,from U_from conj U_to). For a duct it is the power
leaving the duct at its far end.

### What a result states about itself

- **Fidelity:** a reduced-order network model. Its limits:
  - compact monopole apertures;
  - a homogeneous medium at rest;
  - plane-wave ducts;
  - lumped devices;
  - no reflection from, or transmission through, structures between the nodes.
- **Warnings:**
  - apertures that are not compact (ka > 0.5);
  - apertures closer than twice their size;
  - ducts above their first cross mode;
  - couplings used outside their band;
  - one-way couplings (non-reciprocal; the balance is not guaranteed);
  - waypoints or intermediate nodes the free-field model does not follow;
  - apertures that nothing reaches.
- **Not computed:**
  - `acoustic.fdtd` couplings (full-wave run only);
  - couplings whose model is an *interface*;
  - actuators and sensors of quantities no stage-2 model handles.

## The mechanical network

Mechanical interfaces with a `mechanical.lumped` port model (mass, own stiffness and damping
to ground) are coordinates of an `oscillators::Network`. `mechanical.spring` and
`mechanical.damper` couplings join them. `oscillators::drivenResponse` gives the
displacements per unit force (the mechanical block of H), the supplied power and the power
each damper dissipates. A coupling carries 1/2 Re(F conj v) into its receiving end. A
damper's own loss is c w^2 |u_i - u_j|^2 / 2.

No transduction joins a node's acoustic and mechanical interfaces at this stage: the blocks
of H between the two domains are zero, and the result's assumptions say so.

## Network-level answers

| Question | Answer in the code |
|---|---|
| How much energy reaches each node? | per port: pressure, injected, radiated and absorbed power |
| Which nodes contribute to a field point or region? | per output: `byInput` (through the whole network) and `byPort` (each aperture's radiation) |
| How do phase differences matter? | `RegionAnalysis::inputPhase` (each input's contribution at the region's centre, relative to the total) |
| Which paths dominate? | per output: direct, single and multiple scattering |
| Where is energy dissipated? | per port and per duct; the far-field power |
| How does one node's state change the others? | `portInfluence`: every output with the port as it is and made rigid |
| How do nodes interfere? | `RegionAnalysis::interferenceGain`: coherent over incoherent mean square |
| Better field or energy moved elsewhere? | `powerGain` (the total radiated power over the sum of each input alone) and `concentration` = interference gain / power gain |

The answers are also available over frequency (`sweepNetwork`).

## The full-wave reference

`fullWaveCheck` runs the acoustic network as one spatial simulation (`fdtd::run`):

- **Grid:** 3-D, of the system's medium, around the apertures and the field points, with
  absorbing layers.
- **Sources:** the driven apertures are volume-velocity point sources, dQ/dt = w |Q|
  cos(wt + arg Q + pi/2), a continuous wave switched on with a ramp.
- **Resonators:** the Helmholtz ports are `fdtd::GridResonator`s with M = rho L_eff / S,
  R = R_visc and C = V / (rho c^2).
- **Comparison:** after the field settles, the harmonic pressure at the field points and the
  flow into each resonator are compared with the operator solved at the same cell centres.

**Known differences:**

- the grid adds its own cell reactance, about rho / (4 pi 0.62 dx), to each resonator's mass;
- numerical dispersion;
- the grid couples every pair of apertures.

**Measured agreement** (two sources and a resonator at 500 Hz, 14 cells per wavelength):

- field points within 1.5 % in magnitude and 0.01 rad in phase;
- the resonator's flow 11 % low, which is the cell reactance moving it further from its
  resonance.

**Refused:** ducts and lumped-impedance ports (no grid element represents them here) and grids
over the cell limit.

## References used by the tests

| Test | Reference |
|---|---|
| Two monopoles | W = W1 + W2 + 2 sqrt(W1 W2) sinc(kd) cos(dphi), W_i = rho c k^2 \|Q_i\|^2 / 8 pi |
| Matched monopole absorber | the unitary limit: absorption cross-section lambda^2 / 4 pi, scattering equal to absorption |
| Two identical scatterers, symmetric | q = p_inc / (Z_dev + Z_self + Z_12) |
| Helmholtz port at its lumped resonance | absorbed share R_v rho c / (R_v + R_rad)^2 of the incident intensity |
| Duct | `acoustics::solveNetwork` (Norton source, impedance termination) |
| Two masses | Cramer's rule on the 2 x 2 dynamic stiffness |
| In-phase pair at an equidistant point | interference gain 2, power gain 1 + sinc(kd) |
