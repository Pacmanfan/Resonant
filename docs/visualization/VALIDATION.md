# Scientific validation of the visualization engine

**Requirements:** RES-VIS-090..092 (`docs/requirements/visualization.md`).
**Decision:** ADR-000275.

Every visualization method is tested against a known mathematical or geometric case,
through the code the application runs (the data model, the render layers on the real
OpenGL 4.5 Core pipeline, the application's widgets). The tables below map each item of
Prompt 28, Part XX, to the test cases that verify it. Suites: `tests/core/` (core/unit)
and `tests/app/` (app/gui, under a virtual display); both run in the t2 tier.

## 20.1 The data model

| Item | Verified by (test case) | Known case |
|---|---|---|
| Scalar datasets | `VisualizationModel.*` (test_visualization_model.cpp) | values, masks and frames of constructed fields; validation refusals |
| Vector datasets | `VisualizationModel.*`, `VisualizationAdapters.ElectromagneticComponentsAreWrappedAndTheirNormIsTheModulesMagnitude` | |E| of the wrapped components equals the solver's own |
| Tensor datasets | `VisualizationModel.*`, `VisualizationTensors.InvariantsOfADiagonalTensorAndTheirInvarianceUnderRotation` | invariants of a diagonal tensor, unchanged by rotation |
| Complex datasets | `VisualizationAdapters.TheAcousticFieldIsWrappedAndMatchesTheMonopoleClosedForm` | the monopole p = A e^{-jkr} / r |
| Particle datasets | `VisualizationParticles.*`, `VisualizationAdapters.AMolecularDynamicsTrajectoryIsRecordedOnRequestAndWrapped` | the run's own kinetic energy from the wrapped velocities |
| Mesh datasets | `VisualizationModel.*`, `VisualizationStructures.TheOuterSurfaceHasOnlyTheOuterFacesAndCarriesFieldsUnchanged` | a cube of hexahedra has 6 n^2 outer faces |
| Time-dependent datasets | `VisualizationModel.*`, `VisualizationParticles.TheInstantShownIsARecordedFrameUnlessInterpolationIsAllowed`, `VisualizationExploration.LinkedViewsAndTheTimelineStayInStep` | recorded instants, interpolation only where allowed |
| Uncertainty metadata | `VisualizationAdapters.AMeasurementKeepsItsUncertaintyBySourceAndItsProvenance`, `VisualizationUncertainty.CategoriesAreKeptApartAndCombinedOnlyWhenAsked` | categories kept apart; root-sum-square only when asked |
| Unit conversions | `VisualizationExploration.DifferencesAndMeasurementsAgreeWithClosedForms`, `VisualizationUncertainty.ResidualsAreFormedAtTheMeasuredSamplesWithoutDividingByZero` | kPa against Pa compared in the first dataset's unit |
| Coordinate transformations | `VisualizationModel.*` (rigid transforms of vectors and tensors) | R v and R T R^T; proper rotations only |

## 20.2 Algorithms

| Item | Verified by | Known case |
|---|---|---|
| Isosurface extraction | `VisualizationIsosurfaces.TheLevelSetOfALinearFieldIsItsExactPlane`, `VisualizationIsosurfaces.ASphereIsClosedOrientedAndFoundToSecondOrder` | a plane exactly; a sphere's area to second order |
| Volume sampling | `VolumeRender.AUniformMediumHasTheEmissionAbsorptionColourOfItsExtinctionPerMetre`, `VisualizationVolume.OpacityIsPerMetreSoTheStepDoesNotChangeTheTransmission` | Beer-Lambert transmission exp(-k L) |
| Interpolation | `VisualizationModel.*` (sampling by the stated interpolation), `ScalarFieldRender.AQuadrilateralInterpolatesBilinearlyAndOpacityBlends` | bilinear and 20-node serendipity shape functions |
| Streamline integration | `VisualizationFlow.TheStreamlinesOfARigidRotationAreCirclesWithTheirTimeOfFlight` | circles of a rigid rotation, time of flight 2 pi / omega |
| Pathline integration | `VisualizationFlow.PathlinesIntegrateATimeDependentFlowAndDifferFromStreaklines` | the closed-form path in a time-dependent flow |
| Tensor eigendecomposition | `VisualizationTensors.GlyphAxesFollowTheEigenvectorsAndKeepTheSigns` | a rotated diagonal tensor's axes and signed values |
| Phase mapping | `VisualizationWaves.*`, `WaveRender.PhaseAndMagnitudeAreDrawnTogether` | a plane wave's phase fronts; the phasor (not its wrapped phase) interpolated |
| LIC | `VisualizationFlow.TheLicTextureIsCorrelatedAlongTheFieldAndNotAcrossIt` | correlation along against across a uniform field |
| Contour generation | `VisualizationScalar.*` | exact level lines of a linear field; the circle of r^2 |
| Field probing | `VisualizationExploration.AProbeReadsEveryDatasetWithItsUnitsAndSource` | values, units, instants and sources of constructed fields |
| Temporal interpolation | `VisualizationExploration.*`, `VisualizationParticles.TheInstantShownIsARecordedFrameUnlessInterpolationIsAllowed` | linear between frames only when asked or allowed |

## 20.3 Rendering

| Item | Verified by | Known case |
|---|---|---|
| Colour mapping | `ScalarFieldRender.TheColourAtAPointIsTheMapsColourOfTheValueThere` | the pixel's colour is the map's colour of the value there |
| Transparency | `ScalarFieldRender.AQuadrilateralInterpolatesBilinearlyAndOpacityBlends`, `IsosurfaceRender.NestedSpheresAreSeenThroughEachOther` | alpha blending against the background |
| Multiple layers | `LayerStackRender.TheStackIsDrawnInOrderHiddenChangedAndRefusedLayerByLayer`, `GlyphRender.TwoFieldsAreDrawnTogetherEachInItsOwnStyle` | order, visibility, independent styles |
| Volume rendering | `VolumeRender.*` | emission-absorption of a uniform medium; clipping; skipping changes nothing |
| Particle rendering | `ParticleRender.*` | spheres where the particles are, depth order |
| Vector glyphs | `GlyphRender.AnArrowCoversItsLengthAlongItsDirectionInTheScalesColour` | an arrow's pixels along its direction and length |
| Deformation | `StructureRender.ElementStressStaysSharpOnTheSurfaceAndTheDeformedShapeMoves`, `VisualizationStructures.DeformationStatesItsExaggerationAndTheTrueDisplacement` | the moved shape where the displacement puts it |
| Camera behaviour | `VisualizationDemo.ADemonstrationDrivesLayersProbesStatesAndDeterministicScreenshots` | a restored state's camera gives the same pixels (digest) |
| Large datasets | `GpuPerformance.LargePopulationsAreOneDrawWithinTheirBudgets` | 1 000 000 particles and 300 000 glyphs within budgets, stated |
| GPU fallback | `GpuPerformance.TheGpuTimeMemoryAndCapabilitiesAreReportedOrSaidMissing` | capabilities with fallbacks; missing reports said |

## 20.4 Scientific correctness

| Item | Verified by |
|---|---|
| Visualization does not alter simulation results | the adapters wrap the solver's memory (pointer identity in `VisualizationAdapters.*`); every derivation is a new dataset and states itself |
| Correct physical units | units parse (`VisualizationModel.*`); derived units (`VisualizationWaves.*`: 1/m, m/s; `VisualizationEnergy.*`: W/m^2) |
| Correct coordinate systems | frames stated and transformed (`VisualizationModel.*`); world positions of the adapters' grids and meshes |
| Correct field magnitudes | `VisualizationAdapters.*` against the solvers' own values; `VisualizationEnergy.ThePoyntingVectorOfAPlaneWave` (|E|^2 / 2 eta) |
| Correct phase handling | `VisualizationWaves.WavefrontsAreTheZeroCrossingsOfTheInstantaneousField`, `VisualizationModel.*` (wrap to (-pi, pi]) |
| Correct tensor transformations | `VisualizationModel.*` (R T R^T), `VisualizationTensors.*` |
| Correct interpolation behaviour | cell values stay constant (`StructureRender.*`, `ScalarFieldRender.MaskedSamplesAreNotDrawnAndCellValuesStaySharp`) |
| Correct temporal alignment | `VisualizationExploration.DifferencesAndMeasurementsAgreeWithClosedForms` (series compared instant by instant, different instants refused) |
| Exaggeration distinguished from physical scale | `VisualizationStructures.DeformationStatesItsExaggerationAndTheTrueDisplacement` (the statement with the true largest displacement) |
