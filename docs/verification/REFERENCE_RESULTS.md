# Independent Reference Results

**Status:** current (REQ-CHAT-20261128-011, RES-REL-006, ADR-000240). Generated from the registry in
`tests/core/test_reference_results.cpp`, which checks it against the live catalogs: a solver,
analysis, model or coupling without an entry fails `ReferenceResults.EverySolverAnalysisModelAndCouplingHasAnIndependentReference`.

Every entry names one test that compares the result with a value calculated independently:

| Kind | Meaning |
|---|---|
| closed-form | an analytical result written in the test |
| published-benchmark | a value from the literature |
| independent-implementation | a different method computing the same quantity, such as a time integration against a phasor solution, or quadrature against a solver |
| delegates | a laboratory model that passes a solver's result through; the solver's own reference applies |
| record | reads a stored value; calculates nothing |
| none | a stated gap, allowed only for an experimental coupling |

Planned couplings and material-state models marked not implemented are refused by validation,
so they need no reference.

| Catalog | Id | Kind | Test | Reference |
|---|---|---|---|---|
| matter | `laminate` | closed-form | `MatterMechanics.BilayerStiffnessNeutralAxisAndVoigtModulus` | hand-derived bilayer: Voigt modulus, neutral axis and EI by the parallel-axis theorem |
| matter | `modes` | closed-form | `MatterMechanics.CantileverAndPlateModes` | Euler-Bernoulli cantilever roots and Navier plate frequency |
| matter | `harvester` | closed-form | `MatterMechanics.OptimumLoadAndWeakCoupling` | weak-coupling optimum load R omega C = 1; Rayleigh static-shape frequency ratio |
| matter | `thermal` | closed-form | `MatterAnalyses.TheThermalBarrierInSeriesWithItsContactResistance` | hand series sum of t/k plus the contact resistance |
| matter | `electromagnetic` | closed-form | `LayeredMedia.ASingleInterfaceGivesTheFresnelCoefficients` | Fresnel coefficients r = (1 - n)/(1 + n) |
| matter | `coupled-engine` | closed-form | `MatterCoupling.TheBarrierStackRunsInTheCoupledEngine` | series heat flux 500/(sum t/k + Rc) and the interface jump |
| matter | `layered-solid` | closed-form | `LayeredSolid.ThickCylinderUnderInternalPressureMatchesLame` | plane-strain Lame solution |
| matter | `layered-solid-thermal` | closed-form | `LayeredSolid.RadialConductionThroughACoatedPipeMatchesTheLogarithmicProfile` | cylindrical conduction with a contact resistance |
| matter | `piezoelectric-solid` | closed-form | `PiezoelectricSolid.AFreePlateUnderVoltageStrainsByItsD33AndD31` | uniform-field piezoelectric solution: -d33 V, -d31 V L/t, the charge |
| matter | `interface-response` | independent-implementation | `InterfaceResponse.InterfacialDampingAgainstTheComplexSeriesStiffness` | the complex series stiffness of springs and dashpots |
| simulation | `acoustic.freefield.analytical` | closed-form | `AcousticPropagation.SingleSourceSphericalSpreading` | point-source amplitude A (1 m)/r |
| simulation | `acoustic.reflector.kirchhoff` | closed-form | `ReflectorModel.LargeFlatRigidPlateActsAsAnImageSource` | the mirror-image point source exp(-jkr)/r |
| simulation | `acoustic.fdtd` | closed-form | `FdtdPropagation.LineSourceIn2DFollowsTheHankelFunction` | 2D line source (rho S/4)|H0(2)(kr)| |
| simulation | `mechanics.fe` | published-benchmark | `MechanicalPlate.ClampedPlateAndCentralLoadMatchClassicalCoefficients` | Leissa clamped plate 35.99; Timoshenko central-load deflection |
| simulation | `em.analytical` | closed-form | `EmAntennas.ThinDipoleImpedanceAndPatternMatchTheClassicalValues` | induced-EMF dipole impedance 73.08 + j42.51 ohm, directivities |
| simulation | `em.yee` | closed-form | `EmYee.PECCylinderScatteringMatchesTheSeriesSolutionAndConvergesWithRefinement` | Bessel/Hankel series of a PEC cylinder |
| multiscale | `rve.thermal-conductivity` | closed-form | `MultiscaleDerivations.TheArrangementNotTheFractionSetsTheConductivity` | layered RVE: exact series and parallel conductivities |
| multiscale | `rve.elastic-stiffness` | closed-form | `MultiscaleElastic.TheStiffnessOfALaminateIsTheBackusAverageOfTheLibrarysValues` | layered cell: the Backus average of the stiffness |
| multiscale | `atomistic.elastic-constants` | independent-implementation | `Atomistic.ElasticConstantsObeyCauchyAndGiveKittelsBulkModulus` | bulk modulus from brute-force lattice sums; Kittel's value |
| multiscale | `atomistic.md-nve` | closed-form | `Atomistic.NveDynamicsConservesEnergyWithTheTimeStepSquared` | equipartition (mean temperature half the initial) besides energy conservation with dt^2 |
| functional | `em.cavity.rectangular` | closed-form | `FunctionalExamples.MicrowaveCavityMatchesTheClosedFormsAndLosses` | TE101 frequency, wall Q and fill Q |
| functional | `optics.resonator.two-mirror` | closed-form | `FunctionalExamples.OpticalResonatorStabilityModesAndSweep` | g-parameters, waist, free spectral range, finesse |
| functional | `acoustic.horn` | closed-form | `AcousticHorn.AnExponentialHornWithItsOutgoingLoadIsTheInfiniteHorn` | infinite exponential horn throat impedance |
| functional | `mechanics.modal` | closed-form | `FunctionalExamples.MechanicalResonatorMatchesEulerBernoulliReusesItsMeshAndHasTheLengthSensitivity` | Euler-Bernoulli first mode; d ln f/d ln L = -2 |
| functional | `em.periodic.layers` | closed-form | `FunctionalExamples.UnitCellGapMatchesTheQuarterWaveDesignAndTheStack` | quarter-wave gap centre and width (4/pi) asin((n1-n2)/(n1+n2)) |
| functional | `mechanics.periodic-rod` | closed-form | `MechanicalExamples.G_PeriodicRodHasTheStopBandsOfItsBlochAnalysisAndTransmitsNothingInThem` | the closed-form rod dispersion's stop bands |
| functional | `multiphysics.coupled-slab` | independent-implementation | `CoupledValidation.MicrowaveAbsorptionHeatsASlab` | double quadrature of the exact absorption profile with Robin faces |
| functional | `acoustic.helmholtz` | closed-form | `ResonanceExamples.HelmholtzResonatorMatchesItsClosedFormAndTheDuctModel` | f0 = (c/2 pi) sqrt(S/(V Leff)); the stepped-duct model |
| functional | `mechanics.cantilever-resonator` | closed-form | `ResonanceExamples.CantileverResonatorMatchesBeamTheoryAndItsRingDown` | Euler-Bernoulli f1 and Q = 1/eta |
| functional | `mechanics.coupled-cantilevers` | closed-form | `ResonanceExamples.CoupledCantileversSplitExchangeEnergyAndAvoidCrossingWhenDetuned` | the two-degree-of-freedom closed form |
| functional | `acoustic.coupled-helmholtz` | closed-form | `ResonanceExamples.CoupledHelmholtzResonatorsMatchTheTwoByTwoClosedForm` | roots of the 2x2 acoustic circuit |
| functional | `mechanics.mass-in-mass-lattice` | closed-form | `MetamaterialExamples.MassInMassGapComesFromTheCoreResonance` | core resonance and gap edge f2 sqrt(1 + m2/m1) |
| functional | `acoustic.resonator-duct` | closed-form | `ResonatorDuct.TheCellIsReciprocalAndLongWavesAreSlowed` | effective-medium speed c0/sqrt(1 + V/(S a)) |
| functional | `em.layered-effective-medium` | closed-form | `MetamaterialExamples.LayeredAnisotropyMatchesTheExplicitLayersInsideItsValidity` | Wiener bounds eps_par and eps_perp; explicit multilayer transfer matrices |
| functional | `em.split-ring-array` | closed-form | `SplitRing.CircuitValuesFollowTheFormulas` | the ring's inductance and gap capacitance formulas (no full-wave reference) |
| functional | `thermal.layered-conductivity` | closed-form | `MetamaterialExamples.LayeredThermalTensorMatchesFiniteVolumes` | parallel and series means; a finite-volume solve of the explicit layers |
| functional | `mechanics.damaged-cantilever` | closed-form | `DamagedBeam.UndamagedModesMatchEulerBernoulli` | Euler-Bernoulli modes of the undamaged beam |
| coupling | `em.absorption-to-heat` | closed-form | `CoupledValidation.MicrowaveAbsorptionHeatsASlab` | steady conduction with the exact absorption profile |
| coupling | `thermal.temperature-to-em-properties` | independent-implementation | `CoupledValidation.TemperatureDependentLossConvergesToTheLumpedFixedPoint` | a scalar lumped fixed point solved by bisection |
| coupling | `thermal.expansion` | closed-form | `CoupledValidation.UniformHeatingExpandsAndStressesTheColumn` | constrained and free thermal expansion |
| coupling | `thermal.temperature-to-mechanical-properties` | closed-form | `CoupledValidation.TemperatureDependentModulusScalesTheThermalStress` | sigma = -(E0 + slope dT) alpha dT/(1 - nu) |
| coupling | `mechanics.deformation-to-geometry` | closed-form | `StateEvolution.ThermoMechanicalStressFollowsTheTemperature` | updated thickness d (1 + alpha dT (1+nu)/(1-nu)) |
| coupling | `thermal.uniform-expansion` | independent-implementation | `CavityHeating.FeedbackConvergesToTheLumpedFixedPoint` | a scalar fixed point with the cavity re-analysed by bisection |
| coupling | `acoustic.pressure-to-structure` | closed-form | `AcousticLoading.AMatchedResonatorAbsorbsTheLargestCrossSectionOfASimpleSource` | the largest absorption cross-section of a simple source, lambda^2/(2 pi) in a baffle and lambda^2/(4 pi) in free space |
| conversion | `conversion.load-circuit` | closed-form | `LoadCircuit.ARectifierSettlesAtTheClassicalVoltage` | the classical rectified voltage (I0 - 2 w Cp Vd) R / (w Cp R + pi/2); the RC charging curve; the admittances |
| conversion | `conversion.transduction` | closed-form | `Transduction.ASingleModeMatchesItsClosedFormAndBalancesItsPowers` | the scalar closed form of one mode with a resistor; the moving-coil generator's electrical damping (Bl)^2/(Rc+Rl); a partitioned iteration as a second formulation |
| conversion | `conversion.electric-bell` | closed-form | `ElectricBellResponse.TheReferenceMatchesTheChainWrittenOutByHand` | the chain written out by hand: A/r doubled by the baffle on 3/8 b L, the single-mode closed form with the radiation resistance, |V|^2/2R |
| conversion | `conversion.electric-bell-spatial` | independent-implementation | `ElectricBellSpatial.TheDrivenSolutionBalancesAndAgreesWithTheReducedOrderModel` | the reduced-order chain at the same place in its own resonance; the beam formulas sigma = E c M / EI and p b L^4 / 8 EI; the narrow-beam and plate bounds of the first resonance; the fields against the terminal voltage and charge |
| conversion | `coupling.surface-radiation.fdtd` | closed-form | `SurfaceRadiation.APulsatingSphereMatchesTheClosedFormInAmplitudePhaseAndPower` | the pulsating sphere j w rho a^2 U e^{-jk(r-a)}/(r(1 + jka)) and its power 2 pi a^2 rho c U^2 (ka)^2/(1 + (ka)^2); in the same file the oscillating sphere -j rho c U cos(theta) h1(kr)/h1'(ka) with its null, and the rigid wall's doubling of a pulsating hemisphere |
| conversion | `conversion.hand-bell` | closed-form | `HandBell.TheRevolvedMeshRingsLikeAThinRing` | a thin ring's in-plane flexural modes w_n^2 = E I n^2 (n^2 - 1)^2 / (rho A R^4 (n^2 + 1)) for the revolved mesh and its eigensolver; the rigid-wall Hertz contact time 2.87 (m^2 / (R E*^2 v0))^(1/5) and the strike's energy balance (HandBell.TheClappersStrikeFollowsHertzAndItsEnergyIsAccountedFor) |
| conversion | `mechanics.plate-triangle` | closed-form | `PlateOutlines.ClampedCircleMatchesTheBesselRoots` | the clamped circular plate's Bessel roots J_n I_n' - I_n J_n' = 0; in the same file the free circle's free-edge equation with nu, Navier's simply supported square, Lame's simply supported equilateral triangle, the cantilever square (Leissa) and the constant-curvature patch test |
| conversion | `coupling.chladni` | closed-form | `ChladniGrains.TheStationaryDensityIsInverselyProportionalToTheDiffusivity` | the Ito stationary density n proportional to 1/D with D = l^2 / (4 tau) from the ballistic hop; in the same file the hop formulae, free diffusion <r^2> = 4 D t, and on a computed plate the Navier mode shape and P_in = P_d |
| conversion | `coupling.acoustic-radiation-force` | closed-form | `RadiationForce.TheOneDimensionalStandingWaveMatchesTheClosedForm` | the one-dimensional standing wave U = V_p E_ac (f1 cos^2 kz - 3/2 f2 sin^2 kz), F = 4 pi a^3 Phi k E_ac sin 2kz; in the same file the trap stiffness 8 pi a^3 \|Phi\| k^2 E_ac, the monopole's second derivatives with the Helmholtz identity, and two distant opposed point sources |
| conversion | `coupling.trapping-field` | closed-form | `TrappingField.TrapsInAStandingWaveWithGravityMatchTheClosedForm` | the one-dimensional standing wave with the buoyant weight: equilibria sin 2kz = w / F0, stiffness -2 k F0 cos 2kz, the holding force F0 and the barrier to the next trap by dense sampling; in the same file the rigid plane's image source (zero normal velocity, doubled pressure) and the focus's in-phase arrival |
| conversion | `coupling.particle-dynamics` | closed-form | `ParticleDynamics.HertzCollisionsLastHertzsTimeAndRestoreTheirRestitution` | Hertz's collision duration 2.868 (m*^2 / (R* E*^2 v))^(1/5) and largest overlap; in the same file a bead dropped on a wall rebounding to e^2 h, a trapped bead's damped oscillation and Stokes decay, and Bruus's overdamped acoustophoresis trajectory |
| conversion | `coupling.acoustic-assembly` | closed-form | `AcousticAssembly.TheRadiatedPowerIsTheIntensityThroughAFarSphere` | the radiated power of point sources (2 pi / (rho c)) sum Re(A_i A_j*) sinc(k d_ij) against the intensity integrated over a far sphere; in the same file the least-travel assignment against every permutation, the rigid alignment of a moved arrangement, and a released bead's fall against the one-dimensional fall with the same drag law |
| conversion | `coupling.field-removal` | closed-form | `FieldRemoval.AnArrangementInWaterSedimentsAtItsSettlingSpeed` | Stokes's settling speed 2 (rho_p - rho_f) g a^2 / (9 mu) and the terminal speed with Schiller and Naumann's correction, the overdamped sedimentation time over the tolerance, and the inertial lag of the response time (m + m_a) / (6 pi mu a); in the same file an arrangement's fall in air against an independent one-dimensional integration with the same drag law |
| fpcm | `piezoelectric.induced-strain` | closed-form | `FpcmMechanisms.TheConversePiezoelectricStrainAndPrestressAreTheClosedForms` | the free strain S1 = d31 V / t and the fully restrained in-plane prestress -d31 E V / ((1 - nu) t) of a thin layer (REQ-CHAT-20261128-154) |
| fpcm | `piezoelectric.shunt-stiffness` | closed-form | `FpcmMechanisms.AShuntSetsTheLayersEffectiveStiffnessAndDamping` | the open-to-short modulus ratio 1 / (1 - k31^2), the capacitive shunt between them, and the resistive loss peak k31^2 / (2 sqrt(1 - k31^2)) at omega R C^T sqrt(1 - k31^2) = 1 (REQ-CHAT-20261128-154) |
| conversion | `conversion.energy-harvester` | closed-form | `EnergyHarvesterResponse.TheCollectorAndTheCantileverResonateTogetherNotAtTheirOwnFrequencies` | the product of the coupled undamped frequencies w1^2 w2^2 = wH^2 k/m by hand; the hand bell's cavity chain steady state to 1e-9 and the transient settling on the steady state to 1 % |
| coupling | `mechanics.structure-to-acoustic.rayleigh` | closed-form | `MechanicalCoupling.PistonRadiationMatchesTheFarFieldAndAnAntisymmetricModeIsSilentOnAxis` | baffled piston far field rho omega^2 w A/(2 pi r) |
| material-state | `mechanics.j2.point` | closed-form | `Plasticity.ElasticThenHardeningAgainstTheBilinearLaw` | the bilinear law written in the test; tangent E H/(E+H) |
| material-state | `mechanics.j2.bar` | closed-form | `Plasticity.AnIndeterminateBarRedistributesAndKeepsResidualStress` | the analytic two-segment bar P(u), first yield and residual displacement |
| material-state | `mechanics.damaged-cantilever` | closed-form | `DamagedBeam.UndamagedModesMatchEulerBernoulli` | Euler-Bernoulli frequencies and tip stiffness 3EI/L^3 of the undamaged beam |
| material-state | `mechanics.viscoelastic.sls` | closed-form | `Viscoelasticity.RelaxationIsExactAndACycleDissipatesPiEps2LossModulus` | step relaxation and the loss per cycle pi eps0^2 E'' |
| material-state | `thermal.phase-change.slab` | closed-form | `PhaseChange.TheMeltFrontFollowsTheStefanSolution` | the one-phase Stefan (Neumann) solution |
| material-state | `em.preisach` | closed-form | `Hysteresis.TheAscendingBranchAndTheMajorLoopFollowTheClosedForm` | uniform-density Preisach branch and loop area (4/3) Ms Hs |
| material-state | `coupled.evolution` | closed-form | `StateEvolution.EachStepContinuesFromThePreviousTemperature` | adiabatic heating T0 + q t/(rho c) at every step |
| lab | `resonator.lumped` | closed-form | `LaboratoryModels.ResonatorLayeredAndJ2PredictionsAreTheSolvers` | |receptance| = 1/|k - m w^2 + i c w| |
| lab | `em.layered-reflection` | delegates | `LaboratoryModels.ResonatorLayeredAndJ2PredictionsAreTheSolvers` | equals the layered transfer-matrix solution, itself checked against the Fresnel coefficients (delegates to matter/electromagnetic) |
| lab | `thermal.evolution-probe` | delegates | `LaboratoryModels.CoupledEvolutionFunctionalMetricPropertyAndRevision` | equals the coupled evolution's field, itself checked against adiabatic heating (delegates to material-state/coupled.evolution) |
| lab | `material-state.j2-uniaxial` | closed-form | `LaboratoryModels.ResonatorLayeredAndJ2PredictionsAreTheSolvers` | the bilinear law |
| lab | `material.property` | record | `LaboratoryModels.CoupledEvolutionFunctionalMetricPropertyAndRevision` | reads a library value with its provenance; calculates nothing |
| lab | `matter.cell-property` | delegates | `MatterCharacterization.TheCellPropertyModelIsTheHomogenizationAndComparesWithAMeasuredModulus` | equals the elastic homogenization of the cell, itself compared with the Backus average |
| lab | `design-revision.metric` | record | `LaboratoryModels.CoupledEvolutionFunctionalMetricPropertyAndRevision` | reads a promoted candidate's stored evaluation; calculates nothing |
| lab | `acoustic.helmholtz-gain` | closed-form | `HelmholtzResonator.LumpedModelFollowsItsClosedForms` | f0 = c/(2 pi) sqrt(S/(V Leff)) and the half-power bandwidth f0/Q of the function the model evaluates |
| lab | `programmable.transmission` | independent-implementation | `ProgrammableLaboratory.ThePredictionsAreTheStructuresModelsAgainstClosedForms` | the transfer matrices of the junction, the closed side branch, the open gate and the anechoic run of PWS-1 configuration A against the nodal-admittance network (REQ-CHAT-20261128-141) |
| lab | `programmable.joint-trajectory` | closed-form | `ProgrammableLaboratory.ThePredictionsAreTheStructuresModelsAgainstClosedForms` | the trapezoidal profile of the gate drive (0.04 m at 0.1 m/s and 1 m/s^2) (REQ-CHAT-20261128-141) |
| lab | `programmable.transition-energy` | closed-form | `ProgrammableLaboratory.ThePredictionsAreTheStructuresModelsAgainstClosedForms` | 3 x 0.1 J for the covers; 2 (f d / eta + P_h T) + 0.3 J for the gates and covers (REQ-CHAT-20261128-141) |
| lab | `electrical.thermoelectric-generator` | closed-form | `LaboratoryDomains.ThermoelectricOutputFollowsTheClosedForm` | V = Voc R/(R + R_int) |
| lab | `optical.photovoltaic-iv` | independent-implementation | `EnergyConversion.TheDiodeEquationAgreesWithItsClosedForms` | Newton against the Lambert-W solution; Voc and Isc closed forms (the model evaluates the same cell current) |
| lab | `thermal.layered-conduction` | closed-form | `LaboratoryDomains.LayeredConductionTemperaturesAndGradients` | series conduction with contact jumps |
| conversion | `conversion.thermoelectric` | closed-form | `EnergyConversion.AThermoelectricGeneratorMatchesTheConstantPropertyClosedForm` | constant-property couple: I, Qh, P and the efficiency |
| conversion | `conversion.photovoltaic` | independent-implementation | `EnergyConversion.TheDiodeEquationAgreesWithItsClosedForms` | Newton against the Lambert-W solution; Voc, Isc, Green's fill factor |
| conversion | `conversion.piezoelectric-continuum` | closed-form | `PiezoelectricSolid.ASeriesBimorphBendsByThreeHalvesD31VLSquaredOverTSquared` | bimorph tip (3/2) d31 V L^2/t^2 |
| matter | `electrical` | closed-form | `ReferenceResults.TheThroughThicknessElectricalAnalysisIsTheSeriesSum` | R = sum t/sigma + R_c and 1/C = sum t/(eps0 eps_r) from the stack's own layers |
| multiscale | `rve.electrical-conductivity` | closed-form | `ReferenceResults.ALayeredRveConductsInSeriesAcrossAndInParallelAlong` | layered RVE: exact series and parallel conductivities |
| multiscale | `rve.static-permittivity` | closed-form | `ReferenceResults.ALayeredRveConductsInSeriesAcrossAndInParallelAlong` | layered RVE: exact series and parallel permittivities |
| material-state | `mechanics.damage.point` | closed-form | `ReferenceResults.DamageSoftensAlongTheClosedFormOfItsLaw` | sigma = E k0 exp(-(eps - k0)/(kF - k0)) and E k0^n eps^(1-n); the work to failure |
| lab | `functional.metric` | closed-form | `ReferenceResults.AFunctionalMetricPredictionIsTheHelmholtzClosedForm` | f0 = (c/2 pi) sqrt(S/(V Leff)) of the example resonator |
| lab | `matter.stack-metric` | closed-form | `ReferenceResults.AStackMetricPredictionIsTheSeriesResistanceClosedForm` | temperature drop q (sum t/k + R_c) of the coated wall |
| lab | `magnetic.magnetostrictive-harvester` | independent-implementation | `ReferenceResults.TheMagnetostrictiveHarvesterMatchesATimeIntegrationOfItsEquations` | the lumped parameters from the rod's data and an RK4 integration of the coupled equations to steady state |
| lab | `conversion.electric-bell` | closed-form | `ElectricBellResponse.TheReferenceMatchesTheChainWrittenOutByHand` | the model is the chain's harmonic solution (BellLaboratory.TheModelIsTheChainsHarmonicSolution, with I = V/R and P = V^2/2R), whose reference is the chain written out by hand |
| lab | `acoustic.energy-harvester` | delegates | `HarvesterLaboratory.TheModelIsTheDevicesCoupledSolution` | the model is the device's coupled harmonic solution (I = V/R, P = V^2/2R, the acceleration omega^2 times the deflection), whose reference is `conversion.energy-harvester`; its terminals' impedance equals a direct load sweep's optimal resistor within 1 %, a separate code path |
| lab | `computing.network-transfer` | delegates | `ComputingExperiment.TheLaboratoryModelIsTheBackendsTransfer` | delegates to `computing/backends.acoustic.helmholtz-network`: the prediction is the design backend's transfer H(output, input) of the configuration, with the parameters written into it |
| lab | `fpcm.induced-strain` | closed-form | `FpcmLaboratory.TheModelsPredictTheMechanismsClosedForms` | S1 = d31 V / t, S3 = d33 V / t and the restrained prestress -d31 (V / t) / (s11 + s12) with the laboratory's parameter values (REQ-CHAT-20261128-162) |
| lab | `fpcm.shunt-response` | closed-form | `FpcmLaboratory.TheModelsPredictTheMechanismsClosedForms` | the open layer's Y^E / (1 - k31^2) times the strain amplitude and the resistive loss peak k31^2 / (2 sqrt(1 - k31^2)) (REQ-CHAT-20261128-162) |
| lab | `fpcm.switching` | closed-form | `FpcmLaboratory.TheModelsPredictTheMechanismsClosedForms` | the first-order step V2 + (V1 - V2) exp(-(t - t0) / tau) (REQ-CHAT-20261128-162) |
| lab | `distributed.node-transfer` | delegates | `DistributedLaboratory.ANodeParameterIsCalibratedIntoANewSystemRevisionAndValidated` | delegates to `distributed/coupling:acoustic.freefield.point`: the network operator's transfer with the parameters written into the system (REQ-CHAT-20261128-179) |
| conversion | `conversion.magnetostrictive` | independent-implementation | `ReferenceResults.TheMagnetostrictiveHarvesterMatchesATimeIntegrationOfItsEquations` | the lumped parameters from the rod's data and an RK4 integration of the coupled equations |
| coupling | `thermal.temperature-to-thermal-properties` | none | - | experimental: property laws are evaluated and tested, but no coupled conduction with k(T) is compared with an independent solution (Kirchhoff transform) yet |
| adaptive | `nonlinear-transient` | closed-form | `NonlinearNetwork.DuffingFreePeriodMatchesTheEllipticIntegralHardeningAndSoftening` | the exact periods 4 K(m) / W of the free Duffing oscillator (cn solution) and 4 sqrt(L/g) K(sin^2(theta0/2)) of the pendulum; adaptive-system study kinds (REQ-CHAT-20261128-123) |
| adaptive | `nonlinear-frequency-sweep` | independent-implementation | `NonlinearResponse.ContinuationFollowsTheBranchThroughItsTwoSaddleNodes` | the fold (jump) frequencies and the three amplitudes of the harmonic-balance Duffing response (REQ-CHAT-20261128-124) |
| adaptive | `nonlinear-amplitude-sweep` | independent-implementation | `NonlinearResponse.AnAmplitudeSweepAboveResonanceIsHysteretic` | the fold forces of the harmonic-balance Duffing response (REQ-CHAT-20261128-124) |
| adaptive | `stability` | closed-form | `Stability.EquilibriaOfADoubleWellHaveTheirClosedFormEigenvalues` | eigenvalues (-c +- sqrt(c^2 + 4k))/2 at the hilltop and (-c +- i sqrt(8k - c^2))/2 in the wells (REQ-CHAT-20261128-124) |
| adaptive | `coupled-resonators` | published-benchmark | `EnergyTransfer.CoupledDuffingOscillatorsSelfTrapAboveTheDimerThreshold` | the self-trapping threshold A^2 = 16 kc / (3 alpha) of the discrete self-trapping dimer (Kenkre and Campbell 1986); the linear beat period (REQ-CHAT-20261128-125) |
| adaptive | `resonance-tracking` | closed-form | `ResonanceTracker.AStationaryToneIsEstimatedAtTheCramerRaoBound` | the Cramer-Rao bound (fs / 2 pi) sqrt(12 / (eta N (N^2 - 1))) of a tone's frequency in white noise; a single mode's phase and Lorentzian response (REQ-CHAT-20261128-126) |
| adaptive | `closed-loop` | independent-implementation | `ClosedLoop.APidLoopEqualsTheExactlySampledLinearLoopAndTracksAStep` | the exactly sampled linear loop; the delay and gain margins against growing and decaying simulations (REQ-CHAT-20261128-127) |
| adaptive | `linear-analysis` | closed-form | `LinearSystem.TheLinearizationOfADuffingOscillatorAboutADisplacedEquilibriumIsTheAnalyticJacobian` | A = [[0, 1], [-(k + 3 alpha x0^2)/m, -c/m]] (REQ-CHAT-20261128-127) |
| adaptive | `adaptive-resonator` | closed-form | `TunableNetwork.ChangingTheStiffnessUnderLoadDoesParametricWorkAndTheLedgerCloses` | adiabatic invariance E / omega of a slowly tuned oscillator; the steady harmonic solution of the harvester (REQ-CHAT-20261128-128) |
| adaptive | `tunable-bandgap` | closed-form | `AdaptiveSystemStudies.TheBandGapOfALocallyResonantLatticeMovesWithItsResonatorStiffness` | the negative-mass band [f2, f2 sqrt(1 + m2/m1)] and the Bloch decay per cell against the finite chain (REQ-CHAT-20261128-128) |
| adaptive | `adaptive-harvester` | independent-implementation | `AdaptivePlant.TheTimeDomainHarvesterReachesTheSteadyHarmonicSolution` | the steady harmonic (phasor) solution of mechanics/PiezoelectricBeam.h for the fixed mode (REQ-CHAT-20261128-129) |
| adaptive | `ars-1` | independent-implementation | `AdaptivePlant.TheTimeDomainHarvesterReachesTheSteadyHarmonicSolution` | the steady harmonic (phasor) solution of mechanics/PiezoelectricBeam.h for case A (the fixed mode of REH-1A); the other cases are this application's own computation (REQ-CHAT-20261128-132) |
| computing | `encodings.amplitude` | closed-form | `ComputingEncoding.TheDecodedUncertaintyIsTheDeviationSeededNoiseGives` | the deviation sqrt(2/N) sigma of a rectangular-window tone amplitude over N samples against seeded noise; exact round trips (REQ-CHAT-20261128-144) |
| computing | `encodings.phase` | closed-form | `ComputingEncoding.PhaseEncodingRoundTripsThroughADelayAndAReferenceOffset` | the phase phi0 + (v - min)/(max - min) Phi of the encoding and the phase 2 pi f d of a known delay (REQ-CHAT-20261128-144) |
| computing | `encodings.frequency` | published-benchmark | `ComputingEncoding.FrequencySymbolsRoundTripAndTheErrorRateFollowsTheNoncoherentFormula` | the symbol error rate of noncoherent orthogonal M-ary detection, Proakis, Digital Communications, eq. 4.5-43 (REQ-CHAT-20261128-144) |
| computing | `encodings.time` | published-benchmark | `ComputingEncoding.PulsePositionsRoundTripThroughADelayAndTheErrorRateFollowsTheFormula` | pulse-position symbols against the noncoherent orthogonal M-ary error rate (Proakis eq. 4.5-43), through a known delay (REQ-CHAT-20261128-144) |
| computing | `encodings.spatial` | closed-form | `ComputingEncoding.SpatialAndMultichannelEncodingsCarryAChannelAndAVector` | the excited channel recovered (REQ-CHAT-20261128-144) |
| computing | `encodings.multichannel` | closed-form | `ComputingEncoding.SpatialAndMultichannelEncodingsCarryAChannelAndAVector` | each component recovered through its own encoding (REQ-CHAT-20261128-144) |
| computing | `decodings.amplitude` | delegates | `ComputingEncoding.TheDecodedUncertaintyIsTheDeviationSeededNoiseGives` | delegates to `computing/encodings.amplitude`: the decoder of the amplitude encoding (REQ-CHAT-20261128-144) |
| computing | `decodings.phase` | delegates | `ComputingEncoding.PhaseEncodingRoundTripsThroughADelayAndAReferenceOffset` | delegates to `computing/encodings.phase`: the decoder of the phase encoding (REQ-CHAT-20261128-144) |
| computing | `decodings.frequency-band` | delegates | `ComputingEncoding.FrequencySymbolsRoundTripAndTheErrorRateFollowsTheNoncoherentFormula` | delegates to `computing/encodings.frequency`: the decoder of the frequency encoding (REQ-CHAT-20261128-144) |
| computing | `decodings.time-slot` | delegates | `ComputingEncoding.PulsePositionsRoundTripThroughADelayAndTheErrorRateFollowsTheFormula` | delegates to `computing/encodings.time`: the decoder of the pulse-position encoding (REQ-CHAT-20261128-144) |
| computing | `sensors.ideal` | delegates | `ComputingReadout.AnEncodedValueIsRecoveredThroughSensorsWithItsUncertainty` | delegates to `computing/sensors.linear`: the linear sensor without its terms (REQ-CHAT-20261128-144) |
| computing | `sensors.linear` | closed-form | `ComputingReadout.ABandLimitedSensorReadsTheFirstOrderResponseAndACalibrationTakesItOut` | the discrete first-order response (1 - a)/(1 - a e^{-j w / fs}) at its continuous closed form 1/(1 + j f/fc); calibration recovering it; quantization, noise, jitter and phase-reference deviations against their stated values (REQ-CHAT-20261128-144) |
| computing | `representations.real-scalar` | delegates | `ComputingEncoding.AmplitudeEncodingRoundTripsSignedAndUnsignedValues` | delegates to `computing/encodings.amplitude`: carried by the encodings (REQ-CHAT-20261128-144) |
| computing | `representations.real-vector` | delegates | `ComputingEncoding.SpatialAndMultichannelEncodingsCarryAChannelAndAVector` | delegates to `computing/encodings.multichannel`: carried by the multi-channel encoding (REQ-CHAT-20261128-144) |
| computing | `representations.symbols` | delegates | `ComputingEncoding.FrequencySymbolsRoundTripAndTheErrorRateFollowsTheNoncoherentFormula` | delegates to `computing/encodings.frequency`: carried by the symbol encodings (REQ-CHAT-20261128-144) |
| computing | `backends.mechanical.lumped-network` | closed-form | `TransferMatrix.TwoCoupledResonatorsFollowTheirClosedFormAndAreReciprocal` | the 2 x 2 dynamic stiffness inverted by hand; the transient integrator against the phasor solution in the filter test (REQ-CHAT-20261128-145) |
| computing | `backends.acoustic.helmholtz-network` | independent-implementation | `ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels` | one resonator against analyzeHelmholtz (frequency, Q, the Q-fold cavity pressure); two against manipulators::coupledHelmholtz's modes; the power balance (REQ-CHAT-20261128-145) |
| computing | `backends.acoustic.free-field` | closed-form | `ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition` | the monopole superposition j w rho Q e^{-jkr} / (4 pi r) at the bisector and at a half-wavelength point (REQ-CHAT-20261128-145) |
| computing | `backends.acoustic.fdtd` | independent-implementation | `ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition` | the full-wave field on a 17-cells-per-wavelength grid against the free-field closed form (5 % in magnitude, 0.1 rad in phase) (REQ-CHAT-20261128-145) |
| computing | `operations.weighted-combination` | closed-form | `ComputingOperations.InterferenceCombinesTheInputsWithTheWeightsTheGeometryRealizes` | the decoded output against sum w_i v_i; the intensity ratio (a + b)^2 / (a^2 + b^2) of the combined field (REQ-CHAT-20261128-145) |
| computing | `operations.interference-combination` | closed-form | `ComputingOperations.InterferenceCombinesTheInputsWithTheWeightsTheGeometryRealizes` | equal paths realize equal weights; the combined field's intensity against the parts' (REQ-CHAT-20261128-145) |
| computing | `operations.cancellation` | closed-form | `ComputingOperations.InterferenceCombinesTheInputsWithTheWeightsTheGeometryRealizes` | the suppression 20 log10 |1 - r1 / r2| at a half-wavelength path difference (REQ-CHAT-20261128-145) |
| computing | `operations.linear-transform` | delegates | `ComputingOperations.TheRealizedMatrixIsKeptApartFromTheNumericOne` | delegates to `computing/backends.mechanical.lumped-network`: the realized matrix is the backend's; the numeric application is kept apart (REQ-CHAT-20261128-145) |
| computing | `operations.frequency-selective-filter` | closed-form | `ComputingOperations.ASingleResonatorIsTheSecondOrderBandPassItsReferenceDescribes` | a resonator's mobility is exactly the second-order band-pass with B = c / (2 pi m); the centre's sensitivities +1/2 to the stiffness and -1/2 to the mass (REQ-CHAT-20261128-145) |
| computing | `operations.band-separation` | delegates | `ComputingOperations.AResonatorArraySeparatesBands` | delegates to `computing/backends.mechanical.lumped-network`: the separation matrix of a resonator array from the backend's transfer (REQ-CHAT-20261128-145) |
| computing | `operations.delay` | closed-form | `ComputingOperations.DelayPhaseAndCorrelationAreReadFromTheRealizedResponse` | the group delay r / c of a free-field path (REQ-CHAT-20261128-145) |
| computing | `operations.phase-shift` | closed-form | `ComputingOperations.DelayPhaseAndCorrelationAreReadFromTheRealizedResponse` | the phase of 1 / (k - m w^2 + j w c) (REQ-CHAT-20261128-145) |
| computing | `operations.convolution` | independent-implementation | `ComputingOperations.ANetworkConvolvesItsInputWithItsOwnImpulseResponse` | the Runge-Kutta response against the digital convolution of the input with the network's impulse response (REQ-CHAT-20261128-145) |
| computing | `operations.correlation` | delegates | `ComputingOperations.DelayPhaseAndCorrelationAreReadFromTheRealizedResponse` | delegates to `computing/backends.mechanical.lumped-network`: digital analysis of the backend's outputs (hybrid) (REQ-CHAT-20261128-145) |
| computing | `operations.feature-extraction` | independent-implementation | `ComputingOperations.ChangingTheConfigurationChangesTheOperation` | the response's peaks against the model's eigenvalues (REQ-CHAT-20261128-145) |
| computing | `decodings.peak-frequency` | delegates | `ComputingOperations.ChangingTheConfigurationChangesTheOperation` | delegates to `computing/operations.feature-extraction`: the peaks of feature extraction (REQ-CHAT-20261128-145) |
| computing | `decodings.spectral-features` | delegates | `ComputingOperations.ChangingTheConfigurationChangesTheOperation` | delegates to `computing/operations.feature-extraction`: the features of feature extraction (REQ-CHAT-20261128-145) |
| computing | `representations.signal` | delegates | `ComputingOperations.ANetworkConvolvesItsInputWithItsOwnImpulseResponse` | delegates to `computing/operations.convolution`: the sampled input of a convolution (REQ-CHAT-20261128-145) |
| computing | `referenceMethods.analytical` | delegates | `ComputingOperations.ASingleResonatorIsTheSecondOrderBandPassItsReferenceDescribes` | delegates to `computing/operations.frequency-selective-filter`: the analytical references of the operations (REQ-CHAT-20261128-145) |
| computing | `referenceMethods.digital` | delegates | `ComputingOperations.ANetworkConvolvesItsInputWithItsOwnImpulseResponse` | delegates to `computing/operations.convolution`: the digital references of the operations (REQ-CHAT-20261128-145) |
| computing | `referenceMethods.simulated` | delegates | `ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition` | delegates to `computing/backends.acoustic.fdtd`: the simulated outputs of the backends (REQ-CHAT-20261128-145) |
| computing | `couplings.abstract` | closed-form | `ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration` | an abstract edge adds nothing to the stiffness matrix (REQ-CHAT-20261128-145) |
| computing | `nodes.mass-resonator` | delegates | `ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration` | delegates to `computing/backends.mechanical.lumped-network`: built by the mechanical backend (REQ-CHAT-20261128-145) |
| computing | `nodes.mass` | delegates | `ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration` | delegates to `computing/backends.mechanical.lumped-network`: built by the mechanical backend (REQ-CHAT-20261128-145) |
| computing | `nodes.helmholtz-resonator` | delegates | `ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels` | delegates to `computing/backends.acoustic.helmholtz-network`: built by the Helmholtz backend (REQ-CHAT-20261128-145) |
| computing | `nodes.acoustic-cavity` | delegates | `ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels` | delegates to `computing/backends.acoustic.helmholtz-network`: built by the Helmholtz backend (REQ-CHAT-20261128-145) |
| computing | `nodes.source-point` | delegates | `ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition` | delegates to `computing/backends.acoustic.free-field`: built by the field backends (REQ-CHAT-20261128-145) |
| computing | `nodes.field-point` | delegates | `ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition` | delegates to `computing/backends.acoustic.free-field`: built by the field backends (REQ-CHAT-20261128-145) |
| computing | `couplings.spring` | delegates | `ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration` | delegates to `computing/backends.mechanical.lumped-network`: built by its backend (REQ-CHAT-20261128-145) |
| computing | `couplings.damper` | delegates | `ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration` | delegates to `computing/backends.mechanical.lumped-network`: built by its backend (REQ-CHAT-20261128-145) |
| computing | `couplings.acoustic-neck` | delegates | `ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels` | delegates to `computing/backends.acoustic.helmholtz-network`: built by its backend (REQ-CHAT-20261128-145) |
| computing | `couplings.acoustic-path` | delegates | `ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition` | delegates to `computing/backends.acoustic.free-field`: built by its backend (REQ-CHAT-20261128-145) |
| computing | `channelQuantities.force` | delegates | `TransferMatrix.OneResonatorIsTheClosedFormReceptanceMobilityAndAccelerance` | delegates to `computing/backends.mechanical.lumped-network`: an input or output quantity of its backend (REQ-CHAT-20261128-145) |
| computing | `channelQuantities.displacement` | delegates | `TransferMatrix.OneResonatorIsTheClosedFormReceptanceMobilityAndAccelerance` | delegates to `computing/backends.mechanical.lumped-network`: an input or output quantity of its backend (REQ-CHAT-20261128-145) |
| computing | `channelQuantities.velocity` | delegates | `TransferMatrix.OneResonatorIsTheClosedFormReceptanceMobilityAndAccelerance` | delegates to `computing/backends.mechanical.lumped-network`: an input or output quantity of its backend (REQ-CHAT-20261128-145) |
| computing | `channelQuantities.volume-velocity` | delegates | `ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition` | delegates to `computing/backends.acoustic.free-field`: an input or output quantity of its backend (REQ-CHAT-20261128-145) |
| computing | `channelQuantities.pressure` | delegates | `ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels` | delegates to `computing/backends.acoustic.helmholtz-network`: an input or output quantity of its backend (REQ-CHAT-20261128-145) |
| computing | `noise.sensor` | closed-form | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | the repeatability through the readout against sqrt(2/N) sigma with the noise model's term in quadrature (REQ-CHAT-20261128-147) |
| computing | `noise.excitation` | closed-form | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | the input SNR 20 log10(A / sqrt 2 / sigma) (REQ-CHAT-20261128-147) |
| computing | `noise.quantization` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/sensors.linear`: the readout's quantizer (REQ-CHAT-20261128-147) |
| computing | `noise.phase` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/sensors.linear`: the readout's phase-reference uncertainty (REQ-CHAT-20261128-147) |
| computing | `noise.timing` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/sensors.linear`: the readout's sampling jitter (REQ-CHAT-20261128-147) |
| computing | `noise.environment` | closed-form | `ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel` | a resonator's centre drift over the stated span (REQ-CHAT-20261128-147) |
| computing | `noise.component` | closed-form | `ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel` | the centre's deviation sqrt((sk/2)^2 + (sm/2)^2) f0 from the stiffness and mass spreads (REQ-CHAT-20261128-147) |
| computing | `uncertainty.monte-carlo` | closed-form | `ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel` | the Monte Carlo deviation of the centre against the closed form (REQ-CHAT-20261128-147) |
| computing | `uncertainty.linear` | closed-form | `ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel` | the linear deviation against the closed form (REQ-CHAT-20261128-147) |
| computing | `metrics.absolute-error` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.relative-error` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.rms-error` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.relative-rms` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.normalized-error` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/noise.sensor`: computed from the repeated readout (REQ-CHAT-20261128-147) |
| computing | `metrics.phase-error` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.amplitude-error` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.correlation` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.snr` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/noise.sensor`: computed from the repeated readout (REQ-CHAT-20261128-147) |
| computing | `metrics.repeatability` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/noise.sensor`: computed from the repeated readout (REQ-CHAT-20261128-147) |
| computing | `metrics.robustness` | delegates | `ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel` | delegates to `computing/uncertainty.monte-carlo`: the Monte Carlo of the tolerances (REQ-CHAT-20261128-147) |
| computing | `metrics.sensitivity` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.latency` | closed-form | `ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel` | the settling tau ln(1/tol) of a resonator, tau = 2 m / c (REQ-CHAT-20261128-147) |
| computing | `metrics.throughput` | closed-form | `ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel` | the settling tau ln(1/tol) of a resonator, tau = 2 m / c (REQ-CHAT-20261128-147) |
| computing | `metrics.energy` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.size` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.hardware-complexity` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.calibration-burden` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.readout-overhead` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/operations.interference-combination`: the run's comparison with its reference (REQ-CHAT-20261128-147) |
| computing | `metrics.reconfiguration-overhead` | closed-form | `ComputingTopology.ATransitionCostsParametricWorkActuatorEnergySettlingAndMeasurement` | the actuator energy (power per unit rate x travel) and the measurement window (REQ-CHAT-20261128-147) |
| computing | `boundaryComponents.excitation` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/metrics.latency`: a stated figure with its source, counted over the operation time (REQ-CHAT-20261128-147) |
| computing | `boundaryComponents.actuation` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/metrics.latency`: a stated figure with its source, counted over the operation time (REQ-CHAT-20261128-147) |
| computing | `boundaryComponents.sensing` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/metrics.latency`: a stated figure with its source, counted over the operation time (REQ-CHAT-20261128-147) |
| computing | `boundaryComponents.digitization` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/metrics.latency`: a stated figure with its source, counted over the operation time (REQ-CHAT-20261128-147) |
| computing | `boundaryComponents.control` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/metrics.latency`: a stated figure with its source, counted over the operation time (REQ-CHAT-20261128-147) |
| computing | `boundaryComponents.electronics` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/metrics.latency`: a stated figure with its source, counted over the operation time (REQ-CHAT-20261128-147) |
| computing | `boundaryComponents.computation` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/metrics.latency`: a stated figure with its source, counted over the operation time (REQ-CHAT-20261128-147) |
| computing | `boundaryComponents.reconfiguration` | delegates | `ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference` | delegates to `computing/metrics.latency`: a stated figure with its source, counted over the operation time (REQ-CHAT-20261128-147) |
| computing | `backends.mechanical.nonlinear-network` | closed-form | `ComputingNonlinear.TheSnapThroughElementHasTwoStatesABarrierAndASwitchingForce` | the wells +-sqrt(|k1|/k3), their eigenvalues, and the static switching force 2|k1|/3 sqrt(|k1|/3k3) approached by the slow loop (REQ-CHAT-20261128-148) |
| computing | `couplings.polynomial-spring` | delegates | `ComputingNonlinear.TheSnapThroughElementHasTwoStatesABarrierAndASwitchingForce` | delegates to `computing/backends.mechanical.nonlinear-network`: built by the nonlinear backend (REQ-CHAT-20261128-148) |
| computing | `operations.threshold` | closed-form | `ComputingNonlinear.ABistableElementComputesAThresholdAndHoldsABit` | the realized pulse threshold within 10 % of the static switching force; the decisions of a digital threshold (REQ-CHAT-20261128-148) |
| computing | `operations.hysteretic-memory` | closed-form | `ComputingNonlinear.ABistableElementComputesAThresholdAndHoldsABit` | the states after a pulse sequence against a digital set-reset register (REQ-CHAT-20261128-148) |
| computing | `decodings.threshold` | delegates | `ComputingNonlinear.ABistableElementComputesAThresholdAndHoldsABit` | delegates to `computing/operations.threshold`: the nearest stable state (REQ-CHAT-20261128-148) |
| computing | `excitations.harmonic` | closed-form | `ComputingExperiment.ExcitationsAreTheirFormulas` | A cos(2 pi f t + phi) sample by sample (REQ-CHAT-20261128-151) |
| computing | `excitations.multitone` | closed-form | `ComputingExperiment.ExcitationsAreTheirFormulas` | each line's amplitude read over whole periods (REQ-CHAT-20261128-151) |
| computing | `excitations.sweep` | closed-form | `ComputingExperiment.ExcitationsAreTheirFormulas` | 2 (f0 T + (f1 - f0) T / 2) zero crossings, silence after T (REQ-CHAT-20261128-151) |
| computing | `excitations.noise` | closed-form | `ComputingExperiment.ExcitationsAreTheirFormulas` | the stated rms; no power outside the band (REQ-CHAT-20261128-151) |
| computing | `encodings.material-state` | closed-form | `ComputingMaterialState.AShuntCapacitanceCarriesAValueWithinItsStepAndItsUncertainty` | the shunted layer's Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s)) inverted by the decoder: the decoded error within the control's step (REQ-CHAT-20261128-164) |
| computing | `couplings.acoustic-piston` | closed-form | `ComputingProgrammable.APistonPathCouplesTwoCavitiesAsItsThreeCoordinateNetworkSays` | the three-coordinate network of a neck, a piston and two cavities solved directly, and the power balance with the suspension's loss (REQ-CHAT-20261128-165) |
| computing | `programmableGeometries.axial-strip` | closed-form | `ComputingProgrammable.TheStripsStiffnessComesFromTheMaterialStateStageByStage` | k = Y_eff w t / L of the strips against Y^E (short circuit) and Y^E / (1 - k31^2) (open circuit) (REQ-CHAT-20261128-165) |

