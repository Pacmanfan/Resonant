# The Vibrational Matter Fabricator (RES-VMF)

**Owner of:** `RES-VMF-001..059`

**Request:** REQ-CHAT-20261129-004 (Prompt 40, the Vibrational Matter Fabricator:
stage 1 - the audit, the physical capability selection, the fidelity levels and
the stage plan). The stages that follow are their own requests
(REQ-CHAT-20261130-009..019) and extend this requirement file with the
requirements of what they implement.
**Decision:** ADR-000293. **Architecture:**
`docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md`.

**Builds on:** `mechanics.md` (the structural model, modal and harmonic
analysis), `electric_bell.md` (the revolved solid of the hand bell),
`acoustics.md` (sources, arrays, the free-field evaluator), `full_wave_acoustics.md`
(FDTD), `visualization.md` (particle datasets, the visualization data model),
`automation.md` (Demo Studio), `accounting.md` and `coupled_engine.md` (energy
ledgers), `optimization.md` (adapters, algorithms), `laboratory.md`, and the
field-programmable matter engineering of Prompt 41 (REQ-CHAT-20261129-005,
ADR-000287), whose fabrication and consolidation frame this milestone implements
its acoustic part into.

These requirements govern every stage of the milestone. They state no capability
that Resonant has: what exists is listed with its status in the architecture
(sections 2 and 10). Verification of this request is by documentation review and
the documentation audits (`scripts/doc_integrity.py`, `scripts/drift_detect.py`);
each later stage is verified by its own tests and reference results.

### RES-VMF-001 — The audit before the models

Before any model of the milestone is written, the existing infrastructure is
audited from the sources and their tests, and the result is kept current in
`docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md`: what each demonstration
reuses (structural modal and harmonic analysis, the revolved solid, the acoustic
evaluator and arrays, FDTD, particle datasets, the integrators, the visualization
engine, Demo Studio, the workspace pattern, the ledgers, optimization, the
laboratory), what is missing, and the model and stage that adds it. A solver
named in an earlier roadmap is not assumed to exist.

### RES-VMF-002 — Fidelity levels, labelled on every result

Every result of the milestone carries its fidelity level: Level 1 (an existing
validated solver used directly), Level 2 (a new reduced-order model with stated
assumptions, a run-time validity check, an independent reference and an energy
balance), or Level 3 (deferred: requirements and architecture only, nothing
calculated). The label names the model and, for Level 2, what it neglects. A
Level 2 or Level 3 result is never presented as a resolved multiphysics result.

### RES-VMF-003 — Calculated, never drawn

What a view or a demonstration shows of matter moving is calculated:
grains on a plate move by a transport model driven by the computed plate
displacement and are never placed on nodal lines; particles move by integrated
trajectories from a force balance with the computed radiation force and are
never placed at their targets or moved between them without a trajectory; a
fluid surface, jet or droplet is shown only where the fluid model calculated it.
A capability that is not calculated is stated as deferred where it would appear.

### RES-VMF-004 — Validity evaluated, refusal outside it

Each Level 2 model evaluates its validity conditions for the configuration it is
given and refuses a configuration outside them with the reason, or flags the
result when the condition is a stated bound rather than a limit of the
equations. In particular the Gor'kov radiation force is computed only for small
spheres (k a and the viscous boundary layer against the radius within stated
limits) in fields where the gradient force dominates; the direction of trapping
follows from the computed potential and the contrast factors, never from an
assumption that particles go to pressure nodes.

### RES-VMF-005 — Numerical integrity and independent references

Every model of the milestone documents its governing equations, assumptions,
boundary conditions, solver, resolution, time step, coupling, convergence and
limits in a physics page, and registers an independent reference (a closed form,
a published benchmark or an independent implementation) in the reference
registry (RES-REL-006). Plate modes are checked against closed forms on more
than one outline; the radiation force against the one-dimensional standing-wave
closed form; particle trapping and convergence to targets are tested, not
assumed. Results are reproducible from their inputs and stated seeds.

### RES-VMF-006 — Energy at every junction

Each demonstration keeps an energy ledger in the existing accounting
infrastructure: the drive's input, what each stage stores, transfers and
dissipates, and the residual of the balance. A one-way coupling reports the
power its downstream stage takes against the upstream stage's power as its
coupling error and flags the result above the stated bound. A balance that does
not close beyond its numerical error is a defect of the model, not a tolerance
to widen.

### RES-VMF-007 — One fabrication architecture; temporary is not permanent

The fabrication question (particle transport, positioning, organization, contact
and packing, binding or consolidation, final material formation) is implemented
into the fabrication and consolidation frame of field-programmable matter
engineering (Prompt 41, ADR-000287): process state in `materialstate`, a
consolidated result as a matter architecture with its lineage, process kinds in
`matter/Manufacturing` only with a model. No second fabrication representation is
created. An arrangement held only by the field is labelled temporary; it is
called permanent only with a modelled retaining mechanism; its stability after
the field is removed is calculated (fall or sedimentation under gravity,
buoyancy and drag); no strength or function is claimed without a material and
mechanical model.

### RES-VMF-008 — Reuse, not a second framework

The milestone extends the existing modules (the structural model and its
analyses, the acoustic evaluator, the visualization data model and renderer
layers, the project, services and Demo Studio, the ledgers, the optimization
framework) and places cross-domain code in `src/core/coupling`; it creates no
separate application framework, renderer, ledger or optimizer
(`tools/check_layering.py`).

### RES-VMF-009 — Demo W shows what its name promises

Demo W (the Vibrational Matter Fabricator) runs through Demo Studio and plays
results calculated when it runs, as every demonstration does; storing
precomputed results with a demonstration needs the owner's decision first. No
pre-positioned particle, artificial jet or droplet, or invented metric appears;
a headline element that the models cannot calculate is stated as not calculated
in its act, and the coordinator is told before the demonstration lands.

### RES-VMF-010 — Stages as requests

The milestone is delivered in the stages of the architecture (section 9), each
its own request with its requirements added to this file, its references, tests,
evidence and documentation, and its limitations stated in
`IMPLEMENTATION_STATUS.md`.

