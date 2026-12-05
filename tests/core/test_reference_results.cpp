// Independent references (REQ-CHAT-20261128-011, RES-VAL-001, ADR-000240): every solver,
// analysis, model and coupling the application offers names at least one test that compares
// its result with an independently calculated value - a closed form, a published benchmark
// or an independent implementation (a different method computing the same quantity).
// Laboratory models that only pass a solver through name that solver's reference; models that
// only read a stored record calculate nothing. An experimental coupling may be listed as a gap,
// and the gap is stated. The registry below is checked against the live catalogs: a new entry
// without a reference fails here.
//
// The remaining tests are the references the audit found missing.
#include "MatterFixture.h"

#include "computing/ComputingCatalog.h"
#include "coupling/AdaptiveStudies.h"
#include "coupling/CouplingModels.h"
#include "coupling/FunctionalAnalyses.h"
#include "coupling/LaboratoryModels.h"
#include "coupling/MaterialStateModels.h"
#include "coupling/MatterAnalyses.h"
#include "coupling/MultiscaleDerivations.h"
#include "functional/Analysis.h"
#include "distributed/DistributedSystem.h"
#include "fpcm/Mechanisms.h"
#include "mechanics/Damage.h"
#include "mechanics/Magnetostrictive.h"
#include "multiscale/Representation.h"
#include "services/Services.h"
#include "services/Session.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <filesystem>
#include <map>
#include <set>

using namespace matter_test;

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Reference {
    const char* catalog;
    const char* id;
    const char* test;       // Suite.Name ("" only for a stated gap)
    const char* kind;       // closed-form, published-benchmark, independent-implementation, delegates, record, none
    const char* delegatesTo;  // catalog/id whose reference applies (kind delegates)
    const char* reference;
};

