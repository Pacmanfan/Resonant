# Engineered Wave Structure Validation

**Status:** current (REQ-CHAT-20261128-093, Prompt 31 step 20). **Requirement:** RES-META-035, with the
requirements it validates, RES-META-013..034 (`docs/requirements/metamaterials.md`). **Decision:** ADR-000241.

This is the validation catalogue and the acceptance record of the engineered wave structures of Prompt 31
(unit cells, periodic and graded assemblies, Bloch analysis, finite-structure propagation, energy
focusing). Every row names the automated test that performs the check and the independent reference it
is compared with: a closed form, a value computed by another program, or a second formulation of the same
physics. Two runs of the same algorithm are never called independent: where a row compares one solver
with itself (a convergence study), it says so and compares against the order of the scheme. The earlier
metamaterial checks (lumped lattices, retrieval, split rings, layered media) are in
`METAMATERIAL_VALIDATION.md`; the full-wave solver's own validation is in
`../advanced_acoustics/ACOUSTIC_VALIDATION.md`.

## 11.1 Analytical benchmarks

| Benchmark | Reference (independent) | Tolerance | Test |
|---|---|---|---|
| Homogeneous acoustic propagation | the numerical dispersion relation of the scheme and the speed of sound; `A / r` (3D) and the Hankel function (2D) | 2e-4 phase velocity; 3 % amplitude | `FdtdPropagation.PlaneWavePhaseVelocityFollowsTheDispersionRelation`, `FdtdPropagation.PulseTravelsAtTheSpeedOfSound`, `FdtdPropagation.PointSourceIn3DSpreadsAsOneOverRWithTheCalibratedAmplitude`, `FdtdPropagation.LineSourceIn2DFollowsTheHankelFunction` |
| Homogeneous cell in the Bloch analysis | the empty lattice `w = c |k + G|` | 1e-6 relative + 0.01 Hz; no gap | `AcousticBloch.HomogeneousCellGivesTheEmptyLatticeExactlyAndNoGap` |
| Plane-wave propagation | the closed-form flux of a plane wave `|p|^2 / (2 rho c)` times area and time; plane-wave energy density and intensity | 1 % | `EnergyAudit.APlaneWavesFluxIsItsIntensityTimesTheAreaAndTime`, `FocusMetrics.EnergyDensityAndIntensityOfPlaneAndStandingWaves`, `StructureVisualization.APlaneWavesDatasetsHoldItsClosedForms`, `FocusPowerBox.APlaneWaveCarriesItsIntensityThroughTheBoxAndBalances` |
| Reflection at an impedance interface | `R = (Z2 - Z1) / (Z2 + Z1)`, `T = 2 Z2 / (Z2 + Z1)`, `R^2 + (Z1/Z2) T^2 = 1`; an impedance end `(Z - rho c) / (Z + rho c)` | 0.012 (full wave); 1e-12 (transfer matrices) | `FdtdMaterials.InterfaceReflectsAndTransmitsWithTheImpedanceCoefficients`, `FdtdBoundaries.ImpedanceWallReflectsWithTheNormalIncidenceCoefficient`, `LayeredAcoustics.InterfaceMatchingLayerAndHalfWaveWindowFollowTheClosedForms` |
| Oblique incidence, critical angle | Snell's law and the closed-form oblique coefficients | 1e-12 | `LayeredAcoustics.ObliqueIncidenceCriticalAngleAndAttenuation`, `WaveRedirection.AFasterSlabBendsTheWaveBySnellsLawAndPassesItOnInItsFirstDirection` |
| Transmission through layered media | the transfer matrices of the stack (normal incidence, with attenuation) | 0.02 in power | `StructurePropagation.AFinitePeriodicStackReflectsAndTransmitsAsItsTransferMatrices`, `StructurePropagation.AnAttenuatingLayerAbsorbsWhatTheLayeredModelSaysAndItIsReportedAsTheRemainder`, `StructureGrid.TheFullWaveSolverAgreesWithTheLayeredModelOnAPeriodicStack` |
| One-dimensional periodic systems | the layered dispersion relation `cos(q a) = cos(kA a) cos(kB b) - (ZA/ZB + ZB/ZA) sin sin / 2`; the stop band of a finite stack deepening with its cells | 1e-10 (transfer matrices); band edges 2e-4 relative (Bloch analysis) | `LayeredAcoustics.PeriodicLayersFollowTheDispersionRelationAndFiniteStacksDecayInTheStopBand`, `AcousticBloch.LayeredCellFollowsTheClosedFormDispersionRelation` |
| Bands that meet where a gap closes | an exact quarter-wave stack: every band in closed form, `p = m pi -+ asin(sqrt(2 r (1 - cos(q a))) / (1 + r))`, the zone-centre gaps closed at `f = 2 m f0` (double roots), the zone-edge gaps between `f0 (2m + 1 -+ 2 asin(|1 - r| / (1 + r)) / pi)`; a stack whose zone-edge gap closes (half and whole wavelengths); a gap narrower than the scan step against Rytov's relation bisected in the test (REQ-CHAT-20261204-006) | 1e-10 relative (relation); 1e-9 relative (analysis); 0.3 % (plane-wave expansion at the zone centre) | `LayeredAcoustics.TheBandSearchFindsBandsThatMeetWhereAGapClosesAndGapsNarrowerThanItsScan`, `PeriodicBandsAnalysis.AnExactQuarterWaveCellHasItsClosedFormBandsAndTheyMeetWhereItsGapsClose` |
| Simple resonant inclusion models | the side-branch closed form `T = |2 Zb / (2 Zb + Zd)|^2`; `f0 = 1 / (2 pi sqrt(M C))` with the resonator's physical parameters; the transfer-matrix product of a resonator array (hybridization gap); the mass-in-mass closed form | 0.01 + 2 % of T; 1 % in frequency | `LumpedResonator.ASideBranchOnADuctTransmitsAsTheClosedForm`, `LumpedResonator.TheResonanceFollowsThePhysicalParametersOfTheResonator`, `LumpedResonator.APeriodicArrayOpensTheHybridizationGapOfTheTransferMatrixModel`, `LocallyResonantLattice.NumericalBlochMatchesTheClosedForm` |
| Analytical band structures | the empty lattice; the layered relation; monatomic and diatomic chains through the shared band-structure data; the quasi-static mixing rule for long waves; reference frequencies of a rod crystal computed by another program with analytical Fourier coefficients | 1e-9 (chains); 0.2 % (reference frequencies); 0.3 % (mixing rule) | `Dispersion.GapsOfLumpedLatticesFollowTheirClosedForms`, `AcousticBloch.CylindersInAirConvergeFromAboveAndTheirLongWavesFollowTheMixingRule`, `PeriodicBandsAnalysis.TheTwoModelsAgreeOnALayeredCell` |