## Gaps

- **`thermal.temperature-to-thermal-properties`** (experimental): property laws are
  evaluated and tested. No coupled conduction with a temperature-dependent
  conductivity is compared yet with an independent solution, such as the Kirchhoff
  transform of steady conduction.
- **Partial references**, where only part of a model is compared with an independent value:
  - the damaged cantilever: only the undamaged modes;
  - the Preisach model: only the uniform density;
  - the split-ring array: circuit formulas, no full-wave comparison.

## Added by this audit

Seven entries had no independent reference before REQ-CHAT-20261128-011:
- the through-thickness electrical analysis;
- the RVE electrical conductivity and static permittivity;
- the damage law;
- the functional-metric and stack-metric laboratory models;
- the magnetostrictive harvester.

Their tests are in `tests/core/test_reference_results.cpp`.

## Added by REQ-CHAT-20261128-182

The registry has one entry per solver. `acoustic.fdtd` keeps its two-dimensional
closed-form reference and gains a second, three-dimensional one that is not a
registry row:

- `FdtdPropagation3D.AMonopoleBehindALayeredSphereMatchesTheExactSeries`
  (closed-form): a monopole outside a sphere of three concentric fluid layers,
  against the spherical-harmonic series with pressure and normal velocity
  matched at every interface, implemented in the test. Steady-state amplitude
  on the axis behind the sphere within 5 % at ten cells per wavelength (1.2 %
  found at three quarters of a wavelength of radius, 2.6 % at one wavelength),
  in front of it within 3 %. This is the first reference of the 3D scheme
  with materials; it is smaller than the
  demonstration it supports (`docs/demos/LIVING_WAVE_ENGINE.md`).