### RES-VMF-011 — Plates of any outline (REQ-CHAT-20261130-009)
The structural model carries a three-node triangular Kirchhoff plate element (the discrete Kirchhoff
triangle) with the rectangular element's dofs, supports, eigensolver and harmonic analysis: stiffness from
the edge-constrained quadratic slopes, translational mass from the reduced cubic, exact quadrature; it passes
the constant-curvature patch test and carries no energy in rigid motions.
*Verification:* `PlateTriangle.ReproducesConstantCurvatureAndRigidMotions`, `PlateOutlines.ATriangularPlateIsDrawnWithBothFacesAndItsOutline`.

### RES-VMF-012 — Outlines, meshing and supports
A plate's outline is a disc, a rectangle, a regular polygon, an equilateral triangle or a custom polygon;
polygons must be counter-clockwise and star-shaped about their centroid, and anything else is refused with
the reason. Edge conditions free, simply supported (deflection held) or clamped, per outline or per polygon
edge; point supports pin or clamp the nearest node, with its distance reported. The deflection anywhere on the
plate comes from the element's own interpolation.
*Verification:* `PlateOutlines.OutlinesThatCannotBeMeshedAreRefusedWithTheReason`, `PlateOutlines.SupportsHoldTheirNodesAndTheSamplerInterpolatesTheDeflection`.

### RES-VMF-013 — Plate modes against closed forms
Modes of plates of several outlines agree with closed forms computed independently of the solver: Navier's
simply supported rectangle, Lame's simply supported equilateral triangle, the clamped and the free circular
plate's Bessel equations, the cantilever square's classical coefficient; frequencies converge at second order.
*Verification:* `PlateOutlines.SimplySupportedSquareMatchesNavierAndTheRectangularElement`, `-SimplySupportedEquilateralTriangleMatchesLame`, `-ClampedCircleMatchesTheBesselRoots`, `-FreeCircleMatchesTheFreeEdgeEquationAndHasThreeRigidModes`, `-ACantileverSquareMatchesTheClassicalCoefficient`, `-FrequenciesConvergeUnderRefinement`.

### RES-VMF-014 — Steady-state power of a harmonic response
The mean input power of the forces, the mean dissipation of the damping (from the same dynamic stiffness the
analysis factorizes) and the mean kinetic and strain energies of a harmonic solution are reported; input and
dissipation agree in the steady state; modal-ratio damping, which has no matrix, is refused.
*Verification:* `HarmonicPower.TheInputPowerEqualsTheDampingDissipation`.

### RES-VMF-015 — Grains moved by the computed deflection (REQ-CHAT-20261130-010)
Grains on a vibrating plate move by the Level 2 hop-diffusion model driven by the computed deflection: at rest
where the peak acceleration is at most one g, otherwise a ballistic hop with the take-off speed of the plate,
a stated horizontal ratio and a random direction; free edges lose grains (counted), a rim keeps them. The
model's closed forms hold: the hop formulae, the free diffusivity l^2 / (4 tau), the stationary density 1/D.
*Verification:* `ChladniGrains.NothingMovesWhereThePlateStaysBelowOneG`, `ChladniGrains.HopsFollowTheBallisticFormulaeAndDiffuseWithLSquaredOverFourTau`, `ChladniGrains.TheStationaryDensityIsInverselyProportionalToTheDiffusivity`, `ChladniGrains.TheSameSeedGivesTheSameGrainsAndFreeEdgesLoseThem`.

### RES-VMF-016 — The pattern emerges on the computed nodal lines
From a uniform layer the grains collect progressively in the nodal band of the computed deflection (|W| at most
a stated fraction of the largest), on the computed nodal lines; the collected fraction and the fraction at rest
are reported per frame against the band's area share; nothing places a grain on a line.
*Verification:* `ChladniGrains.GrainsCollectProgressivelyInTheQuietBandOfAnAnalyticalMode`, `ChladniPlate.GrainsCollectOnTheComputedNodalLine`.

### RES-VMF-017 — Geometry and frequency decide the pattern
The same frequency on different outlines gives different patterns; changing the driven mode reorganizes the
grains from the previous pattern.
*Verification:* `ChladniPlate.TheSameFrequencyGivesDifferentPatternsOnDifferentOutlines`, `ChladniPlate.AChangeOfModeReorganizesTheGrains`.

### RES-VMF-018 — The plate-grain ledger
The input power equals the plate's dissipation; the grains' take-off power is reported against it as the
one-way coupling error, the ledger closes only within the stated bound, and a result above it is flagged.
*Verification:* `ChladniPlate.TheEnergyBalanceClosesAndTheOneWayCouplingErrorIsReported`.

### RES-VMF-019 — Grains as data that say what they are
The grains are a simulated particle dataset (representation "grain") with their state and local peak
acceleration, the fidelity label and the model's assumptions; a run that cannot be computed is refused.
*Verification:* `ChladniPlate.TheGrainsAreAParticleDatasetThatSaysWhatTheyAre`, `ChladniPlate.WhatCannotBeComputedIsRefused`.