## 11.2 Numerical convergence

The convergence studies of the full-wave experiment compare one solver with itself at several
resolutions. They are not independent validations; they show the order of the scheme and where the
remaining error comes from. Their limits are references in their own right: the transfer matrices, and
a lossless structure's zero remainder.

| Study | What is refined | Result | Test |
|---|---|---|---|
| Mesh refinement | the cell of the plane-wave experiment, 5, 2.5 and 1.25 mm, on a six-cell stack (air and a heavy gas) up to its band edge | largest `|T - T_tmm|` 3.1e-2, 7.1e-3, 1.8e-3: divided by 4.3 and 4.1 per halving, the scheme's second order | `StructureConvergence.MeshRefinementBringsAPeriodicStackToItsTransferMatricesAtSecondOrder` |
| Spatial resolution | the cells per wavelength and across the smallest feature | fewer than asked for are refused; a feature under four cells is a warning; 16 against 32 cells per wavelength in the propagation tests | the test above; `StructurePropagation.WhatTheExperimentCannotRepresentIsRefused`; `FdtdPropagation.PlaneWavePhaseVelocityFollowsTheDispersionRelation` |
| Time-step refinement (transient) | the time step, 0.9 to 0.1125 of the stability limit at a fixed 2.5 mm cell | changes 2.7e-3, 6.7e-4, 1.7e-4: divided by 4.0 per halving; the limit is the semi-discrete solution, 3.6e-3 from the transfer matrices, the cell's error | `StructureConvergence.TimeStepRefinementAtAFixedCellConvergesAtSecondOrderToTheSemiDiscreteSolution` |
| Frequency sampling (record length) | the record of the experiment; a twelve-cell stack whose band-edge resonances ring for a long time | a 0.1 s record misses up to 0.13 of R (R = 1.05 at 1850 Hz) while the energy left in the grid (1.2e-4) is below its warning level; the record's own bound (0.68) reports it. The automatic duration is doubled twice and the spectra then follow the transfer matrices within 0.01 | `StructureConvergence.TheRecordResolvesTheBandEdgesOfALongStackOrSaysThatItDoesNot` |
| Frequency sampling (spectra, operating range) | the spacing of a frequency sweep against a resonance curve | a range narrower than the sampling is reported as unbounded on that side | `FocusMetrics.RegionsAreDataAndTheOperatingRangeFollowsAResonanceCurve`, `FdtdSpectrum.TwoComponentsCloserThanTheResolutionAreNotSeparated` |
| Eigenvalue convergence | the plane-wave truncation of the Bloch analysis | frequencies fall from above as the basis grows (Galerkin upper bounds); the largest change against a coarser truncation is part of every band structure | `AcousticBloch.CylindersInAirConvergeFromAboveAndTheirLongWavesFollowTheMixingRule`, `PeriodicBandsAnalysis.SonicCrystalBandsGapsAndCurvesFromTheProjectsMaterials` |
| Boundary-condition sensitivity | the absorbing ends, 8, 20 and 40 cells thick | the spectra change by less than 2e-5; the lossless stack's remainder (its exact value is zero) falls from 2.3e-4 to 1.1e-5 to 9e-7 | `StructureConvergence.TheAbsorbingEndsDoNotSetTheResult`; `FdtdBoundaries.AbsorbingLayerReflectsLittleAndThickerLayersReflectLess` |
| Boundary-condition sensitivity (walls) | rigid duct walls as mirror planes against the infinite crystal | transmission where the Bloch analysis has a band, none in its gap | `StructurePropagation.AFiniteSonicCrystalStopsWavesWhereItsCellHasNoBlochState` |
| Convergence study of the analysis | `acoustic.structure-transmission` with `settings.convergence` | observed order 2 for the cell and for the time step; a tolerance the coarse levels cannot meet is reported as not converged | `StructureConvergence.TheTransmissionAnalysisReportsItsConvergenceAndAFailureToConverge` |

