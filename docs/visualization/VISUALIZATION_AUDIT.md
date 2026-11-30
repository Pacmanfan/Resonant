# Visualization architecture and gap audit (Prompt 28, Part I)

**Request:** REQ-CHAT-20261128-012. **Requirement:** RES-VIS-001
(`docs/requirements/visualization.md`). **Decision:** ADR-000248.

What exists was read from the code (`src/render`, `src/app`, the result types
of every solver) at the start of milestone 28. Each later part of the prompt
(REQ-CHAT-20261128-013..032) extends what is listed here instead of building a
second system.

## 1. Graphics stack

| Item | What it is |
|---|---|
| API | OpenGL 4.5 Core through Qt 6 (`QOpenGLFunctions_4_5_Core`, `QOpenGLWidget`); the surface format is requested once (`render::requiredSurfaceFormat`, depth buffer, multisampling). |
| Renderer | `render::Renderer`: a lifecycle (initialize with a current context, render, shutdown), a `ShaderLibrary`, and an ordered list of `RenderLayer`s; `addLayer` appends further layers. It knows no scene object and no widget (`app/SceneRenderBridge` turns the scene into draw items). |
| GPU features used | Vertex and index buffers, 3D textures (`glTextureStorage3D`, in-place `glTextureSubImage3D`), alpha blending, fragment-shader colour maps and ray marching. |
| Not used | Compute shaders, instanced drawing, shader storage buffers, transfer-function textures, render-to-texture passes (no order-independent transparency, no progressive accumulation), GPU timer queries. |
| Compute | CUDA for the full-wave solver only (`src/core/compute`, `acceleration.pri`); nothing of the display runs on CUDA. |
| Fallback | The viewport requires OpenGL 4.5 Core. `VolumeLayer::volumeAvailable()` reports when the ray-marching program fails to build; the Living Wave Engine then shows slices and says so. There is no other fallback path. |

## 2. Visualization techniques that exist

| Technique | Where | Data it takes | GPU / CPU | State |
|---|---|---|---|---|
| Ground grid and axes | `render::GridLayer` | camera distance | GPU lines | implemented |
| Scene meshes, opaque then translucent | `render::MeshLayer` | `TriangleMesh` per object, cached by identity | GPU | implemented |
| Marker lines | `render::LineLayer` (two: under and over the volumes) | line segments | GPU, refilled every frame | implemented |
| Complex field slices (magnitude, phase, instantaneous, intensity, dB) | `render::FieldLayer` | complex single-precision scalars on a structured grid (RG32F 3D texture) | GPU: the quantity is chosen in the shader; changing it, the scale or the animation phase never re-uploads | implemented |
| Ray-marched scalar volume with material map, cut-away and three slices | `render::VolumeLayer` (Living Wave Engine) | real single-precision scalars on a grid (R32F), a uint8 material map (R8) | GPU; a new time step replaces the texture's contents in place | implemented with limitations (fixed signed / magnitude colour scales, power-law opacity, no transfer-function editor, no clipping planes beyond one axis cut, no empty-space skipping) |
| Per-vertex scalar meshes (deformation, stress) | `render::ScalarMeshLayer` | positions, normals, one value per vertex | GPU draw; the mesh is rebuilt on the CPU | implemented with limitations (see 4) |
| Camera orbit and camera paths | `render::Camera`, `render::CameraPath` | poses on a parameter axis | CPU mathematics | implemented |
| Line plots | `app/PlotWidget` (QPainter) | curves, optional logarithmic x, markers | CPU | implemented |
| Energy-flow graph (band widths proportional to calculated amounts) | `app/EnergyFlowView` | an accounting report's nodes and edges | CPU | implemented (a Sankey-style view of one report) |
| Layer-stack drawing | `app/StackView` | an architected-matter stack | CPU | implemented |
| Probe traces, spectra, recorded instants | `app/TimeSignalPanel`, `app/FieldAnalysisPanel` | full-wave probe records; point reports | CPU | implemented |
| Material view of a stack (regions, boundaries, interfaces, directions, one field) | `coupling/MatterVisualization` (REQ-CHAT-20261128-008) drawn by the matter panel | surfaces and a per-element or per-node field | CPU geometry, GPU draw | implemented |
| Wave playback (clock, side-by-side, overlay) | `app/WaveAnimationController` | full-wave snapshots | CPU clock, GPU volume | implemented |
| Demo Studio camera, visualization, animate, capture actions | `app/DemoController`, `core/demo` | profile and sequence JSON | - | implemented (the `visualization` action switches the acoustic display quantity) |

