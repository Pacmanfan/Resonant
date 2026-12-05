# Field-Material Interactions: the scientific knowledge records

**Status:** current (REQ-CHAT-20261129-005, Prompt 41; RES-FPM-007, RES-FPM-008).
**Architecture:** `docs/architecture/FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md`.
**Literature:** `docs/materials/FIELD_PROGRAMMABLE_MATTER_LITERATURE.md` (the
reference ids `L-...` used below).

This page is the knowledge base of field-programmable matter engineering. It
records how each external field acts on matter: the mechanism, the governing
equations with their variables and units, the assumptions, the scale at which
they hold, how they fail, and what Resonant can and cannot compute for them
today. It is documentation. **None of these interactions is simulated by
Resonant unless the "In Resonant" line names the code that does it**; the status
vocabulary is the architecture's (implemented, partial, architecturally
represented, planned, research-only, not validated).

Equations are textbook or are taken from the cited references; where a
reference is cited, it was checked against the record it resolves to (see the
literature page). Numbers worked out on this page are calculated here, from the
equations shown, and say so.

## How to read a record

Every record has the same fields (RES-FPM-008):

| Field | Meaning |
|---|---|
| Mechanism | what physically happens, in one paragraph |
| Equations | governing equations; every symbol with its SI unit |
| Assumptions and scale | what the equations assume and where they hold |
| Materials | what a material must have for the mechanism to act at all |
| Families and coupling | the field family and the coupling to other fields |
| Numerical approaches | how it is computed (in general) |
| Validity limits and failure modes | when the model stops being right; how processes based on it fail |
| In Resonant | what exists, with its status |
| Gaps | what is missing (research or implementation) |
| References | ids in the literature page |

The operations of the discipline (RES-FPM-002) are named with their numbers:
O1 transport, O2 positioning, O3 orientation, O4 concentration and packing, O5
contact formation, O6 compaction and densification, O7 chemical or physical
bonding, O8 thermal transformation and sintering, O9 polymerization and
crosslinking, O10 consolidation and characterization. Each record says which
operations its mechanism can perform, and which it cannot.

---

## A. Acoustic fields

### A1. Acoustic radiation force on a small particle (Gor'kov)

**Mechanism.** A particle whose density or compressibility differs from the
fluid's scatters the incident sound. The time average of the second-order
momentum flux of the scattered and incident waves is a steady force, the
acoustic radiation force. In a standing wave it drives particles to the pressure
nodes or antinodes. Operations: O1, O2, O4 (temporary). It does not compact
(the force is small, see A6) and does not bond.

**Equations.** For a sphere of radius `a` much smaller than the wavelength, in an
inviscid fluid, the force is the negative gradient of the Gor'kov potential:

```
U = V_p [ f1/(2 rho0 c0^2) <p_in^2> - (3/4) rho0 f2 <v_in^2> ],      F_rad = -grad U
f1 = 1 - kappa_p/kappa0,    f2 = 2 (rho_p - rho0) / (2 rho_p + rho0),   kappa = 1/(rho c^2)
```

`V_p` particle volume (m^3); `rho0`, `c0` fluid density (kg/m^3) and sound speed
(m/s); `rho_p`, `kappa_p` particle density and compressibility (1/Pa); `p_in`,
`v_in` incident pressure (Pa) and velocity (m/s); `< >` the time average.
For a one-dimensional standing wave `p = p_a cos(kz) cos(wt)`:

```
F_z = 4 pi Phi k a^3 E_ac sin(2 k z),   Phi = f1/3 + f2/2,   E_ac = p_a^2 / (4 rho0 c0^2)
```

`Phi` the acoustic contrast factor (1): `Phi > 0` drives a particle to the
pressure nodes, `Phi < 0` to the antinodes; `E_ac` the acoustic energy density
(J/m^3); `k` the wavenumber (1/m).

