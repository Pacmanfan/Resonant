# Mechanical Waves, Structural Vibration and Elasticity

**Owner of:** `RES-MECH-001..022`
**Source:** REQ-CHAT-20261126-006 ("Prompt 10")
**Refines:** `product.md` RES-PRODUCT-001, -007, -009, -010, -012
**Decisions:** ADR-000205, ADR-000210
**Documents:** `docs/mechanics/`
**Status:** normative; implementation status in `IMPLEMENTATION_STATUS.md`.

### RES-MECH-001 — A separate mechanical domain

Mechanics is a core module (`src/core/mechanics`) with its own equations,
materials, boundary conditions and solvers, without Qt or OpenGL and
without dependence on the acoustic module. Shared signal definitions live
in `src/core/dsp`; coupling between domains in `src/core/coupling`.
*Verification:* suite `layering`; `Mechanical*` cases run without a GUI.

### RES-MECH-002 — Elastic material model with provenance

Isotropic linear elasticity from density, Young's modulus and Poisson's
ratio (optional loss factor), with derived constants; missing values are
named; provenance is carried into results. The example library includes
the common engineering metals, polymers and a ceramic, labelled
illustrative; materials that need anisotropic models are not offered as
isotropic composites.
*Verification:* `MechanicalMaterial.*`, `MaterialLibrary` count test, `MechanicalExamples.A_*`.

### RES-MECH-003 — Explicit structural idealization

An object becomes a beam, plate, membrane or solid only by the user's
choice; the representation is explained, its assumptions stated, and
stretched assumptions warned about; geometry without an idealization is
refused with the reason.
*Verification:* `MechanicalStudy.IdealizationsFollowTheGeometryAndExplainThemselves`,
`MechanicsUiTest.ObjectsBecomeStructures*`.

### RES-MECH-004 — Element formulations

Euler-Bernoulli 3D frame, Kirchhoff ACM plate, bilinear membrane and
trilinear hexahedral solid elements with consistent mass, sparse assembly
and supports appropriate to each.
*Verification:* `MechanicalFrame.*`, `MechanicalPlate.*`, `MechanicalMembrane.*`, `MechanicalSolid.*`.

### RES-MECH-005 — Static analysis

Linear static deformation under actuator forces, refusal of structures
that are not held, stresses where the formulation yields them.
*Verification:* `MechanicalFrame.Cantilever*`, `MechanicalFrame.AStructureWithoutSupports*`,
`MechanicalSolid.PatchTest*`, `MechanicsUiTest.TransientAndStaticResults`.

### RES-MECH-006 — Modal analysis