The convergence study of the analysis is
`"convergence": {"refine": "cellSize" | "timeStep", "levels": 2..4, "tolerance": 0.01}` in the settings
of the full-wave model. The run at the settings is the first level; each further level halves the cell
(the cost of a two-dimensional level grows eightfold) or the time step. The metrics
`convergence.converged`, `convergence.largestChange` and `convergence.observedOrder` and the details'
`convergence` (every R and T at every level) say how far the reported spectra, those of the settings,
are from converged.

## 11.3 Energy verification

| Check | Reference | Result | Test |
|---|---|---|---|
| Energy of a box of the full-wave grid | source work = outflow through each face + absorbed + into resonators + stored, in the discrete form of the scheme | closes to rounding (1e-9 of the source work) | `EnergyAudit.ABoxBalancesSourceWorkFluxAbsorptionAndStoredEnergyToRounding` |
| Incident energy of a pulse through a finite structure | reflected + transmitted + absorbed + taken by resonators + stored at the end, with the residual | the stop band as reflected energy, an attenuating layer as absorbed energy, a resonator's loss in the resonator; residual below 1e-9 | `StructureEnergy.IncidentEnergyIsReflectedTransmittedAbsorbedOrStoredWithTheResidualReported`, `StructureTransmissionAnalysis.IsInTheCatalogueAndTheTwoModelsAgree` |
| Field and resonator together | the leapfrog's conserved discrete energy; the resistance's dissipation | conserved without resistance; the dissipated energy accounts for the rest | `LumpedResonator.FieldAndResonatorKeepTheirEnergyTogetherAndTheResistanceAccountsForTheRest` |
| Steady power around a structure | the conserved discrete intensity of a steady lossless field | power in = power out to the field's steadiness | `FocusPowerBox.APlaneWaveCarriesItsIntensityThroughTheBoxAndBalances`, `EnergyFocusingMetamaterial.TheGradedLensFocusesTheUniformSlabBarelyAndThePowerAroundBothBalances` |

Apparent attenuation is never booked as absorption: the remainder `1 - R - T` of the duct experiment is
reported as such and split by the energy audit; above the duct's first cross mode it also holds other
scattering orders, and the result says so. The one assumption of the split into incident and reflected
energy (the incident energy is that of the empty duct) is stated with every result.

