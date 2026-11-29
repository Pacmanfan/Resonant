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
| simulation | `acoustic.freefield.analytical` | closed-form | `AcousticPropagation.SingleSourceSphericalSpreading` | point-source amplitude A (1 m)/r |
| simulation | `acoustic.reflector.kirchhoff` | closed-form | `ReflectorModel.LargeFlatRigidPlateActsAsAnImageSource` | the mirror-image point source exp(-jkr)/r |
| simulation | `acoustic.fdtd` | closed-form | `FdtdPropagation.LineSourceIn2DFollowsTheHankelFunction` | 2D line source (rho S/4)|H0(2)(kr)| |
| simulation | `mechanics.fe` | published-benchmark | `MechanicalPlate.ClampedPlateAndCentralLoadMatchClassicalCoefficients` | Leissa clamped plate 35.99; Timoshenko central-load deflection |
| simulation | `em.analytical` | closed-form | `EmAntennas.ThinDipoleImpedanceAndPatternMatchTheClassicalValues` | induced-EMF dipole impedance 73.08 + j42.51 ohm, directivities |
| simulation | `em.yee` | closed-form | `EmYee.PECCylinderScatteringMatchesTheSeriesSolutionAndConvergesWithRefinement` | Bessel/Hankel series of a PEC cylinder |
| multiscale | `rve.thermal-conductivity` | closed-form | `MultiscaleDerivations.TheArrangementNotTheFractionSetsTheConductivity` | layered RVE: exact series and parallel conductivities |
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
| lab | `design-revision.metric` | record | `LaboratoryModels.CoupledEvolutionFunctionalMetricPropertyAndRevision` | reads a promoted candidate's stored evaluation; calculates nothing |
| lab | `acoustic.helmholtz-gain` | closed-form | `HelmholtzResonator.LumpedModelFollowsItsClosedForms` | f0 = c/(2 pi) sqrt(S/(V Leff)) and the half-power bandwidth f0/Q of the function the model evaluates |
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
