# The scientific visualization data model

**Requirements:** RES-VIS-002..012 (`docs/requirements/visualization.md`).
**Decision:** ADR-000248. **Code:** `src/core/visualization` (the model),
`src/core/coupling/VisualizationAdapters` (the physics results mapped onto it).
**Tests:** `tests/core/test_visualization_model.cpp`,
`tests/core/test_visualization_adapters.cpp`.

Every visualization technique of Resonant reads its data through this model.
It is independent of rendering (no Qt, no OpenGL) and of physics (no domain is
included); the adapters are the one place where a solver's result becomes a
dataset.

## Datasets

| Type | Holds |
|---|---|
| `FieldDataset` | values at the points or cells of a `Geometry`: scalar, vector or second-order tensor (`ComponentLayout`), real or complex, one frame or a series, an optional `Mask`, optional category names |
| `ParticleDataset` | positions per frame and `ParticleAttribute`s; simulated particles or visualization tracers (which name the field they follow); what one particle stands for (`representation`: atom, molecule, grain, parcel, tracer) |
| `Geometry` | a point set, a `StructuredGrid`, a `CellMesh` or a `SampledAxis`, with `Region`s (each with its kind: layer, coating, grain, inclusion, pore, phase, interface, domain, or not stated) and `Feature`s |
| `Metadata` | what a dataset is (below) |
| `ValueView` | a typed, strided view of values with a shared owner: wraps a solver's memory or owns a copy (`copied()`) |

## Metadata: the facts every dataset states

