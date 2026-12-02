# The visualization API

**Requirements:** RES-VIS-001..092 (`docs/requirements/visualization.md`). The model and the
techniques are C++ in `src/core/visualization` (no Qt, no OpenGL, no physics), the drawing
in `src/render`, the application side in `src/app`, the physics mapped onto the model in
`src/core/coupling/VisualizationAdapters`. Every entry point returns a `Result` or `Status`
that says why it refuses.

## The data model (`src/core/visualization`)

| Header | Entry points |
|---|---|
| `ValueBuffer.h` | `ValueView` (typed, strided, shared owner): `wrap`, `own`, `real`, `value`, `aliases` |
| `DataMetadata.h` | `Metadata` (quantity, unit, frame, time, resolution, interpolation, precision, provenance, uncertainty, assumptions, derivation, declared unknowns), `QuantityInfo`, `TimeInfo` |
| `DataGeometry.h` | `Geometry` (`ofPoints`, `ofGrid`, `ofMesh`, `ofAxis`), `StructuredGrid`, `CellMesh`, `SampledAxis`, `Region` (with its kind), `Feature` |
| `FieldDataset.h` | `FieldDataset` (association, `ComponentLayout`, complex, frames, `Mask`, categories): `value`, `real`, `vector`, `tensor`, `validate` |
| `ParticleDataset.h` | `ParticleDataset` (simulated or tracers, representation, frames, attributes) |
| `DerivedQuantities.h` | `magnitude`, `realPart`, `imaginaryPart`, `phase`, `instantaneous`, `component`, `vonMises`, `principalValue`, `principalDirection`, `trace`, `invariant`, `deviatorNorm`, `decibels`, `wrapPhase`, `unwrapPhase` |
| `FrameTransform.h` | `RigidTransform`, `transformGeometry`, `transformDataset` |
| `FieldSampling.h` | `sampleAt`, `sampleValidated`, `sampleAxisAt`, `shapeFunctions` |
| `DatasetJson.h` | `toJson`, `fieldDatasetFromJson`, `particleDatasetFromJson` (`resonant.vis-dataset` v1) |

## Techniques (`src/core/visualization`)

| Header | Entry points |
|---|---|
| `ColorMap.h` | `builtInColorMaps`, `findColorMap`, `colorMapFromJson`, `ColorScale`, `resolve`, `normalized`, `colorOf`, `niceTicks`, `makeLegend` |
| `Contours.h` | `automaticLevels`, `contourLines`, `filledContours` |
| `DensityMap.h` | particle number and attribute densities |
| `Glyphs.h` | `vectorGlyphs`, `decimateGlyphs` |
| `TransferFunction.h` | `TransferFunction`, `transferPresets`, `transferPreset`, `sampleOpacity` |
| `ParticleEncoding.h` | `particleView`, `inspectParticle`, `pickParticle` |
| `FlowLines.h` | `streamlines`, `pathlines`, `streaklines`, `streamlineTracers`, `lineIntegralConvolution`, `seedGrid`, `seedRegion` |
| `Isosurfaces.h` | `isosurfaces`, `surfaceGeometry`, `sampleOnSurface`, `crossSection` |
| `TensorGlyphs.h` | `tensorGlyphs`, `directionalSurface`, `youngsModulusSurface` |
| `WaveAnalysis.h` | `localWavenumber`, `localPhaseSpeed`, `groupSpeedBetween`, `interferenceFactor`, `superpose`, `standingWave`, `harmonicAnimation`, `superposeInTime`, `phaseMagnitudeLegend` |
| `Structures.h` | `outerSurface`, `onSurface`, `deformed`, `automaticDeformationScale`, `regionMap` |
| `Analytical.h` | `phasePortrait`, `poincareSection`, `restPointEstimates`, `spectrogram`, `scalogram`, `modalAssurance`, `modalAssuranceDataset` |
| `UncertaintyDisplay.h` | `standardUncertainty`, `uncertaintyBand`, `relativeUncertainty`, `uncertaintyOpacity`, `localSensitivity`, `rankInfluence`, `residuals` |
| `EnergyFlow.h` | `poyntingVector`, `acousticIntensity`, `acousticEnergyDensity`, `energyPathway` |
| `Exploration.h` | `probe`, `profileAlong`, `atTime`, `LinkedState`, `Timeline`, `difference`, `distance`, `angle`, `polygonArea`, `enclosedVolume`, `lineIntegral`, `surfaceIntegral`, `volumeIntegral` |
| `VisualizationScene.h` | `Technique`, `Layer`, `DatasetRegistry`, `LayerStack` (`resonant.vis-layers` v1) |
| `Presets.h` | `builtInPresets`, `applyPreset`, `Encoding`, `checkEncoding`, `legendsOf`, `savePreset`, `loadPreset` (`resonant.vis-preset`) |
| `Performance.h` | `Budget`, `decimate`, `volumeResolution`, `Quality`, `qualitySettings`, `FrameClock`, `FrameStats`, `summary`, `Capability`, `fallbackNotices` |
| `Configuration.h` | `VisualizationConfiguration` (`resonant.vis-configuration` v2), `referencesOf` |

## Drawing (`src/render`)

| Class | Draws |
|---|---|
| `ScalarFieldLayer` | real scalars on planar grids and surface meshes per fragment; complex scalars as phase and magnitude (`PhaseView`) |
| `GlyphLayer` | glyph sets, instanced |
| `VolumeLayer` | the Living Wave Engine's volumes, with transfer functions, clipping and empty-space skipping (`displayTransfer`) |
| `ParticleLayer` | particle views, instanced impostors |
| `TensorGlyphLayer` | tensor glyphs, instanced |
| `FlowLineItems`, `IsosurfaceMesh` | flow lines as line items, isosurfaces as mesh items |
| `LayerStackRenderer` | a layer stack and its registry |
| `GpuDiagnostics` | `GpuTimer`, `queryGpuMemory`, `processResidentBytes`, `gpuCapabilities` |

## The application (`src/app`)

| Class | Role |
|---|---|
| `VisualizationWorkspace` | the window's registry, stack, time, probes and states; `importResults`; the Demo Studio's `layers` action (`demoAction`) |
| `VisualizationPanel` | the Visualization dock |
| `ColorLegendWidget`, `FieldImageWidget` | legends; planar datasets as images with their axes |

## Physics to visualization (`src/core/coupling/VisualizationAdapters`)

The contracts (what each adapter wraps, its interpolation, time and what it declares
unknown) are in `docs/visualization/DATA_MODEL.md`.