- The measurements of a transient run (`fdtd::transientMetrics`) are checked on
  analytic fields: `TransientMetrics.WidthConcentrationAndSidelobesOfKnownFields`.

## Added by REQ-CHAT-20261129-006

`coupling.surface-radiation.fdtd` (`coupling::radiateSurface`,
`src/core/coupling/SurfaceRadiation.h`): the sound a vibrating surface radiates,
by the acoustic FDTD solver in the steady state. The body is rigid cells; each
patch's volume velocity v_n A is driven through the staircase faces next to it,
which in the scheme is those faces moving. The tests are in
`tests/core/test_surface_radiation.cpp`. A sphere of radius a = 0.05 m. Each
figure is the worst over the probes and over three positions of the sphere on
the grid. The positions are a cell corner, a cell centre and a generic point.
Where the body falls on the grid changes its staircase.

- **Pulsating sphere** (monopole), 15 probes at 2a, 3a and 4a in five directions,
  against the closed form:

  | ka | Cells per wavelength | Cells of radius | Amplitude | Phase (rad) | Power / exact |
  |---|---|---|---|---|---|
  | 1.5 | 10 | 2.4 | 6.7 % | 0.069 | 0.978 to 0.993 |
  | 1.5 | 15 | 3.6 | 3.8 % | 0.049 | 0.957 to 1.027 |
  | 1.5 | 20 | 4.8 | 2.6 % | 0.020 | 0.972 to 0.994 |
  | 0.5 | 40 | 3.2 | 0.87 % | 0.014 | 0.988 to 0.999 |

  Only the 10, 20 and 40 rows are run by the test; the 15 row was measured with
  the same probes and positions. The tolerances are 8 % / 0.08 rad / 3 %,
  3.5 % / 0.03 rad / 3.5 % and 1.2 % / 0.02 rad / 1.6 %.

  The body must be resolved in cells, not only the wavelength. At ka = 0.5 and
  10 cells per wavelength the sphere is 0.8 cells in radius: 15 % in amplitude
  and up to 18 % in power. At 15 cells per wavelength it is 1.2 cells: 8.6 %.

  The pressure error roughly halves when the cell is halved. The power error does
  not fall steadily: it follows where the staircase puts the sphere's effective
  radius. For a given volume velocity the power goes as 1/(1 + (ka)^2), so an
  error of 0.2 cell in radius is 3 % at ka = 1.5.
