# The Vibrational Matter Fabricator: audit and architecture (Prompt 40)

**Requirements:** `docs/requirements/matter_fabricator.md` (RES-VMF).
**Decision:** ADR-000293. **Request:** REQ-CHAT-20261129-004 (Prompt 40, stage 1:
the audit, the physical capability selection, the fidelity levels and the stage
plan). **Frame:** field-programmable matter engineering (Prompt 41,
REQ-CHAT-20261129-005, ADR-000287), whose fabrication and consolidation
architecture this milestone implements its acoustic part into.
**Status:** current. This page is the audit and the plan. **Stage 1 adds no
capability:** every model below carries its status, and nothing here is working
functionality unless its status says *implemented*.

Prompt 40 asks Resonant to show vibration organizing matter in three steps:
grains collecting on the nodal lines of a vibrating plate (Chladni), water
responding to a vibrating bowl (the spouting singing bowl), and particles
moved through a three-dimensional workspace by a programmable acoustic field
(the acoustic matter sculptor, the assembly study VMA-1). It then asks for the
fabrication question (temporary arrangement or permanent structure), inverse
design of the field, a Matter Fabricator Studio and Demo W. The audit was made
by reading the sources and their tests on 2026-11-30, not the names in earlier
roadmaps.

## 1. The rule of this milestone

Every effect shown is calculated from a stated physical model, at a stated
fidelity level (section 3), and labelled with it. In particular:

- grains are never drawn on nodal lines: their positions come from a transport
  model driven by the calculated plate displacement;
- no jet, droplet or splash is drawn unless the fluid model calculated it;
- particles are never placed at their targets: every trajectory is integrated
  from a force balance whose radiation force comes from the calculated field;
- the Gor'kov radiation force is used only inside its validity (small
  particles, the gradient force of a non-travelling field) and a configuration
  outside it is refused with the reason;
- an arrangement held only while the field acts is reported as temporary; a
  structure is called permanent only with a modelled retaining mechanism;
- every junction of an energy ledger closes, or the residual is reported and
  the coupling's validity flagged (the lesson of the struck bell, where a
  one-way coupled stage created energy).

## 2. The audit: what exists and what each demonstration uses