**Assumptions and scale.** `a << lambda` (Rayleigh regime), a spherical, rigid
or fluid particle, linear acoustics, dilute suspension (no particle-particle
scattering), inviscid fluid. Viscosity changes `f2` when the viscous boundary
layer `delta = sqrt(2 nu / w)` is not small compared with `a` (L-ACO-2).
Larger particles need a full scattering calculation.

**Materials.** A non-zero contrast: a particle matched in density and
compressibility to its fluid feels no force.

**Families and coupling.** Acoustic. Couples to streaming (A2), to heating by
absorption, and to any change of the medium (curing changes `rho0`, `c0` and
the resonance, D1).

**Numerical approaches.** Pressure and velocity fields from a linear acoustic
solver (analytical, finite element, boundary element, angular spectrum),
then the Gor'kov gradient; particle trajectories by integrating the
force with Stokes drag.

**Validity limits and failure modes.** Fails for `a` comparable to `lambda`,
for non-spherical particles (torques appear), at high concentration (secondary
radiation forces between particles, the field shifted by the particles
themselves), and where streaming dominates (A2). A visible band of particles is
a temporary arrangement held only while the field is on.

**In Resonant.** The fields exist, the force does not. Pressure and particle
velocity come from `src/core/acoustics` (`FieldEvaluator`, the free-field
superposition `FreeFieldModel`, `Focusing`) and from the full-wave
`src/core/fdtd` (per-cell density and sound speed). The radiation force on a
small sphere is computed from the free field's exact second derivatives
(`coupling::RadiationForceModel`, RES-VMF-030..033,
`docs/physics/ACOUSTIC_RADIATION_FORCE.md`): Gor'kov's potential, the force and
the trap stiffness, refused outside its validity. Status: implemented at Level 2
for small spheres in the free field; not for full-wave (FDTD) fields.

**Gaps.** Particle tracking with radiation force and drag; secondary forces;
non-spherical and large particles; viscous and thermal corrections; the force in
a full-wave field; concentration effects.

**References.** L-ACO-1 (the radiation force on small particles, tutorial
derivation), L-ACO-2 (viscous fluid), L-ACO-3, L-ACO-4 (reviews); Gor'kov's
original paper is cited through L-ACO-1 (classical sources, literature page).

### A2. Acoustic streaming and drag

**Mechanism.** Attenuation of sound in the bulk (Eckart streaming) and in the
viscous boundary layers at walls (Rayleigh / Schlichting streaming) drives a
steady flow. Particles follow the flow through drag. It transports (O1) and
mixes; it competes with the radiation force for positioning.

**Equations.** Stokes drag on a sphere moving at `u_p` in a flow `v_str`:
`F_drag = 6 pi eta a (v_str - u_p)` (`eta` dynamic viscosity, Pa s). The
radiation force scales as `a^3` and the drag as `a`, so below a critical
radius the streaming drag wins. Where that radius lies depends on the
frequency, the contrast factor and the streaming velocity, and is calculated
for each process, not assumed.

