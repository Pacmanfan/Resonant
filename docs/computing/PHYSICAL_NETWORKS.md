# Physical Networks and Their Backends

**Status:** current (REQ-CHAT-20261128-145, RES-PHC-013..016, ADR-000259). Prompt 36, sections 4 and 5.
Code: `src/core/coupling/ComputingBackends.h`, `src/core/oscillators/TransferMatrix.h`.
Requirements: `docs/requirements/physical_computing.md`.

A physical computational network is a set of physical components (nodes) joined by physical
elements (couplings), with input channels where it is driven and output channels where it is
read. The network is description; a **backend** turns a configuration of it into a model of a
solver the application already has. No backend is a new physics engine.

## The backends

| Backend | Nodes | Couplings | In | Out | Solver | Class |
|---|---|---|---|---|---|---|
| `mechanical.lumped-network` | mass-resonator (mass, spring and damper to ground), mass | spring, damper (between nodes or to ground) | force | displacement, velocity | `oscillators::transferMatrix`, `harmonicBalance`, `integrate`, `naturalModes` | reduced-order |
| `acoustic.helmholtz-network` | Helmholtz resonator (open or closed), cavity | acoustic neck (between cavities or to the outside) | driving pressure at an open mouth | cavity pressure | the same, on the acoustic network below | reduced-order |
| `acoustic.free-field` | source point, field point | free-field path | volume velocity | pressure | `acoustics::propagationMatrix` (free-field model) | analytical (reduced-order) |
| `acoustic.fdtd` | source point, field point | free-field path | volume velocity | pressure | `fdtd::run` on a 3D grid around the nodes | simulated |

An abstract coupling is accepted in a network and never built into a model: a graph edge does
not make a wave path. Conversely, a free field carries every source to every point; when the
graph declares no path for a pair that the physics connects, the model says so and includes it.

### The transfer matrix

    (K - w^2 M + j w C(w)) Q = B U,    Y_r = (j w)^{d_r} (Cy Q)_r,    H(w) = Y / U

B gives the generalized force of each input per unit, Cy the output each coordinate's
displacement makes, d_r the derivative order of output r. One factorization per frequency serves
every input. The damping may depend on the frequency; an undamped resonance (a singular D) is
refused. `harmonicBalance` returns the response to one input vector with the supplied power, the
power dissipated by each mechanism and the time-averaged stored energies. A resonance makes the
response large, never the energy: the supplied power is always the dissipated power.

### Networks of Helmholtz resonators

The acoustic network generalizes `manipulators::coupledHelmholtz` (two resonators) to any number:

- **Coordinates** are the volumes moved through the necks: a resonator's own neck (into its
  cavity, from the outside) and each connecting neck (from one cavity to another, or from a
  cavity to the outside).
- **Stiffness** sum_n (rho c^2 / V_n) a_n a_n^T over the cavities, a_n the net inflow of cavity n
  per coordinate.
- **Inertances** rho L_eff / S; L_eff adds the outer end correction (8a/3pi flanged) and Ingard's
  inner correction 8a/3pi (1 - 1.25 a / R) to an own neck, and the inner correction at both ends to
  a connecting neck (R the cavity's radius; a cavity given only by its volume counts as a large wall).
- **Resistances**: radiation rho c k^2 / 2 pi at each open mouth, and the viscous boundary layer
  (2 L_eff / pi a^3) sqrt(w rho mu / 2) in every neck, evaluated at each frequency of a transfer
  function; in a time-domain run they are frozen at a reference frequency (the lowest natural
  frequency by default), and the run says so.
- **Input**: a driving pressure at an open mouth (the blocked pressure, twice an incident wave's at
  a baffled mouth). **Outputs**: cavity pressures.

The model holds while the necks and cavities are small against the wavelength (ka, kL << 1);
beyond about half a radian across a cavity it warns. It omits higher cavity modes, mutual radiation
between mouths, thermal losses and nonlinear (jet) losses.

### Free field and full wave

The free-field backend superposes monopoles: a volume velocity Q gives p = j w rho Q e^{-jkr} / (4 pi r).
The FDTD backend puts the same sources and points on a uniform 3D grid with absorbing layers on
every face, drives each source with the volume acceleration j w Q (a continuous carrier with its
switch-on ramp), runs past the ramp and the farthest path, and reads the harmonic amplitude over
eight periods at the points. Sources and points move to their nearest cell centres (the run says
by how much; a fixed cell size can put them exactly on centres). At 17 cells per wavelength the two
agree within 5 % in magnitude and 0.1 rad in phase
(`ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition`): the FDTD is the
independent check of the analytical superposition, and the place where scattering objects can be
added later.

## Interference

The output of a coherent combination is the response to all inputs together. Its intensity is
that of the combined field, |sum p_i|^2, never the sum of the parts' intensities; both are reported,
with the interference term between them, and the combined run is checked against the sum of the
single-input runs.

## Limitations

- Lumped models: no distributed modes, no nonlinearity (Prompt 36 section 8 adds nonlinear
  networks with REQ-CHAT-20261128-148).
- The FDTD backend models free-field devices only: no objects, no boundaries other than absorbing.
- No frequency-domain finite-element acoustics, no branched duct networks, no tunable inertance.