const std::vector<Reference>& registry()
{
    static const std::vector<Reference> r = {
    {"matter", "laminate", "MatterMechanics.BilayerStiffnessNeutralAxisAndVoigtModulus", "closed-form", "", "hand-derived bilayer: Voigt modulus, neutral axis and EI by the parallel-axis theorem"},
    {"matter", "modes", "MatterMechanics.CantileverAndPlateModes", "closed-form", "", "Euler-Bernoulli cantilever roots and Navier plate frequency"},
    {"matter", "harvester", "MatterMechanics.OptimumLoadAndWeakCoupling", "closed-form", "", "weak-coupling optimum load R omega C = 1; Rayleigh static-shape frequency ratio"},
    {"matter", "thermal", "MatterAnalyses.TheThermalBarrierInSeriesWithItsContactResistance", "closed-form", "", "hand series sum of t/k plus the contact resistance"},
    {"matter", "electromagnetic", "LayeredMedia.ASingleInterfaceGivesTheFresnelCoefficients", "closed-form", "", "Fresnel coefficients r = (1 - n)/(1 + n)"},
    {"matter", "coupled-engine", "MatterCoupling.TheBarrierStackRunsInTheCoupledEngine", "closed-form", "", "series heat flux 500/(sum t/k + Rc) and the interface jump"},
    {"matter", "layered-solid", "LayeredSolid.ThickCylinderUnderInternalPressureMatchesLame", "closed-form", "", "plane-strain Lame solution"},
    {"matter", "layered-solid-thermal", "LayeredSolid.RadialConductionThroughACoatedPipeMatchesTheLogarithmicProfile", "closed-form", "", "cylindrical conduction with a contact resistance"},
    {"matter", "piezoelectric-solid", "PiezoelectricSolid.AFreePlateUnderVoltageStrainsByItsD33AndD31", "closed-form", "", "uniform-field piezoelectric solution: -d33 V, -d31 V L/t, the charge"},
    {"matter", "interface-response", "InterfaceResponse.InterfacialDampingAgainstTheComplexSeriesStiffness", "independent-implementation", "", "the complex series stiffness of springs and dashpots, against the element-by-element solution"},
    {"simulation", "acoustic.freefield.analytical", "AcousticPropagation.SingleSourceSphericalSpreading", "closed-form", "", "point-source amplitude A (1 m)/r"},
    {"simulation", "acoustic.reflector.kirchhoff", "ReflectorModel.LargeFlatRigidPlateActsAsAnImageSource", "closed-form", "", "the mirror-image point source exp(-jkr)/r"},
    {"simulation", "acoustic.fdtd", "FdtdPropagation.LineSourceIn2DFollowsTheHankelFunction", "closed-form", "", "2D line source (rho S/4)|H0(2)(kr)|"},
    {"simulation", "mechanics.fe", "MechanicalPlate.ClampedPlateAndCentralLoadMatchClassicalCoefficients", "published-benchmark", "", "Leissa clamped plate 35.99; Timoshenko central-load deflection"},
    {"simulation", "em.analytical", "EmAntennas.ThinDipoleImpedanceAndPatternMatchTheClassicalValues", "closed-form", "", "induced-EMF dipole impedance 73.08 + j42.51 ohm, directivities"},
    {"simulation", "em.yee", "EmYee.PECCylinderScatteringMatchesTheSeriesSolutionAndConvergesWithRefinement", "closed-form", "", "Bessel/Hankel series of a PEC cylinder"},
    {"multiscale", "rve.thermal-conductivity", "MultiscaleDerivations.TheArrangementNotTheFractionSetsTheConductivity", "closed-form", "", "layered RVE: exact series and parallel conductivities"},
    {"multiscale", "rve.elastic-stiffness", "MultiscaleElastic.TheStiffnessOfALaminateIsTheBackusAverageOfTheLibrarysValues", "closed-form", "", "layered cell: the Backus average of the stiffness"},
    {"multiscale", "atomistic.elastic-constants", "Atomistic.ElasticConstantsObeyCauchyAndGiveKittelsBulkModulus", "independent-implementation", "", "bulk modulus from brute-force lattice sums; Kittel's value"},
    {"multiscale", "atomistic.md-nve", "Atomistic.NveDynamicsConservesEnergyWithTheTimeStepSquared", "closed-form", "", "equipartition (mean temperature half the initial) besides energy conservation with dt^2"},
    {"functional", "em.cavity.rectangular", "FunctionalExamples.MicrowaveCavityMatchesTheClosedFormsAndLosses", "closed-form", "", "TE101 frequency, wall Q and fill Q"},
    {"functional", "optics.resonator.two-mirror", "FunctionalExamples.OpticalResonatorStabilityModesAndSweep", "closed-form", "", "g-parameters, waist, free spectral range, finesse"},
    {"functional", "acoustic.horn", "AcousticHorn.AnExponentialHornWithItsOutgoingLoadIsTheInfiniteHorn", "closed-form", "", "infinite exponential horn throat impedance"},
    {"functional", "mechanics.modal", "FunctionalExamples.MechanicalResonatorMatchesEulerBernoulliReusesItsMeshAndHasTheLengthSensitivity", "closed-form", "", "Euler-Bernoulli first mode; d ln f/d ln L = -2"},
    {"functional", "em.periodic.layers", "FunctionalExamples.UnitCellGapMatchesTheQuarterWaveDesignAndTheStack", "closed-form", "", "quarter-wave gap centre and width (4/pi) asin((n1-n2)/(n1+n2))"},
    {"functional", "mechanics.periodic-rod", "MechanicalExamples.G_PeriodicRodHasTheStopBandsOfItsBlochAnalysisAndTransmitsNothingInThem", "closed-form", "", "the closed-form rod dispersion's stop bands"},
    {"functional", "multiphysics.coupled-slab", "CoupledValidation.MicrowaveAbsorptionHeatsASlab", "independent-implementation", "", "double quadrature of the exact absorption profile with Robin faces"},
    {"functional", "acoustic.helmholtz", "ResonanceExamples.HelmholtzResonatorMatchesItsClosedFormAndTheDuctModel", "closed-form", "", "f0 = (c/2 pi) sqrt(S/(V Leff)); the stepped-duct model"},
    {"functional", "mechanics.cantilever-resonator", "ResonanceExamples.CantileverResonatorMatchesBeamTheoryAndItsRingDown", "closed-form", "", "Euler-Bernoulli f1 and Q = 1/eta"},
    {"functional", "mechanics.coupled-cantilevers", "ResonanceExamples.CoupledCantileversSplitExchangeEnergyAndAvoidCrossingWhenDetuned", "closed-form", "", "the two-degree-of-freedom closed form"},
    {"functional", "acoustic.coupled-helmholtz", "ResonanceExamples.CoupledHelmholtzResonatorsMatchTheTwoByTwoClosedForm", "closed-form", "", "roots of the 2x2 acoustic circuit"},
    {"functional", "mechanics.mass-in-mass-lattice", "MetamaterialExamples.MassInMassGapComesFromTheCoreResonance", "closed-form", "", "core resonance and gap edge f2 sqrt(1 + m2/m1)"},
    {"functional", "acoustic.resonator-duct", "ResonatorDuct.TheCellIsReciprocalAndLongWavesAreSlowed", "closed-form", "", "effective-medium speed c0/sqrt(1 + V/(S a))"},
    {"functional", "acoustic.effective-properties", "EffectiveProperties.AResonatorLoadedDuctHasANegativeRetrievedBulkModulusWhereTheClosedFormPutsIt", "closed-form", "", "the closed form of the loaded duct for the low-frequency modulus and the negative interval; thickness-weighted means for layers; the Rayleigh form for rods; the own values of a homogeneous slab"},
    {"functional", "acoustic.structure-focusing", "FocusMetrics.PeakPositionWidthsIntegralAndConcentrationOfAGaussianSpot", "closed-form", "", "the measures on a Gaussian spot and on plane and standing waves in closed form; the field is the validated full-wave solver's, and the rod index is checked against the Bloch analysis"},
    {"functional", "acoustic.structure-transmission", "StructurePropagation.AFinitePeriodicStackReflectsAndTransmitsAsItsTransferMatrices", "closed-form", "", "transfer matrices of the layered stack at eight frequencies; the energy audit against the closed-form flux of a plane wave"},
    {"functional", "acoustic.periodic-bands", "AcousticBloch.LayeredCellFollowsTheClosedFormDispersionRelation", "closed-form", "", "layered dispersion relation cos(q a) = cos cos - (ZA/ZB + ZB/ZA) sin sin / 2; the empty lattice; reference frequencies from analytical Fourier coefficients"},
    {"functional", "em.layered-effective-medium", "MetamaterialExamples.LayeredAnisotropyMatchesTheExplicitLayersInsideItsValidity", "closed-form", "", "Wiener bounds eps_par and eps_perp; explicit multilayer transfer matrices"},
    {"functional", "em.split-ring-array", "SplitRing.CircuitValuesFollowTheFormulas", "closed-form", "", "the ring's inductance and gap capacitance formulas (no full-wave reference)"},
    {"functional", "thermal.layered-conductivity", "MetamaterialExamples.LayeredThermalTensorMatchesFiniteVolumes", "closed-form", "", "parallel and series means; a finite-volume solve of the explicit layers"},
    {"functional", "mechanics.damaged-cantilever", "DamagedBeam.UndamagedModesMatchEulerBernoulli", "closed-form", "", "Euler-Bernoulli modes of the undamaged beam"},
    {"coupling", "em.absorption-to-heat", "CoupledValidation.MicrowaveAbsorptionHeatsASlab", "closed-form", "", "steady conduction with the exact absorption profile"},
    {"coupling", "thermal.temperature-to-em-properties", "CoupledValidation.TemperatureDependentLossConvergesToTheLumpedFixedPoint", "independent-implementation", "", "a scalar lumped fixed point solved by bisection"},
    {"coupling", "thermal.expansion", "CoupledValidation.UniformHeatingExpandsAndStressesTheColumn", "closed-form", "", "constrained and free thermal expansion"},
    {"coupling", "thermal.temperature-to-mechanical-properties", "CoupledValidation.TemperatureDependentModulusScalesTheThermalStress", "closed-form", "", "sigma = -(E0 + slope dT) alpha dT/(1 - nu)"},
    {"coupling", "mechanics.deformation-to-geometry", "StateEvolution.ThermoMechanicalStressFollowsTheTemperature", "closed-form", "", "updated thickness d (1 + alpha dT (1+nu)/(1-nu))"},
    {"coupling", "thermal.uniform-expansion", "CavityHeating.FeedbackConvergesToTheLumpedFixedPoint", "independent-implementation", "", "a scalar fixed point with the cavity re-analysed by bisection"},
    {"coupling", "acoustic.pressure-to-structure", "AcousticLoading.AMatchedResonatorAbsorbsTheLargestCrossSectionOfASimpleSource", "closed-form", "", "the largest absorption cross-section of a simple source, lambda^2/(2 pi) in a baffle and lambda^2/(4 pi) in free space, from the separately computed load and radiation resistance"},
    {"conversion", "conversion.load-circuit", "LoadCircuit.ARectifierSettlesAtTheClassicalVoltage", "closed-form", "", "the classical rectified voltage (I0 - 2 w Cp Vd) R / (w Cp R + pi/2); the RC charging curve; the admittances"},
    {"conversion", "conversion.transduction", "Transduction.ASingleModeMatchesItsClosedFormAndBalancesItsPowers", "closed-form", "", "the scalar closed form of one mode with a resistor; the moving-coil generator's electrical damping (Bl)^2/(Rc+Rl); a partitioned iteration as a second formulation"},
    {"conversion", "conversion.electric-bell", "ElectricBellResponse.TheReferenceMatchesTheChainWrittenOutByHand", "closed-form", "", "the chain written out by hand: A/r doubled by the baffle on 3/8 b L, the single-mode closed form with the radiation resistance, |V|^2/2R"},
    {"conversion", "conversion.electric-bell-spatial", "ElectricBellSpatial.TheDrivenSolutionBalancesAndAgreesWithTheReducedOrderModel", "independent-implementation", "", "the reduced-order chain at the same place in its own resonance; the beam formulas sigma = E c M / EI and p b L^4 / 8 EI; the narrow-beam and plate bounds of the first resonance; the fields against the terminal voltage and charge"},
    {"conversion", "coupling.surface-radiation.fdtd", "SurfaceRadiation.APulsatingSphereMatchesTheClosedFormInAmplitudePhaseAndPower", "closed-form", "", "the pulsating sphere j w rho a^2 U e^{-jk(r-a)}/(r(1 + jka)) and its power 2 pi a^2 rho c U^2 (ka)^2/(1 + (ka)^2); in the same file the oscillating sphere -j rho c U cos(theta) h1(kr)/h1'(ka) with its null, and the rigid wall's doubling of a pulsating hemisphere"},
    {"conversion", "conversion.hand-bell", "HandBell.TheRevolvedMeshRingsLikeAThinRing", "closed-form", "", "a thin ring's in-plane flexural modes w_n^2 = E I n^2 (n^2 - 1)^2 / (rho A R^4 (n^2 + 1)) for the revolved mesh and its eigensolver; the rigid-wall Hertz contact time 2.87 (m^2 / (R E*^2 v0))^(1/5) and the strike's energy balance (HandBell.TheClappersStrikeFollowsHertzAndItsEnergyIsAccountedFor)"},
    {"conversion", "mechanics.plate-triangle", "PlateOutlines.ClampedCircleMatchesTheBesselRoots", "closed-form", "", "the clamped circular plate's Bessel roots J_n I_n' - I_n J_n' = 0; in the same file the free circle's free-edge equation with nu, Navier's simply supported square, Lame's simply supported equilateral triangle, the cantilever square (Leissa) and the constant-curvature patch test"},
    {"conversion", "coupling.chladni", "ChladniGrains.TheStationaryDensityIsInverselyProportionalToTheDiffusivity", "closed-form", "", "the Ito stationary density n proportional to 1/D with D = l^2 / (4 tau) from the ballistic hop; in the same file the hop formulae, free diffusion <r^2> = 4 D t, and on a computed plate the Navier mode shape and P_in = P_d"},
    {"conversion", "coupling.acoustic-radiation-force", "RadiationForce.TheOneDimensionalStandingWaveMatchesTheClosedForm", "closed-form", "", "the one-dimensional standing wave U = V_p E_ac (f1 cos^2 kz - 3/2 f2 sin^2 kz), F = 4 pi a^3 Phi k E_ac sin 2kz; in the same file the trap stiffness 8 pi a^3 |Phi| k^2 E_ac, the monopole's textbook second derivatives and the Helmholtz identity, two distant opposed monopoles, Bruus's polystyrene contrast 0.165 and King's travelling-wave force on a rigid sphere"},
    {"conversion", "coupling.trapping-field", "TrappingField.TrapsInAStandingWaveWithGravityMatchTheClosedForm", "closed-form", "", "the one-dimensional standing wave with the buoyant weight: equilibria sin 2kz = w / F0, stiffness -2 k F0 cos 2kz, the holding force F0 and the barrier to the next trap by dense sampling of V E_ac (f1 cos^2 kz - 3/2 f2 sin^2 kz) + w z; in the same file the rigid plane's zero normal velocity and doubled pressure (image source) and the focus's in-phase arrival"},
    {"conversion", "coupling.particle-dynamics", "ParticleDynamics.HertzCollisionsLastHertzsTimeAndRestoreTheirRestitution", "closed-form", "", "Hertz's collision duration 2.868 (m*^2 / (R* E*^2 v))^(1/5) and largest overlap; in the same file a bead dropped on a wall rebounding to e^2 h, a trapped bead's damped oscillation sqrt(k / m_eff - beta^2) and Stokes decay, and Bruus's overdamped acoustophoresis trajectory tan kz = tan kz0 exp(2 k F0 t / (6 pi mu a))"},
    {"conversion", "coupling.acoustic-assembly", "AcousticAssembly.TheRadiatedPowerIsTheIntensityThroughAFarSphere", "closed-form", "", "the radiated power of point sources (2 pi / (rho c)) sum Re(A_i A_j*) sinc(k d_ij) against the intensity integrated over a far sphere; in the same file the least-travel assignment against every permutation, the rigid alignment of a moved arrangement, and a released bead's fall against the one-dimensional fall with the same drag law"},
    {"conversion", "coupling.field-removal", "FieldRemoval.AnArrangementInWaterSedimentsAtItsSettlingSpeed", "closed-form", "", "Stokes's settling speed 2 (rho_p - rho_f) g a^2 / (9 mu) and the terminal speed with Schiller and Naumann's correction, the overdamped sedimentation time over the tolerance, and the inertial lag of the response time (m + m_a) / (6 pi mu a); in the same file an arrangement's fall in air against an independent one-dimensional integration with the same drag law"},
    // Field-programmable materials (REQ-CHAT-20261128-154): every implemented mechanism.
    {"fpcm", "piezoelectric.induced-strain", "FpcmMechanisms.TheConversePiezoelectricStrainAndPrestressAreTheClosedForms", "closed-form", "", "the free strain S1 = d31 V / t and the fully restrained in-plane prestress -d31 E V / ((1 - nu) t) of a thin layer"},
    {"fpcm", "piezoelectric.shunt-stiffness", "FpcmMechanisms.AShuntSetsTheLayersEffectiveStiffnessAndDamping", "closed-form", "", "the open-to-short modulus ratio 1 / (1 - k31^2), the capacitive shunt between them, and the resistive loss peak k31^2 / (2 sqrt(1 - k31^2)) at omega R C^T sqrt(1 - k31^2) = 1"},
    // Distributed physical systems (REQ-CHAT-20261128-174): every available coupling and port model of the network operator.
    {"distributed", "coupling:acoustic.freefield.point", "DistributedNetwork.TwoMonopolesRadiateTheClosedFormPowerAndField", "closed-form", "", "two monopoles W1 + W2 + 2 sqrt(W1 W2) sinc(kd) cos(dphi) and their summed Green's functions by hand; the radiated power against the far-field intensity integrated over a sphere; delay r / c, phase -k r, attenuation e^(-alpha r) (DistributedNetwork.AFreeFieldCouplingStatesItsDelayPhaseAttenuationAndBand)"},
    {"distributed", "coupling:acoustic.duct.plane-wave", "DistributedNetwork.TheDuctCouplingMatchesTheDuctNetworkSolver", "independent-implementation", "", "acoustics::solveNetwork with an incident-wave source and an impedance termination: pressures, duct loss and transmitted power to 1e-9"},
    {"distributed", "coupling:acoustic.fdtd", "DistributedNetwork.TheFullWaveRunAgreesWithTheNetwork", "independent-implementation", "", "fdtd::run of two sources and a Helmholtz resonator against the network operator at the same cell centres: field within 4 % and 0.05 rad"},
    {"distributed", "coupling:mechanical.spring", "DistributedNetwork.MechanicalCouplingsFollowTheTwoMassClosedForm", "closed-form", "", "Cramer's rule on the 2 x 2 dynamic stiffness of two masses on springs and dampers; supplied = dissipated"},
    {"distributed", "coupling:mechanical.damper", "DistributedNetwork.MechanicalCouplingsFollowTheTwoMassClosedForm", "closed-form", "", "the damper's dissipation c w^2 |u1 - u2|^2 / 2 and the two-mass response by hand"},
    {"distributed", "port:acoustic.rigid", "DistributedNetwork.TwoMonopolesRadiateTheClosedFormPowerAndField", "closed-form", "", "rigid velocity sources do not scatter: the sum of the independent monopole fields by hand is exact"},
    {"distributed", "port:acoustic.impedance", "DistributedNetwork.AMatchedMonopoleAbsorbsTheUnitaryLimitLambdaSquaredOverFourPi", "closed-form", "", "the unitary limit lambda^2 / 4 pi of a matched monopole absorber; the symmetric Foldy pair q = p_inc / (Z_dev + Z_self + Z_12) (DistributedNetwork.TwoIdenticalScatterersFollowTheSymmetricFoldySolution)"},
    {"distributed", "port:acoustic.helmholtz", "DistributedNetwork.AHelmholtzPortAbsorbsTheClosedFormShareAtItsResonance", "closed-form", "", "at the lumped resonance the absorbed share R_v rho c / (R_v + R_rad)^2 of the incident intensity, and the absorption peak of a sweep there"},
    {"distributed", "port:mechanical.lumped", "DistributedNetwork.MechanicalCouplingsFollowTheTwoMassClosedForm", "closed-form", "", "two lumped masses on their suspensions, solved by hand"},
    // Material ports (REQ-CHAT-20261128-176): a field-programmable layer in a node's port.
    {"distributed", "port:mechanical.piezo-shunted", "DistributedMaterials.TheChainRunsFromTheCommandThroughTheMaterialToTheNetwork", "closed-form", "", "the mass on its suspension and shunted strip F / (k_s + Y_eff w t / L - w^2 m + j w c) by hand, the open-to-short ratio 1 / (1 - k31^2), and the resistive shunt's loss peak k31^2 / (2 sqrt(1 - k31^2)) with supplied = shunt + damper power (DistributedMaterials.AResistiveShuntTakesTheClosedFormLossAndItsPowerBalances)"},
    {"distributed", "port:acoustic.piezo-membrane", "DistributedMaterials.AMembraneShuntRetunesAnAcousticScatterer", "closed-form", "", "the piston's device impedance (c + j w m + (k + k_layer) / (j w)) / S^2 read back as p / q for an open and a shorted layer; injected = radiated + absorbed and absorbed = shunt + damper power"},
    {"conversion", "conversion.energy-harvester", "EnergyHarvesterResponse.TheCollectorAndTheCantileverResonateTogetherNotAtTheirOwnFrequencies", "closed-form", "", "the product of the coupled undamped frequencies w1^2 w2^2 = wH^2 k/m by hand; the hand bell's cavity chain steady state to 1e-9 (EnergyHarvesterResponse.BehindTheHelmholtzResonatorItIsTheCavityChainsSteadyState) and the transient settling on the steady state to 1 %"},
    {"coupling", "mechanics.structure-to-acoustic.rayleigh", "MechanicalCoupling.PistonRadiationMatchesTheFarFieldAndAnAntisymmetricModeIsSilentOnAxis", "closed-form", "", "baffled piston far field rho omega^2 w A/(2 pi r)"},
    {"material-state", "mechanics.j2.point", "Plasticity.ElasticThenHardeningAgainstTheBilinearLaw", "closed-form", "", "the bilinear law written in the test; tangent E H/(E+H)"},
    {"material-state", "mechanics.j2.bar", "Plasticity.AnIndeterminateBarRedistributesAndKeepsResidualStress", "closed-form", "", "the analytic two-segment bar P(u), first yield and residual displacement"},
    {"material-state", "mechanics.damaged-cantilever", "DamagedBeam.UndamagedModesMatchEulerBernoulli", "closed-form", "", "Euler-Bernoulli frequencies and tip stiffness 3EI/L^3 of the undamaged beam"},
    {"material-state", "mechanics.viscoelastic.sls", "Viscoelasticity.RelaxationIsExactAndACycleDissipatesPiEps2LossModulus", "closed-form", "", "step relaxation and the loss per cycle pi eps0^2 E''"},
    {"material-state", "thermal.phase-change.slab", "PhaseChange.TheMeltFrontFollowsTheStefanSolution", "closed-form", "", "the one-phase Stefan (Neumann) solution"},
    {"material-state", "em.preisach", "Hysteresis.TheAscendingBranchAndTheMajorLoopFollowTheClosedForm", "closed-form", "", "uniform-density Preisach branch and loop area (4/3) Ms Hs"},
    {"material-state", "coupled.evolution", "StateEvolution.EachStepContinuesFromThePreviousTemperature", "closed-form", "", "adiabatic heating T0 + q t/(rho c) at every step"},
    {"lab", "resonator.lumped", "LaboratoryModels.ResonatorLayeredAndJ2PredictionsAreTheSolvers", "closed-form", "", "|receptance| = 1/|k - m w^2 + i c w|"},
    {"lab", "em.layered-reflection", "LaboratoryModels.ResonatorLayeredAndJ2PredictionsAreTheSolvers", "delegates", "matter/electromagnetic", "equals the layered transfer-matrix solution, itself checked against the Fresnel coefficients"},
    {"lab", "thermal.evolution-probe", "LaboratoryModels.CoupledEvolutionFunctionalMetricPropertyAndRevision", "delegates", "material-state/coupled.evolution", "equals the coupled evolution's field, itself checked against adiabatic heating"},
    {"lab", "material-state.j2-uniaxial", "LaboratoryModels.ResonatorLayeredAndJ2PredictionsAreTheSolvers", "closed-form", "", "the bilinear law"},
    {"lab", "material.property", "LaboratoryModels.CoupledEvolutionFunctionalMetricPropertyAndRevision", "record", "", "reads a library value with its provenance; calculates nothing"},
    {"lab", "matter.cell-property", "MatterCharacterization.TheCellPropertyModelIsTheHomogenizationAndComparesWithAMeasuredModulus", "delegates", "multiscale/rve.elastic-stiffness", "equals the elastic homogenization of the cell, itself compared with the Backus average"},
    {"lab", "design-revision.metric", "LaboratoryModels.CoupledEvolutionFunctionalMetricPropertyAndRevision", "record", "", "reads a promoted candidate's stored evaluation; calculates nothing"},
    {"lab", "acoustic.helmholtz-gain", "HelmholtzResonator.LumpedModelFollowsItsClosedForms", "closed-form", "", "f0 = c/(2 pi) sqrt(S/(V Leff)) and the half-power bandwidth f0/Q of the function the model evaluates"},
    {"lab", "electrical.thermoelectric-generator", "LaboratoryDomains.ThermoelectricOutputFollowsTheClosedForm", "closed-form", "", "V = Voc R/(R + R_int)"},
    {"lab", "optical.photovoltaic-iv", "EnergyConversion.TheDiodeEquationAgreesWithItsClosedForms", "independent-implementation", "", "Newton against the Lambert-W solution; Voc and Isc closed forms (the model evaluates the same cell current)"},
    {"lab", "thermal.layered-conduction", "LaboratoryDomains.LayeredConductionTemperaturesAndGradients", "closed-form", "", "series conduction with contact jumps"},
    {"conversion", "conversion.thermoelectric", "EnergyConversion.AThermoelectricGeneratorMatchesTheConstantPropertyClosedForm", "closed-form", "", "constant-property couple: I, Qh, P and the efficiency"},
    {"conversion", "conversion.photovoltaic", "EnergyConversion.TheDiodeEquationAgreesWithItsClosedForms", "independent-implementation", "", "Newton against the Lambert-W solution; Voc, Isc, Green's fill factor"},
    {"conversion", "conversion.piezoelectric-continuum", "PiezoelectricSolid.ASeriesBimorphBendsByThreeHalvesD31VLSquaredOverTSquared", "closed-form", "", "bimorph tip (3/2) d31 V L^2/t^2"},
    {"matter", "electrical", "ReferenceResults.TheThroughThicknessElectricalAnalysisIsTheSeriesSum", "closed-form", "", "R = sum t/sigma + R_c and 1/C = sum t/(eps0 eps_r) from the stack's own layers"},
    {"multiscale", "rve.electrical-conductivity", "ReferenceResults.ALayeredRveConductsInSeriesAcrossAndInParallelAlong", "closed-form", "", "layered RVE: exact series and parallel conductivities"},
    {"multiscale", "rve.static-permittivity", "ReferenceResults.ALayeredRveConductsInSeriesAcrossAndInParallelAlong", "closed-form", "", "layered RVE: exact series and parallel permittivities"},
    {"material-state", "mechanics.damage.point", "ReferenceResults.DamageSoftensAlongTheClosedFormOfItsLaw", "closed-form", "", "sigma = E k0 exp(-(eps - k0)/(kF - k0)) and E k0^n eps^(1-n); the work to failure"},
    {"lab", "functional.metric", "ReferenceResults.AFunctionalMetricPredictionIsTheHelmholtzClosedForm", "closed-form", "", "f0 = (c/2 pi) sqrt(S/(V Leff)) of the example resonator"},
    {"lab", "matter.stack-metric", "ReferenceResults.AStackMetricPredictionIsTheSeriesResistanceClosedForm", "closed-form", "", "temperature drop q (sum t/k + R_c) of the coated wall"},
    {"lab", "magnetic.magnetostrictive-harvester", "ReferenceResults.TheMagnetostrictiveHarvesterMatchesATimeIntegrationOfItsEquations", "independent-implementation", "", "the lumped parameters from the rod's data and an RK4 integration of the coupled equations to steady state"},
    {"lab", "programmable.transmission", "ProgrammableLaboratory.ThePredictionsAreTheStructuresModelsAgainstClosedForms", "independent-implementation", "", "the transfer matrices of the junction, the closed side branch, the open gate and the anechoic run of PWS-1 configuration A against the nodal-admittance network"},
    {"lab", "programmable.joint-trajectory", "ProgrammableLaboratory.ThePredictionsAreTheStructuresModelsAgainstClosedForms", "closed-form", "", "the trapezoidal profile of the gate drive (0.04 m at 0.1 m/s and 1 m/s^2)"},
    {"lab", "programmable.transition-energy", "ProgrammableLaboratory.ThePredictionsAreTheStructuresModelsAgainstClosedForms", "closed-form", "", "3 x 0.1 J for the covers; 2 (f d / eta + P_h T) + 0.3 J for the gates and covers"},
    {"lab", "conversion.electric-bell", "ElectricBellResponse.TheReferenceMatchesTheChainWrittenOutByHand", "closed-form", "", "the model is the chain's harmonic solution (BellLaboratory.TheModelIsTheChainsHarmonicSolution, with I = V/R and P = V^2/2R), whose reference is the chain written out by hand"},
    {"lab", "acoustic.energy-harvester", "HarvesterLaboratory.TheModelIsTheDevicesCoupledSolution", "delegates", "conversion/conversion.energy-harvester", "the model is the device's coupled harmonic solution (with I = V/R, P = V^2/2R and the acceleration omega^2 times the deflection), whose reference is conversion.energy-harvester; its terminals' impedance equals a direct load sweep's optimal resistor within 1 %, a separate code path"},
    {"lab", "computing.network-transfer", "ComputingExperiment.TheLaboratoryModelIsTheBackendsTransfer", "delegates", "computing/backends.acoustic.helmholtz-network", "the prediction is the design backend's transfer H(output, input) of the configuration, with the parameters written into it"},
    {"lab", "fpcm.induced-strain", "FpcmLaboratory.TheModelsPredictTheMechanismsClosedForms", "closed-form", "", "S1 = d31 V / t, S3 = d33 V / t and the restrained prestress -d31 (V / t) / (s11 + s12) with the laboratory's parameter values (REQ-CHAT-20261128-162)"},
    {"lab", "fpcm.shunt-response", "FpcmLaboratory.TheModelsPredictTheMechanismsClosedForms", "closed-form", "", "the open layer's Y^E / (1 - k31^2) times the strain amplitude and the resistive loss peak k31^2 / (2 sqrt(1 - k31^2)) at its optimal resistance (REQ-CHAT-20261128-162)"},
    {"lab", "fpcm.switching", "FpcmLaboratory.TheModelsPredictTheMechanismsClosedForms", "closed-form", "", "the first-order step V2 + (V1 - V2) exp(-(t - t0) / tau) (REQ-CHAT-20261128-162)"},
    {"lab", "distributed.node-transfer", "DistributedLaboratory.ANodeParameterIsCalibratedIntoANewSystemRevisionAndValidated", "delegates", "distributed/coupling:acoustic.freefield.point", "the prediction is the network operator's transfer from the input to the output with the parameters written into the system (REQ-CHAT-20261128-179)"},
    {"conversion", "conversion.magnetostrictive", "ReferenceResults.TheMagnetostrictiveHarvesterMatchesATimeIntegrationOfItsEquations", "independent-implementation", "", "the lumped parameters from the rod's data and an RK4 integration of the coupled equations"},
    {"adaptive", "nonlinear-transient", "NonlinearNetwork.DuffingFreePeriodMatchesTheEllipticIntegralHardeningAndSoftening", "closed-form", "", "the exact periods 4 K(m) / W of the free Duffing oscillator (cn solution) and 4 sqrt(L/g) K(sin^2(theta0/2)) of the pendulum"},
    {"adaptive", "nonlinear-frequency-sweep", "NonlinearResponse.ContinuationFollowsTheBranchThroughItsTwoSaddleNodes", "independent-implementation", "", "the fold (jump) frequencies and the three amplitudes of the harmonic-balance Duffing response"},
    {"adaptive", "nonlinear-amplitude-sweep", "NonlinearResponse.AnAmplitudeSweepAboveResonanceIsHysteretic", "independent-implementation", "", "the fold forces of the harmonic-balance Duffing response"},
    {"adaptive", "stability", "Stability.EquilibriaOfADoubleWellHaveTheirClosedFormEigenvalues", "closed-form", "", "eigenvalues (-c +- sqrt(c^2 + 4k))/2 at the hilltop and (-c +- i sqrt(8k - c^2))/2 in the wells"},
    {"adaptive", "coupled-resonators", "EnergyTransfer.CoupledDuffingOscillatorsSelfTrapAboveTheDimerThreshold", "published-benchmark", "", "the self-trapping threshold A^2 = 16 kc / (3 alpha) of the discrete self-trapping dimer (Kenkre and Campbell 1986); the linear beat period"},
    {"adaptive", "resonance-tracking", "ResonanceTracker.AStationaryToneIsEstimatedAtTheCramerRaoBound", "closed-form", "", "the Cramer-Rao bound (fs / 2 pi) sqrt(12 / (eta N (N^2 - 1))) of a tone's frequency in white noise; a single mode's phase and Lorentzian response"},
    {"adaptive", "closed-loop", "ClosedLoop.APidLoopEqualsTheExactlySampledLinearLoopAndTracksAStep", "independent-implementation", "", "the exactly sampled linear loop; the delay and gain margins against growing and decaying simulations"},
    {"adaptive", "linear-analysis", "LinearSystem.TheLinearizationOfADuffingOscillatorAboutADisplacedEquilibriumIsTheAnalyticJacobian", "closed-form", "", "A = [[0, 1], [-(k + 3 alpha x0^2)/m, -c/m]]"},
    {"adaptive", "adaptive-resonator", "TunableNetwork.ChangingTheStiffnessUnderLoadDoesParametricWorkAndTheLedgerCloses", "closed-form", "", "adiabatic invariance E / omega of a slowly tuned oscillator; the steady harmonic solution of the harvester"},
    {"adaptive", "tunable-bandgap", "AdaptiveSystemStudies.TheBandGapOfALocallyResonantLatticeMovesWithItsResonatorStiffness", "closed-form", "", "the negative-mass band [f2, f2 sqrt(1 + m2/m1)] and the Bloch decay per cell against the finite chain"},
    {"adaptive", "adaptive-harvester", "AdaptivePlant.TheTimeDomainHarvesterReachesTheSteadyHarmonicSolution", "independent-implementation", "", "the steady harmonic (phasor) solution of mechanics/PiezoelectricBeam.h for the fixed mode"},
    {"adaptive", "ars-1", "AdaptivePlant.TheTimeDomainHarvesterReachesTheSteadyHarmonicSolution", "independent-implementation", "", "the steady harmonic (phasor) solution of mechanics/PiezoelectricBeam.h for case A (the fixed mode of REH-1A); the other cases are this application's own computation"},
    {"computing", "encodings.amplitude", "ComputingEncoding.TheDecodedUncertaintyIsTheDeviationSeededNoiseGives", "closed-form", "", "the deviation sqrt(2/N) sigma of a rectangular-window tone amplitude over N samples against seeded noise; exact round trips"},
    {"computing", "encodings.phase", "ComputingEncoding.PhaseEncodingRoundTripsThroughADelayAndAReferenceOffset", "closed-form", "", "the phase phi0 + (v - min)/(max - min) Phi of the encoding and the phase 2 pi f d of a known delay"},
    {"computing", "encodings.frequency", "ComputingEncoding.FrequencySymbolsRoundTripAndTheErrorRateFollowsTheNoncoherentFormula", "published-benchmark", "", "the symbol error rate of noncoherent orthogonal M-ary detection, Proakis, Digital Communications, eq. 4.5-43"},
    {"computing", "encodings.time", "ComputingEncoding.PulsePositionsRoundTripThroughADelayAndTheErrorRateFollowsTheFormula", "published-benchmark", "", "pulse-position symbols against the noncoherent orthogonal M-ary error rate (Proakis eq. 4.5-43), through a known delay"},
    {"computing", "encodings.spatial", "ComputingEncoding.SpatialAndMultichannelEncodingsCarryAChannelAndAVector", "closed-form", "", "the excited channel recovered"},
    {"computing", "encodings.multichannel", "ComputingEncoding.SpatialAndMultichannelEncodingsCarryAChannelAndAVector", "closed-form", "", "each component recovered through its own encoding"},
    {"computing", "encodings.material-state", "ComputingMaterialState.AShuntCapacitanceCarriesAValueWithinItsStepAndItsUncertainty", "closed-form", "",
     "the shunted layer's Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s)) inverted by the decoder: the decoded error within the control's step"},
    {"computing", "decodings.amplitude", "ComputingEncoding.TheDecodedUncertaintyIsTheDeviationSeededNoiseGives", "delegates", "computing/encodings.amplitude", "the decoder of the amplitude encoding"},
    {"computing", "decodings.phase", "ComputingEncoding.PhaseEncodingRoundTripsThroughADelayAndAReferenceOffset", "delegates", "computing/encodings.phase", "the decoder of the phase encoding"},
    {"computing", "decodings.frequency-band", "ComputingEncoding.FrequencySymbolsRoundTripAndTheErrorRateFollowsTheNoncoherentFormula", "delegates", "computing/encodings.frequency", "the decoder of the frequency encoding"},
    {"computing", "decodings.time-slot", "ComputingEncoding.PulsePositionsRoundTripThroughADelayAndTheErrorRateFollowsTheFormula", "delegates", "computing/encodings.time", "the decoder of the pulse-position encoding"},
    {"computing", "sensors.ideal", "ComputingReadout.AnEncodedValueIsRecoveredThroughSensorsWithItsUncertainty", "delegates", "computing/sensors.linear", "the linear sensor without its terms"},
    {"computing", "sensors.linear", "ComputingReadout.ABandLimitedSensorReadsTheFirstOrderResponseAndACalibrationTakesItOut", "closed-form", "", "the discrete first-order response (1 - a)/(1 - a e^{-j w / fs}) at its continuous closed form 1/(1 + j f/fc); calibration recovering it; quantization, noise, jitter and phase-reference deviations against their stated values"},
    {"computing", "representations.real-scalar", "ComputingEncoding.AmplitudeEncodingRoundTripsSignedAndUnsignedValues", "delegates", "computing/encodings.amplitude", "carried by the encodings"},
    {"computing", "representations.real-vector", "ComputingEncoding.SpatialAndMultichannelEncodingsCarryAChannelAndAVector", "delegates", "computing/encodings.multichannel", "carried by the multi-channel encoding"},
    {"computing", "representations.symbols", "ComputingEncoding.FrequencySymbolsRoundTripAndTheErrorRateFollowsTheNoncoherentFormula", "delegates", "computing/encodings.frequency", "carried by the symbol encodings"},
    {"computing", "backends.mechanical.lumped-network", "TransferMatrix.TwoCoupledResonatorsFollowTheirClosedFormAndAreReciprocal", "closed-form", "", "the 2 x 2 dynamic stiffness inverted by hand; the transient integrator against the phasor solution in the filter test"},
    {"computing", "backends.acoustic.helmholtz-network", "ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels", "independent-implementation", "", "one resonator against analyzeHelmholtz (frequency, Q, the Q-fold cavity pressure); two against manipulators::coupledHelmholtz's modes; the power balance"},
    {"computing", "backends.acoustic.free-field", "ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition", "closed-form", "", "the monopole superposition j w rho Q e^{-jkr} / (4 pi r) at the bisector and at a half-wavelength point"},
    {"computing", "backends.acoustic.fdtd", "ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition", "independent-implementation", "", "the full-wave field on a 17-cells-per-wavelength grid against the free-field closed form (5 % in magnitude, 0.1 rad in phase)"},
    {"computing", "operations.weighted-combination", "ComputingOperations.InterferenceCombinesTheInputsWithTheWeightsTheGeometryRealizes", "closed-form", "", "the decoded output against sum w_i v_i; the intensity ratio (a + b)^2 / (a^2 + b^2) of the combined field"},
    {"computing", "operations.interference-combination", "ComputingOperations.InterferenceCombinesTheInputsWithTheWeightsTheGeometryRealizes", "closed-form", "", "equal paths realize equal weights; the combined field's intensity against the parts'"},
    {"computing", "operations.cancellation", "ComputingOperations.InterferenceCombinesTheInputsWithTheWeightsTheGeometryRealizes", "closed-form", "", "the suppression 20 log10 |1 - r1 / r2| at a half-wavelength path difference"},
    {"computing", "operations.linear-transform", "ComputingOperations.TheRealizedMatrixIsKeptApartFromTheNumericOne", "delegates", "computing/backends.mechanical.lumped-network", "the realized matrix is the backend's; the numeric application is kept apart"},
    {"computing", "operations.frequency-selective-filter", "ComputingOperations.ASingleResonatorIsTheSecondOrderBandPassItsReferenceDescribes", "closed-form", "", "a resonator's mobility is exactly the second-order band-pass with B = c / (2 pi m); the centre's sensitivities +1/2 to the stiffness and -1/2 to the mass"},
    {"computing", "operations.band-separation", "ComputingOperations.AResonatorArraySeparatesBands", "delegates", "computing/backends.mechanical.lumped-network", "the separation matrix of a resonator array from the backend's transfer"},
    {"computing", "operations.delay", "ComputingOperations.DelayPhaseAndCorrelationAreReadFromTheRealizedResponse", "closed-form", "", "the group delay r / c of a free-field path"},
    {"computing", "operations.phase-shift", "ComputingOperations.DelayPhaseAndCorrelationAreReadFromTheRealizedResponse", "closed-form", "", "the phase of 1 / (k - m w^2 + j w c)"},
    {"computing", "operations.convolution", "ComputingOperations.ANetworkConvolvesItsInputWithItsOwnImpulseResponse", "independent-implementation", "", "the Runge-Kutta response against the digital convolution of the input with the network's impulse response"},
    {"computing", "operations.correlation", "ComputingOperations.DelayPhaseAndCorrelationAreReadFromTheRealizedResponse", "delegates", "computing/backends.mechanical.lumped-network", "digital analysis of the backend's outputs (hybrid)"},
    {"computing", "operations.feature-extraction", "ComputingOperations.ChangingTheConfigurationChangesTheOperation", "independent-implementation", "", "the response's peaks against the model's eigenvalues"},
    {"computing", "decodings.peak-frequency", "ComputingOperations.ChangingTheConfigurationChangesTheOperation", "delegates", "computing/operations.feature-extraction", "the peaks of feature extraction"},
    {"computing", "decodings.spectral-features", "ComputingOperations.ChangingTheConfigurationChangesTheOperation", "delegates", "computing/operations.feature-extraction", "the features of feature extraction"},
    {"computing", "representations.signal", "ComputingOperations.ANetworkConvolvesItsInputWithItsOwnImpulseResponse", "delegates", "computing/operations.convolution", "the sampled input of a convolution"},
    {"computing", "referenceMethods.analytical", "ComputingOperations.ASingleResonatorIsTheSecondOrderBandPassItsReferenceDescribes", "delegates", "computing/operations.frequency-selective-filter", "the analytical references of the operations"},
    {"computing", "referenceMethods.digital", "ComputingOperations.ANetworkConvolvesItsInputWithItsOwnImpulseResponse", "delegates", "computing/operations.convolution", "the digital references of the operations"},
    {"computing", "referenceMethods.simulated", "ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition", "delegates", "computing/backends.acoustic.fdtd", "the simulated outputs of the backends"},
    {"computing", "couplings.acoustic-piston", "ComputingProgrammable.APistonPathCouplesTwoCavitiesAsItsThreeCoordinateNetworkSays", "closed-form", "",
     "the three-coordinate network of a neck, a piston and two cavities solved directly, and the power balance with the suspension's loss"},
    {"computing", "programmableGeometries.axial-strip", "ComputingProgrammable.TheStripsStiffnessComesFromTheMaterialStateStageByStage", "closed-form", "",
     "k = Y_eff w t / L of the strips against Y^E (short circuit) and Y^E / (1 - k31^2) (open circuit)"},
    {"computing", "couplings.abstract", "ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration", "closed-form", "", "an abstract edge adds nothing to the stiffness matrix"},
    {"computing", "nodes.mass-resonator", "ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration", "delegates", "computing/backends.mechanical.lumped-network", "built by the mechanical backend"},
    {"computing", "nodes.mass", "ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration", "delegates", "computing/backends.mechanical.lumped-network", "built by the mechanical backend"},
    {"computing", "nodes.helmholtz-resonator", "ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels", "delegates", "computing/backends.acoustic.helmholtz-network", "built by the Helmholtz backend"},
    {"computing", "nodes.acoustic-cavity", "ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels", "delegates", "computing/backends.acoustic.helmholtz-network", "built by the Helmholtz backend"},
    {"computing", "nodes.source-point", "ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition", "delegates", "computing/backends.acoustic.free-field", "built by the field backends"},
    {"computing", "nodes.field-point", "ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition", "delegates", "computing/backends.acoustic.free-field", "built by the field backends"},
    {"computing", "couplings.spring", "ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration", "delegates", "computing/backends.mechanical.lumped-network", "built by its backend"},
    {"computing", "couplings.damper", "ComputingBackends.TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration", "delegates", "computing/backends.mechanical.lumped-network", "built by its backend"},
    {"computing", "couplings.acoustic-neck", "ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels", "delegates", "computing/backends.acoustic.helmholtz-network", "built by its backend"},
    {"computing", "couplings.acoustic-path", "ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition", "delegates", "computing/backends.acoustic.free-field", "built by its backend"},
    {"computing", "channelQuantities.force", "TransferMatrix.OneResonatorIsTheClosedFormReceptanceMobilityAndAccelerance", "delegates", "computing/backends.mechanical.lumped-network", "an input or output quantity of its backend"},
    {"computing", "channelQuantities.displacement", "TransferMatrix.OneResonatorIsTheClosedFormReceptanceMobilityAndAccelerance", "delegates", "computing/backends.mechanical.lumped-network", "an input or output quantity of its backend"},
    {"computing", "channelQuantities.velocity", "TransferMatrix.OneResonatorIsTheClosedFormReceptanceMobilityAndAccelerance", "delegates", "computing/backends.mechanical.lumped-network", "an input or output quantity of its backend"},
    {"computing", "channelQuantities.volume-velocity", "ComputingBackends.TheFullWaveFieldAgreesWithTheFreeFieldSuperposition", "delegates", "computing/backends.acoustic.free-field", "an input or output quantity of its backend"},
    {"computing", "channelQuantities.pressure", "ComputingBackends.AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels", "delegates", "computing/backends.acoustic.helmholtz-network", "an input or output quantity of its backend"},
    {"computing", "noise.sensor", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "closed-form", "", "the repeatability through the readout against sqrt(2/N) sigma with the noise model's term in quadrature"},
    {"computing", "noise.excitation", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "closed-form", "", "the input SNR 20 log10(A / sqrt 2 / sigma)"},
    {"computing", "noise.quantization", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/sensors.linear", "the readout's quantizer"},
    {"computing", "noise.phase", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/sensors.linear", "the readout's phase-reference uncertainty"},
    {"computing", "noise.timing", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/sensors.linear", "the readout's sampling jitter"},
    {"computing", "noise.environment", "ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel", "closed-form", "", "a resonator's centre drift over the stated span"},
    {"computing", "noise.component", "ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel", "closed-form", "", "the centre's deviation sqrt((sk/2)^2 + (sm/2)^2) f0 from the stiffness and mass spreads"},
    {"computing", "uncertainty.monte-carlo", "ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel", "closed-form", "", "the Monte Carlo deviation of the centre against the closed form"},
    {"computing", "uncertainty.linear", "ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel", "closed-form", "", "the linear deviation against the closed form"},
    {"computing", "metrics.absolute-error", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.relative-error", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.rms-error", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.relative-rms", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.normalized-error", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/noise.sensor", "computed from the repeated readout"},
    {"computing", "metrics.phase-error", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.amplitude-error", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.correlation", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.snr", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/noise.sensor", "computed from the repeated readout"},
    {"computing", "metrics.repeatability", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/noise.sensor", "computed from the repeated readout"},
    {"computing", "metrics.robustness", "ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel", "delegates", "computing/uncertainty.monte-carlo", "the Monte Carlo of the tolerances"},
    {"computing", "metrics.sensitivity", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.latency", "ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel", "closed-form", "", "the settling tau ln(1/tol) of a resonator, tau = 2 m / c"},
    {"computing", "metrics.throughput", "ComputingBenchmark.TolerancesAndTheEnvironmentPropagateThroughTheModel", "closed-form", "", "the settling tau ln(1/tol) of a resonator, tau = 2 m / c"},
    {"computing", "metrics.energy", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.size", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.hardware-complexity", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.calibration-burden", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.readout-overhead", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/operations.interference-combination", "the run's comparison with its reference"},
    {"computing", "metrics.reconfiguration-overhead", "ComputingTopology.ATransitionCostsParametricWorkActuatorEnergySettlingAndMeasurement", "closed-form", "", "the actuator energy (power per unit rate x travel) and the measurement window"},
    {"computing", "boundaryComponents.excitation", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/metrics.latency", "a stated figure with its source, counted over the operation time"},
    {"computing", "boundaryComponents.actuation", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/metrics.latency", "a stated figure with its source, counted over the operation time"},
    {"computing", "boundaryComponents.sensing", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/metrics.latency", "a stated figure with its source, counted over the operation time"},
    {"computing", "boundaryComponents.digitization", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/metrics.latency", "a stated figure with its source, counted over the operation time"},
    {"computing", "boundaryComponents.control", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/metrics.latency", "a stated figure with its source, counted over the operation time"},
    {"computing", "boundaryComponents.electronics", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/metrics.latency", "a stated figure with its source, counted over the operation time"},
    {"computing", "boundaryComponents.computation", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/metrics.latency", "a stated figure with its source, counted over the operation time"},
    {"computing", "boundaryComponents.reconfiguration", "ComputingBenchmark.ThePhysicalOutputIsMeasuredThroughTheReadoutAndComparedWithItsReference", "delegates", "computing/metrics.latency", "a stated figure with its source, counted over the operation time"},
    {"computing", "backends.mechanical.nonlinear-network", "ComputingNonlinear.TheSnapThroughElementHasTwoStatesABarrierAndASwitchingForce", "closed-form", "", "the wells +-sqrt(|k1|/k3), their eigenvalues, and the static switching force 2|k1|/3 sqrt(|k1|/3k3) approached by the slow loop"},
    {"computing", "couplings.polynomial-spring", "ComputingNonlinear.TheSnapThroughElementHasTwoStatesABarrierAndASwitchingForce", "delegates", "computing/backends.mechanical.nonlinear-network", "built by the nonlinear backend"},
    {"computing", "operations.threshold", "ComputingNonlinear.ABistableElementComputesAThresholdAndHoldsABit", "closed-form", "", "the realized pulse threshold within 10 % of the static switching force; the decisions of a digital threshold"},
    {"computing", "operations.hysteretic-memory", "ComputingNonlinear.ABistableElementComputesAThresholdAndHoldsABit", "closed-form", "", "the states after a pulse sequence against a digital set-reset register"},
    {"computing", "decodings.threshold", "ComputingNonlinear.ABistableElementComputesAThresholdAndHoldsABit", "delegates", "computing/operations.threshold", "the nearest stable state"},
    {"computing", "excitations.harmonic", "ComputingExperiment.ExcitationsAreTheirFormulas", "closed-form", "", "A cos(2 pi f t + phi) sample by sample"},
    {"computing", "excitations.multitone", "ComputingExperiment.ExcitationsAreTheirFormulas", "closed-form", "", "each line's amplitude read over whole periods"},
    {"computing", "excitations.sweep", "ComputingExperiment.ExcitationsAreTheirFormulas", "closed-form", "", "2 (f0 T + (f1 - f0) T / 2) zero crossings, silence after T"},
    {"computing", "excitations.noise", "ComputingExperiment.ExcitationsAreTheirFormulas", "closed-form", "", "the stated rms; no power outside the band"},
    {"coupling", "thermal.temperature-to-thermal-properties", "", "none", "", "experimental: property laws are evaluated and tested, but no coupled conduction with k(T) is compared with an independent solution (Kirchhoff transform) yet"},
    };
    return r;
}

std::set<std::string> testsInThisBinary()
{
    std::set<std::string> out;
    const ::testing::UnitTest& u = *::testing::UnitTest::GetInstance();
    for (int i = 0; i < u.total_test_suite_count(); ++i) {
        const ::testing::TestSuite* s = u.GetTestSuite(i);
        for (int j = 0; j < s->total_test_count(); ++j)
            out.insert(std::string(s->name()) + "." + s->GetTestInfo(j)->name());
    }
    return out;
}

}  // namespace

TEST(ReferenceResults, EverySolverAnalysisModelAndCouplingHasAnIndependentReference)
{
    // The catalogs, as the application offers them.
    std::map<std::string, std::set<std::string>> offered;
    for (const auto& c : coupling::matterCapabilities())
        offered["matter"].insert(c.id);
    for (const auto& m : coupling::laboratoryModels())
        offered["lab"].insert(m.id);
    std::set<std::string> experimental;
    for (const auto& c : coupling::couplingModels()) {
        if (c.status == "planned")
            continue;  // refused by validation: nothing to reference
        offered["coupling"].insert(c.id);
        if (c.status == "experimental")
            experimental.insert(c.id);
    }
    for (const auto& d : coupling::derivationMethods())
        offered["multiscale"].insert(d.id);
    for (const auto& m : coupling::materialStateModels())
        if (m.status == "implemented")
            offered["material-state"].insert(m.id);
    auto& analyses = functional::AnalysisRegistry::instance();
    coupling::registerFunctionalAnalyses(analyses);
    for (const auto& k : analyses.kinds())
        offered["functional"].insert(k.id);
    services::OwnedProjectHost host(Project::createNew("references"));
    services::Session session(host);
    auto solvers = session.services().simulation.solvers(services::CallContext{});
    ASSERT_TRUE(solvers);
    for (const auto& s : solvers.value())
        offered["simulation"].insert(s.id);
    for (const auto& k : coupling::adaptiveStudyKinds())
        offered["adaptive"].insert(k.id);
    for (const auto& m : fpcm::mechanisms())
        if (m.status == "implemented")
            offered["fpcm"].insert(m.id);
    // Distributed physical systems (REQ-CHAT-20261128-174 on): every available coupling and port model.
    for (const auto& m : distributed::couplingModels())
        if (m.status == "available")
            offered["distributed"].insert("coupling:" + m.id);
    for (const auto& m : distributed::portModels())
        if (m.status == "available")
            offered["distributed"].insert("port:" + m.id);
    // Physical computing (REQ-CHAT-20261128-144 on): every kind the catalog marks implemented.
    for (computing::CatalogSection section : computing::allCatalogSections())
        for (const auto& k : computing::kinds(section))
            if (k.status == "implemented")
                offered["computing"].insert(std::string(computing::toString(section)) + "." + k.id);
    offered["conversion"] = {"conversion.thermoelectric", "conversion.magnetostrictive", "conversion.photovoltaic", "conversion.piezoelectric-continuum", "conversion.load-circuit", "conversion.transduction", "conversion.electric-bell", "conversion.electric-bell-spatial", "coupling.surface-radiation.fdtd", "conversion.hand-bell", "conversion.energy-harvester", "mechanics.plate-triangle", "coupling.chladni", "coupling.acoustic-radiation-force", "coupling.trapping-field", "coupling.particle-dynamics", "coupling.acoustic-assembly", "coupling.field-removal"};

    const std::set<std::string> tests = testsInThisBinary();
    std::map<std::string, const Reference*> byKey;
    for (const Reference& r : registry()) {
        const std::string key = std::string(r.catalog) + "/" + r.id;
        byKey[key] = &r;
        EXPECT_TRUE(offered[r.catalog].count(r.id)) << key << " is registered but no longer offered: remove it";
        const std::string kind = r.kind;
        EXPECT_TRUE(kind == "closed-form" || kind == "published-benchmark" || kind == "independent-implementation" || kind == "delegates" ||
                    kind == "record" || kind == "none")
            << key;
        EXPECT_FALSE(std::string(r.reference).empty()) << key;
        if (kind == "none") {
            EXPECT_TRUE(std::string(r.catalog) == "coupling" && experimental.count(r.id)) << key << ": only an experimental coupling may be a stated gap";
            continue;
        }
        EXPECT_TRUE(tests.count(r.test)) << key << ": the test " << r.test << " is not in this binary";
        if (kind == "record") {
            EXPECT_TRUE(std::string(r.catalog) == "lab") << key << ": only a laboratory model reading a record calculates nothing";
        }
    }
    for (const Reference& r : registry())
        if (std::string(r.kind) == "delegates") {
            ASSERT_TRUE(byKey.count(r.delegatesTo)) << r.id << " delegates to " << r.delegatesTo << ", which has no entry";
            const std::string k = byKey[r.delegatesTo]->kind;
            EXPECT_TRUE(k != "delegates" && k != "record" && k != "none") << r.id;
        }
    int counted = 0;
    for (const auto& [catalog, ids] : offered)
        for (const std::string& id : ids) {
            ++counted;
            EXPECT_TRUE(byKey.count(catalog + "/" + id)) << catalog << "/" << id << " has no independent reference registered";
        }
    EXPECT_GE(counted, 70);  // 71 when written: a sanity floor against an empty catalog
}

// --- the references the audit found missing --------------------------------------------------------

TEST(ReferenceResults, TheThroughThicknessElectricalAnalysisIsTheSeriesSum)
{
    auto p = example("c-thermal-barrier.resonant");
    matter::Architecture a = architecture(*p, "arch-tbc");
    const matter::Stack* s = a.stack("st-wall");
    ASSERT_NE(s, nullptr);
    // Electrical properties chosen here, one per region, so the expected sums are this test's own.
    double resistance = 0.0, inverseC = 0.0;
    int k = 0;
    std::set<std::string> done;
    for (const matter::Layer& layer : s->layers) {
        matter::FunctionalRegion* region = a.region(layer.region);
        ASSERT_NE(region, nullptr);
        const double sigma = 1e3 * std::pow(10.0, -k), epsr = 2.0 + 3.0 * k;
        if (done.insert(layer.region).second) {
            matter::SourcedValue sv1, sv2;
            sv1.value = sigma;
            sv2.value = epsr;
            region->properties["electromagnetic.conductivity"] = sv1;
            region->properties["electromagnetic.relativePermittivity"] = sv2;
            ++k;
        }
        const double sg = region->properties["electromagnetic.conductivity"].value, er = region->properties["electromagnetic.relativePermittivity"].value;
        resistance += layer.thickness / sg;
        inverseC += layer.thickness / (8.8541878128e-12 * er);
    }
    for (matter::Interface& in : a.interfaces) {  // perfect electrical contact, declared: the sum is the layers'
        in.models.erase(std::remove_if(in.models.begin(), in.models.end(), [](const matter::InterfaceModel& m) { return m.kind == "electrical-contact-resistance"; }),
                        in.models.end());
        if (!in.model("perfect"))
            in.models.push_back({"perfect", {}});
    }
    auto r = coupling::analyzeStack(a, "st-wall", "electrical", {{"voltage", 2.0}}, p->materials);
    ASSERT_TRUE(r) << r.message();
    EXPECT_NEAR(r.value()["metrics"]["seriesResistance"].get<double>() / resistance, 1.0, 1e-9);
    EXPECT_NEAR(r.value()["metrics"]["capacitancePerArea"].get<double>() * inverseC, 1.0, 1e-9);
    EXPECT_NEAR(r.value()["metrics"]["leakageCurrentDensity"].get<double>(), 2.0 / resistance, 1e-9 * 2.0 / resistance);
}

TEST(ReferenceResults, ALayeredRveConductsInSeriesAcrossAndInParallelAlong)
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / "multiscale" / "c-porous-composite.resonant");
    ASSERT_TRUE(loaded) << loaded.message();
    Project& p = *loaded.value().project;
    // Electrical data for the two phases, chosen here: alumina-like and air-like (a weak conductor, so the series form is finite).
    const auto set = [&](const char* id, double sigma, double epsr) {
        Material* m = p.materials.findMutable(Id(id));
        ASSERT_NE(m, nullptr) << id;
        PropertyValue s, e, mu;
        s.value = sigma;
        e.value = epsr;
        mu.value = 1.0;
        ASSERT_TRUE(m->setProperty(PhysicsDomain::Electromagnetic, "conductivity", s));
        ASSERT_TRUE(m->setProperty(PhysicsDomain::Electromagnetic, "relativePermittivity", e));
        ASSERT_TRUE(m->setProperty(PhysicsDomain::Electromagnetic, "relativePermeability", mu));
    };
    set("mat-ex-alumina-dense", 2.0, 9.8);
    set("mat-ex-pore-air", 0.01, 1.0);
    const auto model = multiscale::modelOf(p).value();
    const multiscale::Representation* rep = model.find("rve-layered-pores");
    ASSERT_NE(rep, nullptr);
    const auto value = [](const json& d, const std::string& key, const std::string& component) {
        for (const json& q : d["properties"])
            if (q["key"] == key && q["component"] == component)
                return q["value"].get<double>();
        ADD_FAILURE() << "no " << key << " " << component << " in " << d.dump().substr(0, 400);
        return std::nan("");
    };
    auto sigma = coupling::derive(*rep, p, "rve.electrical-conductivity", json::object(), nullptr);
    ASSERT_TRUE(sigma) << sigma.message();
    EXPECT_NEAR(value(sigma.value(), "conductivity", "zz"), 1.0 / (0.8 / 2.0 + 0.2 / 0.01), 1e-6 * 0.05);
    EXPECT_NEAR(value(sigma.value(), "conductivity", "xx"), 0.8 * 2.0 + 0.2 * 0.01, 1e-6 * 1.6);
    set("mat-ex-alumina-dense", 0.0, 9.8);  // the static permittivity is a constant of insulators only
    set("mat-ex-pore-air", 0.0, 1.0);
    auto eps = coupling::derive(*rep, p, "rve.static-permittivity", json::object(), nullptr);
    ASSERT_TRUE(eps) << eps.message();
    EXPECT_NEAR(value(eps.value(), "relativePermittivity", "zz"), 1.0 / (0.8 / 9.8 + 0.2 / 1.0), 1e-6 * 4.0);
    EXPECT_NEAR(value(eps.value(), "relativePermittivity", "xx"), 0.8 * 9.8 + 0.2 * 1.0, 1e-6 * 8.0);
}

TEST(ReferenceResults, DamageSoftensAlongTheClosedFormOfItsLaw)
{
    mechanics::DamageParameters p;
    p.youngsModulus = 30e9;
    p.thresholdStrain = 1e-4;
    p.softeningStrain = 1e-3;
    mechanics::DamageState state;
    double work = 0.0, previousStress = 0.0, previousStrain = 0.0;
    for (int n = 1; n <= 4000; ++n) {
        const double eps = 1e-2 * n / 4000.0;
        const auto r = mechanics::damageUpdate(p, state, eps);
        // Exponential softening, written here: below the threshold elastic, above it E k0 exp(-(eps - k0)/(kF - k0)).
        const double expected = eps <= p.thresholdStrain ? p.youngsModulus * eps
                                                         : p.youngsModulus * p.thresholdStrain * std::exp(-(eps - p.thresholdStrain) / (p.softeningStrain - p.thresholdStrain));
        ASSERT_NEAR(r.stress, expected, 1e-9 * p.youngsModulus * p.thresholdStrain) << eps;
        work += 0.5 * (r.stress + previousStress) * (eps - previousStrain);
        previousStress = r.stress;
        previousStrain = eps;
        state = r.state;
    }
    // The work to (nearly) complete failure: E k0^2/2 + E k0 (kF - k0) (1 - exp(-(eps_end - k0)/(kF - k0))).
    const double k0 = p.thresholdStrain, kf = p.softeningStrain, e = p.youngsModulus;
    const double area = 0.5 * e * k0 * k0 + e * k0 * (kf - k0) * (1.0 - std::exp(-(1e-2 - k0) / (kf - k0)));
    EXPECT_NEAR(work, area, 1e-4 * area);
    EXPECT_NEAR(state.dissipated + mechanics::damageUpdate(p, state, 1e-2).storedEnergy, area, 2e-3 * area);
    // The power law: sigma = E k0^n eps^(1-n).
    p.law = "power";
    p.exponent = 0.5;
    const auto r = mechanics::damageUpdate(p, {}, 4e-4);
    EXPECT_NEAR(r.stress, e * std::pow(k0, 0.5) * std::pow(4e-4, 0.5), 1e-9 * r.stress);
}

TEST(ReferenceResults, AFunctionalMetricPredictionIsTheHelmholtzClosedForm)
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / "resonance" / "a-helmholtz-resonator.resonant");
    ASSERT_TRUE(loaded) << loaded.message();
    coupling::registerFunctionalAnalyses(functional::AnalysisRegistry::instance());
    auto f0 = coupling::predictLaboratoryModel("functional.metric", {{"structure", "fs-helmholtz"}, {"metric", "helmholtz.f0"}}, {}, {},
                                               *loaded.value().project, nullptr);
    ASSERT_TRUE(f0) << f0.message();
    const double S = kPi * 0.005 * 0.005, V = kPi * 0.025 * 0.025 * 0.05;
    const double leff = 0.01 + 8.0 / (3 * kPi) * 0.005 * (1.0 + (1.0 - 1.25 * 0.2));
    EXPECT_NEAR(f0.value().values[0].real(), 343.0 / (2 * kPi) * std::sqrt(S / (V * leff)), 1e-9);
}

TEST(ReferenceResults, AStackMetricPredictionIsTheSeriesResistanceClosedForm)
{
    auto p = example("c-thermal-barrier.resonant");
    const json cfg{{"architecture", "arch-tbc"}, {"stack", "st-wall"}, {"analysis", "thermal"}, {"metric", "temperatureDrop"}, {"axisOption", "heatFlux"}};
    const std::vector<double> fluxes{1e5, 3e5};
    auto r = coupling::predictLaboratoryModel("matter.stack-metric", cfg, {}, fluxes, *p, nullptr);
    ASSERT_TRUE(r) << r.message();
    const double resistance = 3e-3 / 11.4 + 1e-4 / 4.3 + 3e-4 / 1.0 + 2e-5;  // the layers in series and the bond's contact resistance
    for (size_t k = 0; k < fluxes.size(); ++k)
        EXPECT_NEAR(r.value().values[k].real(), fluxes[k] * resistance, 1e-9 * fluxes[k] * resistance);
}

TEST(ReferenceResults, TheMagnetostrictiveHarvesterMatchesATimeIntegrationOfItsEquations)
{
    mechanics::MagnetostrictiveRod rod;
    rod.material = mechanics::PiezomagneticConstants::terfenolD();
    rod.length = 0.05;
    rod.area = 1e-4;
    rod.turns = 500;
    rod.coilResistance = 2.0;
    rod.tipMass = 0.2;
    rod.dampingRatio = 0.05;
    const auto model = mechanics::magnetostrictiveModel(rod).value();
    // The lumped parameters from the rod's data (Rayleigh: a third of the rod's mass moves with the tip).
    const auto& c = rod.material;
    const double rodMass = c.density * rod.area * rod.length;
    const double m = rod.tipMass + rodMass / 3.0, mf = rod.tipMass + rodMass / 2.0;
    const double k = rod.area / (c.complianceH * rod.length), theta = rod.area * c.d33 * rod.turns / (c.complianceH * rod.length);
    const double mu33S = c.permeabilityT - c.d33 * c.d33 / c.complianceH;  // mu^S = mu^T - d^2 / s^H
    const double inductance = mu33S * rod.turns * rod.turns * rod.area / rod.length;
    const double damping = 2 * rod.dampingRatio * std::sqrt(k * m);
    EXPECT_NEAR(model.mass, m, 1e-12 * m);
    EXPECT_NEAR(model.stiffnessH, k, 1e-9 * k);
    EXPECT_NEAR(model.theta, theta, 1e-9 * theta);
    EXPECT_NEAR(model.inductance, inductance, 1e-9 * inductance);
    // The coupled equations in time: m x'' + c x' + k x - theta i = -m_f a cos(w t); L i' + (R_c + R_L) i = -theta x'.
    const double load = 20.0, a = 2.0, f = 0.9 * model.openCoilHz, w = 2 * kPi * f, R = rod.coilResistance + load;
    const auto rhs = [&](double t, const std::array<double, 3>& y) {
        const double force = -mf * a * std::cos(w * t);
        return std::array<double, 3>{y[1], (force - damping * y[1] - k * y[0] + theta * y[2]) / m, (-theta * y[1] - R * y[2]) / inductance};
    };
    std::array<double, 3> y{0.0, 0.0, 0.0};
    const double period = 1.0 / f, dt = period / 400.0;
    const int steps = static_cast<int>(std::ceil(80.0 * period / dt));  // the transient decays as exp(-zeta w0 t): 80 periods at zeta 0.05
    double peak = 0.0;
    for (int n = 0; n < steps; ++n) {
        const double t = n * dt;
        const auto k1 = rhs(t, y);
        std::array<double, 3> y2, y3, y4;
        for (int q = 0; q < 3; ++q)
            y2[q] = y[q] + 0.5 * dt * k1[q];
        const auto k2 = rhs(t + 0.5 * dt, y2);
        for (int q = 0; q < 3; ++q)
            y3[q] = y[q] + 0.5 * dt * k2[q];
        const auto k3 = rhs(t + 0.5 * dt, y3);
        for (int q = 0; q < 3; ++q)
            y4[q] = y[q] + dt * k3[q];
        const auto k4 = rhs(t + dt, y4);
        for (int q = 0; q < 3; ++q)
            y[q] += dt / 6.0 * (k1[q] + 2 * k2[q] + 2 * k3[q] + k4[q]);
        if (t > 75.0 * period)
            peak = std::max(peak, std::abs(y[2]));
    }
    const auto point = mechanics::magnetostrictiveHarvester(rod, model, f, load, a);
    EXPECT_NEAR(peak, std::abs(point.current), 2e-3 * std::abs(point.current));
    EXPECT_NEAR(point.loadPower, 0.5 * load * peak * peak, 5e-3 * point.loadPower);
}