- **Oscillating rigid sphere** (dipole, v_n = U cos(theta), ka = 1), probes at 3a,
  against -j rho c U cos(theta) h1(kr)/h1'(ka) and the power
  1/2 Re(-j rho c U^2 h1(ka)/h1'(ka)) 4 pi a^2/3:

  | Cells per wavelength | Cells of radius | Pattern \|p\|/\|p(0)\| vs \|cos\| | Null at 90 degrees | Front/back antiphase | Amplitude | Phase (rad) | Power / exact |
  |---|---|---|---|---|---|---|---|
  | 20 | 3.2 | 0.0065 | 1.4e-2 of the axis | 0.0096 rad | +9.8 % | 0.042 | 1.13 to 1.19 |
  | 40 | 6.4 | 0.0036 | 3.6e-3 | 0.0023 rad | +4.7 % | 0.023 | 1.06 to 1.08 |

  The pattern and the null are resolved closely. The dipole's strength is not:
  the front and back cancel, and the staircase moves more air than the sphere
  does. This error is first order in dx/a, against the second-order behaviour of
  the pressure of a given volume velocity. Every radiator whose net volume
  velocity cancels shares this limit, the bending modes of a bell among them.
  Resolve such a body by six or more cells of radius. Quote the change between
  two resolutions as the uncertainty.
- **Rigid wall** (the axis-aligned plane is the grid's own face): a pulsating
  hemisphere standing on the wall, ka = 1.5, 20 cells per wavelength. Against the
  whole sphere's closed form, with half the volume velocity: 1.3 % in amplitude
  and 0.016 rad in phase, the probes on the wall included. The power is 0.997 of
  half the sphere's. Against the whole sphere in free space on the mirrored
  cells, the pressure per unit volume velocity is twice the free one within
  1.8e-3. That residual comes from the patches at the rim, where the wall's face
  and the mirrored body differ.
- **Power check**: `radiatedPower` is the flux 1/2 Re(p v*) through a closed box
  of cell faces. `surfacePower` is 1/2 Re sum p conj(v_n) A at the driven cells.
  In every run above they agree within 3e-8 of the power, and the field changes by
  less than 1e-7 between the last two analysis windows. In the steady state they
  are equal by the scheme's energy balance over the lossless air between them.
  Their agreement therefore shows that the run is steady and the box closed. It
  is not an independent accuracy check.
- **Reported, not hidden**: a shell thinner than a cell (no rigid cell between its
  faces), patches with no rigid face behind them, faces of opposite orientation in
  one cell, probes in the body or behind the wall, probes interpolated linearly
  next to the body, and an unsteady run. Each has a warning, tested in
  `SurfaceRadiation.AShellThinnerThanACellIsReportedAndInvalidInputIsRefused`.
  The CUDA backend is refused, never substituted.