**Assumptions and scale.** Low particle Reynolds number; streaming velocity from
a second-order perturbation solution (Nyborg's formulation), valid for small
acoustic Mach numbers.

**Validity limits and failure modes.** Streaming rolls smear a positioned
pattern; heating by absorption changes viscosity and sound speed. A process that
needs sub-micrometre particles positioned by radiation force must show the
radiation force exceeds the drag.

**In Resonant.** Not modelled: `docs/advanced_acoustics/ADVANCED_ACOUSTICS.md`
lists acoustic streaming as a future effect.

**Gaps.** A second-order streaming solution on top of the linear acoustic
field; drag-coupled particle tracking.

**References.** L-ACO-3 (by title), L-ACO-4.

### A3. Acoustic field synthesis: arrays, holograms, levitation

**Mechanism.** The pressure field is shaped by the sources: transducer arrays
with independent phases, phase plates (acoustic holograms), reflectors and
cavities. Standing waves, focused beams, twin traps and vortex traps hold
particles in fluid or levitate them in air. Operations: O1, O2, O3 (vortex
torques), O4.

**Equations.** Linear superposition of the sources' fields,
`p(x) = sum_n A_n exp(i phi_n) G(x, x_n)` (Green's function `G` of the medium
and boundaries), then the Gor'kov potential of A1. Inverse design chooses the
phases `phi_n` (or a hologram's thickness map) so that `U` has minima where
particles must sit.

**Assumptions and scale.** Linear acoustics; the array's element pattern and
cross-talk known; the levitated object small (Gor'kov) or computed by full
scattering.

**Validity limits and failure modes.** A desired field is not always
realizable (finite aperture, element count, power, grating lobes, heating of
the transducers). Traps in air are stiff only in some directions; particles
interact and the trap changes when more are loaded.

**In Resonant.** Partial. Arrays (linear, planar, circular, spherical,
custom), focusing with phase or time delays and tapers (`acoustics/Focusing`)
and regularized least-squares inverse design of complex source weights for
point pressure targets (`acoustics/InverseDesign`) exist. Trap design on the
Gor'kov potential, phase-only (hologram) design and trap stiffness do not; the
free-field model has no scattering by objects.

**Gaps.** Hologram and phase-pattern design for Gor'kov targets; trap
stiffness and stability analysis.

**References.** L-ACO-5 (holographic acoustic elements with a phased array),
L-ACO-6 (acoustic holograms), L-ACO-7 (3D assembly with holographic fields,
fixed by gelling the medium), L-ACO-4.

### A4. Acoustic assembly fixed by curing (the basis of VME-1)

**Mechanism.** Particles patterned by an acoustic field in a liquid resin are
fixed in place by curing the resin (UV or thermal). The acoustic field
positions; the cure makes the arrangement permanent. Operations: O2, O4, then
O9 and O10.

**Equations.** A1 for the pattern; C1 for the cure; D1 for their coupling.

**Validity limits and failure modes.** The pattern moves while the resin
cures (shrinkage, viscosity rise, exotherm, changing sound speed); particles
scatter and absorb the curing light; a pattern seen in the liquid is not proof of
the pattern in the solid (it must be measured after cure).

**In Resonant.** Research-only (the architecture's VME-1).

**References.** L-ACO-8 (review organised around making sound-made patterns
permanent), L-ACO-9, L-ACO-10, L-ACO-11, L-ACO-12, L-FAM-1, L-FAM-4.

### A5. Surface and bulk acoustic waves, cavitation

**Mechanism.** Surface acoustic waves (on piezoelectric substrates) and bulk
waves drive streaming, droplet motion and particle patterning in thin layers;
high amplitudes nucleate cavitation, whose bubble collapse erodes, heats and
emulsifies. Cavitation is a damage and mixing mechanism, not a positioning one.

**Validity limits.** Cavitation thresholds depend on dissolved gas, nuclei and
pulse length; no model here predicts them.

**In Resonant.** Not modelled (surface acoustic waves on a piezoelectric
substrate, cavitation).

**References.** L-ACO-3, L-ACO-4.

### A6. Acoustic pressure is not compaction pressure

The oscillating acoustic pressure averages to zero over a cycle; what remains
is the second-order radiation stress, of the order of `E_ac`. Calculated here:
a standing wave with `p_a = 1 MPa` in water (`rho0 = 1000 kg/m^3`,
`c0 = 1500 m/s`) has `E_ac = p_a^2/(4 rho0 c0^2) = 1e12 / 9e9 = 111 J/m^3`, a
stress of about 0.1 kPa. Powder compaction uses sustained pressures of tens to
hundreds of megapascals (E1): five to seven orders of magnitude more. Acoustic
organization in a liquid (A1) and solid-state compaction (E1) are different
processes and are never substituted for each other (RES-FPM-002).

---

## B. Optical and laser fields

### B1. Optical gradient and scattering forces (optical tweezers)

**Mechanism.** A dielectric particle in a light field is pulled up the intensity
gradient (gradient force) and pushed along the beam (scattering force,
radiation pressure). A tightly focused beam whose axial gradient force exceeds
the scattering force traps a particle in three dimensions. Operations: O1, O2,
O3 (birefringent or shaped particles). Forces are piconewtons: optical
manipulation moves single particles or small groups, it does not compact.

**Equations.** For a sphere much smaller than the wavelength (Rayleigh regime),
the gradient force is

```
F_grad = (2 pi n_m a^3 / c) ((m^2 - 1)/(m^2 + 2)) grad I,     m = n_p / n_m
```

`n_m`, `n_p` refractive indices of the medium and particle (1); `c` speed of
light (m/s); `I` intensity (W/m^2). The scattering force grows as `a^6/lambda^4`
in the same regime. Particles larger than the wavelength are described by ray
optics; between the two, by full electromagnetic scattering (Mie, T-matrix,
Maxwell stress tensor).

**Assumptions and scale.** Non-absorbing particle; absorption adds heating and
a photophoretic force. Requires a high numerical aperture for 3D trapping.

**Validity limits and failure modes.** Heating of absorbing particles or media;
limited penetration in scattering suspensions; few particles at a time.

**In Resonant.** Not modelled. `electromagnetics/RadiationForce` computes the
radiation pressure of a plane wave on planar layered slabs (RES-ACC-009), a
momentum balance of layers, not a force on particles; there is no beam
source, no particle scattering and no trap.

**References.** L-OPT-1, L-OPT-2, L-ELE-3 (forces and torques from
dielectrophoresis to optical tweezers in one framework).

### B2. Optical energy as transformation: what each wavelength can do

| Region | What it can do directly | What it cannot do without help |
|---|---|---|
| UV (about 200-400 nm) | excite common photoinitiators: radical or cationic photopolymerization, crosslinking, photoresist chemistry | penetrate far into filled or absorbing resins (cure depth, C1) |
| Visible (about 400-700 nm) | excite visible-light photoinitiators or sensitizer systems (dye plus co-initiator) | initiate a UV-only photoinitiator |
| Near infrared (about 700-1400 nm) | heat absorbers (photothermal); drive two-photon absorption at high peak intensity; drive upconversion that emits visible or UV light locally | initiate ordinary one-photon photopolymerization: a mechanism (two-photon absorption, upconversion, an NIR-sensitive initiator or photothermal curing) must be named |
| Mid infrared and longer | heat by vibrational absorption (polymer processing, softening, melting) | photochemistry |

Photothermal heating (energy into heat, then thermal chemistry) and
photochemical activation (a photon excites an initiator) are different
mechanisms with different kinetics, depths and controls (RES-FPM-005).

### B3. Laser heating, sintering and melting

**Mechanism.** Absorbed laser power heats the material; above the softening or
melting point particles fuse (laser sintering, melting). Operations: O7, O8.

**Equations.** Absorbed power density `q = mu_a I` (`mu_a` absorption
coefficient, 1/m), in the heat equation of D2:
`rho c_p dT/dt = div(k grad T) + q`. Melt pools need fluid flow, phase change
and surface tension (Marangoni) as well.

**Validity limits and failure modes.** Reflectivity changes with temperature
and phase; powder beds absorb differently from bulk; balling, porosity,
residual stress.

**In Resonant.** Not modelled. Absorbed power in planar layers
(`electromagnetics/LayeredMedia`) and heat conduction with sources
(`thermal/HeatConduction`) exist; a laser source, a melt pool and sintering do
not. Manufacturing awareness lists powder-bed fusion as a process with stated
constraints only (no process simulation).

**References.** L-FAM-1, L-FAM-3 (field-assisted metal additive
manufacturing).

---

## C. Photopolymerization

### C1. Cure depth and kinetics (UV and visible)

**Mechanism.** A photoinitiator absorbs a photon and produces radicals (or
acids); they start chain polymerization and crosslinking of the monomer.
Operations: O9, then O7 (bonding by an enclosing matrix), O10.

**Equations.** Light attenuates with depth (Beer-Lambert):
`I(z) = I0 exp(-z / D_p)` (`D_p` penetration depth, m). The cured depth after a
dose `E = I0 t` (J/m^2) follows the working curve `C_d = D_p ln(E / E_c)`
(`E_c` the critical dose, J/m^2), the stereolithography relation (Jacobs; a
book, see the literature page). For radical chain polymerization with
bimolecular termination at steady state, the rate is
`R_p = k_p [M] sqrt(R_i / (2 k_t))` with `R_i = phi I_a` (`[M]` monomer
concentration, mol/m^3; `k_p`, `k_t` propagation and termination constants;
`phi` the initiation quantum yield; `I_a` the absorbed photon rate per volume;
conventions for `k_t` differ by a factor 2).

**Assumptions and scale.** Uniform initiator concentration; no scattering;
oxygen inhibition neglected (a recognized limitation that whole reviews
address: L-PHO-2);
the working curve is empirical per resin and wavelength.

**Materials.** An initiator absorbing at the light's wavelength. Filled resins
scatter and absorb: particles change `D_p` and the cured shape.

**Validity limits and failure modes.** Oxygen inhibition (tacky surfaces,
induction time); cure shrinkage (stress, distortion, moved particles);
over-cure and light bleed; exotherm (heats the resin).

**In Resonant.** Not modelled. Manufacturing awareness has the process kind
"vat photopolymerization" with stated constraints only.

**References.** L-PHO-1 (photochemistry of radical and cationic systems in
its review of two-photon polymerization), L-PHO-2 (oxygen inhibition),
L-FAM-1; the working curve's source is a classical book (literature page).

### C2. Two-photon polymerization (NIR)

**Mechanism.** At high peak intensity (femtosecond NIR pulses) an initiator
absorbs two photons at once. The absorption rate grows as the square of the
intensity, so polymerization is confined to the focal volume and 3D features
smaller than the diffraction limit are written. Operations: O9.

**Equations.** The two-photon absorption rate per molecule is `sigma_2 F^2`,
with `F = I / (h nu)` the photon flux density (photons/(m^2 s)) and `sigma_2`
the two-photon cross-section (1 GM = 1e-58 m^4 s per photon). Because the rate
goes as `I^2`, only the focal volume reaches the polymerization threshold; the
voxel size follows from the dose above that threshold.

**Validity limits.** Slow (point by point), small volumes; heating at high
repetition rates.

**In Resonant.** Not modelled.

**References.** L-PHO-1, L-PHO-3 (the first 3D microfabrication by
two-photon photopolymerization).

### C3. Upconversion and volumetric curing

**Mechanism.** Upconverting materials (for example triplet-triplet annihilation
systems) absorb NIR light and emit visible or UV light where the NIR intensity
is high, curing inside a volume. Tomographic (computed axial) printing cures a
whole volume by superposing projected doses. Operations: O9.

**In Resonant.** Not modelled.

**References.** L-PHO-4 (volumetric printing by tomographic reconstruction),
L-PHO-5 (triplet fusion upconversion nanocapsules for volumetric printing).

---

## D. Coupled acoustic, optical and thermal effects in a curing resin

### D1. The field changes as the material changes

As a resin cures its density, sound speed, viscosity and absorption change; a
resonant acoustic field tuned to the liquid detunes, the contrast factor of the
particles changes and the trap moves. Exotherm and acoustic absorption heat
the resin. Shrinkage displaces particles. Particles scatter the curing light.
Each of these couples models that are valid on their own; combined, they need a
coupled calculation or a validated approximation (RES-FPM-006).

### D2. Heat conduction and thermal transformation

**Equations.** `rho c_p dT/dt = div(k grad T) + q` (`k` W/(m K), `c_p` J/(kg K),
`q` W/m^3 from absorption, induction, friction or reaction). Thermal cure
kinetics in Arrhenius form `d alpha/dt = A exp(-E_a / (R T)) f(alpha)`
(`alpha` conversion, `E_a` activation energy J/mol, `R` gas constant).

**In Resonant.** Conduction is implemented: `thermal/HeatConduction` (3D
finite volume, steady or implicit, sources, convective boundaries;
RES-CEME-010) and `thermal/PhaseChange` (1D enthalpy method against the Stefan
solution; RES-DMS-007). Absorbed electromagnetic power is coupled into it;
heating by acoustic absorption is a planned coupling. Cure kinetics do not
exist.

---

## E. Mechanical and vibrational fields

### E1. Powder compaction

**Mechanism.** A sustained pressure on a powder in a die rearranges particles,
then deforms them elastically and plastically (or fractures them), closing
pores. Friction at the die wall and between particles opposes it, so density
varies through the compact. Operations: O4, O5, O6. A green compact is not
sintered: its strength comes from interlocking and cold welding (O7 only for
ductile metals), and it is fragile until O8.

**Equations.** The Heckel relation for the densification of a ductile powder,
`ln(1/(1 - D)) = K P + A` (`D` relative density, `P` applied pressure, Pa; `K`
related to the yield stress), is classical and empirical (a journal paper
without a DOI, see the literature page). Elastic contact of two spheres
(Hertz): `F = (4/3) E* sqrt(R*) delta^(3/2)` (`E*` effective modulus, Pa;
`R*` effective radius, m; `delta` overlap, m); plastic contact needs
elastic-plastic contact laws. Die-wall friction makes the axial stress decay
with depth (Janssen-type analysis).

**Numerical approaches.** Discrete element method (DEM) with contact laws for
rearrangement; continuum plasticity (Drucker-Prager cap, modified Cam-clay) for
densification; multi-particle finite elements at high density.

**Validity limits and failure modes.** Empirical relations are fitted per
powder; lamination, capping and density gradients; elastic springback on
ejection.

**In Resonant.** Not modelled: no powder, discrete-element or compaction
model. Pieces a future model would reuse: Hertz contact (the clapper in
`coupling/HandBell`), Coulomb friction with penalty contact at layered-solid
interfaces, J2 plasticity in the dynamic material state, porosity as a stated
value of a matter microstructure, and the `dynamics` integrators.

**References.** L-PWD-1 (ultrasonic-assisted hot compaction of aluminium
powder), L-PWD-2 (hot and vibration-assisted compaction with Drucker-Prager cap
models); the Heckel relation's source is classical (literature page).

### E2. Ultrasonic vibration in compaction and consolidation

**Mechanism.** Vibration superimposed on the static pressure reduces the
effective friction at the die wall and between particles, helps particles
rearrange, and heats contacts by friction and hysteresis; in ultrasonic welding
and ultrasonic consolidation of metal foils, interfacial shear under pressure
disperses oxides and forms solid-state bonds. Operations: O5, O6, O7. The
vibration is applied through solid contact (a horn and a die), not through a
liquid: this is not acoustic manipulation (A1).

**Validity limits.** Coupling of the horn to the powder, damping, local
temperature and the bond mechanism are material dependent; claims of bonding
need microstructural evidence.

**In Resonant.** Not modelled. The structural solvers (harmonic response of the
horn and die) exist; contact, friction and plasticity do not.

**References.** L-PWD-1, L-PWD-2; L-PWD-3, L-PWD-4, L-PWD-5 (ultrasonic
consolidation of metal foils, listed by title: no abstract was available).

### E3. Sintering

**Mechanism.** At high temperature, diffusion (surface, grain boundary, volume)
and viscous flow grow necks between particles and reduce porosity. Operations:
O8, O10. Sintering is never claimed without a defensible model of its
mechanism and its temperature history (RES-FPM-012).

**In Resonant.** Not modelled; manufacturing awareness has "sintering" as a
process kind with stated constraints only.

---

## F. Electric fields

### F1. Electrophoresis

**Mechanism.** A charged particle (or the charged double layer around it) moves
in an electric field. A uniform field is enough. Operations: O1, O2
(deposition on an electrode).

**Equations.** `v = mu_e E`; for a thin double layer (Smoluchowski)
`mu_e = eps_m zeta / eta` (`eps_m` permittivity of the medium, F/m; `zeta` zeta
potential, V; `eta` viscosity, Pa s).

**Validity limits.** Thin double layer (`kappa a >> 1`); electro-osmosis of the
medium, electrode reactions and Joule heating in conductive media.

**In Resonant.** Not modelled. Electrostatics exists only inside piezoelectric
bodies (`mechanics/PiezoelectricSolid`; electrode potentials in
`coupling/FpcmElectrostatics`, RES-FPCM-010..012); there is no electrostatic
solver for arbitrary dielectrics and no electrokinetics.

**References.** L-ELE-1, L-ELE-3.

### F2. Dielectrophoresis and electro-orientation

**Mechanism.** A polarizable particle in a non-uniform field feels a net force
toward (positive) or away from (negative) high field strength, depending on the
frequency-dependent contrast of complex permittivities. A uniform field
polarizes and aligns particles and forms pearl chains, but gives no net
dielectrophoretic force. Operations: O1, O2, O3, O4.

**Equations.**

```
F_DEP = 2 pi eps_m a^3 Re[K(w)] grad |E_rms|^2
K(w) = (eps_p* - eps_m*) / (eps_p* + 2 eps_m*),    eps* = eps - i sigma / w
```

`K` the Clausius-Mossotti factor (1); `sigma` conductivity (S/m); `w` angular
frequency (rad/s). Anisotropic particles align with the axis of largest
polarizability along the field (torque proportional to the polarizability
difference and `E^2`).

**Validity limits.** Dipole approximation (multipoles near electrodes);
electrothermal and AC electro-osmotic flows; Joule heating; particle-particle
interaction at high concentration.

**In Resonant.** Not modelled. The electrodes of an FPCM programmable region
are a data model a future field calculation can use; `matter/Mixing` gives the
effective permittivity of a mixture (Maxwell Garnett, Bruggeman), which is a
material property, not a force.

**References.** L-ELE-1 (theory and technology review), L-ELE-2 (measuring
dielectrophoretic forces), L-ELE-3.

### F3. Electrohydrodynamics, electrodeposition, electrorheology

- **Electrohydrodynamic jetting:** an electric field pulls a cone-jet from a
  meniscus (Taylor cone) and prints features smaller than the nozzle (L-ELE-4).
- **Electrodeposition:** mass deposited by charge `Q`, `m = Q M / (n F)`
  (Faraday; `M` molar mass, `n` electrons per ion, `F` Faraday constant); the
  shape follows the current distribution. O7 (a chemical bond is formed).
- **Electrorheological fluids:** polarizable particles chain along the field
  and the suspension gains a yield stress while the field is on (reversible;
  a temporary state, not consolidation). FPCM lists this as a mechanism that
  needs a rheological model.

**In Resonant.** Not modelled.

---

## G. Magnetic fields

### G1. Magnetophoresis

**Mechanism.** A particle whose susceptibility differs from its medium's moves
in a field gradient: toward high field when it is more susceptible (positive),
away when less (negative magnetophoresis). A uniform field gives no net
translational force. Operations: O1, O2, O4.

**Equations.** For linear, weakly magnetic materials (`|chi| << 1`):

```
F = (V_p Delta_chi / mu0) (B . grad) B = (V_p Delta_chi / (2 mu0)) grad(B^2)    (current-free region)
```

For a saturated particle of moment `m` (A m^2): `F = (m . grad) B`. Velocity at
low Reynolds number: `v = F / (6 pi eta a)`. `Delta_chi = chi_p - chi_m` (1);
`mu0` vacuum permeability (H/m); `B` flux density (T).

**Validity limits.** Saturation (the linear law overestimates), demagnetization
of non-spherical particles, particle-particle attraction (chaining), heating in
AC fields.

**In Resonant.** Not modelled: no magnetostatic solver, and no coil or
permanent magnet as a field source. What exists: a scalar Preisach hysteresis
model (`electromagnetics/Hysteresis`), a lumped magnetostrictive rod in a coil
(`mechanics/Magnetostrictive`) and moving-coil transduction
(`conversion/Transduction`).

**References.** L-MAG-1 (magnetophoresis review).

### G2. Magnetic torque, alignment and chaining

**Mechanism.** A field exerts a torque `tau = m x B` (N m) on a magnetic moment,
and on a soft anisotropic particle through its shape anisotropy: particles and
fibres rotate into alignment without moving their centres. Dipole-dipole
attraction forms chains and columns (magnetorheological fluids gain a yield
stress). Operations: O3, O4 (chains, temporary).

**Equations.** Dipolar interaction energy
`U_dd = (mu0 / (4 pi r^3)) [m1 . m2 - 3 (m1 . r^)(m2 . r^)]`; chaining is
significant when `U_dd` is large compared with `k_B T`.

**References.** L-MAG-2, L-MAG-3 (magnetic orientation of reinforcing
particles during printing), L-MAG-4 (magnetorheological fluids).

### G3. Induction and magnetic heating

**Mechanism.** A time-varying field induces eddy currents in conductors (Joule
heating) and dissipates hysteresis and relaxation losses in magnetic particles.
Operations: O8 (heating that can cure or sinter, by D2). It moves nothing by
itself.

**In Resonant.** Not modelled.

---

## H. Thermal fields

### H1. Thermophoresis

**Mechanism.** Particles drift in a temperature gradient,
`v_T = -D_T grad T` (`D_T` thermophoretic mobility, m^2/(s K)); the sign and
size depend on the particle, its surface and the solvent. Operations: O1, O4.

**References.** L-THM-1.

**In Resonant.** Not modelled.

(Heat conduction and cure kinetics are D2; sintering E3.)

---

## I. Multi-field coupling

Combinations named by the request, with what couples them:

| Combination | Intended roles | Couplings that invalidate single-field models |
|---|---|---|
| acoustic + UV | position (A1), then fix (C1) | D1: curing changes the acoustic medium; particles scatter light; shrinkage |
| acoustic + magnetic | position (A1), orient (G2) | magnetic dipole forces shift acoustic equilibria; magnetic particles change the acoustic contrast |
| acoustic + electric | position (A1), polarize and align (F2) | electrodes are acoustic boundaries; Joule and electrothermal flows; piezoelectric transducers share electrodes |
| magnetic + electric | orientation (G2), polarization (F2) | induction in conductive media; coupled electromagnetic response |
| acoustic + pressure + ultrasonic vibration | organize, compact (E1), assist (E2) | different media: liquid organization and dry compaction are sequential, not one field |
| acoustic + optical + thermal | arrange, cure, post-cure | absorption heats; temperature changes sound speed and cure rate |
| optical + electric + magnetic | local activation with field orientation | heating changes conductivity and susceptibility |

A coordinated process must account for the energy of each field (input,
stored, useful work, dissipation and the residual of the balance;
RES-FPM-013) and must state, for every pair of fields it uses together, whether
their coupling is computed, approximated with stated validity, or neglected
with a justification.

---

## J. Extension points (documented, not modelled)

- **Plasma and ionized gas:** surface activation, etching and deposition; needs
  a plasma chemistry model.
- **Fluid flow and shear:** hydrodynamic focusing, shear alignment of fibres in
  extrusion (an existing additive process family); needs flow and orientation
  (Jeffery orbits) models.
- **Reaction-diffusion and chemical concentration fields:** gelation fronts,
  frontal polymerization.
- **Gravitational and centrifugal:** sedimentation, centrifugal casting
  (functional grading).

Each is added only when a request needs it, with a model and a reference test.