## 11.4 Dispersion verification

The Bloch analysis (plane-wave expansion) is compared with the closed-form layered relation, the empty
lattice, the mixing rule and reference frequencies from another program (11.1); with the finite
structure in the full-wave solver (transmission in the bands, none in the gap); with the closed-form
layered model inside the analysis (`PeriodicBandsAnalysis.TheTwoModelsAgreeOnALayeredCell`); and its
long-wave index with Rayleigh's closed form for rods (`GradedIndexDesign.RelationsAgreeWithTheBlochAnalysisAndTheirDefinitions`).
Group and energy velocities of Bloch waves are two formulations compared in
`WaveDirections.InAnAnisotropicCrystalTheEnergyLeavesTheWavefrontNormal`.

## 11.5 Focusing verification

| Quantity | Check | Test |
|---|---|---|
| Focal location, focal dimensions, peak field, integrated target energy, concentration ratio | the measures on a Gaussian spot, whose values are closed forms, with written definitions | `FocusMetrics.PeakPositionWidthsIntegralAndConcentrationOfAGaussianSpot`, `Localization.AGaussianSpotHasItsClosedFormMeasures` |
| The same on a computed lens | the graded rod lens concentrates where the field says, short of the ray focus, about a wavelength across | `StructureFocusing.AGradedRodLensConcentratesAPlaneWaveWhereTheFieldSaysNotWhereTheRaysSay`, `EnergyFocusingMetamaterial.TheGradedLensFocusesTheUniformSlabBarelyAndThePowerAroundBothBalances` |
| Sensitivity to frequency | gain over a sweep and the range above half its largest value | `StructureFocusing.FrequencySensitivityAndRefusals`, `FocusMetrics.RegionsAreDataAndTheOperatingRangeFollowsAResonanceCurve` |
| Sensitivity to geometry | measures under a change of the rods and the regions; tolerance studies with local sensitivities | `StructureFocusingAnalysis.MeasuresWithDefinitionsAndRegionsAndSensitivityToTheGeometry`, `StructureTolerance.LocalSensitivitiesFollowTheScalingLawsAndRangesBracketTheNominal` |

## 11.6 Independent verification

Each pair below is two formulations, not two runs of one algorithm:

- the full-wave solver (time stepping on a grid) against the transfer matrices (closed-form matrices) on
  layered stacks, in the pass bands and inside the stop band;
- the plane-wave Bloch analysis (an eigenproblem of the infinite crystal) against the full-wave
  experiment on the finite crystal;
- the plane-wave Bloch analysis against reference frequencies computed by a separate program with
  analytical Fourier coefficients;
- the supercell defect state (infinite crystal) against the full-wave ring-down of the same defect in a
  finite crystal (`Localization.TheDefectRingsInAFiniteCrystalAndKeepsItsEnergyLongerBehindMoreCladding`);
- the long-wave homogenization against the slab retrieval of effective properties
  (`EffectiveProperties.RetrievalAgreesWithTheLongWaveLimitAndFlagsWhereTheSlabIsNotAMaterial`);
- the lumped resonators in the grid against the side-branch closed form and the transfer-matrix array.

No comparison with measurements exists: nothing here was built and measured.

## 11.7 Failure reporting

| Failure | How it is reported | Test |
|---|---|---|
| Failed convergence | the convergence study's warning and `convergence.converged = 0`; the Bloch analysis's convergence against a coarser truncation with a warning when large | `StructureConvergence.TheTransmissionAnalysisReportsItsConvergenceAndAFailureToConverge`, `AcousticBloch.WhatTheModelDoesNotHoldIsRefusedOrSaid` |
| Invalid boundary conditions | refused with the reason: an impedance face without a positive impedance, an absorbing layer outside 4 to 200 cells, a time step beyond the stability limit, an unknown boundary kind | `ValidationFailures.InvalidBoundaryConditionsAreRefusedWithTheirReasonNotRepaired`, `FdtdStability.TimeStepBeyondTheCourantLimitIsRefused`, `FdtdSettingsTest.PersistAndValidate` |
| Inadequate discretization | fewer cells per wavelength than asked for refused; features under four cells warned; a record that does not resolve the spectra warned (or lengthened when automatic); a field that is not steady warned | `StructurePropagation.WhatTheExperimentCannotRepresentIsRefused`, `StructureConvergence.*`, `StructureFocusing.FrequencySensitivityAndRefusals` |
| Unsupported physical assumptions | refused: three-dimensional and oblique lattices in the duct experiment, rigid regions and resonators in the plane-wave Bloch model, a resonator the time step cannot follow, a side branch; stated: anisotropy, interface layers, attenuation in the Bloch model | `StructurePropagation.WhatTheExperimentCannotRepresentIsRefused`, `AcousticBloch.WhatTheModelDoesNotHoldIsRefusedOrSaid`, `LumpedResonator.WhatTheSchemeCannotFollowIsRefused`, `StructureMaterials.ResolvedForAStructureWithUsesByLevelAndStatedLimits` |