| # | Area | What exists (verified in the sources and tests) | Use in this milestone | Missing |
|---|---|---|---|---|
| 1 | Structural model and modal analysis | `mechanics/StructuralModel`: one element kind per model - frame, **plate (Kirchhoff, Adini-Clough-Melosh 4-node rectangle, 3 DOF per node, translational mass only)**, membrane, 8-node and 20-node hexahedra; consistent mass; `mechanics/Eigensolver` dense up to 1200 DOF, above it shift-invert Lanczos with residuals; free-free models through a negative shift (rigid modes near 0 Hz); per-node DOF masks (point supports), plate edges free, pinned or clamped (ADR-000210; `test_mechanics`: Navier simply supported plate within 1 %, Leissa clamped square, convergence) | the rectangular and square Chladni plates (Level 1) | **no element for a circle, triangle or other outline**: the plate element and `mechanics/Meshing` cover axis-aligned rectangles only; no circular, triangular or free-plate reference |
| 2 | Forced (harmonic) response | `mechanics/Analyses` `solveHarmonic`: direct (sparse LU of K - w^2 M + jwC) or modal; damping none, Rayleigh, loss factor (per material), modal ratio; point and distributed forces; complex DOF fields | the plate driven at a frequency (Chladni), the bowl driven at its rim | no input or dissipated power of a harmonic solution; no interpolation of the plate deflection inside an element (the shape functions are private) |
| 3 | Revolved thin solids | `mechanics/LayeredSolid`: reference surfaces plane (rectangle), cylinder, sphere, **revolution** (profile swept up to 2 pi), meshed into 20-node hexahedra with seams and poles merged; the hand bell (`coupling/HandBell`, ADR-000232, ADR-000255): a revolved wall of varying thickness, about 5000 free DOF, modes classified by nodal diameters and circles, validated against the thin ring (`test_hand_bell`, `test_layered_solid`) | the singing bowl's wall and modes (Level 1) | a closed bowl bottom (a pole at r = 0) is allowed by the surface but refused by the hand bell's validation: untested (closed by stage 3a: `coupling/SingingBowl`, the revolved bottom against the clamped circular plate, `docs/physics/SINGING_BOWL.md`) |
| 4 | Structure to fluid | `coupling/SurfaceRadiation` (one-way: a prescribed surface velocity drives a 3-D FDTD air run; pulsating and oscillating sphere references), `coupling/StructuralRadiation` (Rayleigh integral of a baffled plate), `coupling/AcousticLoading` (blocked pressure on a face; the added mass is estimated and **not applied**) | the bowl's and plate's sound in air, if shown | no two-way coupling, no added mass of water on a structure |
| 5 | Fluid dynamics | **none**: the physics domains are acoustic, mechanical, electromagnetic, thermal (`foundation/Types.h`); `coupling/CouplingModels` lists fluid-structure interaction as "not implemented: Resonant has no fluid-dynamics domain"; the material catalogue has no viscosity or surface tension; water exists only as an acoustic medium | - | every fluid model of the bowl: free surface, gravity-capillary waves, viscous damping, parametric (Faraday) instability, breakup, droplets (stage 3b adds a reduced Level 2 model of the water, `coupling/BowlWater`, `docs/physics/BOWL_WATER.md`; breakup and droplets remain Level 3) |
| 6 | Analytical acoustic fields | `acoustics/FieldEvaluator` with `FreeFieldModel`: complex pressure and **particle velocity** v = -grad p / (j w rho) (exact for omnidirectional sources; the directivity's angular derivative is ignored), intensity; arrays linear, planar, circular, cylindrical, spherical, custom with per-element amplitude, phase, delay and activity; focusing by phase or delay; SVD inverse design for complex pressure at points (ADR-000207, ADR-000208); a single Kirchhoff reflection (`manipulators/ReflectorModel`, no velocity) | the programmable trapping field from phased arrays (Level 1 field) | **no second derivatives of the field** (the radiation force needs the gradient of p^2 and v^2); no image-source model of a rigid wall; no velocity or force targets in inverse design |
| 7 | Full-wave acoustics | `fdtd`: staggered pressure-velocity grid in 2-D and 3-D, up to 255 cell materials, rigid, pressure-release, impedance and PML faces, lock-in harmonic pressure, about 1e8 cell updates per second per core (ADR-000209) | a cross-check of a trapping field in a closed chamber | harmonic velocity not extracted (pressure only) |
| 8 | Acoustic radiation force, streaming, levitation | **none** for acoustics: `docs/physics/FORCE_AND_MOMENTUM.md` lists the Gor'kov radiation force as a planned adapter; `electromagnetics/RadiationForce` is the electromagnetic force on planar layers | - | the Gor'kov potential and force, contrast factors, validity checks, the 1-D standing-wave reference |
| 9 | Particles | `visualization/ParticleDataset`: frames of positions with attributes, `simulated` versus tracers, `representation` (grain, parcel, ...) (ADR-000257); `ParticleEncoding`, `DensityMap`, `FlowLines` (massless tracers); `atomistic/MolecularDynamics` (velocity Verlet, Lennard-Jones, all pairs, no contact); `dynamics/Integrators` (RK4, Dormand-Prince 4(5)) | the output format of every grain and particle trajectory; the integrators | no particle dynamics in a field, no drag, no contact or collision model, no granular model (stage 4b adds particle dynamics in acoustic fields with drag and Hertz contact, `coupling/ParticleDynamics`; a granular model remains absent) |
| 10 | Nonlinear dynamics and contact | `oscillators/NonlinearNetwork` (piecewise stiffness, regularized friction, quadratic drag elements), Hertz contact of the bell's clapper | collision handling may reuse the Hertz law | no contact between many bodies |
| 11 | Metamaterials and lenses | `metastructure`, acoustic structure focusing and transmission | not used in the first stages | - |
| 12 | Visualization engine | `visualization` data model (ADR-000248); in `src/render` a `ParticleLayer` (instanced spheres, discs, streaks, trails), `ScalarMeshLayer`, `VolumeLayer`, `GlyphLayer`, `CameraPath`; `mechanics/DisplayMesh` deformed surfaces animated by `MechanicsController`; `WaveAnimationController` with cinematic, engineering and analytical modes | plate deflection with grains, bowl wall and surface, pressure field with particles and force glyphs | **`ParticleLayer` and `GlyphLayer` are not used by the application** (tests only); no playback of particle frames in the application |
| 13 | Demo Studio | `demo` profiles and sequences (JSON), the demonstration standard (ADR-000246); steps dispatched by `app/DemoController`; the `animate` and `bell` actions calculate in the background and then play; Demo letters A-I, P, V in use, **W free**; `demos/README.md`: every number a demonstration shows is calculated when it runs, and `demos/assets` holds no simulation caches | Demo W | a `fabricator` action and its presentation controller |
| 14 | Workspaces | a project extension, a service (`services/Services.h`), an application controller and a panel with a `.ui` form, a dock (the Physical Computing Studio, the Electric Bell workspace) | the Matter Fabricator Studio | the extension `matterFabricator`, its service, controller and panel |
| 15 | Energy accounting | `multiphysics/Ledger` (`EnergyLedger`: input, transfer, boundary out, dissipated, stored; `audit` with a residual), `accounting` (ledgers of exchanges, holdings and force records, conservation checks; ADR-000226) | the plate-grain, bowl-water and field-particle ledgers | harmonic power of a structural model |
| 16 | Optimization and inverse design | `optimization` (sweep, random, Latin hypercube, Nelder-Mead, L-BFGS with finite differences, differential evolution, NSGA-II, Bayesian), adapters registered in `coupling/OptimizationRegistry`; the acoustic adapter's quantities are pressure-based (focus, targets, side lobes, effort) (ADR-000214) | field design for trap targets | an adapter whose objectives are trap potentials, stiffness and simulated assembly |
| 17 | Experimental laboratory | `laboratory` comparisons, calibrations and validations; reference studies as named studies with an example, a document, tests and a registry entry (ARS-1, RAPN-1) | VMA-1 is built the same way | no measured dataset of any experiment of this milestone exists: nothing is compared with a measurement |
| 18 | Neighbouring disciplines | field-programmable constitutive materials (`fpcm`, ADR-000279), programmable structures (`programmable`, ADR-000258), field-programmable matter engineering (Prompt 41: operations, field-material interactions, material-state transformation, fabrication and consolidation; ADR-000287) | the fabrication record (section 6) | - |
| 19 | References and units | the independent-reference registry (`tests/core/test_reference_results.cpp`, ADR-000240) and the dimensional-consistency test | every new model registers its reference | - |

What the audit settles:

- **Plates:** the rectangular plate is Level 1 today. A circle, a triangle or a
  custom outline needs a plate element that is not a rectangle; the structural
  solver is extended (a triangular Kirchhoff element, section 4.1), not
  replaced.
- **The bowl wall** is Level 1 (the revolved 20-node solid of the hand bell).
  **The water is not**: Resonant has no fluid dynamics at all, so every fluid
  result of this milestone is a new Level 2 model, and breakup and droplets are
  Level 3.
- **The acoustic field** of phased arrays is Level 1; **the radiation force**
  and **the particle dynamics** are new Level 2 models.
- **Particles can be stored and rendered**, but the application shows neither
  particles nor their playback yet.

## 3. Fidelity levels

| Level | Meaning | Label shown with every result |
|---|---|---|
| 1 | an existing, validated solver used directly (with its own validity) | "Level 1: <solver>" |
| 2 | a new reduced-order model with stated assumptions, a validity check evaluated at run time, an independent reference test and an energy balance | "Level 2 reduced-order: <model>; neglected: <list>" |
| 3 | advanced multiphysics: requirements and architecture only, nothing computed | "Level 3: not calculated (deferred)" |

A Level 2 or 3 result is never presented as a resolved multiphysics result.

| Phenomenon | Level 1 (existing) | Level 2 (new, this milestone) | Level 3 (deferred) |
|---|---|---|---|
| Plate modes and forced response | rectangle: ACM plate, modal and harmonic analysis | circle, triangle, rectangle, custom outline: triangular Kirchhoff element in the same structural model (it becomes Level 1 once validated) | thick-plate (Mindlin) effects, plates with stiffeners |
| Grains on the plate | - | time-averaged hop-diffusion transport of individual grains driven by the local vibration amplitude (section 4.2) | resolved grain impacts, friction, rolling and grain-grain collisions (discrete elements); air-driven inverse patterns of light powders |
| Bowl wall | revolved 20-node solid: modes, forced response at the rim | added mass of the water on the wall | two-way structure-fluid coupling |
| Water in the bowl | - | linear gravity-capillary waves in an idealized container, forced by the wall, with viscous damping; the parametric (Faraday) threshold as the onset of nonlinearity (section 4.3) | nonlinear free surface, wave breaking, surface fracture, droplet detachment and flight |
| Acoustic field | free-field superposition of phased sources: pressure and velocity | second derivatives of the field (exact for monopoles); a rigid wall by image sources; trap finding | multiple scattering between particles; nonlinear acoustics |
| Radiation force | - | Gor'kov potential and force with validity checks (section 4.4) | viscous and thermal boundary-layer corrections; large particles (partial-wave or full-wave); acoustic streaming |
| Particle dynamics | - | force balance with radiation force, drag (Stokes, with a stated finite-Reynolds correction), gravity, buoyancy, inertia or the overdamped limit, wall and particle contact (section 4.5) | secondary (Bjerknes) forces between particles beyond the pair estimate; hydrodynamic interaction; Brownian motion of sub-micron particles |
| Fabrication | - | the fabrication record and stability after field removal (sedimentation or fall) (section 6) | every consolidation mechanism (photopolymer cure, sintering, binding, gelation, drying): research-only in the frame of Prompt 41 |

## 4. The models

Each model states its governing equations, assumptions, boundary conditions,
solver, resolution, time step, coupling, convergence and limits in its own
physics page when it is implemented (`docs/physics/`), and registers an
independent reference (RES-VMF-005).

### 4.1 Thin plates of any outline (stage 2)

Kirchhoff plate: D nabla^4 w + rho h d^2w/dt^2 = f, D = E h^3 / (12 (1 - nu^2)).
The structural model gains a three-node triangular plate element (the discrete
Kirchhoff triangle: quadratic rotations constrained to the Kirchhoff condition
along the edges; translational mass from the reduced cubic deflection) and a
mesher for discs, convex and star-shaped polygons (rectangles, squares,
equilateral and general triangles, custom outlines given by their vertices). It
uses the existing node DOF layout, supports, eigensolver and harmonic analysis.
Configurable: outline and dimensions, thickness, density, elastic constants,
loss factor, material from the library, edge conditions (free, simply
supported, clamped), point supports (for example Chladni's clamped centre),
excitation location.

Independent references (closed forms, not the solver): simply supported
rectangle (Navier), simply supported equilateral triangle (eigenvalues of the
membrane problem, Lamé: lambda^2 = 16 pi^2 / 9 (m^2 + mn + n^2)), clamped
circular plate (J_n(l) I_n'(l) - I_n(l) J_n'(l) = 0: lambda^2 = 10.216, 21.260,
34.877, 39.771), free circular plate (the free-edge Bessel equation with
Poisson's ratio), and the existing ACM plate on the same rectangle; plus the
patch test and convergence under refinement. The same frequency is never
assumed to give the same pattern on different outlines: every pattern is
computed for its own plate.

### 4.2 Grains on a vibrating plate (stage 2, Level 2)

The plate is driven harmonically at frequency f (omega = 2 pi f); the
calculated deflection amplitude |W(x)| gives the local peak acceleration
Gamma(x) = omega^2 |W(x)| / g. The transport model is time-averaged and
stochastic:

- where Gamma <= 1 a grain stays in contact and does not move (friction
  holds it; rolling drift is neglected);
- where Gamma > 1 the grain leaves the plate when the plate's downward
  acceleration reaches g, at take-off speed v_t = omega |W| sqrt(1 - 1/Gamma^2),
  flies ballistically for t_f = 2 v_t / g, and lands with a horizontal
  displacement of length l = 2 e v_t^2 / g in a uniformly random direction,
  where e is the stated ratio of horizontal to vertical take-off speed (a
  model parameter, from the irregularity of grains and the local plate slope);
- one hop takes tau = max(t_f, 1/f); a grain makes elapsed / tau hops.

In the continuum limit this is diffusion with a position-dependent diffusivity
D(x) = l^2 / (4 tau) in Ito form, dn/dt = nabla^2 (D n), whose stationary
density is proportional to 1/D where grains move. Because the hop length grows
as Gamma^2 - 1, D falls to zero at the edge of the quiet band (Gamma <= 1):
grains gather along that edge and enter the band only by an overshooting hop,
so a line of grains is the quiet band's edges, which merge into one line when
the drive is strong and the band narrow (at 60 g peak at the antinodes the band
is a few millimetres wide). The pattern is therefore measured in a stated nodal
band (|W| at most 10 % of the plate's largest deflection), and the grains at
rest (Gamma <= 1) are counted apart. The pattern emerges progressively because
each grain needs many hops to reach the band. Grains
hopping over a free edge fall off and are counted as lost (a rimmed plate
reflects them).

Neglected and stated with every result: grain-grain collisions and the
granular layer's thickness, rolling and sliding friction drift (which in
reality also carry grains into the quiet band), the
deterministic drift from the local slope, air drag and the air streaming that
carries light powders to antinodes, and the grains' load on the plate
(one-way coupling, checked below). The model is validated on analytical
amplitude fields (its stationary distribution, its absorbing band, its
reproducibility from a seed) and then on computed plate modes (the grains end
within the computed nodal band, on the computed nodal line; the fraction
collected grows with time).

Energy: the drive's input power equals the plate's damping dissipation in the
steady state (both computed); the power the grains take from the plate
(the kinetic energy of each take-off per hop) is reported against the input
power. The model is one-way, so this ratio is its coupling error: above the
stated bound (1 %) the result is flagged as outside the model's validity.

### 4.3 The singing bowl and its water (stage 3)

**Wall (Level 1):** a revolved bowl profile (rim radius, height, wall
thickness varying along the profile, closed bottom), meshed with the layered
solid; free or resting on a soft support; modes classified by nodal diameters
(the singing modes are the (n, 0) modes, n >= 2) and the forced response to a
rim excitation (striking or rubbing is represented as a harmonic force at the
rim; the stick-slip of rubbing is not modelled).

**Water (Level 2):** with Resonant having no fluid dynamics, the first model is
a reduced one, labelled so: linear potential-flow surface waves of an inviscid
liquid of depth h in an idealized container whose wall at the waterline moves
with the computed wall velocity (radial displacement of the n-th wall mode),
with gravity and surface tension in the dispersion relation
omega^2 = (g k + sigma k^3 / rho) tanh(k h), viscous damping from the bulk and
the wall's boundary layer, and the added mass of the water on the wall (which
lowers the singing frequency; the shift is computed and reported). The onset of
nonlinear behaviour is identified by the model's own criteria: wave steepness
k A against its stated limit, and the parametric (Faraday) threshold of the
vertically accelerated surface near the wall (the damped Mathieu stability
boundary), reported as "the model predicts nonlinear behaviour above this
drive". Which mechanism (direct forcing at the drive frequency or parametric
waves at half of it) carries the energy for a given bowl is computed, not
assumed; the stage's request verifies the literature it relies on before using
it.

**Droplets (Level 3):** wave breaking, surface fracture, droplet detachment
and flight need a nonlinear free-surface solver (volume of fluid, level set or
boundary integral with topology change) that Resonant does not have. Until
one exists the demonstration shows the calculated surface and the predicted
onset, and states "droplet ejection: not calculated (deferred)". No droplet,
jet or splash is drawn.

### 4.4 The acoustic radiation force (stage 4, Level 2)

For a small sphere of radius a, density rho_p and compressibility kappa_p in a
fluid of density rho_0, sound speed c_0 and compressibility kappa_0 =
1/(rho_0 c_0^2), the time-averaged potential (Gor'kov) is

U = V_p ( f_1 kappa_0 / 2 <p^2> - 3 f_2 rho_0 / 4 <|v|^2> ),
f_1 = 1 - kappa_p / kappa_0, f_2 = 2 (rho_p - rho_0) / (2 rho_p + rho_0),

and F = -grad U. With peak phasors, <p^2> = |P|^2 / 2 and <|v|^2> = |V|^2 / 2;
grad U needs the gradients of |P|^2 and |V|^2, hence the second derivatives of
the field: the acoustics domain gains them (exact for monopoles), and the force
is a coupling adapter (RES-FPM-004). Whether a particle collects at pressure
nodes or antinodes follows from the sign of the contrast factor Phi = f_1 / 3
+ f_2 / 2 in a standing wave and from the full U elsewhere: it is never
assumed.

Validity, evaluated for every particle and refused or flagged outside it:
k a small (default limit 0.4, the limit is stated); the viscous boundary layer
delta = sqrt(2 nu / omega) small against a (default delta / a <= 0.1; outside
it the viscous correction is required and is not implemented, so the
configuration is refused); the field is not dominated by a travelling wave
(the travelling-wave scattering force, of order (k a)^6, is neglected and its
estimate is reported); the particle is a sphere. Reference: the closed form in
a one-dimensional standing wave p = P_0 cos(k z) cos(omega t), where
U = V_p E_ac (f_1 cos^2 kz - 3/2 f_2 sin^2 kz) and
F_z = 4 pi a^3 Phi k E_ac sin(2 k z), with E_ac = P_0^2 / (4 rho_0 c_0^2):
for Phi > 0 the stable positions are the pressure nodes, for Phi < 0 the
antinodes, and the trap stiffness there is 8 pi a^3 |Phi| k^2 E_ac.

**Status:** implemented by stage 4a (REQ-CHAT-20261130-013, RES-VMF-030..033):
`acoustics::FieldDerivatives` and `PlaneWaveEvaluator`, `coupling::RadiationForceModel`,
`docs/physics/ACOUSTIC_RADIATION_FORCE.md`. The image sources of a rigid plane and
trap finding are not part of it.

### 4.5 Particle dynamics (stage 4, Level 2)

m dv/dt = F_rad + F_drag + (m - m_f) g + F_contact, with the Stokes drag
6 pi mu a (u_f - v) (u_f = 0: streaming is neglected), a stated finite-Reynolds
correction when Re_p = 2 rho_0 |v| a / mu exceeds 1, gravity with buoyancy, and
a stiff repulsive contact between particles and with walls (Hertz law, the
dissipation of each collision counted). The overdamped limit (velocity =
force / drag coefficient) is used only when the particle response time
m / (6 pi mu a) is small against the time scale of the field change, and the
choice is stated. Trajectories are integrated (`dynamics/Integrators`, with a
step limited by the contact and trap stiffness) and written as a
`ParticleDataset`; nothing teleports. Energy: the work of the radiation force
equals the decrease of U along the path; drag and contact dissipation, kinetic
and gravitational energy close the ledger to the integration error. Two
reference regimes are carried:

- **air**, 40 kHz phased arrays facing each other, millimetre beads of
  expanded polystyrene (the levitation regime: inertial, weakly damped; the
  trap must hold the weight, which is computed and reported);
- **liquid** (water, and later a resin carrier for the consolidation question),
  megahertz fields, 10 to 100 micrometre polystyrene or silica particles (the
  overdamped regime).

### 4.6 Programmable trapping fields (stage 4)

Phased sources (the existing arrays and per-element overrides) produce the
field by free-field superposition; standing waves come from opposed arrays or
from a rigid wall represented by image sources (exact for an infinite rigid
plane, a stated idealization otherwise). Traps are the local minima of U
found from the computed field, with their stiffness (the Hessian of U) and
their depth against gravity and against the particles' thermal or drag
escape; multiple traps, varying intensity, phase and amplitude programs and
their reconfiguration are field programs (RES-FPM-006). The field and the
particles are shown together. A cross-check in a closed chamber uses the 3-D
FDTD solver (pressure) where the free field is not the right model.

### 4.7 Assembly and VMA-1 (stage 5)

A target is a set of positions with tolerances: a line, a ring, a square
lattice, a three-dimensional grid and a user-defined object. The field program
that moves particles towards them is calculated: stage 5 traps each particle
where it is and moves the traps to the targets of least travel, the phase-only
drive designed from the radiation force for the traps' positions at every update
(`docs/physics/ACOUSTIC_ASSEMBLY.md`); stage 7 adds the optimization adapter
around it (amplitudes, frequency, the assembly as objective, NSGA-II).
The trajectories are integrated, and the metrics are measured from the
trajectories: number of particles and size distribution, target-position
error, assembly time, collision count, trapping stability (stiffness,
depth, escape), particle loss, field intensity, radiation force, control energy
(the radiated acoustic power of the sources over time), dissipation, final
geometric deviation, and stability after field removal (section 6). **VMA-1**
assembles a small open lattice (recommended first: the eight corners of a cube
in the air regime from two opposed arrays) through the ten steps of the
request. If the field cannot hold the lattice, the number of particles is
reduced and the reduction reported; a failed assembly is reported as failed.

## 5. Inverse design (stage 7)

The question "what acoustic field assembles this?" is an optimization problem
in the existing framework, through a new adapter registered in
`coupling/OptimizationRegistry`. Stage 5 already designs the phase-only drive
for traps at given points by gradient descent on the Gor'kov force balance and
stiffness (`designDrive`, `docs/physics/ACOUSTIC_ASSEMBLY.md`); the adapter
builds on it. Variables: source phases and amplitudes (and
frequency, positions where the rig allows); objectives and constraints:
U and its Laplacian at the targets (trap strength), the force balance with
gravity, side traps, and, for the final check, the simulated assembly
(position error, time, collisions, stability) from the particle model. The
optimizer never assigns positions: every candidate is evaluated through the
field and the particle dynamics. Multiobjective runs use NSGA-II; infeasible
targets (traps closer than the field can resolve, weight above the trap force)
are reported as infeasible with the binding limit.

**Implemented** (REQ-CHAT-20261130-017, `docs/physics/TRAPPING_INVERSE_DESIGN.md`): the adapter
`acoustic.trapping` in `coupling/TrappingOptimization`.
- **Variables:** each array's amplitude, and the frequency where a range is given; the phases are
  designed inside each evaluation.
- **Models:** `trapping.gorkov` (the designed drive's traps) and `trapping.assembly` (the particles
  integrated).
- **Feasibility:** `trappingFeasibility` checks the resolution, the region, the model's validity and the
  trap force against the rated amplitude.
- **Template:** `acoustic.trapping.amplitudes`.

## 6. Fabrication: from assembly to permanent structure (stage 6)

There is **one** fabrication and consolidation architecture: the frame of
field-programmable matter engineering (Prompt 41, ADR-000287). This milestone
adds no second one. The request's six stages map onto its operations:

| Request stage | Operation (Prompt 41) | Computed here | Leaves |
|---|---|---|---|
| 1. particle transport | O1 transport | trajectories under the radiation force | moved |
| 2. particle positioning | O2 positioning | trap positions and errors | arranged, temporarily |
| 3. particle organization | O2 / O4 | the target metrics | arranged, temporarily |
| 4. contact and packing | O4 concentration and packing, O5 contact formation | contacts and their forces from the contact law | in contact, not bonded |
| 5. binding or consolidation | O7-O9 | **nothing**: no consolidation mechanism has a model (photopolymer cure, sintering, binding, gelation, polymerization, drying are research-only) | - |
| 6. final material formation | O10 | only for a modelled retaining mechanism | - |

The fabrication record is the process description of the frame: the
**feedstock** (particle material, size distribution, density, shape, acoustic
properties and contrast factors, carrier fluid or gas), the **field program**
(sources, field, trajectories, targets, assembly sequence), the
**consolidation** (mechanism, conditions, energy, time: "none modelled" until a
model exists) and the **final structure** (geometry, material distribution,
porosity and density where computed, provenance). Process state lives in
`materialstate`; a consolidated result would become a matter architecture with
its lineage; no process kind is added to `matter/Manufacturing` before it has a
model.

Every arrangement is labelled **temporary (held by the field)** unless a
modelled retaining mechanism holds it. "Stability after field removal" is
calculated, not asserted: with the field off the particles move under gravity,
buoyancy and drag; the time for the arrangement to leave its tolerance (a fall
in air, Stokes sedimentation in a liquid) is reported. No structural strength
or function is claimed without a material and mechanical model.

**Implemented** (REQ-CHAT-20261130-016, `docs/physics/FABRICATION_RECORD.md`):
- the record, `coupling/FabricationRecord`, written as `resonant.fabrication-record` v1;
- its acoustic adapter, `fabricationRecord` in `coupling/AcousticAssembly`;
- the stability after removal, `coupling/FieldRemoval`;
- the process state as a `materialstate` record of kind "process".

Consolidation is "none modelled", and a named mechanism is refused (RES-VMF-046).

## 7. Visualization, the Matter Fabricator Studio and Demo W (stages 2-9)

- **Data:** every view is a dataset of the visualization model computed by the
  models above (ADR-000248): the plate's deformed surface with the deflection
  field and the nodal band, grains as a `ParticleDataset` (representation
  "grain"), the bowl wall and the water surface as meshes with fields, the
  pressure and U as field grids, radiation forces as glyphs, particle
  trajectories, targets and assembly progress.
- **Application:** the existing `ParticleLayer` and `GlyphLayer` are wired
  into the viewport with frame playback (no second renderer); cinematic,
  engineering and analytical modes reuse those of the wave animation.
- **Studio:** the project extension `matterFabricator` with a service, a
  controller and a panel (`.ui` form) with the four experiments - Chladni plate,
  spouting bowl, acoustic matter sculptor, three-dimensional assembly - and
  the object-design view for target arrangements; save and reload through the
  project.
- **Demo W:** a Demo Studio profile and sequence with three acts, played by a
  `fabricator` action that, like the `animate` and `bell` actions, calculates
  in the background and then plays: every number it shows is calculated when
  it runs (`demos/README.md`). Storing precomputed results with the demo would
  change that rule and needs the owner's decision first. A headline element
  that would be a stand-in (for example droplets, which are Level 3) is not
  shown as a result: the act states what is not calculated.

**Implemented** (REQ-CHAT-20261130-018, `docs/physics/MATTER_FABRICATOR_STUDIO.md`):
- the extension `matterFabricator` and the four experiments, `coupling/MatterFabricator`: each the run of
  its stated model, with visualization datasets (grids, particles, outlines as lines) and a summary of the
  model, fidelity, quantities, validity and what is not calculated;
- `MatterFabricatorService` and the automation API's `MatterFabricatorService` with MCP tools;
- the panel (`.ui` form) with the target-design view, a background run, the run drawn by the viewport's
  layer stack (colour maps, contours, glyphs, particles, outlines; no second renderer) and its playback;
- the examples `examples/fabricator/vma-1.resonant` (the reference study's settings) and `studio.resonant`.

Deviations from the plan above: the plate is drawn flat with its acceleration as the colour map (not as a
deformed surface), the bowl's wall as lines and the water surface as a grid (not as meshes); the cinematic,
engineering and analytical modes are the layer stack's presets (`visualization/Presets.h`, the same layers and
renderers), chosen in the Studio's **Style**, rather than the wave animation's own modes, which belong to its
separate renderer.

**Implemented** (REQ-CHAT-20261130-019, `docs/demos/VIBRATIONAL_MATTER_FABRICATOR_DEMO.md`): Demo W, its project
`examples/fabricator/demo-w.resonant` and the `fabricator` action (`src/app/FabricatorPresentationController`):
the project's runs side by side in one background job, each shown through the Studio's controller with a panel of
the run's own quantities and played with a camera move; nothing is stored with the demonstration. The bowl's run
now draws its wall's motion (the driven mode on the inner surface, in the water's phase reference) beside the
water, the water on rings fine enough for its waves, and a session keeps a bowl's dry modes for its runs. The plate
is still drawn flat and the bowl's wall and water in their rest shape, their motion as colour.

## 8. Module placement (layering)

| Module | Adds | Stage |
|---|---|---|
| `mechanics` | the triangular plate element, outline meshing, the plate deflection inside an element, harmonic input and dissipated power | 2 |
| `acoustics` | second derivatives of the free-field transfer; image sources of a rigid plane | 4 |
| `coupling` | the Chladni plate (plate model, response, grain transport, ledgers, datasets); the singing bowl (wall, water model, ledgers); the radiation-force adapter; particle dynamics; trapping fields and assembly; VMA-1; the fabrication record into the frame of Prompt 41; the optimization adapter; the workspace document | 2-7 |
| `visualization` | nothing new beyond datasets and encodings | - |
| `services`, `automation_api` | the matter fabricator service | 8 |
| `src/render`, `src/app` | particle and glyph layers in the viewport, playback, the studio panel, the `fabricator` demo action | 8, 9 |
| `demos` | Demo W | 9 |

Physics domains do not include each other: the grain transport and the
particle dynamics combine mechanics or acoustics with particles and therefore
live in `coupling` (`tools/check_layering.py`).

## 9. Stage plan

| Stage | Content | Request |
|---|---|---|
| 1 | the audit, the fidelity levels, the models, the stage plan (this page), requirements, ADR | REQ-CHAT-20261129-004 |
| 2a | plates of any outline: the triangular Kirchhoff element, outline meshing, supports, harmonic power; closed-form references | REQ-CHAT-20261130-009 |
| 2b | grains on a vibrating plate: the transport model, the Chladni study, the plate-grain ledger, datasets | REQ-CHAT-20261130-010 |
| 3a | the singing bowl's wall: revolved bowl, closed bottom, modes and rim response | REQ-CHAT-20261130-011 |
| 3b | the bowl's water: the reduced surface-wave model, added mass, damping, nonlinear onset; droplets stated as deferred | REQ-CHAT-20261130-012 |
| 4a | the radiation force: field second derivatives, Gor'kov with validity and refusals, the 1-D reference | REQ-CHAT-20261130-013 |
| 4b | particle dynamics and trapping fields: force balance, regimes, contacts, traps, rigid wall images | REQ-CHAT-20261130-014 |
| 5 | assembly targets, reconfiguration, metrics, VMA-1 | REQ-CHAT-20261130-015 |
| 6 | the fabrication record and stability after field removal, into the frame of Prompt 41 | REQ-CHAT-20261130-016 |
| 7 | inverse design of the field | REQ-CHAT-20261130-017 |
| 8 | the Matter Fabricator Studio: viewport particle and glyph layers, playback, the panel, the service | REQ-CHAT-20261130-018 |
| 9 | Demo W and its on-screen verification | REQ-CHAT-20261130-019 |

Each stage is its own request with its requirements (added to RES-VMF), its
reference tests and its evidence.

## 10. Status

| Capability | Status |
|---|---|
| Rectangular plate modes and forced response | implemented (reused, Level 1) |
| Plates of other outlines | implemented, Level 1 (REQ-CHAT-20261130-009, `docs/mechanics/PLATE_OUTLINES.md`) |
| Grain transport, Chladni patterns | implemented, Level 2 (REQ-CHAT-20261130-010, `docs/physics/CHLADNI_PATTERNS.md`) |
| Revolved bowl wall modes | implemented, Level 1: a closed bowl of revolution, its modes classified, free or on a cushion, its response to a force at the rim (stage 3a, REQ-CHAT-20261130-011, `docs/physics/SINGING_BOWL.md`) |
| Water in the bowl | implemented, Level 2 reduced-order: waves, added mass, damping, the onsets of nonlinearity; droplets not calculated (stage 3b, REQ-CHAT-20261130-012, `docs/physics/BOWL_WATER.md`) |
| Droplets, breakup, wave breaking | Level 3: not calculated |
| Phased-array pressure and velocity fields | implemented (reused, Level 1) |
| Acoustic radiation force on small spheres | implemented (stage 4a, REQ-CHAT-20261130-013) |
| Particle dynamics, trapping | implemented, Level 2: phased arrays and rigid-wall images, programs, traps with stiffness and depth, the force balance, the overdamped limit where it holds, Hertz contact, the energy ledger, the air and liquid regimes (stage 4b, REQ-CHAT-20261130-014, `docs/physics/PARTICLE_DYNAMICS.md`) |
| Assembly, VMA-1 | implemented, Level 2: targets, field programs with drives designed from the radiation force at every update, metrics from the trajectories, stability after the field's removal, the VMA-1 study with its reductions (stage 5, REQ-CHAT-20261130-015, `docs/physics/ACOUSTIC_ASSEMBLY.md`) |
| Fabrication record, stability after removal | implemented: the frame's four-part record for an assembly (feedstock, field program, consolidation none modelled, final structure) with evidence origins, its process state in `materialstate`; the decay after removal (a fall in air, sedimentation in a liquid) with the one-dimensional reference; no consolidation mechanism recorded without its model (stage 6, REQ-CHAT-20261130-016, `docs/physics/FABRICATION_RECORD.md`) |
| Consolidation of an assembled structure | research-only (frame of Prompt 41) |
| Inverse design of trapping fields | implemented: the `acoustic.trapping` adapter (the arrays' amplitudes and, where allowed, the frequency; phases designed in each evaluation; no position a variable), the Gor'kov and assembly models, NSGA-II runs with the front checked by the assembly, infeasible targets with their binding limit (stage 7, REQ-CHAT-20261130-017, `docs/physics/TRAPPING_INVERSE_DESIGN.md`) |
| Matter Fabricator Studio | implemented: the extension `matterFabricator`, the four experiments as runs of their stated models with datasets and summaries, the service and automation API, the panel with the target-design view, the run drawn by the viewport's layer stack and played back, the VMA-1 example (stage 8, REQ-CHAT-20261130-018, `docs/physics/MATTER_FABRICATOR_STUDIO.md`) |
| Demo W | implemented: three acts on five runs calculated when it runs, the `fabricator` action, the verification of six of the runs' numbers, captures of every act looked at, the assets and the last stop of the standard tour (stage 9, REQ-CHAT-20261130-019, `docs/demos/VIBRATIONAL_MATTER_FABRICATOR_DEMO.md`) |

## 11. Literature named by this page

Named classical and review sources; none of them is registered in the
verified library of Prompt 41 by this page, and nothing here rests on a value
taken from them without the stage's own check: E. F. F. Chladni, *Entdeckungen
über die Theorie des Klanges* (1787); A. W. Leissa, *Vibration of Plates*,
NASA SP-160 (1969); L. P. Gor'kov, "On the forces acting on a small particle
in an acoustical field in an ideal fluid", Soviet Physics Doklady 6 (1962);
H. Bruus, "Acoustofluidics 7: The acoustic radiation force on small
particles", Lab on a Chip 12 (2012); J.-L. Batoz, K.-J. Bathe and L.-W. Ho,
"A study of three-node triangular plate bending elements", International
Journal for Numerical Methods in Engineering 15 (1980); T. B. Benjamin and
F. Ursell, "The stability of the plane free surface of a liquid in vertical
periodic motion", Proceedings of the Royal Society A 225 (1954); D. Terwagne
and J. W. M. Bush, "Tibetan singing bowls", Nonlinearity 24 (2011).