### RES-VMF-020 — The singing bowl's wall (REQ-CHAT-20261130-011)
A bowl of revolution is described by its rim radius, its height, the radius of a flat base joined to a quarter
ellipse rising to the rim (or a meridian given point by point from the bottom's centre), a wall thickness that
varies linearly along the meridian from the bottom to the rim, its material and its loss factor. Its bottom is
closed: the meridian starts on the axis, the elements around the centre collapse into wedges and their nodes
merge. It is meshed with the layered solid's 20-node elements, two or more through the wall. Anything that
cannot be such a bowl is refused with the reason (a base wider than the rim, an open bottom, a wall thicker than
a quarter of the rim radius, one element through the wall, a count around that is not a multiple of 8). A bowl
is written and read as `resonant.singing-bowl` version 1.
*Verification:* `SingingBowl.WhatCannotBeABowlIsRefusedAndABowlIsWrittenAndRead`, `SingingBowl.TheBowlsModesAreClassifiedAndItsSingingModesComeInPairs` (the mesh's mass against Pappus's theorem on the wall's section).

### RES-VMF-021 — The closed bottom and the thin-wall limits against independent references
The revolved wall reproduces references computed independently of the solver: a flat disk revolved from its
centre and clamped at its rim gives the clamped circular plate's frequencies from the roots of the Bessel
equation (within 0.3 %); a short ring of square section gives the thin ring's in-plane bending with E I (within
0.5 %), distinct from the plate value; a free open cylinder gives Love's inextensional shell modes with the plate
stiffness D (within 0.5 %), distinct from E I. The mesh keeps every element within about five wall thicknesses
along and around, where the 20-node elements through a thin curved wall stay free of locking
(REQ-CHAT-20261130-022).
*Verification:* `SingingBowl.TheClosedRevolvedBottomIsTheClampedCircularPlate`, `SingingBowl.AShortRingIsTheThinRingAndALongCylinderTheShell`.

### RES-VMF-022 — The bowl's modes, classified
The bowl's modes come from the finite-element eigenproblem, each classified by the motion of its rim: its
kind (bending, torsional, axial), its nodal diameters n (the dominant circumferential harmonic) and its nodal
circles m (the sign changes of the wall's normal displacement along the meridian). Modes in which the bowl moves
as a body (rigid, or on its support) are told apart by their mass-weighted share in the six rigid motions; modes
with n > 0 are reported as degenerate pairs. The singing modes are the lowest (n, 0) bending mode of each
n >= 2, rising with n. The default mesh's singing frequencies are within 0.3 % of a mesh half as fine again
along and around; a mesh whose elements are longer than five wall thicknesses carries a warning.
*Verification:* `SingingBowl.TheBowlsModesAreClassifiedAndItsSingingModesComeInPairs`, `SingingBowl.TheSingingFrequenciesChangeLittleWithTheMesh`.

### RES-VMF-023 — Free or resting on a cushion
The bowl is free (six rigid modes at zero frequency) or rests on a cushion: springs along the axis (and a
stated fraction sideways) under the outer face of the bottom within the cushion's radius, of a stated total
stiffness spread in proportion to each node's radius. On a soft cushion the body modes rise from zero, one of
them the bounce at sqrt(k / M), and the singing modes and the rim response are those of the free bowl. The
structural model carries such grounded springs on Solid and Solid20 models, on the translations only; a
rotational stiffness on a solid's node is refused.
*Verification:* `SingingBowl.OnASoftCushionTheBowlBouncesSlowlyAndSingsAsWhenFree`, `SingingBowl.ASolidModelsSpringsActOnItsTranslationsOnly`.

### RES-VMF-024 — The steady response to a force at the rim
A harmonic force at one point of the rim, radial (a strike) or tangential (along the rim, as a rubbing stick
drags it), drives the bowl with the wall's loss factor, directly (sparse LU) or by modal superposition. The rim's
radial displacement is reported at the drive point and 45 and 90 degrees round; the direct solution reports
the force's mean input power and the damping's dissipation, which agree in the steady state. At the (2, 0)
frequency the rim shows that mode's shape (a node at 45 degrees, the opposite motion at 90). Striking and
rubbing are represented as a force of one frequency: their contact and stick-slip are not modelled, and the
results say so with the fidelity label.
*Verification:* `SingingBowl.TheRimResponsePeaksAtTheSingingModeAndItsPowerBalances`.

### RES-VMF-025 — The water in the bowl, a labelled reduced model (REQ-CHAT-20261130-012)
Water in a singing bowl (RES-VMF-020) is a Level 2 reduced-order linear model, labelled so on every
result, driven by the bowl's computed wall: the liquid's density, surface tension, viscosity, gravity and
surface condition (inextensible, the default, or clean) and a fill depth below 95 % of the bowl's height. A
bowl whose meridian does not rise steadily outwards, a fill outside it, a driven mode other than an (n, 0)
mode with n >= 2, a wave that cannot oscillate and a water section that cannot be seen whole from its
surface's centre are refused with the reason. Droplet ejection, wave breaking and surface fracture are Level
3 and stated "not calculated". The literature the model relies on was checked before use (Terwagne and Bush,
Nonlinearity 24 (2011) R51; Lamb; Benjamin and Ursell; Havelock), and each formula taken from it is
verified by an independent computation.
*Verification:* `BowlWater.WhatCannotBeComputedIsRefused`, `BowlWater.TheWaterLowersTheSingingFrequencyAndTheModelStatesItsOnsets`.

### RES-VMF-026 — Capillary-gravity waves and their viscous damping
Surface waves follow omega^2 = (g k + sigma k^3 / rho) tanh(k h), with the minimum phase speed (4 g sigma /
rho)^(1/4) and the deep, shallow and capillary limits. Their damping is the root of the exact linearized
Navier-Stokes dispersion relation of a deep free surface, clean or inextensible, which tends to Lamb's 2 nu k^2
and k sqrt(nu omega) / (2 sqrt 2) where those limits hold, and carries the next term (about 5 % for water at
the bowl's wavelengths).
*Verification:* `BowlWater.TheDispersionRelationHasItsClosedFormLimits`, `BowlWater.TheViscousDampingIsLambsForACleanAndForAnInextensibleSurface`.

### RES-VMF-027 — The added mass of the water and the frequency drop
The water's added mass on each singing mode comes from the potential flow in the bowl's own section below the
waterline, driven by the computed normal motion of the wall (the mode's n-th harmonic), the free surface at
zero potential; the wet frequency is f_dry / sqrt(1 + mu). The potential flow agrees with the analytic flow in
a cylindrical container within 0.5 % and with the two-dimensional interior limit rho pi R^2 / n. More water
lowers the note; French's relation as Terwagne and Bush quote it is reported beside the computed drop.
*Verification:* `BowlWater.TheAddedMassMatchesThePotentialFlowInACylinder`, `BowlWater.TheWaterLowersTheSingingFrequencyAndTheModelStatesItsOnsets`.

### RES-VMF-028 — The direct waves and the water's share of the energy
The wall at the waterline makes waves at the singing frequency of Havelock's piston amplitude (twice the
wall's motion in deep water, k h in shallow water), across an idealized cylindrical container of the
waterline's radius, damped by their viscous decay. The power they take equals the flux the wall sends into
them (within the reflections, 10 %); the wall's Stokes boundary layer, from the potential flow's slip along the
wetted wall, is added. The energy ledger of the singing mode at a stated rim amplitude closes: the input
sustains the wall's, the waves' and the boundary layer's losses, and the water's loss factor is reported.
*Verification:* `BowlWater.HavelocksPistonGivesTwiceItsStrokeInDeepWaterAndKhInShallow`, `BowlWater.TheWallsBoundaryLayerUsesTheFlowsSlipOnTheWall`, `BowlWater.TheWaterLowersTheSingingFrequencyAndTheModelStatesItsOnsets`.

### RES-VMF-029 — The onset of nonlinear behaviour, by the model's own criteria
Two criteria, each as a rim amplitude: the direct waves' steepness k A against a stated limit, and the
parametric (Faraday) instability of waves at half the singing frequency forced at the waterline (Benjamin and
Ursell's Mathieu equation with the waves' viscous damping, Gamma_F = 4 beta (1 + 1/Bo) / omega_F, Gamma = X
omega^2 / g). The threshold agrees with Floquet integration of the damped Mathieu equation; for an
inextensible surface it lies within 15 % of Terwagne and Bush's measured onset in water-filled bowls from 144 to
300 Hz, a clean surface's being 2 to 3.2 times lower. Which criterion is reached first is computed, and above
it the result reads "the model predicts nonlinear behaviour above this drive".
*Verification:* `BowlWater.TheDampedMathieuThresholdMatchesFloquetIntegration`, `BowlWater.TheFaradayOnsetLiesBetweenItsBoundsAndNearTerwagneAndBushsMeasurement`, `BowlWater.TheWaterLowersTheSingingFrequencyAndTheModelStatesItsOnsets`.

### RES-VMF-030 — Second derivatives of the acoustic field (REQ-CHAT-20261130-013)
The acoustics domain gives the complex pressure with its gradient and its matrix of second derivatives at
any point: the free-field transfer of a point source in closed form, exact for omnidirectional sources (for a
directional source the directivity's angular derivatives are not included and the result says it is not
exact), summed over the sources by the field evaluator; and a superposition of plane waves, which gives the
one-dimensional standing wave. Inside a source's near-source limit the derivatives are not given and the
sample is flagged; an evaluator without particle velocity (the Kirchhoff reflector) offers none.
*Verification:* `FieldDerivatives.TheSecondDerivativesOfAMonopoleAreTheClosedFormAndSatisfyHelmholtz`, `FieldDerivatives.ASuperpositionMatchesFiniteDifferencesAndDirectionalSourcesAreNotExact`, `FieldDerivatives.TwoCounterPropagatingPlaneWavesAreTheStandingWave`.

### RES-VMF-031 — The Gor'kov potential and force on a small sphere
For a small sphere (radius, density, compressibility) in a carrier fluid (the acoustic medium with its
viscosity), the radiation-force adapter computes the contrast factors f1 = 1 - kappa_p / kappa_0,
f2 = 2 (rho_p - rho_0) / (2 rho_p + rho_0) and Phi = f1 / 3 + f2 / 2, the time-averaged potential
U = V_p (f1 kappa_0 <p^2> / 2 - 3 f2 rho_0 <|v|^2> / 4) and the force -grad U from the field's second
derivatives, the trap stiffness (the Hessian of U, by central differences of the exact force with a stated
step), and reports beside them the neglected travelling-wave scattering force estimated along the active
intensity. Where a particle collects follows from the computed potential, never from an assumption.
*Verification:* `RadiationForce.ContrastFactorsFollowTheirDefinitionsAndThePublishedValues`, `RadiationForce.TheOneDimensionalStandingWaveMatchesTheClosedForm`.

### RES-VMF-032 — Validity evaluated, configurations outside it refused
The adapter refuses, with the reason and the value: k a above its stated limit (0.4); a viscous boundary
layer sqrt(2 nu / omega) above its stated fraction of the radius (0.1; the viscous correction is not
implemented); a particle that is not a sphere (aspect ratio beyond 1.05); a field without exact second
derivatives (directional sources, reflectors) or of another medium or frequency; and a region whose
travelling-wave scattering estimate exceeds the stated fraction (0.1) of its largest gradient force.
*Verification:* `RadiationForce.ConfigurationsOutsideTheValidityAreRefusedWithTheReason`, `RadiationForce.ATravellingWaveIsRefusedAndItsForceEstimateIsKingsResult`.

### RES-VMF-033 — References: the standing wave and the trap stiffness
In the one-dimensional standing wave p = P0 cos(k z) cos(omega t) the potential is
V_p E_ac (f1 cos^2 kz - 3/2 f2 sin^2 kz) and the force 4 pi a^3 Phi k E_ac sin(2 k z), with
E_ac = P0^2 / (4 rho_0 c_0^2); particles with Phi > 0 collect at the pressure nodes and with Phi < 0 at the
antinodes, where the trap stiffness is 8 pi a^3 |Phi| k^2 E_ac. Both hold for plane waves and for two
distant opposed point sources (the free-field second derivatives); the reference is registered (RES-REL-006).
*Verification:* `RadiationForce.TheOneDimensionalStandingWaveMatchesTheClosedForm`, `RadiationForce.TheTrapStiffnessIsEightPiACubedPhiKSquaredEac`, `RadiationForce.TwoDistantOpposedMonopolesGiveTheStandingWaveForce`.

### RES-VMF-034 — Programmable trapping fields (REQ-CHAT-20261130-014)
A trapping field is made by planar phased arrays of omnidirectional point sources at one frequency, each
element with its own amplitude and phase, by free-field superposition; a rigid wall adds each element's
mirror image (exact for an infinite rigid plane, a stated idealization otherwise), and an element behind
the wall is refused. A trap is programmed by a point and a phase signature: a focus (every element arrives
in phase there) or a node (the elements on one side of a plane through the point in antiphase); several
traps by phase-only superposition of their drives, each trap with its own phase. Because equal phases can
cancel (a node trap half a wavelength above another between opposed arrays), the traps' phases and weights
can be balanced by iterative backpropagation with their signatures (REQ-CHAT-20261130-015). A phase-only
drive can also be designed for traps at given points from the radiation force: the net force (Gor'kov's and
the buoyant weight) minimised and the stiffness's eigenvalues maximised at every point, with the analytic
gradient, the design's force being the radiation model's (REQ-CHAT-20261130-015). A program is a sequence of
steps over which the traps move linearly (their phases the shorter way round) and the amplitude changes; the
array updates at a stated rate and the field is constant between updates.
*Verification:* `TrappingField.ARigidWallsImagesGiveZeroNormalVelocityAndTwiceThePressure`, `TrappingField.AFocusArrivesInPhaseAndANodeCancelsBetweenOpposedArrays`, `ParticleDynamics.AMovingTrapCarriesBeadsAndTheLedgerCloses`, `AcousticAssembly.BalancedTrapsShareTheDriveInsteadOfCancelling`, `AcousticAssembly.DesignedDrivesFormTheTrapsWhereSuperpositionCannot`.

### RES-VMF-035 — Traps found from the computed potential
Traps are the local minima of the particle's total potential (Gor'kov's U and the buoyant weight's) over a
region of one, two or three dimensions, found on a grid and refined by Newton's method with the Hessian. Each
trap reports its stiffness (eigenvalues and axes), natural frequencies and damping ratios, its depth (the
lowest barrier, over a saddle inside the region or through its edge, by a watershed on the grid, to the grid's
resolution), the largest upward radiation force with which it holds the weight and their ratio, the uniform
carrier flow that pushes the particle out along its weakest axis, and the depth against k_B T. In the
one-dimensional standing wave with gravity the equilibria, stiffness, holding force and barrier match the
closed form; the reference is registered (RES-REL-006).
*Verification:* `TrappingField.TrapsInAStandingWaveWithGravityMatchTheClosedForm`, `TrappingField.OpposedArraysHoldABeadAndTheTrapFollowsItsTarget`.

### RES-VMF-036 — The force balance of a particle
A particle moves under (m + m_a) dv/dt = F_rad + F_drag + (m - m_f) g + F_contact: the radiation force of the
field acting at the time (RES-VMF-031), the Stokes drag with Schiller and Naumann's stated finite-Reynolds
correction (refused above Re = 800), the buoyant weight and the added mass rho_f V / 2; the carrier is at rest
(streaming and hydrodynamic interaction neglected, stated). A particle that leaves the region or enters a
source's near-source limit is lost and reported. The inertial integration is adaptive (Dormand-Prince) with
sub-intervals short against the particles' motion, the trap's period and each collision; nothing teleports.
*Verification:* `ParticleDynamics.ATrappedBeadOscillatesAtTheTrapsFrequencyAndDecaysByItsDrag`, `ParticleDynamics.WhatCannotBeComputedIsRefused`.

### RES-VMF-037 — The overdamped limit, used only where it holds
The overdamped limit, v = F / (6 pi mu a f(Re)), is used only when the particle's response time
(m + m_a) / (6 pi mu a) is below a stated fraction (0.05) of the time over which the force on it changes (the
drag over the field's stiffness, and the field's update interval); the choice and its numbers are stated, and
the overdamped limit is refused where it does not hold. It reproduces Bruus's closed-form acoustophoresis
trajectory and agrees with the inertial integration in the liquid regime.
*Verification:* `ParticleDynamics.TheOverdampedLimitFollowsTheAnalyticAcoustophoresis`, `ParticleDynamics.WhatCannotBeComputedIsRefused`.

### RES-VMF-038 — Contact between particles and with walls
Particles touch each other and rigid planes by Hertz's law with Tsuji's dashpot, whose coefficient is
computed so that a collision restores the stated coefficient of restitution at every impact speed; the contact
never pulls and has no friction; each collision is counted and its dissipation is in the ledger. An elastic
collision lasts Hertz's time and reaches Hertz's overlap; a bead dropped on a wall rebounds to e^2 times its
height. In the overdamped limit the contacts are elastic and resolved implicitly at short intervals.
*Verification:* `ParticleDynamics.HertzCollisionsLastHertzsTimeAndRestoreTheirRestitution`, `ParticleDynamics.ABeadDroppedOnAWallReboundsToESquaredItsHeight`, `ParticleDynamics.OverdampedParticlesMeetAtTheNodeWithoutOverlapping`.

### RES-VMF-039 — The energy ledger, the trajectories and the two regimes
Every run closes an energy ledger: the change of the kinetic, radiation, gravitational and contact elastic
energies equals the field's work at its updates less the drag and contact dissipation, and the residual is
reported. The trajectories are a simulated particle dataset with persistent identity, the speed and the
radiation force per frame. Two reference regimes are carried: air (40 kHz opposed arrays, millimetre expanded
polystyrene beads, inertial, the weight held and reported) and liquid (water, megahertz, 10 to 100 micrometre
polystyrene or silica, overdamped).
*Verification:* `ParticleDynamics.AMovingTrapCarriesBeadsAndTheLedgerCloses`, `ParticleDynamics.OverdampedParticlesMeetAtTheNodeWithoutOverlapping`, `TrappingField.OpposedArraysHoldABeadAndTheTrapFollowsItsTarget`.

### RES-VMF-040 — Assembly targets (REQ-CHAT-20261130-015)
A target arrangement is a set of positions with a tolerance: a line, a ring, a square lattice, a
three-dimensional grid or a user-defined object, which can be turned, scaled and shifted, and written and read
as `resonant.assembly-target` version 1. A target without positions or tolerance, or with two positions closer
than a particle's diameter, is refused.
*Verification:* `AcousticAssembly.TargetsHaveTheirShapes`, `AcousticAssembly.WhatCannotBeAssembledIsRefused`.

### RES-VMF-041 — Field programs that assemble and reconfigure
Particles are assembled through the physical model, never placed: each particle is trapped where it is (a drawn
start is redrawn, a stated number of times, until the field can capture it), assigned the target of least total
squared travel (the Hungarian method, checked against every permutation), and the traps move along straight
lines to the targets, hold, move to a reconfigured arrangement of the same count, hold, and the field is ramped
down and switched off; the particles are integrated through the whole program (RES-VMF-036..039). At every
update of the array the drive is designed for the traps' positions then (RES-VMF-034), warm-started from the
update before; the traps found at the start, the targets and the reconfigured targets are reported with their
distances. More particles than target positions, or a reconfiguration of another count, is refused.
*Verification:* `AcousticAssembly.TheAssignmentIsTheLeastTravelAgainstEveryPermutation`, `AcousticAssembly.DesignedDrivesFormTheTrapsWhereSuperpositionCannot`, `AcousticAssembly.ABeadIsCarriedToItsTargetAndFallsWhenTheFieldIsOff`, `AcousticAssembly.WhatCannotBeAssembledIsRefused`, `AcousticAssembly.Vma1AssemblesAnOpenLatticeOrReducesTheCount`.

### RES-VMF-042 — Assembly metrics measured from the trajectories
Every assembly reports, from its trajectories and fields: the number of particles and their size distribution,
the target-position errors, the assembly time and order, the collisions, the trapping stability (the traps of
the holding field at the targets: stiffness, holding ratio, depth), the particles lost, the field's pressure and
energy density at the targets, the largest radiation force, the control energy (the acoustic power the sources
radiate, mutual radiation included, over the program, checked against the intensity through a far sphere), the
dissipation, the final geometric deviation (after the best rigid alignment) and the reconfiguration's errors.
*Verification:* `AcousticAssembly.TheRadiatedPowerIsTheIntensityThroughAFarSphere`, `AcousticAssembly.TheAlignedDeviationRemovesARigidMotionAndKeepsTheRest`, `AcousticAssembly.ABeadIsCarriedToItsTargetAndFallsWhenTheFieldIsOff`.

### RES-VMF-043 — Assembled is not stable: the field removed
The stability after the field is removed is calculated, not asserted: the run continues with the field off, or
an arrangement is released where the field leaves it (REQ-CHAT-20261130-016), and the particles move under
their buoyant weight, added mass, drag and contacts - a fall in air, sedimentation in a liquid, a rise when
lighter than the carrier. Reported: when each particle leaves its tolerance about its target and when the
arrangement does (the first), the one-dimensional reference with the same forces (Stokes's settling speed and
the terminal speed with the finite-Reynolds drag where overdamped), and the shape's deviation after the best
rigid alignment then (a uniform fall keeps the shape while losing the place). An arrangement that leaves is
labelled temporary (held by the field); one that stays for the computed time (resting on a support, neutrally
buoyant) is stable for that time only and stated as not bonded. Hydrodynamic interaction between particles,
Brownian motion and convection are not modelled and are stated so.
*Verification:* `AcousticAssembly.ABeadIsCarriedToItsTargetAndFallsWhenTheFieldIsOff`, `AcousticAssembly.Vma1AssemblesAnOpenLatticeOrReducesTheCount`, `FieldRemoval.AnArrangementInAirFallsAsTheOneDimensionalFallAndKeepsItsShape`, `FieldRemoval.AnArrangementInWaterSedimentsAtItsSettlingSpeed`, `FieldRemoval.OnAFloorTheArrangementStaysButIsNotBonded`.

### RES-VMF-044 — The VMA-1 reference study
VMA-1 assembles a small open lattice of expanded polystyrene beads in air between two opposed 40 kHz arrays of
16 x 16 elements: the eight corners of a cube of side one wavelength (on node planes), reconfigured by an eighth
of a turn about the vertical. When the lattice cannot be
assembled under the model, the particle count is reduced (a regular tetrahedron of alternate corners, a pair,
one) and every attempt is reported with its verdict; a failed assembly is never reported as assembled. The
study reports the request's ten steps from the run - the disordered start, the field, the traps formed, the
movement, the assembly order, the reconfiguration, the final geometry, the field's removal, the stability
assessment, and consolidation stated as not performed (no validated model) - with the metrics of RES-VMF-042,
and states the difference between the pattern held by the field and a stable material structure.
*Verification:* `AcousticAssembly.Vma1AssemblesAnOpenLatticeOrReducesTheCount`.

### RES-VMF-045 — The fabrication record (REQ-CHAT-20261130-016)
An assembly is recorded as the fabrication record of field-programmable matter engineering (RES-FPM-011,
RES-VMF-007), whose four parts are the stable interface: the feedstock (the particle material, count, shape and
values - radius, density, compressibility, the acoustic contrast factors, the contact restitution - and the
carrier's density, sound speed and viscosity); the field program (each phase a step with the frame's operation
it performs - capture and hold O2 positioning, moves O1 transport, ramp down and off field removal - its
results at its end, the model that computed them and its validity, and the energy the sources radiate in it,
the steps summing to the run's control energy); the consolidation; and the final structure (the particles'
positions at the end of the last hold, their materials and radii, the packing fraction where computed, the
label, the stability after removal of RES-VMF-043, the provenance). Every value carries its evidence origin -
stated, simulated or measured (RES-FPM-013) - and its source. The record is written and read as
`resonant.fabrication-record` version 1, and its process state as a `materialstate` record of kind "process"
whose positions are reversible and which has nothing to commit. The record's parts are physics-free; the
acoustic content stays with the adapter that computed it (`coupling::runAssembly`), which the record names. The
VMA-1 study carries its record.
*Verification:* `FabricationRecord.AnAssemblyIsRecordedInTheFourPartsAndReadsBack`, `AcousticAssembly.Vma1AssemblesAnOpenLatticeOrReducesTheCount`.

### RES-VMF-046 — No consolidation mechanism without its model
The consolidation is "none modelled", with the statement that no consolidation mechanism has a validated model
and the arrangement is not bonded. A named mechanism - photopolymer cure, photopolymerization, thermal cure,
sintering, binding, gelation, polymerization, crosslinking, drying, welding, electrodeposition, compaction - is
refused as research-only, and any other name as not modelled. A record is refused, built or read, when it
claims a consolidation other than none, labels its structure permanent, consolidated, bonded or a stable
material without a modelled retaining mechanism, labels an arrangement that leaves its tolerance without the
field as anything but a temporary arrangement held by the field, contains a bonding, sintering, curing or
consolidation step (O7-O10) or an operation outside the frame's, names no model for a step, or gives an
evidence origin other than stated, simulated or measured. No process kind is added to `matter/Manufacturing`.
*Verification:* `FabricationRecord.NoConsolidationMechanismWithoutItsModel`.

### RES-VMF-047 — An optimization adapter for trapping fields (REQ-CHAT-20261130-017)
The optimization framework has an adapter, `acoustic.trapping`, registered in `coupling/OptimizationRegistry`,
that designs the drive of two opposed phased arrays for target trap positions. Its variables are what the rig can
set: each array's element amplitude (up to the elements' rated drive) and, only where the configuration gives a
frequency range, the frequency. The element phases are designed for the targets inside every evaluation (the
phase-only design of RES-VMF-034: the Gor'kov force balance with the buoyant weight and the stiffness's
eigenvalues), so a candidate is a drive the arrays can be programmed with. No variable is a particle or trap
position: the traps are found in the computed field and the assembly model integrates the particles from their
start. Two models: `trapping.gorkov` (the designed drive's traps at the targets - position error, equilibrium
offset, weakest stiffness eigenvalue, smallest holding ratio and depth, side traps near the targets, peak pressure,
radiated power) and `trapping.assembly` (also the particles integrated through capture, move and hold with the
drive designed at every update - position errors, assembly time, particles placed and lost, collisions, control
energy, holding stiffness). An unknown binding is not a design; a configuration that cannot be stated is refused.
*Verification:* `TrappingOptimization.TheAdapterDesignsTheDriveAndNeverAssignsAPosition`.

### RES-VMF-048 — Multiobjective inverse design
Multiobjective runs use NSGA-II over the adapter's quantities: the radiated power against the weakest trap's
stiffness, and on the assembly model the assembly time against the control energy with the position error
constrained (position error, stability, collisions and energy are all objectives or constraints a problem can
choose). The Pareto front is checked by the assembly model (the problem's validation model). A template
(`acoustic.trapping.amplitudes`) states the first trade for two traps of the reference levitator.
*Verification:* `TrappingOptimization.MultiobjectiveRunsTradeTheDriveAgainstStiffnessAndAssembly`.

### RES-VMF-049 — Infeasible targets reported with their binding limit
Before any search the targets are checked, and each violated limit is reported with the targets it concerns, its
value, its bound and a statement:
- resolution: two targets closer than half the shortest wavelength the frequency can take;
- region: a target less than half a wavelength in front of an array or beside its aperture;
- validity: the particle outside the radiation model's validity at a frequency the problem can take;
- trap force: the buoyant weight above the largest holding force of a trap designed at the target alone at the
  elements' rated amplitude, with the amplitude it would need (a necessary condition: several traps share the
  drive).
The adapter requires every problem to hold the targets feasible and every target holding its particle, so no
candidate of infeasible targets, and no drive that does not hold every particle, is reported as feasible.
*Verification:* `TrappingOptimization.InfeasibleTargetsAreReportedWithTheirBindingLimit`.

### RES-VMF-050 — The Studio's experiments kept in the project (REQ-CHAT-20261130-018)
A project keeps the Matter Fabricator Studio's experiments and target designs in the extension `matterFabricator`
(format `resonant.matter-fabricator-workspace`, version 1; `coupling/MatterFabricator`). An experiment has an id,
a name, one of four kinds - `chladni` (grains on a vibrating plate), `bowl` (water in a singing bowl), `sculptor`
(particles held and moved between two patterns by an acoustic field), `assembly` (a target arrangement assembled
in three dimensions) - and the parameters that differ from its kind's stated defaults; a target design is a line,
ring, square lattice, grid or a free arrangement of positions (`object`), with a tolerance. The workspace is saved
and reloaded with the project unchanged; an empty one leaves no extension; an unknown format, an unknown kind, a
duplicate or empty id and a target that cannot be built are refused with the reason.
*Verification:* `MatterFabricator.TheWorkspaceIsKeptInTheProjectAndReadBack`.

### RES-VMF-051 — Every experiment is the stated model's run
A run of an experiment is the run of the existing model of its kind with the experiment's settings, and nothing
else: the Chladni plate (RES-VMF-002..011: the plate's modes and harmonic response, the grains moved by the computed
deflection; a mode number drives at the plate model's own frequency, the force scaled to the stated peak
acceleration), the singing bowl with water (RES-VMF-018..029: the wet singing mode and the surface waves at a stated
rim amplitude or a fraction of the first onset), and the sculptor and the assembly (RES-VMF-034..046: two opposed
arrays, the drive designed at every update, the particles integrated from a disordered start, never placed). Each
run gives the datasets of the visualization model (RES-VIS: grids of the peak acceleration and deflection, the
water surface over the drive's periods, the pressure amplitude and the radiation force on a plane at the program's
updates, the grains' and particles' trajectories, outlines, arrays and targets as lines), each with its source,
precision, resolution and unknown uncertainty stated; and a summary: the model, its fidelity, the labels, every
quantity computed with its unit, the validity checks, the assumptions and what the model does not calculate (for
example droplets in the bowl, consolidation of an assembled arrangement). A material without mechanical properties,
a free plate without support and settings outside a model's range are refused. The settings of an assembly can be
read without running it, and the VMA-1 example's are the reference study's (RES-VMF-044).
*Verification:* `MatterFabricator.TheChladniPlateRunsItsModelAndGivesItsDatasets`,
`MatterFabricator.TheBowlShowsTheComputedWaterSurface`,
`MatterFabricator.TheSculptorAndTheAssemblyMoveParticlesInTheComputedField`,
`MatterFabricator.TheVma1ExampleIsTheReferenceStudysCube`.

### RES-VMF-052 — The service and the automation API
`MatterFabricatorService` (`services/Services.h`) gives the catalog (the kinds with their defaults, the materials
with mechanical properties, the outlines, edges, particle materials, media, target kinds and planes), the workspace,
a Chladni experiment's plate modes, and a run by id or inline (the summary, the datasets and layers by id and the
playback span); runs and modes change nothing. Storing and deleting experiments and target designs are undoable
changes. The automation API offers the same as `MatterFabricatorService` (`proto/resonant/v1/fabricator`), and
the MCP tools at their levels (read for the catalog, workspace, modes and runs; modify for storing and deleting).
*Verification:* `MatterFabricatorService.StoresExperimentsAndRunsThemByName`,
`python/tests/test_matter_fabricator_api.py` (through `PythonApi.ThePackageTestsPassAgainstThisBuildsModule`).

### RES-VMF-053 — The Studio panel
**Panels > Matter Fabricator Studio** is a dock with a `.ui` form: the experiment's kind, its saved experiments
(save under a name, delete), the geometry, material and excitation of each kind (the plate's outline, size,
thickness, edge, material, the mode or frequency, drive point and peak acceleration, the grains; the bowl's
dimensions, material, fill depth, harmonic and rim amplitude or onset fraction; the arrays' frequency, size,
separation and amplitude, the medium, the particle material and radius, the move time and the field's plane), the
plate's computed modes, and a run in the background with its progress and cancel. The results show the summary of
RES-VMF-051 and the scalar fields the colour map can show. The run's datasets are drawn in the main viewport by the
visualization workspace's layer stack - colour maps, contours, glyphs, particles and outlines, with no second
renderer - so the Visualization panel lists and edits them; the view is framed from the side the result is read
from (the plate from above, the field's plane face on). Particles too small to see are drawn enlarged by a stated
factor, named in the layer; the assembly's beads are drawn at their size. A style chooses how the same datasets are
drawn: the Studio's layers, or the layer stack's engineering, cinematic or analytical preset for the run's fields and
particles (with the run's outlines kept), every layer of which is drawn.
*Verification:* `MatterFabricatorPanelTest.AChladniPlateRunsAndPlaysInTheViewport`,
`MatterFabricatorPanelTest.TheAssemblyBuildsTheDesignedTargetInTheComputedField`.

### RES-VMF-054 — The target-design view
The Studio's target-design (object-design) view states a target arrangement - a line, ring, square lattice, grid or
a table of positions - with its centre, size, axis and tolerance, draws it from above and from the front to one
stated scale with each position's tolerance, lists the generated positions (a generated pattern can be turned into
an editable free arrangement), shows it in the viewport, and keeps it in the project; an assembly experiment names
the target design it builds. A design that cannot be built is shown with the reason instead of a drawing.
*Verification:* `MatterFabricatorPanelTest.ATargetIsDesignedAndKeptInTheProject`,
`MatterFabricatorPanelTest.TheAssemblyBuildsTheDesignedTargetInTheComputedField`.

### RES-VMF-055 — Playback of the computed frames
A run's frames are played through the time they were computed for (the grains' simulated seconds, the water's
drive periods, the assembly program's milliseconds) over a chosen wall-clock length, looped or stopped at the end,
by the play button and the time slider; the time shown is the simulated time with the program phase it falls in, and
every layer shows the frame at or before it (the scene's time). No frame is interpolated or invented between the
computed ones.
*Verification:* `MatterFabricatorPanelTest.AChladniPlateRunsAndPlaysInTheViewport`.

### RES-VMF-056 — The bowl's wall moves with its water (REQ-CHAT-20261130-019)
The spouting bowl's run draws the wall's inner surface as a surface coloured by its radial displacement through the
same drive periods as the water's surface: the driven singing mode's shape on the inner surface (the water model's
own rings), scaled so that at the waterline it is the waterline amplitude in the water's phase reference. The wall's
vibration and the water's response are seen together, and at the waterline the two agree. The water's surface is
drawn on rings around the axis, a sixth of a surface wavelength apart or closer where the waves are (within four
decay lengths of the wall), each sample the water model's own elevation, so that waves shorter than a millimetre are
drawn and not lost between samples. Both surfaces are opaque, so the wall below the waterline does not show through
the water. A bowl's dry modes are calculated once per configuration in a session and shared by its runs (the second
harmonic and the third need one eigensolution); nothing is stored with the project.
*Verification:* `MatterFabricator.TheBowlShowsTheComputedWaterSurface`.

### RES-VMF-057 — The `fabricator` action of Demo Studio
A demonstration step's `fabricator` action presents the open project's Studio experiments: `prepare` starts their
runs in the background and returns at once, each run available as soon as it has finished; `await` waits for one or
all of them; `show` waits for its run if needed and draws it in the viewport through the Studio (its layers, a style,
the colour map's field, a time), with a panel in the viewport of the run's own quantities, the time with its program
phase and what the model does not calculate; `play` plays a part of the run's span over a stated time with an
optional camera move, following the recording's frames when a video is recorded; `close` removes the Studio's
layers. A camera is stated by its angles, distance or a zoom relative to the run's framing (never compounded) and
where its target appears in the viewport, so that the subject stays clear of the panels; `hide` names the run's
layers not to draw; a play may change the heading. Every colour map of a Studio run keeps one range over the whole
run, so that a colour means the same value at every time and the colour bar the panel draws states what every frame
shows. A step whose experiment, layer, phase or operation does not exist, a play with nothing shown, or a run that
failed fails with the reason; the step's result holds the run's quantities for the profile's verification criteria.
*Verification:* `FabricatorDemo.TheActionPreparesShowsAndPlaysTheStudiosRuns`,
`FabricatorDemo.WhatTheActionCannotDoIsRefusedWithTheReason`, `MatterFabricator.TheBowlShowsTheComputedWaterSurface`.

### RES-VMF-058 — Demo W, the Vibrational Matter Fabricator
Demo W is a Demo Studio profile and sequence on its own project with three acts, every result calculated when it
runs: I - a plate begins vibrating and its grains gather into a Chladni pattern, the mode shown beside the pattern,
then a plate of another outline at another frequency makes another; II - a singing bowl with water at its singing
mode, the wall's motion with the water's, then a higher singing mode with a more complex surface, with the onset of
nonlinear waves stated and droplets stated as not calculated; III - the three-dimensional acoustic workspace, a
disordered cloud of beads captured and moved into the corners of a cube, the field changed to turn it, the final
structure with its measured geometry and its stability after the field is off, and the closing message. The
profile's verification criteria check the numbers from the run (the grains in the nodal band, the bowl's regime,
the beads placed). No pre-positioned particle, artificial jet or droplet, or invented metric appears.
*Verification:* `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults/demo_w_vibrational_matter_fabricator`,
`FabricatorDemo.DemoWRunsItsThreeActsWithTheRunsNumbers`.

### RES-VMF-059 — Demo W verified on screen
The demonstration is launched in the application and played to the end, and its acts are looked at on screen
(captures of each act are kept in the evidence): the grains forming the patterns, the bowl's wall and water moving
together, the beads assembling and turning. Its preview and result summary are recorded from such a run
(`demos/assets/demo-w-vibrational-matter-fabricator/`), and it is the last stop of the standard tour.
*Verification:* the evidence of REQ-CHAT-20261130-019 (captures of a run with `--run-demo`).