A failed calculation is never replaced by an approximate one: the record's shortfall is a warning with
its bound, an unresolved convergence study is a warning with the quantity and its change, and a refused
setting returns no result.

**Found by this validation and fixed.** A plane-wave experiment on a long periodic stack returned
spectra with a reflection above one (1.05) and an error of 0.13 near the band edge without a warning:
its band-edge resonances rang beyond the automatic duration, and the energy left in the grid (1.2e-4)
stayed below the warning level of 1e-3. The experiment now bounds what its record misses
(`PlaneWaveSpectrum::recordLengthChange`), lengthens an automatic record while the bound exceeds 0.01, and
warns when a set record falls short. No tolerance of an existing test was widened.

## XII Shared interfaces for future wave domains

The milestone established one description shared by every wave domain, with no physics in it
(`tools/check_layering.py` keeps `src/core/metastructure` free of physics domains; ADR-000241):

| Shared | Where | Domain-specific part (acoustics today) |
|---|---|---|
| Periodic geometry and unit cells | `metastructure/WaveLattice.h`, `metastructure/UnitCell.h`, `metastructure/CellAssembly.h` | materials resolved by `acoustics/StructureMaterials.h` |
| Bloch-wave analysis data | `metastructure/Dispersion.h` (reciprocal paths, band structures, gaps) | `acoustics/BlochAcoustics.h` (the acoustic equation); mechanical chains use the same band-structure data |
| Dispersion visualization | the band curves, nodes and gaps of the analysis result; the visualization datasets | the analysis `acoustic.periodic-bands` |
| Eigenmode inspection | the mode's field as a dataset on its cell | `acoustics/BlochModes.h` |
| Fidelity | `metastructure/Fidelity.h` (six classes) | every result names one |
| Optimization | the functional-structure adapter of the optimization framework | the analyses' metrics |
| Uncertainty | `coupling::engineeredToleranceStudy` | the analyses' settings and material overrides |
| Demonstration authoring | Demo Studio (`docs/demos/`) | Demonstration J |

Elastic metamaterials, flexural plates, electromagnetic metamaterials and photonic crystals, thermal wave
control and coupled acoustic-elastic structures are prepared for, not implemented: each would supply its
own equations and constitutive relations to these descriptions, and none is forced into the acoustic
solver.

## XIII Testing

| Section | Items | Tests |
|---|---|---|
| 13.1 Geometry | unit-cell construction, periodic assembly, lattice orientation (rotated lattices and content), material regions, defect placement, graded geometry, geometry validity | `WaveLattice.*`, `UnitCell.*`, `CellAssembly.*`, `StructureMaterials.*` |
| 13.2 Physics | acoustic propagation, interface conditions, resonant inclusions, reflection and transmission, dispersion, band-gap identification, focusing, energy flow | the tables above; `WaveDirections.*`, `Waveguides.*` |
| 13.3 Optimization | objective calculations, parameter bounds, constraint enforcement, multi-objective results; design revision preservation | `MetastructureOptimization.*`; `OptimizationPersistence.WorkspacesRoundTripAndStayOutOfTheDesignSnapshot`, `OptimizationUiTest.ARunIsABackgroundJobAndTheDesignIsUnchangedUntilACandidateIsPromoted` |
| 13.4 Visualization | field values, phase, wavefronts, energy vectors, dispersion data, comparison maps; volumes of the three-dimensional run | `StructureDisplay.*`, `StructureVisualization.*`, `EnergyFocusingDemo.*` |
| 13.6 Regression | the Electric Bell, acoustic focusing, passive acoustic focusing and every other demonstration | `DemoStudioTest.EveryDemonstrationRunsFromACleanStateWithRealResults`, `DemoNarration.EveryBundledDemonstrationIsNarratedHonestly` (t2) |