| Fact | Field | If not known |
|---|---|---|
| source solver, source result | `sourceSolver`, `sourceResult` | declared unknown with the reason |
| quantity: id, name, unit (parses, or `dB` / `FS`) | `quantity` | required |
| coordinate frame of positions and components | `frame` (`world`: the project's right-handed frame, m) | required |
| spatial dimension | `Geometry::domainDimension()` (0 points or axis, 1 lines, 2 surfaces, 3 volumes) | derived from the geometry |
| time: static (what the state stands for), series (what the times count from), harmonic (frequency, phase convention, peak or RMS) | `time` | required, checked against the frames |
| sampling resolution | `spacing`, `resolution` | declared unknown |
| interpolation between samples | `interpolation`: none, nearest, linear, cell-constant, element-shape | required, checked against the association and the cells |
| computed precision | `computedPrecision` (the stored precision is the view's type) | declared unknown |
| provenance | `provenance`: computed, measured, synthetic, derived, imported | required |
| uncertainty by source | `uncertainty`: measurement, model, parameter, numerical; absolute, relative or per sample | declared unknown |
| assumptions, derivation | `assumptions`, `derivation` | - |
| multiscale role and scale | `representation`: resolved or homogenized; `scale`: component, representative, cell or local (written only when stated) | empty: not part of a multiscale description |

## Conventions

- Grid index: sample (iu, iv, iw) at `origin + iu/(nu-1) axisU + iv/(nv-1) axisV + iw/(nw-1) axisW`,
  stored at `iu + nu (iv + nv iw)`; grid cells `iu + cu (iv + cv iw)` with `cu = max(nu-1, 1)`.
- Cell node order: lines, triangles and quadrilaterals counter-clockwise;
  hexahedra corners 0-7 then (20-node) edge midpoints 8-11, 12-15, 16-19 as in
  `mechanics/StructuralModel`.
- Natural coordinates: lines t in [0, 1]; triangles and tetrahedra barycentric;
  quadrilaterals and hexahedra [-1, 1].
- Tensor components are named by their labels (`xx`, `yz`, ...); a symmetric
  tensor stores six; `engineeringShear` marks a strain whose off-diagonal
  components are stored doubled.
- Phase: wrapped to (-pi, pi]; harmonic datasets state their convention
  (`e^{+j omega t}` everywhere in Resonant today).

## Units and coordinate frames

- Every quantity's unit is a string the project's unit parser reads (`foundation/Dimensions`:
  SI units and their prefixes, products, quotients and powers such as `W/m^2`, `Pa^2 s`,
  `1/m`), or `dB` / `FS` for levels; `1` marks a dimensionless quantity. A dataset whose unit
  does not parse is invalid.
- Values are stored in the quantity's unit; comparisons convert the second dataset to the first's
  unit (`difference`, `residuals`) and refuse units of another dimension.
- Positions are metres in the dataset's frame; `world` is the project's right-handed frame (the
  scene's axes). A dataset in another frame states it (a body frame) and is brought to the world
  frame by a proper rigid transform (`transformDataset`), vectors as R v and tensors as R T R^T.
- Time is seconds: a series counts from the origin it states, a harmonic dataset states its
  frequency, its phase convention (`e^{+j omega t}` throughout Resonant) and whether amplitudes
  are peak or RMS.
- Phases are radians wrapped to (-pi, pi]; levels state their reference (20 log10 for field
  quantities, 10 log10 for power quantities).

## Derived quantities (`DerivedQuantities.h`)

`magnitude`, `realPart`, `imaginaryPart`, `phase`, `instantaneous`,
`component`, `vonMises`, `principalValue`, `principalDirection`, `trace`,
`decibels`, plus `wrapPhase` and `unwrapPhase`. Each returns a new dataset
with provenance `derived`, a named quantity, its derivation and its
uncertainty declared not propagated; each refuses what it does not define
(the phase of a real value, the von Mises stress of a strain, a level of a
level, the magnitude of a tensor).

## Frames and sampling

`transformDataset` applies a proper rigid transform (positions, R v, R T R^T)
and records it. `sampleAt` (and `sampleAxisAt`) read a dataset at a position
the way its interpolation says, report the samples and weights used and never
blend a masked sample in. Point location on a mesh tests every cell: it is
meant for probes.

## JSON

`toJson` / `fieldDatasetFromJson` / `particleDatasetFromJson`:
`{"format": "resonant.vis-dataset", "version": 1, "type": "field" | "particles", ...}`
with every value in its stored type (complex values interleaved, non-finite
values as `"nan"`, `"inf"`, `"-inf"`). A dataset read back owns its values.

## Physics-to-visualization contracts (`coupling/VisualizationAdapters.h`)

| Adapter | Dataset | Memory | Interpolation | Time | Unknown |
|---|---|---|---|---|---|
| `acousticFieldDataset` | acoustic pressure, complex scalar on the field grid, near-source mask | wrapped | linear (a display reconstruction between evaluated samples) | harmonic, peak, e^{+j omega t} | uncertainty |
| `fdtdSnapshotDataset` | instantaneous pressure, series on the (strided) snapshot frame | every snapshot wrapped | linear | series from the start of the run | uncertainty (the dispersion is stated) |
| `fdtdStatisticDataset` | `peak` (Pa) or `exposure` (Pa^2 s) per cell | wrapped | nearest | static, with what it stands for | uncertainty |
| `fdtdHarmonicDataset` | steady-state pressure phasors (double) | wrapped | linear | harmonic, with the analysis window | uncertainty |
| `fdtdMaterialDataset` | material index with names | wrapped (a region of medium only: one byte per cell owned) | nearest | static | - |
| `emFieldDataset` | E (V/m) or H (A/m), complex vector, exclusion mask | three components wrapped | linear | harmonic, peak | uncertainty |
| `layeredGeometry` | 20-node mesh, a region per layer | nodes used in place, connectivity copied | - | - | - |
| `layeredDisplacementDataset` | displacement (m), vector at the nodes | wrapped (stride 3) | element shape | static | source result, uncertainty |
| `layeredStressDataset` | Cauchy stress (Pa), symmetric tensor per element (xx yy zz xy yz zx) | wrapped (stride of the element result) | cell-constant | static | source result, uncertainty |
| `matterViewDataset` | the view's field on its surface triangles, regions and features | per node wrapped; per element one value per triangle copied | linear / cell-constant | static | uncertainty |
| `measurementDataset` | a record on its time, frequency or swept axis | values, axis and per-sample uncertainty wrapped | none | static (the axis carries time or frequency) | uncertainty when the record has no budget |
| `crystalParticles` | atoms with species, one frame | positions computed (owned) | none | static | source solver |
| `layeredInterfaceDatasets` | the layered solid's interface points: state (categories), normal and shear traction (Pa), opening and slip (m), failure index | tractions, opening and slip wrapped (stride of the point result); state and failure index owned | none | static | source result, uncertainty |
| `mdTrajectoryParticles` | atoms per recorded step with velocity, mass, species | positions, velocities, masses wrapped | none | series | uncertainty |

## Techniques on the model

Every technique built on the model, with the data it takes, its uses, limits,
cost and code, is listed in `docs/visualization/TECHNIQUES.md`.
