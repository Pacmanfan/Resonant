# Architected Matter Validation

**Status:** current (REQ-CHAT-20261127-001, RES-FAM-020; the scientific validation of Part XV by
REQ-CHAT-20261128-113, below). Every benchmark below is an
automated test. The architectures in `examples/matter` use representative handbook
values that are labelled as such; they verify the methods and are not measurements.

## Data model

| Requirement (section 19) | Test |
|---|---|
| a homogeneous material, a multilayer, a graded material, a multimaterial 3D structure | `MatterArchitecture.EveryExampleRoundTripsWithoutLossAndValidates` (examples a, b, d, f) |
| spatially varying properties, orientation, interfaces, provenance | `MatterArchitecture.*`, `MatterFields.*`, `MatterAnalyses.OrientationRotatesTheProperties` |
| serialized and reloaded without loss | the round trip of every example, through the project file |

## Physical benchmarks against closed forms

| Benchmark | Reference | Tolerance | Test |
|---|---|---|---|
| bilayer modulus, neutral axis and bending stiffness | rule of mixtures (equal Poisson's ratios), parallel-axis theorem | 1e-10 | `MatterMechanics.BilayerStiffnessNeutralAxisAndVoigtModulus` |
| cross-ply [0/90]s moduli | the cross-ply formula from Q11, Q22, Q12 | 1e-12 | `MatterMechanics.CrossPlyModuliAndAnInvalidPly` |
| thermal curvature of a bimetal | Timoshenko (1925) | 1e-10 | `MatterMechanics.ThermalCurvatureIsTheTimoshenkoBimetal` |
| power-law graded plate | the moments of E(z) | 1e-5 | `MatterMechanics.PowerLawGradedPlateAgainstItsIntegrals` |
| cantilever and plate modes | Euler–Bernoulli roots, the Navier plate | 1e-9 | `MatterMechanics.CantileverAndPlateModes` |
| coated against bare cantilever | the parallel-axis theorem over every layer | 1e-9 | `MatterAnalyses.TheCoatedCantileverIsNotTheBareOne` |
| unimorph short- and open-circuit frequencies | `f_oc / f_sc = sqrt(1 + k^2)` | 1e-12 | `MatterMechanics.UnimorphFrequenciesCouplingAndEnergyBalance` |
| the unimorph's energy balance | input = damping + electrical | 1e-12 | the same |
| optimum load, weak coupling | `1 / (omega C)` | 1 % | `MatterMechanics.OptimumLoadAndWeakCoupling` |
| electrode coverage | `phi'(0.8 L) / phi'(L) = 0.96` | 1e-12 | `MatterAnalyses.TheEnergyConverterHarvestsWithABalancedLedger` |
| poling of a bimorph | equal poling cancels in parallel | 1e-9 | `MatterMechanics.PolingElectrodesAndDamping` |
| film orientation (PVDF) | `theta` scales by `d32 / d31` | 1e-9 | `MatterAnalyses.OrientationRotatesTheProperties` |
| series thermal resistance with a contact resistance | `sum h / k + R` and the jump `q R` | 1e-10 | `ThermalContact.SeriesResistanceAndTheTemperatureJump`, `MatterAnalyses.TheThermalBarrierInSeriesWithItsContactResistance` |
| the same in the coupled engine | the series formula | 1e-6 | `MatterCoupling.TheBarrierStackRunsInTheCoupledEngine` |
| linearly graded conductivity | `(k2 - k1) / ln(k2 / k1)` | 1e-12 | `MatterFields.LinearGradingCombinesInSeriesByTheLogarithmicMean` |
| graded composition in series and in the engine | Simpson's rule of `1 / k(s)` | 1e-4, 2e-3 (40 sublayers) | `MatterAnalyses.AGradedLayer...`, `MatterCoupling.GradedLayersBecomeSublayersWithLaws` |
| Hashin–Shtrikman, Maxwell Garnett, Bruggeman, Gibson–Ashby | their closed forms; nested bounds | 1e-12 | `MatterMixing.*` |
| Salisbury screen | the quarter-wave frequency `c / (4 d sqrt(eps_r))` | 3 % | `MatterAnalyses.TheSalisburyScreenAbsorbsAtItsQuarterWave` |

## Architecture changes behaviour

The tests check that each change moves the prediction:
- a bonded PZT plate shifts the first mode by more than 5 %, and a thin film by
  less;
- a graded layer and two discrete layers of the same constituents differ in
  thermal resistance by more than 5 %;
- turning the PVDF film by 90° cuts the coupling to `d32 / d31`.

## Optimization, manufacturing, exploration

| Check | Test |
|---|---|
| a thickness moves the frequency the expected way | `MatterOptimization.AThicknessVariableMovesTheFrequencyTheExpectedWay` |
| a material choice changes the result | `MatterOptimization.AMaterialChoiceChangesTheResult` |
| unmanufacturable architectures are constrained or rejected | `MatterOptimization.ArchitecturesThatCannotBeMadeAreIdentified` |
| competing objectives give a Pareto set (power against stiffness) | `MatterOptimization.CompetingObjectivesGiveAParetoSet` |
| the film delaminates, the bonded plate does not, a hot cure is flagged | `MatterManufacturing.*` |
| findings apart from hypotheses; neutral surface, electrodes, delamination | `MatterExploration.*` |
| a contact resistance calibrated from measurements and validated on another set | `MatterCoupling.InterfaceResistanceCalibratedFromMeasurements` |

## User acceptance

`MatterPanelTest.*` drives the workflow in the real main window:
- the regions, stack and interfaces of a multimaterial structure;
- an analysis run and plotted, and a refused one with its reason;
- manufacturability and exploration;
- an alternative duplicated, compared and undone;
- a stack sent to the coupled engine.

The project round trip covers reopening without loss.

## Performance

| Operation | Measured time |
|---|---|
| a stack analysis | about 0.1–1 ms |
| exploring an architecture (about twenty analyses) | about 10 ms |
| an NSGA-II run of 160 evaluations | about 0.1 s |

These were measured by the tests on the debug build of the reference machine.
Graded layers cost linearly in their sublayers (40 by default; 200 for
conduction). A contact-resistance calibration takes about 10 ms. The analyses
are closed forms, so architectures with tens of layers stay interactive. The cost
lies in the coupled engine (its cells) and in optimization (the evaluations).

## Scientific validation (Part XV)

REQ-CHAT-20261128-113 asks for each part of the architected-matter work to be checked against an
independent reference. Every row below names the automated test and the reference its expectation is
computed from: a closed form, a bound, a second formulation, or a value the test constructs by a
different route. A round trip or a comparison of the code with itself is never called a benchmark: such
rows say so and are marked **structural**. Rows marked **stated limit** are checks that are weaker than
a benchmark; the limit is written down here and in `IMPLEMENTATION_STATUS.md` rather than hidden. The
new benchmarks are in `tests/core/test_matter_validation.cpp` (`MatterValidation.*`), and the closed-form
calibration checks in `MatterCalibration.AnAcceptedCalibrationBecomesARevisionAndTheSourceStays`.

### 15.1 Geometry

| Item | Reference (independent) | Tolerance | Test | Kind |
|---|---|---|---|---|
| architecture construction | the stack thickness as the sum of its layers; the enclosed volume of the regions' solids against the layer volumes | 1e-15 m; 1e-12 | `MatterArchitecture.StacksLayersPatternsAndInterfaces`, `MatterVisualization.RegionsAreClosedSolidsWithTheLayersVolumes` | benchmark |
| unit-cell assembly | the share of surface cells `1 - 1/27` of a 3 x 3 x 3 block; lower levels referenced, never copied | 1e-12 | `MatterTransfer.AFiniteBlockOfCellsLiesBetweenItsTwoApparentValuesAndTheGapClosesWithTheCount`, `MatterHierarchy.ALowerLevelIsReferencedAndNeverCopied` | benchmark (share); structural (references) |
| lattice geometry | the cubic lattice's exact solid fraction `3 pi rho^2 - 8 sqrt(2) rho^3`; strut and sheet lattices `12 sqrt(2) pi (r/a)^2`, `4 sqrt(3) pi (r/a)^2`; minimal-surface areas | 1e-14 (closed forms); 1 % (voxels); 3 % (areas) | `MatterFamilies.TheCubicLatticeMatchesItsExactClosedForm`, `MatterFamilies.StrutAndSheetLattices*` | benchmark |
| material assignment | the volume of a feature's inclusions `10 (4/3) pi r^3` over the region | 1e-12 | `MatterElements.AFeatureHasAPhysicalDefinitionAndAMaterialAssignment` | benchmark |
| interfaces | the interface area of a layered cell and its voxel count | 1e-15; exact | `MicrostructureResolution.ALayeredCellReports*` | benchmark |
| grading fields | linear grading in series: the logarithmic mean `(k2 - k1) / ln(k2/k1)`; polynomial gradings `4 k0 / pi`, `k0 / (1 - 1/e)`; second-order convergence of the discretization | 1e-12; 1e-8; ratio 4 +- 0.1 | `MatterFields.LinearGradingCombinesInSeriesByTheLogarithmicMean`, `MatterGrading.Polynomial*`, `MatterFields.DiscretizationConvergesAtSecondOrder` | benchmark |
| orientation fields | the Tsai-Pagano invariants of turned plies; an off-axis ply's transformed reduced stiffness (Jones, eq. 2.84) with the sign of its coupling terms; a balanced symmetric laminate without extension-shear coupling | 1e-9 | `MatterGrading.AnOrientationFieldTurnsThePlies*`, `MatterValidation.AnOffAxisPlyHasTheClosedFormTransformedReducedStiffness` | benchmark |
| geometry hierarchy | reference counts, cycles and stale references | exact | `MatterHierarchy.*` | structural |

### 15.2 Materials

| Item | Reference (independent) | Tolerance | Test | Kind |
|---|---|---|---|---|
| constitutive tensor validity | the eigenmodes of an invalid stiffness (nu = 0.6 names the dilatation mode); `|nu12| < sqrt(E1/E2)` | 1e-4 | `TensorAnalysis.AnInvalidTensorIsRefused*`, `LayeredSolid.AnInvalidElasticityMatrixIsRefusedByTheModel` | benchmark |
| tensor rotations (second order) | the principal values of a known tensor; `(k1 - k2) sin t cos t` off the axes | 1e-12; 1e-9 | `TensorAnalysis.PrincipalDirectionsFollow*`, `MatterServices.TheAnisotropyOfARegionIsReported` | benchmark |
| tensor rotations (stiffness, 6 x 6) | the fourth-order transformation `q_ip q_jq q_kr q_ls C_pqrs` written in the test; the off-axis modulus `1/E(t) = c^4/E1 + (1/G12 - 2 nu12/E1) s^2 c^2 + s^4/E2`; the Voigt bulk and shear invariants; `C_ijkk` turning like the second-order rotation | 1e-12 (definition, invariants); 1e-9 (modulus) | `MatterValidation.TheStiffnessRotationIsTheFourthOrderTransformationWithItsInvariants` | benchmark |
| unit consistency | fields whose units do not match their property, or are not SI, are refused (not converted) | exact | `MatterGrading.InconsistentFields*`, `DimensionalConsistency.*` | structural |
| anisotropy | the directional Young's modulus of cubic solids `1/(s11 - 2 (s11 - s12 - s44/2) J)`; symmetry classes | 1e-6 | `VisualizationTensors.TheDirectionalYoungsModulusOfIsotropicAndCubicSolids`, `TensorAnalysis.TheSymmetryClassOfAStiffnessInItsBasis` | benchmark |
| effective property derivation | Hashin-Shtrikman transport bounds; the two-phase Hashin-Shtrikman bulk and shear bounds (1963) inside Voigt and Reuss; Backus' laminate; Hashin's composite cylinders for the lamina's G12; Levin's exact relation for the thermal expansion of two phases | 1e-12; 1e-9; 1e-6 C11; 1e-12 | `MatterMixing.*`, `ElasticHomogenization.ALaminateMatchesTheExactBackusAverage`, `MatterValidation.TheElasticBoundsOfTwoWellOrderedPhasesAreHashinShtrikmans`, `MatterValidation.TheLaminaShearModulusIsHashinsCompositeCylinders`, `MatterValidation.ThermalExpansionLiesInLevinsExactRangeAndTurnersEstimateIsItsUniformStrainEnd` | benchmark |
| material revision preservation | a derived revision names its source, which keeps its own revision | exact | `MatterElements.ARevisionNamesItsSourceAndNeverOverwritesIt`, `MatterServices.ARevisionIsDerivedAndItsSourceIsProtected` | structural (an invariant) |

### 15.3 Multiscale

| Item | Detailed against homogenized | Tolerance | Test | Kind |
|---|---|---|---|---|
| effective stiffness | the finite-element cell against Backus (laminate, exact); an inclusion between Reuss and Voigt (energy inequalities); a lattice's `E/Es ~ rho/3` (first-order scaling) | 1e-6 C11; inequalities; +-35 % (stated as first order) | `ElasticHomogenization.*`, `MultiscaleElastic.ALatticeCell*` | benchmark |
| effective conductivity | the potential problem against the arithmetic and harmonic means (exact for layers); a dilute sphere converging to Maxwell Garnett; random spheres inside Hashin-Shtrikman | 1e-8; 2 %; bounds | `PotentialHomogenization.LayersGiveTheArithmeticAndHarmonicMeansExactly`, `MultiscaleDerivations.*` | benchmark |
| effective thermal behaviour | steady conduction through the homogenized region against the resolved stack (series model); mass-averaged specific heat | 1 %; 1e-9 | `MatterTransfer.FromACellToAnEffectiveRegion*`, `MatterAnalyses.TheLayeredSolidConductsLikeTheSeriesModel*`, `MatterMixing.CellularSolids*` | benchmark (steady); stated limit (transient: not compared) |
| effective acoustic properties | the exact Bloch wave of a steel-epoxy layered cell (Rytov's relation) against the quasi-static medium (Wood's averages): the error grows as `(a/lambda)^2` (ratio 4.0 when the wavelength doubles); 1.2 % at `lambda/a = 10`, 3.7 % at 6, 10 % at 4, 38 % at 3 | ratio 4 +- 0.05; < 2 % at 10 | `MatterValidation.TheQuasiStaticWaveSpeedOfALayeredCellErrsAsTheSquareOfTheCellOverTheWavelength`; the long-wave limit `sqrt(C33/rho)` in `MultiscaleElastic.*` | benchmark |
| convergence | apparent bounds of finite blocks bracketing the periodic value, the gap shrinking monotonically; an RVE study converging below 5 % | monotone; 5 % | `MatterTransfer.AFiniteBlock*`, `MultiscaleDerivations.RveStudyConverges*` | benchmark |
| validity limits | the scale-separation thresholds (`lambda/a` satisfied from 10, violated below 4) against the error of the homogenized wave above (1.2 % and 10 % for the steel-epoxy cell: the thresholds are conventions, and the error at them depends on the contrast) | as above | `MatterValidation.TheQuasiStaticWaveSpeed*`, `MatterTransfer.TheValidityOfAHomogenizedCellWhereItIsUsed` | benchmark (wavelength); structural (other criteria) |

### 15.4 Interfaces

| Item | Reference (independent) | Tolerance | Test | Kind |
|---|---|---|---|---|
| perfect bonding | the series compliance of the layers `1/cn`; the bonded bilayer | 1e-12; 1.5 % | `InterfaceResponse.PerfectInterfacesGiveTheSeriesOfTheLayers`, `LayeredSolid.PerfectlyBondedBilayer*` | benchmark |
| finite stiffness | `1 / (cn + 1/kn)`; `sigma (t1/E1 + t2/E2 + 1/kn)`; Lame's compound cylinder | 1e-12; 1e-6; 0.5 % | `InterfaceResponse.AFiniteStiffness*`, `LayeredSolid.InterfaceSpringsAddTheirComplianceInSeries`, `LayeredSolid.CompoundCylinderWithAFiniteStiffnessInterfaceMatchesLame` | benchmark |
| thermal resistance | `q = dT / (t1/k1 + R + t2/k2)` and the jump `q R` | 1e-6; 1e-12 | `LayeredSolid.ConductionThroughLayersWithAContactResistance`, `MatterAnalyses.TheThermalBarrierInSeries*` | benchmark |
| electrical resistance | contact resistances in series with the layers, `R = sum t/sigma + sum Rc`; the drop `J Rc`; the leakage current `V / R` | 1e-12 | `MatterValidation.ContactResistancesAddInSeriesThroughTheStack` | benchmark |
| slip or friction | Coulomb's limit `mu p`; the Jenkins element's dissipation `4 tau_c (X - tau_c / k)` | 1e-3; 2e-4 | `LayeredSolid.FrictionalContactSticksBelowAndSlipsAtTheCoulombLimit`, `InterfaceResponse.FrictionalDissipation*` | benchmark |
| interfacial energy consistency | `sigma^2 / (2 kn) + tau^2 / (2 ks)`; the complex series stiffness; energy over adhesion | 1e-12; 1e-9 | `InterfaceResponse.*` | benchmark |
| a model without its parameter | refused with the parameter named by every analysis (it was read through a null pointer when validation was skipped) | exact | `MatterValidation.AnInterfaceModelWithoutItsParameterIsRefusedNotRead` | structural (a refusal) |

### 15.5 Manufacturing

| Item | Reference geometry | Tolerance | Test | Kind |
|---|---|---|---|---|
| minimum feature | a 0.2 mm feature against a 0.3 mm minimum (invalid), the margin of a valid one | exact; 1e-9 | `MatterManufacturability.InvalidReferenceGeometriesAreViolations` | benchmark |
| wall thickness | thin walls of known width: `2 x 256` and `8 x 256` voxels | exact | `ArchitectureVisualization.ManufacturingMapsFindThinWalls*` | benchmark |
| strut diameter | a valid lattice's solid fraction `4 sqrt(3) pi (r/a)^2` at its smallest and largest strut | 1e-12 | `MatterManufacturability.AValidLatticeIsFeasibleOnlyWhenEveryQuestionIsAnswered` | benchmark |
| build orientation | the strut inclination `pi/4` and `asin(1/sqrt(3))`; flat struts counted; unsupported voxels `256 - 32`, `256 - 36`, none when flipped | 1e-12; exact | `MatterManufacturability.StrutDirectionsAgainstTheBuildDirection`, `ArchitectureVisualization.*` | benchmark |
| process constraints | the process windows (temperature, feature, thickness) against invalid and valid architectures; the residual stress of a hot cure from lamination theory (itself checked against Timoshenko's bimetal) | exact; above 3e8 Pa | `MatterManufacturing.*`, `MatterMechanics.ThermalCurvatureIsTheTimoshenkoBimetal` | benchmark (windows); stated limit (the stress value is not compared with a thin-film closed form) |
| manufacturability reports | the valid and invalid reference geometries in one report | exact | `MatterManufacturability.*`, `MatterServices.TheManufacturabilityReportAndTheProcessState` | benchmark |

### 15.6 Experimental

| Item | Reference (independent) | Tolerance | Test | Kind |
|---|---|---|---|---|
| data ingestion, metadata, unit conversion | kHz to Hz, mm/N to m/N, degrees to radians, degrees Celsius to kelvin; the source's SHA-256 | 1e-15; 1e-12 | `LaboratoryImport.FrequencyResponseWithUnitsAndMetadata`, `LaboratoryImport.TimeSeriesAndConversions` | benchmark |
| calibration | the synthetic truth the data were generated from, within four standard errors; the least-squares estimate in closed form, `R + sum(q p) / sum(q^2)` for the drop `q (S + R)` and the run's known offsets `p` | 4 SE; 1e-3 of the shift | `MatterCalibration.AnAcceptedCalibrationBecomesARevisionAndTheSourceStays`, `MatterCoupling.InterfaceResistanceCalibratedFromMeasurements` | benchmark (synthetic data, labelled) |
| identifiability | two resistances in series: only their sum is determined | exact | `MatterCalibration.ParametersTheDataDoNotDetermine*` | benchmark |
| independent validation | validating on the calibration data is refused; a second data set validates within its uncertainty | exact | `MatterCalibration.*` | benchmark |
| residual reporting | `measured - predicted` at every point; the validation's normalized RMS before and after calibration in closed form from the held-out run's known offsets (`p - q shift` and `p + q (R - R0)`, over 0.2 K) | 1e-12; 1e-3 and 1e-6 | `ArchitectureVisualization.AComparisonKeepsMeasuredPointsMeasuredAndSaysWhatWasReconstructed`, `MatterCalibration.AnAcceptedCalibrationBecomesARevisionAndTheSourceStays` | benchmark |
| revision creation | the revision holds the estimate; the source revision is unchanged | 1e-18; exact | `MatterCalibration.*` | benchmark |

### 15.7 Visualization

| Item | Reference (independent) | Tolerance | Test | Kind |
|---|---|---|---|---|
| fields from model data | the local fields of a laminate against the series and parallel closed forms (flux, `-k grad T`, `D`, `E`, `ED/2`) | 1e-6 | `ArchitectureVisualization.LocalFieldsOfALaminateFollowTheSeriesAndParallelClosedForms` | benchmark |
| stack views | the solver's nodal values shown (extremes); a bar's modulus within bounds | exact; bounds | `MatterVisualization.*` | stated limit (not every displayed value is compared) |
| coordinate transformations | invariants under a frame change; fields after a frame transform; voxel centres | 1e-9; 1e-12; 1e-15 | `VisualizationTensors.Invariants*`, `LaboratoryComparison.FieldsAfterAFrameTransform` | benchmark |
| tensor orientation | glyph axes along the eigenvectors; `n.K n` of an effective tensor | 1e-12; 1e-9 | `VisualizationTensors.GlyphAxesFollowTheEigenvectors*`, `ArchitectureVisualization.AnEffectiveTensorKeeps*` | benchmark (axis-aligned tensors); stated limit (a turned region's tensor display is not compared) |
| units | the unit of every dataset (W/m^2, J/m^3, Pa^2, Pa^3) | exact | `ArchitectureVisualization.*` | structural |
| multiscale representation | the levels labelled resolved or homogenized; the mean flux `-K G` | exact; 1e-4 | `ArchitectureVisualization.TheLatticeCoreIsShown*` | structural |

### 15.8 Regression

The new tests run in the core suite with every existing test of the matter, multiscale, laboratory and
visualization work; no existing test was changed or loosened.

### Found by this validation

- **The thermal expansion estimate's statement.** Turner's estimate was described as "every phase under
  the same hydrostatic stress"; it is the uniform-strain estimate (every phase strained alike, their
  hydrostatic stresses balancing). Its bounds were the constituents' range. For two phases the bounds are
  now Levin's exact range, the volume average (uniform stress) and Turner (uniform strain), and the text
  says that Turner is the uniform-strain end of it (`matter/Mixing.cpp`). The value is unchanged.
- **An interface model without its parameter.** The electrical, thermal and interface analyses and the
  coupled engine's set-up read a contact resistance or a strength through a pointer that is null when the
  parameter is missing; only validation reported it. Every analysis now refuses such an interface with the
  parameter named (`matter::missingInterfaceParameters`).
- Every other closed form the audit compared agrees with the code within the stated tolerance.

### What remains stated, not benchmarked

Transient homogenized conduction against a resolved laminate; the value of a process residual stress
against the thin-film closed form; the tensor display of a turned region; the stack views beyond their
extremes. Each is a check of a value
the architecture already computes by a validated method (lamination theory, the series model, the
displayed solver values), not a new method, and each is listed in `IMPLEMENTATION_STATUS.md`.

### Assumptions and limitations (Part XVII)

- **Physical assumptions:** linear elasticity, Fourier conduction, ohmic conduction and ideal fluids at
  normal incidence for the layered waves; perfect bonding unless an interface model says otherwise.
- **Scale limitations and homogenization validity:** quasi-static effective properties need the wavelength
  well above the cell; for a steel-epoxy layered cell the error of the effective wave speed is 1.2 % at
  `lambda/a = 10` and 10 % at 4 (above). Near a cell resonance a local effective property is not used.
- **Manufacturing limitations:** the checks are geometric rules and process windows; no process simulation.
- **External dependencies:** none beyond Eigen for the tensor algebra.
- **Numerical limitations:** voxel geometries converge at first order in the voxel size (1 % at the
  resolutions used); finite-element cells are compared with exact laminates at 1e-6.
- **Experimental uncertainty:** the calibrations use synthetic data, labelled synthetic; their estimates
  are compared with the truth within four standard errors.