Not covered because not built: an interactive band-diagram view, placement of a target region by pointing
in the viewport (regions are set in the analysis settings; the visualization engine's probe takes typed
positions), and linked side-by-side comparison views (the visualization engine holds the linked-view
state; difference and ratio maps and Demo Studio's comparisons exist).

## Final acceptance (Milestone 31)

| # | Criterion | State | Grounds |
|---|---|---|---|
| 1 | Reusable engineered-wave-structure data model | Fully implemented | the description of XII, with JSON round trips (RES-META-014..016) |
| 2 | Unit-cell geometry | Implemented with limitations | every lattice kind and region shape; polygons and rings in two dimensions only |
| 3 | Periodic structures assembled and analyzed | Implemented with limitations | finite assemblies with defects and grading; analysis in one and two dimensions, three-dimensional Bloch analysis checked only against the empty lattice |
| 4 | Acoustic metamaterial solver operational | Implemented with limitations | heterogeneous fluids in the full-wave solver and the transfer matrices; solids as fluids (no shear waves) |
| 5 | Resonant inclusions physically modeled | Implemented with limitations | lumped Helmholtz, mass-spring and membrane resonators coupled to the field; resonators resolved as geometry are computed but not validated against end-correction formulas |
| 6 | Bloch-Floquet analysis | Implemented with limitations | plane-wave expansion of lossless fluids; rigid regions and resonators refused |
| 7 | Dispersion curves and band structures | Implemented with limitations | data and curves in the analysis; no dedicated band-diagram view |
| 8 | Band gaps identified and characterized | Fully implemented | complete and directional gaps, whole-zone check; a statement about the infinite cell |
| 9 | Finite-structure wave propagation | Implemented with limitations | two dimensions; the duct experiment at normal incidence, the open-region experiment at an angle |
| 10 | Reflection and transmission quantified | Implemented with limitations | power in the plane-wave order; the remainder kept apart |
| 11 | Energy focusing physically calculated | Implemented with limitations | steady two-dimensional fields and the three-dimensional runs of EFM-1; graded-index focusing only (no resonant focusing structure is validated) |
| 12 | Focusing metrics quantitatively defined | Fully implemented | every measure with its written definition |
| 13 | Effective properties retrieved where justified | Implemented with limitations | retrieval for one-dimensional chains; long-wave homogenization in two dimensions; negative values reported, not stored |
| 14 | Homogenization validity reported | Fully implemented | validity range, uncertainty and flags with every value |
| 15 | Geometry optimized with the existing framework | Implemented with limitations | continuous parameters; no categorical variables, no adjoint gradients |
| 16 | Uncertainty and sensitivity | Implemented with limitations | a core function, not in the panel or a service; independent tolerances |
| 17 | The visualization engine displays actual behavior | Implemented with limitations | datasets from solver values in two dimensions and the 3D run's statistics; not opened in the viewport automatically after an analysis |
| 18 | Design workspace integrated | Implemented with limitations | functional structures, panels, services, Python, MCP and a guided workflow; the description is edited as text, no graphical editor |
| 19 | Demonstration J through Demo Studio | Implemented with limitations | runs in the tests with the three-dimensional runs at a reduced frequency; the full-resolution run is evidence |
| 20 | A professional video can be produced | Implemented with limitations | recorded on the frame clock and assembled by an external ffmpeg; validated on one machine (`docs/demos/VIDEO_PRODUCTION_GUIDE.md`) |
| 21 | Analytical and numerical validation tests pass | Fully implemented | this catalogue; the t2 run of the work record |
| 22 | Energy-accounting residuals reported | Implemented with limitations | the audit closes to rounding on the CPU backend; not on CUDA |
| 23 | Existing demonstrations remain functional | Fully implemented | every demonstration runs from a clean state in t2 |
| 24 | Documentation and verification evidence | Fully implemented | requirements RES-META-013..035, this catalogue, `IMPLEMENTATION_STATUS.md`, the evidence of each step |

Not implemented, and stated: a graphical unit-cell editor and a workspace dock; a band-diagram view with
clickable modes; interactive target placement and linked comparison views; Bloch-periodic faces in the
full-wave solver; an elastic metamaterial field solver; resonant focusing; leakage and loss of guided
waves. Prepared for future work: the other wave domains of XII.