Not present: colour legends as a reusable component, discrete / logarithmic /
custom colour maps, contours, isosurfaces, vector glyphs, streamlines,
pathlines, streaklines, LIC, tensor glyphs, particles, phase-space plots,
spectrograms, wavelets, uncertainty displays, residual maps, a universal probe,
linked views, a layer manager, presets, a visualization configuration format,
performance diagnostics.

## 3. Data each solver produces

| Result | Layout | Precision | Notes |
|---|---|---|---|
| `acoustics::FieldResult` | complex pressure phasors on a `GridFrame` (index iu + nu (iv + nv iw)), a uint8 near-source mask, statistics | evaluated in double, stored `complex<float>` | peak amplitude, e^{+j omega t}; refused above 1 GiB |
| `fdtd::FdtdResult` | snapshots `vector<vector<float>>` on the (strided) snapshot frame; per-cell peak and exposure (float); harmonic field `complex<double>`; uint8 material map with names; probe traces; energy | the backend's, stated in `RunOutput::backend`; snapshots stored single | `snapshotField(i)` converts a snapshot into a new complex `FieldResult` (see 4) |
| `em::EmFieldResult` | E and H as three `vector<complex<float>>` each (one array per component) on a `SampleGrid` (same index convention), a uint8 exclusion mask | evaluated in double, stored single | peak phasors, e^{+j omega t} |
| `mechanics::StructuralResult` | dof vectors (double) of a `StructuralModel`; per-element stresses | double | static, modal, harmonic, transient |
| `mechanics::LayeredStaticResult` | 20-node hexahedral mesh (`StructuralModel`, Solid20), displacement dofs interleaved (ux uy uz per node), per-element stress at the centre in Voigt order xx yy zz xy yz zx, interface points | double | Voigt order differs from the plasticity module's (xx yy zz yz xz xy): the order must be data, not an assumption |
| `coupling::MatterView` | surface triangles of the regions; one field per element (vertices duplicated per face, so it draws flat) or per node | double | the only existing cell-data display, made by duplicating vertices |
| `experiments::MeasurementRecord` + `MeasurementData` | real or complex values on a time base or an axis (frequency, swept quantity), an uncertainty budget by source and type, per-sample standard uncertainty in `auxiliary` for imported data | stored double | data category (raw, calibrated, processed, simulated, reconstructed, command) and the simulated-device flag say what the numbers are |
| `atomistic::MdResult` | energies, temperature, g(r), MSD at the sample times | double | no positions were recorded: there was no trajectory to visualize (added on request by this audit, `MdSettings::trajectoryEvery`) |
| `multiphysics::quantityRegistry` | typed quantity descriptors (id, SI unit, rank, real/complex, meaning) | - | the quantity ids the visualization model reuses |

## 4. Copies, CPU work, memory and precision

- **Full-wave snapshot display (`FdtdController`)**: `FdtdResult::snapshotField`
  copies a float snapshot into a new `FieldResult` of `complex<float>` plus a
  uint8 mask: 9 bytes per sample instead of 4, a second copy per shown instant.
  The Living Wave Engine's volume path does not copy (it points the volume at
  the snapshot). The data model wraps the snapshots in place
  (`coupling::fdtdSnapshotDataset`).
- **Electromagnetic display (`EmController`)**: `componentArray` copies the
  selected component (or computes |E|, |H|) into a new array on every display
  change. The data model wraps the three components where they are
  (`coupling::emFieldDataset`); the magnitude is a derivation.
- **Mechanical animation (`MechanicsController`)**: the deformed surface and
  its values are rebuilt on the CPU and re-uploaded for every animation phase
  (a 30 fps timer); von Mises stresses are **averaged from the elements onto
  the nodes**, a smoothing the solver never computed, and the averaging takes
  the first 2, 4 or 8 nodes of an element by kind. The data model keeps
  element values per cell (cell-constant, RES-VIS-005); the deformation on the
  GPU belongs to Part IX (REQ-CHAT-20261128-021).