Natural frequencies, mass-normalized mode shapes, effective mass fractions
and residuals from the generalized eigenproblem, by a dense solver or
shift-invert Lanczos; rigid-body modes handled. Every member of a degenerate
cluster within the requested count is returned - the six rigid-body modes of
a free body, both members of each pair of an axisymmetric body: after the
Lanczos run converges, deflated restarts from fresh start vectors (the same
factorization, M-orthogonal to every accepted pair) add each eigenvalue below
the largest accepted one until a restart finds none; the method text states
the restarts and the members they added, and says so when the restart limit
may leave a cluster incomplete (REQ-CHAT-20261130-021). Run as a job, the solve
stops within a moment of a cancellation (REQ-CHAT-20261204-009): the one sparse
factorization (`mechanics::SparseLdlt`, Eigen's simplicial LDL^T written out step for
step, its factors and solutions bit for bit Eigen's) asks the job between its rows,
the Lanczos run at every step, the post-processing between modes; a cancelled solve
fails with "cancelled".
*Verification:* `MechanicalFrame.BendingFrequencies*`, `MechanicalEigensolver.*`,
`EigensolverClusters.*`, `MechanicalExamples.A_*`, `MechanicalExamples.B_*`,
`MechanicalSparseLdlt.*`.

### RES-MECH-007 — Forced response and damping

Harmonic sweeps by direct solution or modal superposition with Rayleigh,
loss-factor or modal damping, the model always stated, invalid
combinations refused.
*Verification:* `MechanicalHarmonic.*`, `MechanicalExamples.C_*`.

### RES-MECH-008 — Transient analysis

Newmark average-acceleration integration with actuator signals and true
delays, sensor and snapshot recording, energy balance, stated accuracy.
*Verification:* `MechanicalTransient.*`, `MechanicalExamples.D_*`.

### RES-MECH-009 — Mechanical field quantities

Displacement, velocity and acceleration; stresses for beams, plates and
solids; energies; vector components and magnitudes distinguished; a
quantity a result does not have is not offered.
*Verification:* `MechanicsUiTest.ModalResultIsShown*`, `MechanicsUiTest.TransientAndStaticResults`.

### RES-MECH-010 — Mechanical wave propagation

Longitudinal and flexural waves propagate with their theoretical speeds
and dispersion and reflect at supports.
*Verification:* `MechanicalTransient.LongitudinalPulse*`,
`MechanicalTransient.FlexuralWaves*`, `MechanicalExamples.E_*`.

### RES-MECH-011 — Actuator, sensor and vibration target objects

Actuators (point or distributed force, amplitude, phase, delay, signal,
active state, target structure, named device whose response is not
modelled), sensors (direction, calibration fields) and targets (wanted
displacement, quiet points) are scene objects, attached with reported
distances and lost force components.
*Verification:* `MechanicalStudy.Attachments*`, `MechanicalPersistence.*`,
`MechanicsUiTest.ObjectsBecomeStructures*`.

### RES-MECH-012 — Vibration targeting

Actuator inputs for wanted displacements and quiet points at a frequency by
regularized least squares, with residual and achieved values reported,
applied as one undoable step.
*Verification:* `MechanicalExamples.F_*`, `MechanicsUiTest.TargetingSolvesAppliesAndUndoes`.

### RES-MECH-013 — Mechanical wave manipulators

Horn geometry analysed as a member of varying section, reproducing the
stepped horn's resonance and amplification.
*Verification:* `MechanicalExamples.H_*`.

### RES-MECH-014 — Periodic structures

Longitudinal Bloch band structure of a periodic rod validated against the
dispersion relation, and attenuation of a finite periodic rod inside its
stop band.
*Verification:* `MechanicalExamples.G_*`, `MechanicsUiTest.BandStructure*`.

### RES-MECH-015 — One-way acoustic coupling

Sound radiated by a vibrating plate or membrane into the acoustic domain by
the Rayleigh integral, with its assumptions stated.
*Verification:* `MechanicalCoupling.*`, `MechanicsUiTest.BandStructureAndSoundRadiatedByAPlate`.

### RES-MECH-016 — Measured data

Measured frequency responses imported from CSV with sensor metadata,
stored in the project and compared with simulation; no hardware acquisition.
*Verification:* `MechanicalMeasurement.*`, `MechanicsUiTest.FrequencyResponseIsPlotted*`.

### RES-MECH-017 — Display separates magnification from physics

Deformed results are drawn with a visual magnification reported separately
from the physical displacement (or stated arbitrary for modes), with the
undeformed outline, animation and display changes without recalculation.
*Verification:* `MechanicsUiTest.ModalResultIsShown*`, `MechanicalExamples.A_*`.

### RES-MECH-018 — Resources, reproducibility, validation and examples

Preflight of mesh size and memory with refusal instead of coarsening;
background jobs with progress and cancellation; results with complete
metadata; validation recorded in `docs/mechanics/MECHANICAL_VALIDATION.md`;
eight example projects generated and checked by the tests.
*Verification:* `MechanicalStudy.*`, `MechanicalExamples.*`.

### RES-MECH-019 — Layered three-dimensional bodies

A layered or coated body is modeled in three dimensions: a reference surface
(plane, cylinder, sphere or surface of revolution) and layers built along its
normal, meshed with quadratic 20-node hexahedra with elements through every
layer. Layers may be:
- isotropic, orthotropic (axes following the surface) or graded;
- of constant thickness, or of thickness varying along the surface.

Seams and poles are joined. The existing static, modal, harmonic and transient
analyses apply to these models. Layered-plate theory and the beam and plate
models remain lower-fidelity references and are never presented as equivalent.
*Verification:* `LayeredSolid.CantileverStripMatchesTimoshenkoBeamTheory`, `-ModesMatchBeamTheory`, `-PerfectlyBondedBilayerMatchesLaminateTheoryAsItsThinLimit`, `-ThickCylinderUnderInternalPressureMatchesLame`, `-FullRingMergesItsSeamAndMatchesLame`, `-ThickSphereUnderInternalPressureMatchesLame`, `-ARevolvedProfileIsTheSameBodyAsTheCylinder`, `-ATaperedLayerHasItsVolumeAndBendsLikeATaperedBeam`, `-AGradedLayerBendsWithTheStiffnessOfItsProfile`, `-AnOrthotropicLayerFollowsItsMaterialAxes`, `-TheDisplayMeshDrawsTheOuterQuadraticFaces`.

### RES-MECH-020 — Non-ideal interfaces, never assumed

Every interface between two layers states its mechanical model:
- perfect bonding, an explicitly selected idealization;
- finite normal and shear stiffness;
- sliding;
- frictional contact (Coulomb, no tension).

An interface without a model, or with a model the solver does not represent
(a cohesive zone), refuses the analysis with the reason. Debonded regions carry
no traction. Normal and shear strengths give the quadratic initiation index
`(max(t_n, 0) / N)^2 + (t_s / S)^2`; damage evolution is not modelled. Modes
of a frictional contact are refused. A body or layer that is not held is
refused, never solved.
*Verification:* `LayeredSolid.InterfaceSpringsAddTheirComplianceInSeries`, `-CompoundCylinderWithAFiniteStiffnessInterfaceMatchesLame`, `-ASlidingInterfaceCarriesNoShear`, `-FrictionalContactSticksBelowAndSlipsAtTheCoulombLimit`, `-ADebondedRegionIsTractionFreeAndSoftensTheStrip`, `-TheQuadraticCriterionPredictsInitiationUnderUniformTension`, `-AnInterfaceWithoutAModelIsRefusedNeverAssumedPerfect`, `-AnInvalidElasticityMatrixIsRefusedByTheModel`.

### RES-MECH-021 — Thermal contact in three dimensions

Steady conduction runs on the same layered geometry. Each interface states
perfect contact or a contact resistance (a missing thermal model, or a layer
without a conductivity, is refused). The result reports:
- the heat flow from the reactions;
- the mean temperature jump at each interface;
- the temperature range of each layer.

*Verification:* `LayeredSolid.ConductionThroughLayersWithAContactResistance`, `-RadialConductionThroughACoatedPipeMatchesTheLogarithmicProfile`.

### RES-MECH-022 — Layered solids of architected matter

An architecture's stack is analysed as a three-dimensional body through the
matter capability system:
- `layered-solid`: modal or static, with interface tractions, states and
  initiation indices;
- `layered-solid-thermal`.

Both declare what they represent, and the stack check refuses the rest with
reasons. The surface, mesh, supports, loads and debonded regions are analysis
options. The analyses are available through the matter service and the Matter
panel.
*Verification:* `MatterAnalyses.TheLayeredSolidConductsLikeTheSeriesModelThroughAFlatStack`, `-TheLayeredSolidModesLieBetweenTheNarrowBeamAndTheWidePlate`, `-TheLayeredSolidReportsInterfaceTractionsAndRefusesWhatItCannotDo`, `MatterPanelTest.TheLayeredStackAsAThreeDimensionalBody`, `-TheThreeDimensionalSolidRefusesACohesiveZone`, `python/tests/test_matter_api.py`.

### RES-MECH-023 — Layers and non-ideal interfaces in series

A stack loaded through its thickness by a uniform normal and a uniform shear
stress is solved as layers and interfaces in series. An interface is perfect,
a spring layer (finite stiffness), a sliding contact or a Coulomb contact. It
may have a loss factor (interfacial damping, a complex stiffness) and
strengths. The result gives:
- the series stiffness with the interfaces as they are, and with every
  interface taken as perfect, so that the difference is visible;
- at each interface: the displacement jump, the stored energy, the energy
  dissipated per cycle and its share of the stack's stored energy;
- the loss factor from the complex series compliance, and its first-order
  form (the strain-energy method);
- contact states: open under tension, sticking below the friction limit,
  slipping above it, sliding without shear;
- the initiation index of an interface with strengths.

A spring in series with a Coulomb slider dissipates 4 tau_c (X - tau_c / k)
per cycle beyond its sticking amplitude, and nothing below it. The model is
one-dimensional: edge effects, bending and non-uniform contact pressure are the
three-dimensional solid's (RES-MECH-019, -020).
*Verification:* `InterfaceResponse.PerfectInterfacesGiveTheSeriesOfTheLayers`, `-AFiniteStiffnessInterfaceIsNotPerfectBonding`, `-InterfacialDampingAgainstTheComplexSeriesStiffness`, `-CoulombContactOpensSticksOrSlipsAndASlidingInterfaceCarriesNoShear`, `-FrictionalDissipationAgainstTheIntegratedHysteresisLoop` (the loop integrated step by step), `-TheInitiationIndexAndTheEnergyAgainstTheAdhesion`.

### RES-MECH-024 — Elastic homogenization of a periodic cell

The effective stiffness of a periodic voxel cell is computed by finite
elements: for the six unit macroscopic strains, the periodic fluctuation is
solved and the effective tensor is the volume average of the stress. The
result is the full 6x6 tensor in the Voigt order xx yy zz xy yz zx with
engineering shear; no symmetry is assumed or imposed, and its asymmetry and
its energy consistency (Hill–Mandel) are reported. Beside it:
- the Voigt and Reuss averages, which bound the energy of any strain;
- the effective density (the volume average, exact);
- engineering constants along the tensor's axes;
- long-wavelength plane waves along a direction (speeds, polarizations and
  impedances from the Christoffel tensor), valid only for wavelengths much
  longer than the cell.

An empty phase needs a small stiffness, not zero, and a zero stiffness is
refused.
*Verification:* `ElasticHomogenization.ALaminateMatchesTheExactBackusAverage` (the exact effective stiffness of a laminate), `-AnInclusionLiesBetweenTheReussAndVoigtBoundsAndKeepsTheCellsSymmetry`, `-ACubicLatticeCarriesAlongItsStrutsAndTheCellsOfAFamilyDiffer`, `-PlaneWavesAndEngineeringConstantsInClosedForm`, `-AHomogeneousCellAndWhatIsRefused`.

### RES-MECH-025 — Curved walls of 20-node elements: the stiffening stated

20-node hexahedra on a curved wall are too stiff in bending when their edges
along the curve are long against the wall (membrane locking of curved
quadratic elements; REQ-CHAT-20261130-022). The stiffening is governed by
`beta = L^2 / (R t) = 8 s / t` - `L` an element edge's length, `R` its radius
of curvature, `s` its bow out of its chord and `t` the thickness of the wall
it bends with (its layer and the layers perfectly bonded to it) - not by
`L / t` alone: more elements through the wall do not reduce it, and a flat
wall does not lock. The bending frequencies rise by about `3 beta^2` per cent
(measured on a free open cylinder, n = 2 to 4); where `beta` varies, by 3 %
of the volume-weighted mean of each element's largest `beta^2` (confirmed on
the singing bowl, the hand bell and a hemisphere: the estimate lies between
the rises of the lowest and the higher modes). Every static and modal
analysis of a layered body - and through it the hand bell, the singing bowl,
the piezoelectric solid and the project's layered-body analysis - states the
largest `beta`, its place and the estimate; when the estimate reaches 1 % it
warns with the edge, which way it runs, the estimate and how many times as
many elements that way bring it below 1 %. One element through the wall is
accepted wherever more were required only against this stiffening (the
singing bowl). The structure study builds trilinear hexahedra only and keeps
its own warning for them.
*Verification:* `LayeredSolid.ACurvedWallOfLongElementsIsStatedTooStiff`, `-AFlatWallOfLongElementsDoesNotLock`, `SingingBowl.TheSingingFrequenciesChangeLittleWithTheMesh`, `-TheBowlsModesAreClassifiedAndItsSingingModesComeInPairs`, `-WhatCannotBeABowlIsRefusedAndABowlIsWrittenAndRead`, `HandBell.TheReferenceBellsModesAreClassifiedAndConverge`.