- **Material map in the volume**: the uint8 material texture is sampled with
  linear filtering, so a cell-constant map is blended across one cell at every
  interface (the edge highlight uses that gradient). Cell-constant data is
  read as nearest in the data model; the renderer keeps its display filter
  until the volume work (REQ-CHAT-20261128-015) states it per layer.
- **GPU copies**: every field shown on the GPU is a second copy of the CPU
  result (a 3D texture of the same size, single precision). There is no
  memory budget across layers; the acoustic field refuses its own result above
  1 GiB; the full-wave solver's snapshot stride is the only reduction.
- **Precision**: every texture is single precision; double-precision results
  (full-wave harmonic, mechanics, measurements) are narrowed at upload. The
  data model keeps the stored precision and says what it was computed in.

## 5. Opportunities to reuse

- `RenderLayer` / `Renderer::addLayer` carry every new technique as a layer;
  `FieldLayer` and `VolumeLayer` are the scalar-grid techniques to extend
  (colour maps, transfer functions, clipping) rather than replace.
- `CameraPath` and `WaveAnimationController`'s clock are the time and camera
  machinery for a universal timeline (Part XII) and Demo Studio (Part XVIII).
- `PlotWidget`, `EnergyFlowView`, `TimeSignalPanel` are the plot, Sankey and
  signal views to extend (Parts X and XI).
- `foundation/Dimensions` parses every unit; `multiphysics::quantityRegistry`
  names quantities; `experiments::UncertaintyBudget` is the uncertainty model
  of measurements; the coupling adapters already map domains for the engine and
  the optimizer, so visualization adapters follow the same pattern.
- Demo Studio's `visualization`, `camera`, `animate` and `capture` actions are
  extended with layer and preset actions (Part XVIII); its eight demonstrations
  A-H and Demo V keep working on the existing layers.

## 6. Decision taken here (ADR-000248)

The unified data model (`src/core/visualization`, RES-VIS-002..011) and the
adapters (`coupling/VisualizationAdapters`, RES-VIS-012) are implemented in
this request. Nothing in the renderer or the panels changes yet: each
technique of the later parts consumes the model and records its own state
(implemented and verified, implemented with limitations, architecturally
prepared, not implemented) in `IMPLEMENTATION_STATUS.md`.

| Part | Request | Reuses |
|---|---|---|
| III scalar fields, colour maps, contours | REQ-013 | `FieldLayer`, `ScalarMeshLayer` colour code, the data model's sampling |
| VI vector fields and glyphs | REQ-014 | the model's vector layouts, `LineLayer`; instancing is new |
| IV volumes and transfer functions | REQ-015 | `VolumeLayer` |
| V particles | REQ-016 | the particle datasets, the MD trajectory adapter |
| VI.3-7 streamlines, pathlines, LIC | REQ-017 | grid sampling (RES-VIS-010) |
| III.4 isosurfaces | REQ-018 | grids and cell meshes |
| VII tensors | REQ-019 | principal values and directions (RES-VIS-008), frame transforms |
| VIII waves and phase | REQ-020 | phase, instantaneous value, unwrap (RES-VIS-008) |
| IX structures and materials | REQ-021 | the layered-solid and matter-view adapters |
| X analytical views | REQ-022 | `PlotWidget`, axis datasets |
| X.5 uncertainty | REQ-023 | uncertainty by source in the metadata |
| XI energy flow | REQ-024 | `EnergyFlowView`, the accounting reports |
| XII probes and linked views | REQ-025 | `sampleAt`, `CameraPath`, the playback clock |
| XIII layer manager | REQ-026 | `Renderer` layers |
| XIV presets | REQ-027 | the layer manager |
| XVI GPU performance | REQ-028 | the zero-copy views, texture reuse of `VolumeLayer` |
| XVII configuration | REQ-029 | the JSON form (RES-VIS-011) |
| XVIII Demo Studio | REQ-030 | the existing actions |
| XIX GUI | REQ-031 | `.ui` forms in `src/app/forms` |
| XX testing | REQ-032 | the tests of every part |
